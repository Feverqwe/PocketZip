// HfsHandler.h

#ifndef ZIP7_INC_HFS_HANDLER_H
#define ZIP7_INC_HFS_HANDLER_H

#include "Windows/PropVariant.h"

#include "7zip/Archive/IArchive.h"
#include "7zip/Compress/LzfseDecoder.h"
#include "7zip/Compress/ZlibDecoder.h"

namespace NArchive {
namespace NHfs {

static const UInt32 kCompressionBlockSize = 1 << 16;
static const UInt32 kDecmpfsResourceMapSize = 50;

static const UInt32 k_decmpfs_HeaderSize = 16;
inline constexpr UInt32 kMethod_ZLIB_RSRC = 4;
inline constexpr UInt32 kMethod_LZVN_RSRC = 8;
inline constexpr UInt32 kMethod_LZFSE_RSRC = 12;

inline UInt32 MaxResourceBlockSize(UInt32 method) {
    // A raw LZFSE block can carry an eight-byte header and a four-byte end marker.
    return kCompressionBlockSize + (method == kMethod_LZFSE_RSRC ? 12 : 1);
}

struct CCompressHeader {
    UInt64 UnpackSize;
    UInt32 Method;
    Byte DataPos;
    bool IsCorrect;
    bool IsSupported;
    bool IsResource;

    bool IsMethod_Compressed_Inline() const { return DataPos == k_decmpfs_HeaderSize; }
    bool IsMethod_Uncompressed_Inline() const { return DataPos == k_decmpfs_HeaderSize + 1; }
    bool IsMethod_Resource() const { return IsResource; }

    void Parse(const Byte *p, size_t size);

    void Clear() {
        UnpackSize = 0;
        Method = 0;
        DataPos = 0;
        IsCorrect = false;
        IsSupported = false;
        IsResource = false;
    }

    CCompressHeader() { Clear(); }

    void MethodToProp(NWindows::NCOM::CPropVariant &prop) const;
};

void MethodsMaskToProp(UInt32 methodsMask, NWindows::NCOM::CPropVariant &prop);
bool IsDecmpfsResourceMap(const Byte *map);

class CDecoder {
    CMyComPtr2_Create<ICompressCoder, NCompress::NZlib::CDecoder> _zlibDecoder;
    CMyComPtr2_Create<ICompressCoder, NCompress::NLzfse::CDecoder> _lzfseDecoder;

    CByteBuffer _tableBuf;
    CByteBuffer _buf;

    HRESULT ExtractResourceFork_ZLIB(ISequentialInStream *inStream,
                                     ISequentialOutStream *realOutStream, UInt64 forkSize,
                                     UInt64 unpackSize, UInt64 progressStart,
                                     IArchiveExtractCallback *extractCallback);

    HRESULT ExtractResourceFork_LZFSE(ISequentialInStream *inStream,
                                      ISequentialOutStream *realOutStream, UInt64 forkSize,
                                      UInt64 unpackSize, UInt64 progressStart, UInt32 method,
                                      IArchiveExtractCallback *extractCallback);

  public:
    HRESULT DecodeResourceBlock(const Byte *packed, UInt32 packedSize, UInt32 unpackSize, UInt32 method,
                                ISequentialOutStream *output);
    HRESULT Extract(ISequentialInStream *inStreamFork, ISequentialOutStream *realOutStream,
                    UInt64 forkSize, const CCompressHeader &compressHeader, const CByteBuffer *data,
                    UInt64 progressStart, IArchiveExtractCallback *extractCallback, int &opRes);

    CDecoder(bool IsAdlerOptional);
};

// Bounded random-access decoding, shared by HFS+ and APFS GetStream callers.
HRESULT CreateDecmpfsStream(ISequentialInStream *fork, UInt64 forkSize,
                            const CCompressHeader &header, const CByteBuffer *data,
                            ISequentialInStream **stream);

} // namespace NHfs
} // namespace NArchive

#endif
