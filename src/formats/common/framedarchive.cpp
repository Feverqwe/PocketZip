// SPDX-License-Identifier: GPL-2.0-only
// Shared Lzip/LZ4 archive services adapted from the LGPL-2.1-or-later Brotli handler.
#include "formats/common/framedarchive.h"
#include "7zip/Archive/Common/DummyOutStream.h"
#include "7zip/Common/ProgressUtils.h"
#include "7zip/Common/StreamUtils.h"
#include "Common/ComTry.h"
#include "Windows/PropVariant.h"

using namespace NWindows;

namespace NArchive::NFramed {

static const Byte kProps[] = {kpidSize, kpidPackSize};
static const Byte kArcProps[] = {kpidErrorFlags};
IMP_IInArchive_Props
IMP_IInArchive_ArcProps

Z7_COM7F_IMF(CHandler::GetArchiveProperty(PROPID id, PROPVARIANT *value)) {
    NCOM::CPropVariant prop;
    if (id == kpidErrorFlags)
        prop = _stream ? _errorFlags : UInt32(kpv_ErrorFlags_IsNotArc);
    else if (id == kpidPhySize && _stream)
        prop = _packSize;
    prop.Detach(value);
    return S_OK;
}

Z7_COM7F_IMF(CHandler::GetNumberOfItems(UInt32 *count)) {
    *count = _stream ? 1 : 0;
    return S_OK;
}

Z7_COM7F_IMF(CHandler::GetStream(UInt32 index, ISequentialInStream **stream)) {
    COM_TRY_BEGIN
    *stream = nullptr;
    if (!_stream || index != 0)
        return E_INVALIDARG;
    return _openStream ? _openStream(_stream, _packSize, stream) : S_FALSE;
    COM_TRY_END
}

Z7_COM7F_IMF(CHandler::GetProperty(UInt32 index, PROPID id, PROPVARIANT *value)) {
    if (!_stream || index)
        return E_INVALIDARG;
    NCOM::CPropVariant prop;
    if (id == kpidPackSize)
        prop = _packSize;
    else if (id == kpidSize && _unpackSize)
        prop = *_unpackSize;
    prop.Detach(value);
    return S_OK;
}

Z7_COM7F_IMF(CHandler::Open(IInStream *stream, const UInt64 *, IArchiveOpenCallback *callback)) {
    COM_TRY_BEGIN
    Close();
    if (!stream)
        return E_INVALIDARG;
    UInt64 size;
    RINOK(InStream_AtBegin_GetSize(stream, size))
    if (size > INT64_MAX)
        return S_FALSE;
    if (callback) {
        RINOK(callback->SetTotal(nullptr, &size))
        const UInt64 zero = 0;
        RINOK(callback->SetCompleted(nullptr, &zero))
    }
    Byte signature[4];
    size_t count = sizeof(signature);
    RINOK(ReadStream(stream, signature, &count))
    if (count != sizeof(signature) || !_isMagic(signature))
        return S_FALSE;
    if (callback) {
        const UInt64 completed = count;
        RINOK(callback->SetCompleted(nullptr, &completed))
    }
    _packSize = size;
    _stream = stream;
    return S_OK;
    COM_TRY_END
}

Z7_COM7F_IMF(CHandler::Close()) {
    _stream.Release();
    _packSize = 0;
    _unpackSize.reset();
    _errorFlags = 0;
    return S_OK;
}

Z7_COM7F_IMF(CHandler::Extract(const UInt32 *indices, UInt32 count, Int32 testMode,
                               IArchiveExtractCallback *callback)) {
    COM_TRY_BEGIN
    if (!count)
        return S_OK;
    if (count != UINT32_MAX && (count != 1 || !indices || indices[0]))
        return E_INVALIDARG;
    if (!_stream)
        return E_FAIL;

    _unpackSize.reset();
    _errorFlags = 0;
    RINOK(callback->SetTotal(_packSize))
    const Int32 askMode = testMode ? NExtract::NAskMode::kTest : NExtract::NAskMode::kExtract;
    CMyComPtr<ISequentialOutStream> realOutput;
    RINOK(callback->GetStream(0, &realOutput, askMode))
    if (!testMode && !realOutput)
        return S_OK;
    RINOK(callback->PrepareOperation(askMode))

    CMyComPtr2_Create<ISequentialOutStream, CDummyOutStream> output;
    output->SetStream(realOutput);
    output->Init();
    realOutput.Release();
    CMyComPtr2_Create<ICompressProgressInfo, CLocalProgress> progress;
    progress->Init(callback, true);
    UInt64 unpackSize = 0;
    Int32 operation;
    RINOK(_decode(_stream, _packSize, output, progress, unpackSize, operation))

    using namespace NExtract::NOperationResult;
    switch (operation) {
    case kOK:
        _unpackSize = unpackSize;
        break;
    case kUnexpectedEnd:
        _errorFlags = kpv_ErrorFlags_UnexpectedEnd;
        break;
    case kDataAfterEnd:
        _errorFlags = kpv_ErrorFlags_DataAfterEnd;
        break;
    default:
        _errorFlags = kpv_ErrorFlags_DataError;
        break;
    }
    RINOK(callback->SetCompleted(&_packSize))
    return callback->SetOperationResult(operation);
    COM_TRY_END
}

} // namespace NArchive::NFramed
