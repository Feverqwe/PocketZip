// SPDX-License-Identifier: GPL-2.0-only
// Native stream services for the official C ffdecompress loop.
#include "formats/lzip/lzipstream.h"
#include "formats/common/frameio.h"

#ifdef POCKETZIP_USE_LZLIB_MODULE
import pocketzip.dependencies.lzlib;
#else
#include "dependencies/lzlib/lzlib.h"
#endif

HRESULT PocketZipDecodeLzip(IInStream *source, UInt64 offset, UInt64 sourceSize,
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
        pocketzip::lzlib::decode(state, {.offset = offset, .size = sourceSize}, produced);
    const HRESULT finished = state.finish(result, consumed, produced, operationResult);
    if (finished == S_OK && result.status == pocketzip::lzlib::Status::trailing_data)
        operationResult = kDataAfterEnd;
    return finished;
}
