// SPDX-License-Identifier: GPL-2.0-only
// Modern frame parsing and decoding remain the official LZ4 C library.
#include "formats/common/framedarchive.h"
#include "formats/lz4/lz4framestream.h"
#include "formats/lz4/lz4indexedstream.h"
#include "7zip/Common/RegisterArc.h"
#include "7zip/Common/StreamUtils.h"

namespace NArchive::NLz4Frame {

// Length-prefixed signatures: normal Frame plus all sixteen skippable magics.
static const Byte kSignatures[] = {
    4, 4,    0x22, 0x4d, 0x18, 4, 0x50, 0x2a, 0x4d, 0x18, 4, 0x51, 0x2a, 0x4d, 0x18,
    4, 0x52, 0x2a, 0x4d, 0x18, 4, 0x53, 0x2a, 0x4d, 0x18, 4, 0x54, 0x2a, 0x4d, 0x18,
    4, 0x55, 0x2a, 0x4d, 0x18, 4, 0x56, 0x2a, 0x4d, 0x18, 4, 0x57, 0x2a, 0x4d, 0x18,
    4, 0x58, 0x2a, 0x4d, 0x18, 4, 0x59, 0x2a, 0x4d, 0x18, 4, 0x5a, 0x2a, 0x4d, 0x18,
    4, 0x5b, 0x2a, 0x4d, 0x18, 4, 0x5c, 0x2a, 0x4d, 0x18, 4, 0x5d, 0x2a, 0x4d, 0x18,
    4, 0x5e, 0x2a, 0x4d, 0x18, 4, 0x5f, 0x2a, 0x4d, 0x18};

static HRESULT DecodeLz4(IInStream *input, UInt64 size, ISequentialOutStream *output,
                         ICompressProgressInfo *progress, UInt64 &unpacked, Int32 &operation) {
    UInt64 offset = 0;
    for (;;) {
        UInt64 consumed;
        RINOK(PocketZipDecodeLz4Frame(input, offset, size, output, progress, consumed, unpacked,
                                     operation))
        if (operation != NExtract::NOperationResult::kOK)
            return S_OK;
        offset += consumed;
        if (offset == size)
            return S_OK;
        RINOK(InStream_SeekSet(input, offset))
        Byte next[4];
        size_t count = sizeof(next);
        RINOK(ReadStream(input, next, &count))
        if (count != sizeof(next) || !PocketZipIsLz4FrameMagic(next)) {
            operation = NExtract::NOperationResult::kDataAfterEnd;
            return S_OK;
        }
    }
}

REGISTER_ARC_I_CLS(NFramed::CHandler(PocketZipIsLz4FrameMagic, DecodeLz4, OpenLz4IndexedStream),
                   "Lz4", "lz4", nullptr,
                   0xF5, kSignatures, 0,
                   NArcInfoFlags::kKeepName | NArcInfoFlags::kPureStartOpen |
                       NArcInfoFlags::kMultiSignature,
                   nullptr)

} // namespace NArchive::NLz4Frame
