// Adapted from 7-Zip, Igor Pavlov, LGPL-2.1-or-later.

#include "7zip/Archive/StdAfx.h"

#include "archive/streams/seekposition.h"

#include "Common/ComTry.h"

#include "Windows/PropVariant.h"

#include "7zip/Common/ProgressUtils.h"
#include "7zip/Common/RegisterArc.h"
#include "7zip/Common/StreamUtils.h"

#include "7zip/Compress/CopyCoder.h"

#include "7zip/Archive/Common/MultiStream.h"

using namespace NWindows;

namespace NArchive {
namespace NSplit {

struct CVol
{
  CMyComPtr<IInStream> Stream;
  UInt64 Size;
  UInt64 GlobalOffset;
};

Z7_CLASS_IMP_IInStream(CVolumeInStream)
  UInt64 _pos = 0;
  UInt64 _totalSize;
public:
  CObjectVector<CVol> Vols;

  explicit CVolumeInStream(UInt64 totalSize): _totalSize(totalSize) {}
};

Z7_CLASS_IMP_CHandler_IInArchive_1(IInArchiveGetStream)
  UInt64 _totalSize = 0;

  CObjectVector<CVol> Vols;
  UString _subName;

  HRESULT Open2(IInStream *stream, IArchiveOpenCallback *callback);
};

static const Byte kArcProps[] =
{
  kpidNumVolumes,
  kpidTotalPhySize
};

static const Byte kProps[] =
{
  kpidPath,
  kpidSize
};

IMP_IInArchive_Props
IMP_IInArchive_ArcProps

Z7_COM7F_IMF(CHandler::GetArchiveProperty(PROPID propID, PROPVARIANT *value))
{
  NCOM::CPropVariant prop;
  switch (propID)
  {
    case kpidMainSubfile: prop = (UInt32)0; break;
    case kpidPhySize: if (!Vols.IsEmpty()) prop = Vols[0].Size; break;
    case kpidTotalPhySize: prop = _totalSize; break;
    case kpidNumVolumes: prop = (UInt32)Vols.Size(); break;
    default: break;
  }
  prop.Detach(value);
  return S_OK;
}

Z7_COM7F_IMF(CHandler::GetProperty(UInt32 /* index */, PROPID propID, PROPVARIANT *value))
{
  COM_TRY_BEGIN
  NCOM::CPropVariant prop;
  switch (propID)
  {
    case kpidPath: prop = _subName; break;
    case kpidSize:
    case kpidPackSize:
      prop = _totalSize;
      break;
    default: break;
  }
  prop.Detach(value);
  return S_OK;
  COM_TRY_END
}


HRESULT CHandler::Open2(IInStream *stream, IArchiveOpenCallback *callback)
{
  Close();
  if (!callback)
    return S_FALSE;
  Z7_DECL_CMyComPtr_QI_FROM(IArchiveOpenVolumeCallback, volumeCallback, callback)
  if (!volumeCallback)
    return S_FALSE;

  CSplitVolName seq;
  {
    NCOM::CPropVariant prop;
    RINOK(volumeCallback->GetProperty(kpidName, &prop))
    if (prop.vt != VT_BSTR)
      return S_FALSE;
    seq.Name = prop.bstrVal;
  }
  if (!seq.ParseName())
    return S_FALSE;
  seq.Generate_SubName(_subName);
  {
    CMyComPtr<IInStream> nextStream;
    do
    {
      UInt64 size;
      RINOK(InStream_AtBegin_GetSize(stream, size))
      CVol &v = Vols.AddNew();
      v.Stream = stream;
      v.Size = size;
      v.GlobalOffset = _totalSize;
      _totalSize += size;
      if (_totalSize < size)
        return S_FALSE;
      stream = NULL; // we don' want (stream) to point to (nextStream) object
      {
        const UInt64 numFiles = Vols.Size();
        RINOK(callback->SetCompleted(&numFiles, NULL))
      }
      if (!seq.GetNextName())
        break;
      seq.GenerateName();
      nextStream.Release();
      HRESULT result = volumeCallback->GetStream(seq.Name, &nextStream);
#ifndef Z7_SFX
      if (result == S_FALSE && !nextStream && seq.IsComplicated)
      {
        seq.AddPostfix_2Chars();
        seq.GenerateName();
        result = volumeCallback->GetStream(seq.Name, &nextStream);
      }
#endif
      if (result != S_OK && result != S_FALSE)
        return result;
      stream = nextStream;
    }
    while (stream);
  }

#ifndef Z7_SFX
  if (Vols.Size() == 1) // for single volume case, we allow only 7zip_style files with dot : "*.001"
    if (seq.ChangedPos == 0 || seq.IsLatinPostfix())
      return S_FALSE;
#endif
  return S_OK;
}


