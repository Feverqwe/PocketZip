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
using OpenStream = HRESULT (*)(IInStream *, UInt64, ISequentialInStream **);

class CHandler final : public IInArchive, public IInArchiveGetStream, public CMyUnknownImp {
    Z7_COM_QI_BEGIN2(IInArchive)
    else if (iid == IID_IInArchiveGetStream && _openStream) {
        *outObject = static_cast<IInArchiveGetStream *>(this);
    }
    Z7_COM_QI_END
    Z7_COM_ADDREF_RELEASE
    Z7_IFACE_COM7_IMP(IInArchive)
    Z7_IFACE_COM7_IMP(IInArchiveGetStream)

    IsMagic _isMagic;
    Decode _decode;
    OpenStream _openStream;
    CMyComPtr<IInStream> _stream;
    UInt64 _packSize = 0;
    std::optional<UInt64> _unpackSize;
    UInt32 _errorFlags = 0;

public:
    CHandler(IsMagic isMagic, Decode decode, OpenStream openStream = nullptr)
        : _isMagic(isMagic), _decode(decode), _openStream(openStream) {}
};

} // namespace NArchive::NFramed
