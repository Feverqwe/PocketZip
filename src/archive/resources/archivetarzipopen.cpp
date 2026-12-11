#include "7zip/Common/FileStreams.h"
#include "Common/ComTry.h"
#include "archive/codecs/archivecodeccatalog.h"
#include "archive/resources/archivenativeopen.h"

namespace {
class TarZipExtractCallback final : public IArchiveExtractCallback, public CMyUnknownImp {
    Z7_COM_UNKNOWN_IMP_2(IArchiveExtractCallback, IProgress)
    ISequentialOutStream *output_;
    IOpenCallbackUI &progress_;

  public:
    bool Succeeded = false;

    TarZipExtractCallback(ISequentialOutStream *output, IOpenCallbackUI &progress)
        : output_(output), progress_(progress) {}

    Z7_COM7F_IMF(SetTotal(UInt64 total)) override {
        return progress_.Open_SetTotal(nullptr, &total);
    }
    Z7_COM7F_IMF(SetCompleted(const UInt64 *completed)) override {
        RINOK(progress_.Open_CheckBreak())
        return progress_.Open_SetCompleted(nullptr, completed);
    }
    Z7_COM7F_IMF(GetStream(UInt32, ISequentialOutStream **stream, Int32 mode)) override {
        *stream = nullptr;
        if (mode == NArchive::NExtract::NAskMode::kExtract) {
            *stream = output_;
            output_->AddRef();
        }
        return S_OK;
    }
    Z7_COM7F_IMF(PrepareOperation(Int32)) override { return progress_.Open_CheckBreak(); }
    Z7_COM7F_IMF(SetOperationResult(Int32 result)) override {
        Succeeded = result == NArchive::NExtract::NOperationResult::kOK;
        return S_OK;
    }
};
} // namespace

HRESULT ArchiveNativeOpen::OpenTarZip(const QString &path) {
    COM_TRY_BEGIN
    const auto *format = formatInfo();
    if (link_.Arcs.Size() != 1 || !format || !format->Name.IsEqualTo("zip") ||
        !path.endsWith(QStringLiteral(".tar.zip"), Qt::CaseInsensitive))
        return S_OK;

    const int tar = catalog_->formatIndex(QStringLiteral("tar"));
    if (tar < 0)
        return S_OK;
    const auto &outer = arc();
    UInt32 count;
    RINOK(outer.Archive->GetNumberOfItems(&count))
    if (count != 1)
        return S_OK;
    constexpr UInt32 index = 0;
    bool directory, encrypted;
    RINOK(Archive_GetItemBoolProp(outer.Archive, index, kpidIsDir, directory))
    RINOK(Archive_GetItemBoolProp(outer.Archive, index, kpidEncrypted, encrypted))
    if (directory || encrypted)
        return S_OK;
    CArc inner;
    RINOK(outer.GetItem_Path(index, inner.Path))
    if (!QString::fromWCharArray(inner.Path).endsWith(QStringLiteral(".tar"), Qt::CaseInsensitive))
        return S_OK;

    // ZIP's GetItemStream is internal and returns packed bytes. Let the official
    // Extract implementation decode and verify the member before exposing its TAR.
    using NWindows::NFile::NDir::CTempFile;
    auto file = std::make_unique<CTempFile>();
    CMyComPtr2_Create<ISequentialOutStream, COutFileStream> output;
    output->ProcessedSize = 0;
#ifndef _WIN32
    output->File.mode_for_Create = 0600;
#endif
    if (!file->CreateRandomInTempFolder(FTEXT("pocketzip-tar"), &output->File))
        return S_OK;
    auto *extractCallback = new TarZipExtractCallback(output, *this);
    CMyComPtr<IArchiveExtractCallback> extraction = extractCallback;
    const HRESULT extracted = outer.Archive->Extract(&index, 1, false, extraction);
    const HRESULT closed = output->Close();
    if (extracted == E_ABORT)
        return E_ABORT;
    if (extracted != S_OK || closed != S_OK || !extractCallback->Succeeded)
        return S_OK;

    CMyComPtr2_Create<IInStream, CInFileStream> input;
    if (!input->Open(file->GetPath()))
        return S_OK;
    CMyComPtr2_Create<IArchiveOpenCallback, COpenCallbackImp> progress;
    progress->Callback = this;
    RINOK(progress->SetSubArchiveName(inner.Path))
    CIntVector excluded;
    COpenOptions options;
    options.props = nullptr;
    options.codecs = const_cast<CCodecs *>(&nativeCodecs());
    options.stream = input;
    options.excludedFormats = &excluded;
    options.callback = progress;
    options.filePath = inner.Path;
    options.openType.FormatIndex = tar;
    options.openType.MaxStartOffset_Defined = true;
    options.openType.MaxStartOffset = 0;
    const HRESULT opened = inner.OpenStream(options);
    if (opened == E_ABORT)
        return E_ABORT;
    if (opened != S_OK || inner.FormatIndex != tar || inner.GetGlobalOffset() != 0 ||
        inner.ErrorInfo.AreThereErrors())
        return S_OK;

    RINOK(outer.GetItem_MTime(index, inner.MTime))
    inner.SubfileIndex = index;
    inner.IsReadOnly = true;
    link_.Arcs.Add(inner);
    tarZipFile_ = std::move(file);
    return S_OK;
    COM_TRY_END
}
