// SPDX-License-Identifier: LGPL-2.1-or-later
#include "7zip/Archive/StdAfx.h"

#include "formats/zstd/zstdseekablestream.h"

#include "7zip/Common/StreamUtils.h"
#include "Common/ComTry.h"
#include "Common/MyCom.h"
#include "archive/streams/seekposition.h"
#include "platform/cpu/CpuArch.h"
#define XXH_STATIC_LINKING_ONLY
#include "zstd/lib/common/xxhash.h"
#define ZSTD_STATIC_LINKING_ONLY
#include "zstd/lib/zstd.h"
#include "zstd/lib/zstd_errors.h"
#include <algorithm>
#include <array>
#include <mutex>
#include <vector>

namespace NArchive::NZstd {
namespace {
// Zstandard Seekable Format 0.1.0, seek table footer and skippable frame.
constexpr UInt32 kSeekableMagic = 0x8f92eab1;
constexpr UInt32 kMaxIndexedFrames = 1u << 20;
constexpr UInt64 kMaxCachedFrame = 8u << 20;

struct SeekPoint {
    UInt64 packed;
    UInt64 unpacked;
    UInt32 checksum;
};
} // namespace

struct SeekTable {
    CMyComPtr<IInStream> input;
    std::vector<SeekPoint> frames;
    bool checksums = false;
    mutable std::mutex inputMutex;

    HRESULT ReadAt(UInt64 offset, void *data, size_t size) const {
        std::lock_guard lock(inputMutex);
        RINOK(InStream_SeekSet(input, offset))
        return ReadStream_FALSE(input, data, size);
    }
};

HRESULT ReadSeekTable(IInStream *input, UInt64 size, IArchiveOpenCallback *progress,
                      std::shared_ptr<SeekTable> &table, SeekTableProbe &probe) {
    constexpr size_t footerSize = kSeekTableFooterSize;
    constexpr size_t headerSize = 8;
    if (size < footerSize)
        return S_OK;
    auto candidate = std::make_shared<SeekTable>();
    candidate->input = input;
    Byte footer[footerSize];
    RINOK(candidate->ReadAt(size - footerSize, footer, sizeof(footer)))
    probe.footerSignature = GetUi32(footer + 5) == kSeekableMagic;
    const UInt32 count = GetUi32(footer);
    const Byte descriptor = footer[4];
    candidate->checksums = (descriptor & 0x80) != 0;
    const size_t entrySize = candidate->checksums ? 12 : 8;
    const UInt64 payloadSize = UInt64(count) * entrySize + footerSize;
    if (payloadSize > UINT32_MAX || payloadSize + headerSize > size)
        return S_OK;
    const UInt64 tableOffset = size - payloadSize - headerSize;
    if (probe.footerSignature)
        probe.claimedOffset = tableOffset;
    Byte header[headerSize];
    RINOK(candidate->ReadAt(tableOffset, header, sizeof(header)))
    if (GetUi32(header) != kSeekTableMagic)
        return S_OK;
    if (GetUi32(header + 4) != payloadSize || (descriptor & 0x7c))
        return S_OK;
    // Large indexes can still be read with the ordinary sequential decoder.
    if (count > kMaxIndexedFrames) {
        probe = {};
        return S_OK;
    }

    candidate->frames.reserve(size_t(count) + 1);
    UInt64 packed = 0, unpacked = 0;
    constexpr UInt32 batch = 1024;
    std::array<Byte, batch * 12> entries;
    for (UInt32 start = 0; start < count; start += batch) {
        if (progress)
            RINOK(progress->SetCompleted(nullptr, nullptr))
        const auto n = (std::min)(batch, count - start);
        RINOK(candidate->ReadAt(tableOffset + headerSize + UInt64(start) * entrySize,
                                entries.data(), n * entrySize))
        for (UInt32 i = 0; i < n; ++i) {
            const auto *entry = entries.data() + i * entrySize;
            const UInt32 packedSize = GetUi32(entry);
            const UInt32 unpackedSize = GetUi32(entry + 4);
            if (packedSize == 0 || packedSize > tableOffset - packed)
                return S_OK;
            candidate->frames.push_back(
                {packed, unpacked, candidate->checksums ? GetUi32(entry + 8) : 0});
            packed += packedSize;
            unpacked += unpackedSize;
        }
    }
    if (packed != tableOffset)
        return S_OK;
    if (!probe.footerSignature) {
        probe.claimedOffset = tableOffset;
        return S_OK;
    }
    candidate->frames.push_back({packed, unpacked, 0});
    table = std::move(candidate);
    return S_OK;
}

UInt64 SeekTableSize(const SeekTable &table) { return table.frames.back().unpacked; }

namespace {
class FrameDecoder {
    std::unique_ptr<ZSTD_DCtx, decltype(&ZSTD_freeDCtx)> context_{ZSTD_createDCtx(), ZSTD_freeDCtx};
    std::vector<Byte> inputBytes_ = std::vector<Byte>(ZSTD_DStreamInSize());
    std::vector<Byte> outputBytes_ = std::vector<Byte>(ZSTD_DStreamOutSize());

