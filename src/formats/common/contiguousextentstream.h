// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include "7zip/Common/LimitedStreams.h"

namespace NArchive {

inline HRESULT CreateContiguousExtentStream(IInStream *input, UInt64 offset, UInt64 size,
                                             ISequentialInStream **stream) {
    // Each cursor seeks on read so interleaved views can share the input.
    auto *extentStream = new CExtentsStream;
    CMyComPtr<ISequentialInStream> owner = extentStream;
    extentStream->Stream = input;
    CSeekExtent extent;
    extent.Virt = 0;
    extent.Phy = offset;
    extentStream->Extents.Add(extent);
    extent.Virt = size;
    extent.Phy = 0;
    extentStream->Extents.Add(extent);
    extentStream->Init();
    *stream = owner.Detach();
    return S_OK;
}

} // namespace NArchive
