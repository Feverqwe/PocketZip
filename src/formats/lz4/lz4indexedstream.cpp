// SPDX-License-Identifier: GPL-2.0-only
#include "formats/lz4/lz4indexedstream.h"

#include "7zip/Common/StreamUtils.h"
#include "Common/ComTry.h"
#include "Common/MyCom.h"
#include "archive/resources/archivereadstream.h"
#include "archive/streams/seekposition.h"
#include "platform/cpu/CpuArch.h"
#define LZ4F_STATIC_LINKING_ONLY
#include <lz4frame.h>
#include <algorithm>
#include <array>
#include <map>
#include <vector>

namespace {
constexpr size_t kHistorySize = 64 * 1024;
constexpr size_t kCheckpointLimit = 256;
constexpr UInt32 kFrameMagic = 0x184d2204;
constexpr UInt32 kSkippableMagic = 0x184d2a50;

struct Checkpoint {
    UInt64 packed;
    UInt64 frameStart;
    UInt64 blockNumber;
    LZ4F_frameInfo_t info;
    std::vector<Byte> dictionary;
};

class Lz4IndexedStream final : public IInStream,
                               public IArchiveReadStream,
                               public IArchiveProgressiveStream,
                               public CMyUnknownImp {
    Z7_COM_UNKNOWN_IMP_4(IInStream, ISequentialInStream, IArchiveReadStream, IArchiveProgressiveStream)

    CMyComPtr<IInStream> input_;
    const UInt64 packedSize_;
    LZ4F_dctx *decoder_ = nullptr;
    LZ4F_frameInfo_t info_{};
    std::map<UInt64, Checkpoint> checkpoints_;
    UInt64 checkpointStride_ = 1;
    UInt64 visitedPacked_ = 0;
    std::vector<Byte> history_, resumeDictionary_, block_;
    std::array<Byte, 64 * 1024> inputBuffer_;

    UInt64 position_ = 0, packed_ = 0, frameStart_ = 0, blockStart_ = 0;
    UInt64 blockNumber_ = 0;
    size_t wireRemaining_ = 0, buffered_ = 0, consumed_ = 0;
    size_t decoded_ = 0, visible_ = 0;
    bool inFrame_ = false, inBlock_ = false, eof_ = false;
    HRESULT failure_ = S_OK;

    HRESULT ReadAt(UInt64 offset, void *data, size_t size);
    HRESULT StartFrame();
    HRESULT StartBlock();
    HRESULT Pump(IProgress *request);
    void SaveCheckpoint();
    HRESULT RestoreCheckpoint(bool needed);
    void StoreHistory();

  public:
    Lz4IndexedStream(IInStream *input, UInt64 size) : input_(input), packedSize_(size) {}
    ~Lz4IndexedStream() { LZ4F_freeDecompressionContext(decoder_); }

    Z7_COM7F_IMF(Read(void *data, UInt32 size, UInt32 *processed)) override {
        return ReadWithRequest(data, size, processed, nullptr);
    }
    Z7_COM7F_IMF(Seek(Int64 offset, UInt32 origin, UInt64 *position)) override {
        return SeekWithRequest(offset, origin, position, nullptr);
    }
    Z7_COM7F_IMF(ReadWithRequest(void *data, UInt32 size, UInt32 *processed, IProgress *request))
    override;
    Z7_COM7F_IMF(SeekWithRequest(Int64 offset, UInt32 origin, UInt64 *position, IProgress *request))
    override;
};

HRESULT Lz4IndexedStream::ReadAt(UInt64 offset, void *data, size_t size) {
    if (offset > packedSize_ || size > packedSize_ - offset)
        return S_FALSE;
    RINOK(InStream_SeekSet(input_, offset))
    return ReadStream_FALSE(input_, data, size);
}

HRESULT Lz4IndexedStream::StartFrame() {
    if (packed_ == packedSize_) {
        eof_ = true;
        return S_OK;
    }
    Byte header[LZ4F_HEADER_SIZE_MAX];
    RINOK(ReadAt(packed_, header, 4))
    const UInt32 magic = GetUi32(header);
    if ((magic & 0xfffffff0) == kSkippableMagic) {
        RINOK(ReadAt(packed_ + 4, header + 4, 4))
        if (GetUi32(header + 4) > packedSize_ - packed_ - 8)
            return S_FALSE;
        packed_ += 8 + UInt64(GetUi32(header + 4));
        return S_OK;
    }
    if (magic != kFrameMagic)
        return S_FALSE;
    RINOK(ReadAt(packed_ + 4, header + 4, 1))
    const auto size = LZ4F_headerSize(header, 5);
    if (LZ4F_isError(size) || size < 5 || size > sizeof(header))
        return S_FALSE;
    RINOK(ReadAt(packed_ + 5, header + 5, size - 5))
    size_t used = size;
    if (LZ4F_isError(LZ4F_getFrameInfo(decoder_, &info_, header, &used)) || used != size)
        return S_FALSE;
    const auto blockSize = LZ4F_getBlockSize(info_.blockSizeID);
    if (LZ4F_isError(blockSize))
        return S_FALSE;
    block_.resize(blockSize);
    frameStart_ = blockStart_;
    history_.clear();
    resumeDictionary_.clear();
    blockNumber_ = 0;
    packed_ += used;
    inFrame_ = true;
    return S_OK;
}

void Lz4IndexedStream::SaveCheckpoint() {
    if (packed_ <= visitedPacked_)
        return;
    visitedPacked_ = packed_;
    const auto interval = checkpointStride_ * (info_.blockMode == LZ4F_blockLinked ? 16 : 1);
    if (blockNumber_ % interval)
        return;
    if (checkpoints_.size() == kCheckpointLimit) {
        bool remove = false;
        for (auto it = checkpoints_.begin(); it != checkpoints_.end();) {
            if (remove)
                it = checkpoints_.erase(it);
            else
                ++it;
            remove = !remove;
        }
        checkpointStride_ *= 2;
    }
    checkpoints_.insert_or_assign(blockStart_,
                                  Checkpoint{packed_, frameStart_, blockNumber_, info_, history_});
}

HRESULT Lz4IndexedStream::StartBlock() {
    Byte header[8];
    RINOK(ReadAt(packed_, header, 4))
    const UInt32 length = GetUi32(header);
    if (length == 0) {
        const size_t size = info_.contentChecksumFlag ? 8 : 4;
        if (size == 8)
            RINOK(ReadAt(packed_ + 4, header + 4, 4))
        size_t used = size, decoded = 0;
        if (LZ4F_decompress(decoder_, block_.data(), &decoded, header, &used, nullptr) != 0 ||
            used != size)
            return S_FALSE;
        packed_ += used;
        inFrame_ = false;
        return S_OK;
    }
    const size_t payload = length & 0x7fffffffu;
    if (!payload || payload > block_.size())
        return S_FALSE;
    SaveCheckpoint();
    size_t used = 4, decoded = 0;
    if (LZ4F_isError(LZ4F_decompress(decoder_, block_.data(), &decoded, header, &used, nullptr)) ||
        used != 4)
        return S_FALSE;
    packed_ += used;
    wireRemaining_ = payload + (info_.blockChecksumFlag ? 4 : 0);
    if (wireRemaining_ > packedSize_ - packed_)
        return S_FALSE;
    inBlock_ = true;
    return S_OK;
}

void Lz4IndexedStream::StoreHistory() {
    if (info_.blockMode != LZ4F_blockLinked)
        return;
    const auto keep = (std::min)(decoded_, kHistorySize);
    const auto previous = (std::min)(history_.size(), kHistorySize - keep);
    if (previous != history_.size())
        history_.erase(history_.begin(), history_.end() - previous);
    history_.insert(history_.end(), block_.data() + decoded_ - keep, block_.data() + decoded_);
}

HRESULT Lz4IndexedStream::Pump(IProgress *request) {
    if (!decoder_) {
        if (LZ4F_isError(LZ4F_createDecompressionContext(&decoder_, LZ4F_VERSION)))
            return E_OUTOFMEMORY;
        LZ4F_setProgressiveDecoding(decoder_, 1);
    }
    if (!inBlock_) {
        if (decoded_ > UInt64(INT64_MAX) - blockStart_)
            return S_FALSE;
        blockStart_ += decoded_;
        decoded_ = visible_ = 0;
        while (!inFrame_ || !inBlock_) {
            if (request)
                RINOK(request->SetCompleted(nullptr))
            if (!inFrame_) {
                RINOK(StartFrame())
                if (eof_)
                    return S_OK;
            } else {
                RINOK(StartBlock())
            }
        }
    }

    const size_t before = visible_;
    do {
        if (request)
            RINOK(request->SetCompleted(nullptr))
        if (consumed_ == buffered_ && wireRemaining_) {
            const bool canShowEarly = blockNumber_ == 0 && !visible_ && !info_.blockChecksumFlag;
            const size_t chunk = canShowEarly ? 4096 : inputBuffer_.size();
            const auto ask = UInt32((std::min)(chunk, wireRemaining_));
            UInt32 actual = 0;
            RINOK(InStream_SeekSet(input_, packed_))
            RINOK(input_->Read(inputBuffer_.data(), ask, &actual))
            if (!actual || actual > ask)
                return S_FALSE;
            consumed_ = 0;
            buffered_ = actual;
        }
        size_t used = buffered_ - consumed_;
        size_t decoded = block_.size() - decoded_;
        const auto hint = LZ4F_decompress(decoder_, block_.data() + decoded_, &decoded,
                                          inputBuffer_.data() + consumed_, &used, nullptr);
        if (LZ4F_isError(hint) || (!used && !decoded && wireRemaining_))
            return S_FALSE;
        wireRemaining_ -= used;
        packed_ += used;
        consumed_ += used;
        decoded_ += decoded;
        // Even raw blocks must wait for their stored CRC before publication.
        if (!info_.blockChecksumFlag || wireRemaining_ == 0)
            visible_ = decoded_;
        if (wireRemaining_ == 0) {
            if (hint != 4)
                return S_FALSE;
            StoreHistory();
            ++blockNumber_;
            inBlock_ = false;
            break;
        }
    } while (visible_ == before);
    return S_OK;
}

HRESULT Lz4IndexedStream::RestoreCheckpoint(bool needed) {
    if (!decoder_)
        return S_OK;
    auto it = checkpoints_.upper_bound(position_);
    if (it == checkpoints_.begin())
        return needed ? S_FALSE : S_OK;
    --it;
    const auto &checkpoint = it->second;
    if (!needed && checkpoint.packed <= packed_)
        return S_OK;
    resumeDictionary_ = checkpoint.dictionary;
    if (LZ4F_isError(LZ4F_resumeFrame(decoder_, &checkpoint.info, it->first - checkpoint.frameStart,
                                     resumeDictionary_.data(), resumeDictionary_.size())))
        return S_FALSE;
    info_ = checkpoint.info;
    block_.resize(LZ4F_getBlockSize(info_.blockSizeID));
    history_ = resumeDictionary_;
    blockStart_ = it->first;
    frameStart_ = checkpoint.frameStart;
    blockNumber_ = checkpoint.blockNumber;
    packed_ = checkpoint.packed;
    decoded_ = visible_ = buffered_ = consumed_ = 0;
    inFrame_ = true;
    inBlock_ = eof_ = false;
    return S_OK;
}

Z7_COM7F_IMF(Lz4IndexedStream::ReadWithRequest(void *data, UInt32 size, UInt32 *processed,
                                              IProgress *request)) {
    COM_TRY_BEGIN
    if (processed)
        *processed = 0;
    if (!size)
        return S_OK;
    RINOK(failure_)
    RINOK(RestoreCheckpoint(position_ < blockStart_))
    while (position_ - blockStart_ >= visible_) {
        if (eof_)
            return S_OK;
        const auto status = Pump(request);
        if (status != S_OK) {
            if (status != E_ABORT)
                failure_ = status;
            return status;
        }
    }
    const auto within = size_t(position_ - blockStart_);
    size = UInt32(std::min<size_t>(size, visible_ - within));
    memcpy(data, block_.data() + within, size);
    position_ += size;
    if (processed)
        *processed = size;
    return S_OK;
    COM_TRY_END
}

Z7_COM7F_IMF(Lz4IndexedStream::SeekWithRequest(Int64 offset, UInt32 origin, UInt64 *position,
                                              IProgress *request)) {
    COM_TRY_BEGIN
    if (origin == STREAM_SEEK_END) {
        RINOK(failure_)
        while (!eof_) {
            const auto status = Pump(request);
            if (status != S_OK) {
                if (status != E_ABORT)
                    failure_ = status;
                return status;
            }
        }
    }
    return SeekStreamPosition(offset, origin, blockStart_ + visible_, position_, position);
    COM_TRY_END
}
} // namespace

HRESULT OpenLz4IndexedStream(IInStream *input, UInt64 size, ISequentialInStream **stream) {
    CMyComPtr<ISequentialInStream> cursor = new Lz4IndexedStream(input, size);
    *stream = cursor.Detach();
    return S_OK;
}
