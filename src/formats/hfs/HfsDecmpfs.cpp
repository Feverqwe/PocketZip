// Extracted from the corresponding 7-Zip handler; retained LGPL notices apply.
#include "7zip/Archive/StdAfx.h"

#include "7zip/Archive/IArchive.h"
#include "7zip/Common/StreamObjects.h"
#include "7zip/Common/StreamUtils.h"
#include "Windows/PropVariantUtils.h"
#include "platform/cpu/CpuArch.h"

#include "formats/hfs/HfsHandler.h"
#define Get16(p) GetBe16(p)
#define Get32(p) GetBe32(p)

namespace NArchive {
namespace NHfs {
// static const UInt32 kMethod_1_NO_COMPRESSION = 1; // in xattr
static const UInt32 kMethod_ZLIB_ATTR = 3;
// static const UInt32 kMethod_DEDUP = 5; // de-dup within the generation store
// macos 10.10
static const UInt32 kMethod_LZVN_ATTR = 7;
static const UInt32 kMethod_COPY_ATTR = 9;
static const UInt32 kMethod_COPY_RSRC = 10;
// macos 10.11
// static const UInt32 kMethod_LZFSE_ATTR = 11;

// static const UInt32 kMethod_ZBM_RSRC = 14;

static const char *const g_Methods[] = {
    NULL,        NULL,        NULL,        "ZLIB-attr",  "ZLIB-rsrc",  NULL, NULL,      "LZVN-attr",
    "LZVN-rsrc", "COPY-attr", "COPY-rsrc", "LZFSE-attr", "LZFSE-rsrc", NULL, "ZBM-rsrc"};

static const Byte k_COPY_Uncompressed_Marker = 0xcc;
static const Byte k_LZVN_Uncompressed_Marker = 6;

void CCompressHeader::Parse(const Byte *p, size_t dataSize) {
    Clear();

    if (dataSize < k_decmpfs_HeaderSize)
        return;
    if (GetUi32(p) != 0x636D7066) // magic == "fpmc"
        return;
    Method = GetUi32(p + 4);
    UnpackSize = GetUi64(p + 8);
    dataSize -= k_decmpfs_HeaderSize;
    IsCorrect = true;

    if (Method == kMethod_ZLIB_RSRC || Method == kMethod_COPY_RSRC || Method == kMethod_LZVN_RSRC ||
        Method == kMethod_LZFSE_RSRC
        // || Method == kMethod_ZBM_RSRC // for debug
    ) {
        IsResource = true;
        if (dataSize == 0)
            IsSupported = Method != kMethod_COPY_RSRC;
        return;
    }

    if (Method == kMethod_ZLIB_ATTR || Method == kMethod_COPY_ATTR || Method == kMethod_LZVN_ATTR
        // || Method == kMethod_LZFSE_ATTR
    ) {
        if (dataSize == 0)
            return;
        const Byte b = p[k_decmpfs_HeaderSize];
        if ((Method == kMethod_ZLIB_ATTR && (b & 0xf) == 0xf) ||
            (Method == kMethod_COPY_ATTR && b == k_COPY_Uncompressed_Marker) ||
            (Method == kMethod_LZVN_ATTR && b == k_LZVN_Uncompressed_Marker)) {
            dataSize--;
            // if (UnpackSize > dataSize)
            if (UnpackSize != dataSize)
                return;
            DataPos = k_decmpfs_HeaderSize + 1;
            IsSupported = true;
        } else {
            if (Method != kMethod_COPY_ATTR)
                IsSupported = true;
            DataPos = k_decmpfs_HeaderSize;
        }
    }
}

void CCompressHeader::MethodToProp(NWindows::NCOM::CPropVariant &prop) const {
    if (!IsCorrect)
        return;
    const UInt32 method = Method;
    const char *p = NULL;
    if (method < Z7_ARRAY_SIZE(g_Methods))
        p = g_Methods[method];
    AString s;
    if (p)
        s = p;
    else
        s.Add_UInt32(method);
    // if (!IsSupported) s += "-unsuported";
    prop = s;
}

void MethodsMaskToProp(UInt32 methodsMask, NWindows::NCOM::CPropVariant &prop) {
    FLAGS_TO_PROP(g_Methods, methodsMask, prop);
}

CDecoder::CDecoder(bool IsAdlerOptional) {
    /* Some new hfs files contain zlib resource fork without Adler checksum.
       We do not know how we must detect case where there is Adler
       checksum or there is no Adler checksum.
    */
    _zlibDecoder->IsAdlerOptional = IsAdlerOptional;
    _lzfseDecoder->LzvnMode = true;
}

// The same block decoder serves sequential extraction and seekable reads.
HRESULT CDecoder::DecodeResourceBlock(const Byte *packed, UInt32 packedSize, UInt32 unpackSize,
                                      UInt32 method, ISequentialOutStream *output) {
    if (!packedSize || packedSize > MaxResourceBlockSize(method))
        return S_FALSE;
    const bool stored = (method == kMethod_LZVN_RSRC && packed[0] == k_LZVN_Uncompressed_Marker) ||
                        (method == kMethod_ZLIB_RSRC && (packed[0] & 0xf) == 0xf);
    if (stored) {
        if (packedSize - 1 != unpackSize)
            return S_FALSE;
        return output ? WriteStream(output, packed + 1, unpackSize) : S_OK;
    }
    CMyComPtr2_Create<ISequentialInStream, CBufInStream> input;
    input->Init(packed, packedSize);
    const UInt64 expected = unpackSize;
    if (method != kMethod_ZLIB_RSRC) {
        const UInt64 size = packedSize;
        _lzfseDecoder->LzvnMode = method == kMethod_LZVN_RSRC;
        return _lzfseDecoder.Interface()->Code(input, output, &size, &expected, nullptr);
    }
    RINOK(_zlibDecoder.Interface()->Code(input, output, nullptr, &expected, nullptr))
    if (_zlibDecoder->GetOutputProcessedSize() != unpackSize ||
        _zlibDecoder->GetInputProcessedSize() > packedSize)
        return S_FALSE;
    // As in the original resource reader, APFS permits trailing block padding.
    return S_OK;
}

bool IsDecmpfsResourceMap(const Byte *map) {
    return Get16(map + 24) == 28 && Get16(map + 26) == kDecmpfsResourceMapSize &&
           Get16(map + 28) == 0 && Get32(map + 30) == 0x636d7066 &&
           Get16(map + 34) == 0 && Get16(map + 36) == 10 && Get16(map + 38) == 1 &&
           Get16(map + 40) == 0xffff && (Get32(map + 42) & 0xFFFFFF) == 0;
}

HRESULT CDecoder::ExtractResourceFork_ZLIB(ISequentialInStream *inStream,
                                           ISequentialOutStream *outStream, UInt64 forkSize,
                                           UInt64 unpackSize, UInt64 progressStart,
                                           IArchiveExtractCallback *extractCallback) {
    const unsigned kHeaderSize = 0x100 + 8;

    const size_t kBufSize = kCompressionBlockSize;
    _buf.Alloc(kBufSize + 0x10); // we need 1 additional bytes for uncompressed chunk header

    RINOK(ReadStream_FALSE(inStream, _buf, kHeaderSize))
    Byte *buf = _buf;
    const UInt32 dataPos = Get32(buf);
    const UInt32 mapPos = Get32(buf + 4);
    const UInt32 dataSize = Get32(buf + 8);
    const UInt32 mapSize = Get32(buf + 12);

    if (mapSize != kDecmpfsResourceMapSize || dataPos > mapPos || dataSize != mapPos - dataPos ||
        mapSize > forkSize || mapPos != forkSize - mapSize)
        return S_FALSE;

    const UInt32 dataSize2 = Get32(buf + 0x100);
    if (4 + dataSize2 != dataSize || dataSize2 < 8 || dataSize2 > dataSize)
        return S_FALSE;

    const UInt32 numBlocks = GetUi32(buf + 0x100 + 4);
    if (((dataSize2 - 4) >> 3) < numBlocks)
        return S_FALSE;
    {
        const UInt64 up = unpackSize + kCompressionBlockSize - 1;
        if (up < unpackSize || up / kCompressionBlockSize != numBlocks)
            return S_FALSE;
    }

    const UInt32 tableSize = (numBlocks << 3);

    _tableBuf.AllocAtLeast(tableSize);

    RINOK(ReadStream_FALSE(inStream, _tableBuf, tableSize))
    const Byte *tableBuf = _tableBuf;

    UInt32 prev = 4 + tableSize;

    UInt32 i;
    for (i = 0; i < numBlocks; i++) {
        const UInt32 offs = GetUi32(tableBuf + i * 8);
        const UInt32 size = GetUi32(tableBuf + i * 8 + 4);
        if (size == 0 || prev != offs || offs > dataSize2 || size > dataSize2 - offs)
            return S_FALSE;
        prev = offs + size;
    }

    if (prev != dataSize2)
        return S_FALSE;

    // bool padError = false;
    UInt64 outPos = 0;

    for (i = 0; i < numBlocks; i++) {
        const UInt64 rem = unpackSize - outPos;
        if (rem == 0)
            return S_FALSE;
        UInt32 blockSize = kCompressionBlockSize;
        if (rem < kCompressionBlockSize)
            blockSize = (UInt32)rem;

        const UInt32 size = GetUi32(tableBuf + i * 8 + 4);

        if (size > kCompressionBlockSize + 1)
            return S_FALSE;

        RINOK(ReadStream_FALSE(inStream, buf, size))

        RINOK(DecodeResourceBlock(buf, size, blockSize, kMethod_ZLIB_RSRC, outStream))

        outPos += blockSize;
        if ((i & 0xFF) == 0) {
            const UInt64 progressPos = progressStart + outPos;
            RINOK(extractCallback->SetCompleted(&progressPos))
        }
    }

    if (outPos != unpackSize)
        return S_FALSE;

    // if (padError) return S_FALSE;

    /* We check Resource Map
       Are there HFS files with another values in Resource Map ??? */

    RINOK(ReadStream_FALSE(inStream, buf, mapSize))
    return IsDecmpfsResourceMap(buf) ? S_OK : S_FALSE;
}

HRESULT CDecoder::ExtractResourceFork_LZFSE(ISequentialInStream *inStream,
                                            ISequentialOutStream *outStream, UInt64 forkSize,
                                            UInt64 unpackSize, UInt64 progressStart, UInt32 method,
                                            IArchiveExtractCallback *extractCallback) {
    const UInt32 kNumBlocksMax = (UInt32)1 << 29;
    if (unpackSize >= (UInt64)kNumBlocksMax * kCompressionBlockSize)
        return S_FALSE;
    const UInt32 numBlocks =
        (UInt32)((unpackSize + kCompressionBlockSize - 1) / kCompressionBlockSize);
    const UInt32 numBlocks2 = numBlocks + 1;
    const UInt32 tableSize = (numBlocks2 << 2);
    if (tableSize > forkSize)
        return S_FALSE;
    _tableBuf.AllocAtLeast(tableSize);
    RINOK(ReadStream_FALSE(inStream, _tableBuf, tableSize))
    const Byte *tableBuf = _tableBuf;

    {
        UInt32 prev = GetUi32(tableBuf);
        if (prev != tableSize)
            return S_FALSE;
        for (UInt32 i = 1; i < numBlocks2; i++) {
            const UInt32 offs = GetUi32(tableBuf + i * 4);
            if (offs <= prev)
                return S_FALSE;
            prev = offs;
        }
        if (prev != forkSize)
            return S_FALSE;
    }

    const UInt32 maxBlockSize = MaxResourceBlockSize(method);
    _buf.Alloc(maxBlockSize);

    UInt64 outPos = 0;

    for (UInt32 i = 0; i < numBlocks; i++) {
        const UInt64 rem = unpackSize - outPos;
        if (rem == 0)
            return S_FALSE;
        UInt32 blockSize = kCompressionBlockSize;
        if (rem < kCompressionBlockSize)
            blockSize = (UInt32)rem;

        const UInt32 size = GetUi32(tableBuf + i * 4 + 4) - GetUi32(tableBuf + i * 4);

        if (size > maxBlockSize)
            return S_FALSE;

        RINOK(ReadStream_FALSE(inStream, _buf, size))
        const Byte *buf = _buf;

        RINOK(DecodeResourceBlock(buf, size, blockSize, method, outStream))

        outPos += blockSize;
        if ((i & 0xFF) == 0) {
            const UInt64 progressPos = progressStart + outPos;
            RINOK(extractCallback->SetCompleted(&progressPos))
        }
    }

    return S_OK;
}

HRESULT CDecoder::Extract(ISequentialInStream *inStreamFork, ISequentialOutStream *realOutStream,
                          UInt64 forkSize, const CCompressHeader &compressHeader,
                          const CByteBuffer *data, UInt64 progressStart,
                          IArchiveExtractCallback *extractCallback, int &opRes) {
    opRes = NExtract::NOperationResult::kDataError;

    if (compressHeader.IsMethod_Uncompressed_Inline()) {
        const size_t packSize = data->Size() - compressHeader.DataPos;
        if (realOutStream) {
            RINOK(WriteStream(realOutStream, *data + compressHeader.DataPos, packSize))
        }
        opRes = NExtract::NOperationResult::kOK;
        return S_OK;
    }

    if (compressHeader.Method == kMethod_ZLIB_ATTR || compressHeader.Method == kMethod_LZVN_ATTR) {
        CMyComPtr2_Create<ISequentialInStream, CBufInStream> bufInStream;
        const size_t packSize = data->Size() - compressHeader.DataPos;
        bufInStream->Init(*data + compressHeader.DataPos, packSize);

        if (compressHeader.Method == kMethod_ZLIB_ATTR) {
            const HRESULT hres = _zlibDecoder.Interface()->Code(bufInStream, realOutStream, NULL,
                                                                &compressHeader.UnpackSize, NULL);
            if (hres == S_OK)
                if (_zlibDecoder->GetOutputProcessedSize() == compressHeader.UnpackSize &&
                    _zlibDecoder->GetInputProcessedSize() == packSize)
                    opRes = NExtract::NOperationResult::kOK;
            return hres;
        }
        {
            const UInt64 packSize64 = packSize;
            _lzfseDecoder->LzvnMode = true;
            const HRESULT hres = _lzfseDecoder.Interface()->Code(
                bufInStream, realOutStream, &packSize64, &compressHeader.UnpackSize, NULL);
            if (hres == S_OK) {
                // in/out sizes were checked in Code()
                opRes = NExtract::NOperationResult::kOK;
            }
            return hres;
        }
    }

    HRESULT hres;
    if (compressHeader.Method == NHfs::kMethod_ZLIB_RSRC) {
        hres = ExtractResourceFork_ZLIB(inStreamFork, realOutStream, forkSize,
                                        compressHeader.UnpackSize, progressStart, extractCallback);
        // for debug:
        // hres = NCompress::CopyStream(inStreamFork, realOutStream, NULL);
    } else if (compressHeader.Method == kMethod_LZVN_RSRC ||
               compressHeader.Method == kMethod_LZFSE_RSRC) {
        hres = ExtractResourceFork_LZFSE(inStreamFork, realOutStream, forkSize,
                                         compressHeader.UnpackSize, progressStart,
                                         compressHeader.Method, extractCallback);
    }
    else {
        opRes = NExtract::NOperationResult::kUnsupportedMethod;
        hres = S_FALSE;
    }

    if (hres == S_OK)
        opRes = NExtract::NOperationResult::kOK;
    return hres;
}

} // namespace NHfs
} // namespace NArchive