Z7_COM7F_IMF(CHandler::Open(IInStream *stream, const UInt64 *, IArchiveOpenCallback *callback))
{
  COM_TRY_BEGIN
  const HRESULT res = Open2(stream, callback);
  if (res != S_OK)
    Close();
  return res;
  COM_TRY_END
}

Z7_COM7F_IMF(CHandler::Close())
{
  _totalSize = 0;
  _subName.Empty();
  Vols.Clear();
  return S_OK;
}

Z7_COM7F_IMF(CHandler::GetNumberOfItems(UInt32 *numItems))
{
  *numItems = Vols.IsEmpty() ? 0 : 1;
  return S_OK;
}

Z7_COM7F_IMF(CHandler::Extract(const UInt32 *indices, UInt32 numItems,
    Int32 testMode, IArchiveExtractCallback *extractCallback))
{
  COM_TRY_BEGIN
  if (numItems == 0)
    return S_OK;
  if (numItems != (UInt32)(Int32)-1 && (numItems != 1 || indices[0] != 0))
    return E_INVALIDARG;

  RINOK(extractCallback->SetTotal(_totalSize))
  int opRes;
  {
    CMyComPtr<ISequentialOutStream> outStream;
    const Int32 askMode = testMode ?
        NExtract::NAskMode::kTest :
        NExtract::NAskMode::kExtract;
    RINOK(extractCallback->GetStream(0, &outStream, askMode))
    if (!testMode && !outStream)
      return S_OK;
    RINOK(extractCallback->PrepareOperation(askMode))

    NCompress::CCopyCoderBase copyCoder;
    CMyComPtr2_Create<ICompressProgressInfo, CLocalProgress> lps;
    lps->Init(extractCallback, false);

    opRes = NExtract::NOperationResult::kOK;
    FOR_VECTOR(i, Vols)
    {
      const CVol &v = Vols[i];
      IInStream *inStream = v.Stream;
      RINOK(InStream_SeekToBegin(inStream))
      RINOK(copyCoder.Code(inStream, outStream, NULL, lps))
      if (copyCoder.TotalSize != v.Size)
        opRes = NExtract::NOperationResult::kDataError;
      CLocalProgress *lps2 = lps.ClsPtr();
      lps2->InSize += copyCoder.TotalSize;
      lps2->OutSize = lps2->InSize;
      RINOK(lps2->SetCur())
    }
  }
  return extractCallback->SetOperationResult(opRes);
  COM_TRY_END
}


Z7_COM7F_IMF(CVolumeInStream::Read(void *data, UInt32 size, UInt32 *processedSize))
{
  if (processedSize)
    *processedSize = 0;
  if (size == 0 || _pos >= _totalSize)
    return S_OK;

  unsigned left = 0, right = Vols.Size();
  while (left < right)
  {
    const unsigned mid = left + (right - left) / 2;
    const CVol &v = Vols[mid];
    if (_pos < v.GlobalOffset)
      right = mid;
    else if (_pos - v.GlobalOffset >= v.Size)
      left = mid + 1;
    else
    {
      const UInt64 localPos = _pos - v.GlobalOffset;
      RINOK(InStream_SeekSet(v.Stream, localPos))
      const UInt64 remaining = v.Size - localPos;
      if (size > remaining)
        size = (UInt32)remaining;

      UInt32 actual = 0;
      const HRESULT result = v.Stream->Read(data, size, &actual);
      _pos += actual;
      if (processedSize)
        *processedSize = actual;
      return result;
    }
  }
  return E_FAIL;
}

Z7_COM7F_IMF(CVolumeInStream::Seek(Int64 offset, UInt32 seekOrigin, UInt64 *newPosition))
{
  return SeekStreamPosition(offset, seekOrigin, _totalSize, _pos, newPosition);
}

Z7_COM7F_IMF(CHandler::GetStream(UInt32 index, ISequentialInStream **stream))
{
  COM_TRY_BEGIN
  if (index != 0)
    return E_INVALIDARG;
  *stream = NULL;
  // Every opened item owns its cursor and keeps the selected volumes alive.
  CVolumeInStream *streamSpec = new CVolumeInStream(_totalSize);
  CMyComPtr<ISequentialInStream> streamTemp = streamSpec;
  streamSpec->Vols = Vols;
  *stream = streamTemp.Detach();
  return S_OK;
  COM_TRY_END
}

REGISTER_ARC_I_NO_SIG(
  "Split", "001", NULL, 0xEA,
  0,
  0,
  NULL)

}}
