// SPDX-License-Identifier: GPL-2.0-only
// Lzip parsing and decoding remain the official lzlib C library.
#include "formats/common/framedarchive.h"
#include "formats/lzip/lzipstream.h"
#include "7zip/Common/RegisterArc.h"
#include <cstring>

namespace NArchive::NLzip {

static const Byte kSignature[] = {0x4c, 0x5a, 0x49, 0x50};

static bool IsLzip(const Byte *header) {
    return memcmp(header, kSignature, sizeof(kSignature)) == 0;
}

static HRESULT DecodeLzip(IInStream *input, UInt64 size, ISequentialOutStream *output,
                          ICompressProgressInfo *progress, UInt64 &unpacked, Int32 &operation) {
    UInt64 consumed;
    return PocketZipDecodeLzip(input, 0, size, output, progress, consumed, unpacked, operation);
}

REGISTER_ARC_I_CLS(NFramed::CHandler(IsLzip, DecodeLzip), "Lzip", "lz", nullptr, 0xF6, kSignature, 0,
                   NArcInfoFlags::kKeepName | NArcInfoFlags::kPureStartOpen, nullptr)

} // namespace NArchive::NLzip
