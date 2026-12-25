// SPDX-License-Identifier: GPL-2.0-only
// Native stream services for the original C LZ4IO frame loop.
#include "formats/lz4/lz4framestream.h"
#include "formats/common/frameio.h"

#ifdef POCKETZIP_USE_LZ4_MODULE
import pocketzip.dependencies.lz4;
#else
#include "dependencies/lz4/lz4.h"
#endif

bool PocketZipIsLz4FrameMagic(const Byte *p) {
    return (p[0] == 4 && p[1] == 0x22 && p[2] == 0x4d && p[3] == 0x18) ||
           ((p[0] & 0xf0) == 0x50 && p[1] == 0x2a && p[2] == 0x4d && p[3] == 0x18);
}

HRESULT PocketZipDecodeLz4Frame(IInStream *source, UInt64 offset, UInt64 sourceSize,
                               ISequentialOutStream *output, ICompressProgressInfo *progress,
                               UInt64 &consumed, UInt64 &produced, Int32 &operationResult) {
    using namespace NArchive::NExtract::NOperationResult;
    consumed = 0;
    operationResult = kDataError;
    if (!source || !output || offset > sourceSize || sourceSize > INT64_MAX)
        return E_INVALIDARG;
    RINOK(InStream_SeekSet(source, offset))
    NArchive::NFramed::FrameIo state{source, output, progress};
    const auto result =
        pocketzip::lz4::decode(state, {.offset = offset, .size = sourceSize}, produced);
    return state.finish(result, consumed, produced, operationResult);
}