  public:
    template <class Output>
    HRESULT Decode(const SeekTable &table, size_t index, Int32 &result, Output output,
                   std::span<const Byte> dictionary = {}, bool ignoreFrameChecksum = false) {
        using namespace NExtract::NOperationResult;
        result = kDataError;
        if (!context_)
            return E_OUTOFMEMORY;
        if (ZSTD_isError(ZSTD_DCtx_reset(context_.get(), ZSTD_reset_session_only)))
            return E_FAIL;
        if (ignoreFrameChecksum &&
            ZSTD_isError(ZSTD_DCtx_setParameter(context_.get(), ZSTD_d_forceIgnoreChecksum,
                                                ZSTD_d_ignoreChecksum)))
            return E_FAIL;
        if (!dictionary.empty()) {
            const auto load =
                ZSTD_DCtx_loadDictionary(context_.get(), dictionary.data(), dictionary.size());
            if (ZSTD_isError(load))
                return ZSTD_getErrorCode(load) == ZSTD_error_memory_allocation
                           ? E_OUTOFMEMORY : S_FALSE;
        } else {
            const auto load = ZSTD_DCtx_loadDictionary(context_.get(), nullptr, 0);
            if (ZSTD_isError(load))
                return E_FAIL;
        }
        const auto &begin = table.frames[index];
        const auto &end = table.frames[index + 1];
        UInt64 packed = begin.packed, unpacked = begin.unpacked;
        ZSTD_inBuffer input{inputBytes_.data(), 0, 0};
        XXH64_state_t checksum;
        if (table.checksums)
            XXH64_reset(&checksum, 0);

        for (;;) {
            if (input.pos == input.size && packed < end.packed) {
                const auto n = size_t(std::min<UInt64>(inputBytes_.size(), end.packed - packed));
                RINOK(table.ReadAt(packed, inputBytes_.data(), n))
                packed += n;
                input = {inputBytes_.data(), n, 0};
            }
            const auto start = input.pos;
            ZSTD_outBuffer decoded{outputBytes_.data(), outputBytes_.size(), 0};
            const auto status = ZSTD_decompressStream(context_.get(), &decoded, &input);
            if (ZSTD_isError(status)) {
                const auto error = ZSTD_getErrorCode(status);
                if (error == ZSTD_error_memory_allocation)
                    return E_OUTOFMEMORY;
                if (error == ZSTD_error_checksum_wrong)
                    result = kCRCError;
                return S_FALSE;
            }
            if (decoded.pos > end.unpacked - unpacked)
                return S_FALSE;
            if (table.checksums)
                XXH64_update(&checksum, outputBytes_.data(), decoded.pos);
            RINOK(output(unpacked, outputBytes_.data(), decoded.pos, packed - input.size + input.pos))
            unpacked += decoded.pos;
            if (status == 0)
                break;
            if (input.pos == start && decoded.pos == 0)
                return S_FALSE;
        }
        if (packed != end.packed || input.pos != input.size || unpacked != end.unpacked)
            return S_FALSE;
        if (table.checksums && UInt32(XXH64_digest(&checksum)) != begin.checksum) {
            result = kCRCError;
            return S_FALSE;
        }
        result = kOK;
        return S_OK;
    }
};

class IndexedStream final : public IInStream, public CMyUnknownImp {
    Z7_COM_UNKNOWN_IMP_2(IInStream, ISequentialInStream)
    std::shared_ptr<SeekTable> table_;
    FrameDecoder decoder_;
    UInt64 position_ = 0;
    size_t cachedIndex_ = size_t(-1);
    std::vector<Byte> cache_;

  public:
    explicit IndexedStream(std::shared_ptr<SeekTable> table) : table_(std::move(table)) {}

    Z7_COM7F_IMF(Seek(Int64 offset, UInt32 origin, UInt64 *position)) override {
        return SeekStreamPosition(offset, origin, SeekTableSize(*table_), position_, position);
    }

