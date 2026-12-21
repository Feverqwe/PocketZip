// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_LZIP_STREAM_H
#define POCKETZIP_LZIP_STREAM_H
#include "7zip/ICoder.h"
#include "7zip/IStream.h"
HRESULT PocketZipDecodeLzip(IInStream *source, UInt64 offset, UInt64 sourceSize,
                           ISequentialOutStream *output, ICompressProgressInfo *progress,
                           UInt64 &consumed, UInt64 &produced, Int32 &operationResult);
#endif
