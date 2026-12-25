// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "7zip/Archive/IArchive.h"
#include "7zip/ICoder.h"
#include "Common/MyCom.h"
#include <optional>

namespace NArchive::NFramed {

using IsMagic = bool (*)(const Byte *);
using Decode = HRESULT (*)(IInStream *, UInt64, ISequentialOutStream *, ICompressProgressInfo *,
                           UInt64 &, Int32 &);

Z7_CLASS_IMP_CHandler_IInArchive_0
    IsMagic _isMagic;
    Decode _decode;
    CMyComPtr<IInStream> _stream;
    UInt64 _packSize = 0;
    std::optional<UInt64> _unpackSize;
    UInt32 _errorFlags = 0;

public:
    CHandler(IsMagic isMagic, Decode decode) : _isMagic(isMagic), _decode(decode) {}
};

} // namespace NArchive::NFramed