    Z7_COM7F_IMF(Read(void *data, UInt32 size, UInt32 *processed)) override {
        COM_TRY_BEGIN
        if (processed)
            *processed = 0;
        if (!size || position_ >= SeekTableSize(*table_))
            return S_OK;
        auto *dest = static_cast<Byte *>(data);
        const UInt64 end = std::min<UInt64>(position_ + size, SeekTableSize(*table_));
        UInt64 next = position_;
        while (next < end) {
            const auto &frames = table_->frames;
            const auto after = std::upper_bound(frames.begin(), frames.end(), next,
                                                [](UInt64 offset, const SeekPoint &point) {
                                                    return offset < point.unpacked;
                                                });
            const size_t index = size_t(after - frames.begin() - 1);
            const UInt64 frameStart = frames[index].unpacked;
            const UInt64 readEnd = (std::min)(end, after->unpacked);
            if (index != cachedIndex_) {
                cachedIndex_ = size_t(-1);
                const UInt64 frameSize = after->unpacked - frameStart;
                const bool cacheFrame = frameSize <= kMaxCachedFrame;
                cache_.resize(cacheFrame ? size_t(frameSize) : 0);
                Int32 result;
                RINOK(decoder_.Decode(*table_, index, result,
                                      [&](UInt64 offset, const Byte *bytes, size_t count, UInt64) {
                    if (cacheFrame) {
                        memcpy(cache_.data() + (offset - frameStart), bytes, count);
                    } else {
                        const auto begin = (std::max)(next, offset);
                        const auto limit = (std::min)(readEnd, offset + count);
                        if (begin < limit)
                            memcpy(dest + (begin - position_), bytes + (begin - offset), limit - begin);
                    }
                    return S_OK;
                }))
                if (cacheFrame)
                    cachedIndex_ = index;
            }
            if (index == cachedIndex_)
                memcpy(dest + (next - position_), cache_.data() + (next - frameStart), readEnd - next);
            next = readEnd;
        }
        if (processed)
            *processed = UInt32(end - position_);
        position_ = end;
        return S_OK;
        COM_TRY_END
    }
};
} // namespace

HRESULT OpenIndexedStream(std::shared_ptr<SeekTable> table, ISequentialInStream **stream) {
    *stream = nullptr;
    if (!table)
        return S_FALSE;
    CMyComPtr<ISequentialInStream> cursor = new IndexedStream(std::move(table));
    *stream = cursor.Detach();
    return S_OK;
}

HRESULT ExtractIndexedStream(const SeekTable &table, ISequentialOutStream *output,
                             ICompressProgressInfo *progress, Int32 &result,
                             std::span<const Byte> dictionary, bool ignoreFrameChecksum) {
    result = NExtract::NOperationResult::kOK;
    FrameDecoder decoder;
    for (size_t i = 0; i + 1 < table.frames.size(); ++i) {
        std::span<const Byte> selected;
        if (!dictionary.empty()) {
            const auto &begin = table.frames[i];
            const auto &end = table.frames[i + 1];
            Byte header[ZSTD_FRAMEHEADERSIZE_MAX];
            const auto size = size_t(std::min<UInt64>(sizeof(header), end.packed - begin.packed));
            RINOK(table.ReadAt(begin.packed, header, size))
            if (size >= 4 && GetUi32(header) == ZSTD_MAGICNUMBER) {
                selected = dictionary;
                if (ZSTD_getDictID_fromFrame(header, size) == 0) {
                    // Length and checksum checks also cover the probe. Publish
                    // bytes only after deciding how to decode this frame.
                    const auto probe = [&](UInt64, const Byte *, size_t, UInt64) -> HRESULT {
                        return progress->SetRatioInfo(&begin.packed, &begin.unpacked);
                    };
                    const auto ordinary =
                        decoder.Decode(table, i, result, probe, {}, ignoreFrameChecksum);
                    if (ordinary == S_OK) {
                        selected = {};
                        if (!output)
                            continue;
                    } else {
                        if (ordinary != S_FALSE)
                            return ordinary;
                        const Int32 ordinaryError = result;
                        const auto withDictionary = decoder.Decode(
                            table, i, result, probe, selected, ignoreFrameChecksum);
                        if (withDictionary == S_FALSE) {
                            if (ordinaryError == NExtract::NOperationResult::kCRCError)
                                result = ordinaryError;
                            return S_OK;
                        }
                        RINOK(withDictionary)
                        if (!output)
                            continue;
                    }
                }
            }
        }
        const auto status = decoder.Decode(table, i, result,
                                           [&](UInt64 offset, const Byte *bytes, size_t count,
                                               UInt64 packed) -> HRESULT {
            if (output && count)
                RINOK(WriteStream(output, bytes, count))
            const UInt64 written = offset + count;
            return progress->SetRatioInfo(&packed, &written);
        }, selected, ignoreFrameChecksum);
        if (status == S_FALSE)
            return S_OK;
        RINOK(status)
    }
    return S_OK;
}
} // namespace NArchive::NZstd
