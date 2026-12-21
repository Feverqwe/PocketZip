// Copy/Move workflow extracted from 7-Zip App.cpp (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Native routing/refresh phases retain their existing Qt transport adaptations.
#include "7zip/UI/FileManager/resource.h"
#include "Windows/FileName.h"
#include "archive/agent/Agent.h"
#include "archive/resources/archivenativeopen.h"
#include "archive/resources/qtarchivefileresource.h"
#include "filemanager/App.h"
#include "fileops/native/FileDir.h"
#include "ui/diagnostics/qtdiagnostictext.h"
#include <QCoreApplication>
#include <QDir>
#include <QScopedValueRollback>

struct CApp::CopyRequest {
    unsigned Source;
    unsigned Destination;
    UString SourcePath;
    UString DestinationPath;
    CSelectedState SourceSelection;
    CSelectedState DestinationSelection;
};

void CApp::CopyToPeer(unsigned sourceIndex) {
    if (!_presentation || NumPanels != 2 || sourceIndex >= kNumPanelsMax)
        return;
    const unsigned destinationIndex = 1 - sourceIndex;
    auto &source = Panels[sourceIndex];
    auto &destination = Panels[destinationIndex];
    if (!source.DoesItSupportOperations() ||
        !_presentation->IsCopyDestinationAvailable(destinationIndex))
        return;
    const auto path = destination.GetFsPath();
    if (path.IsEmpty() || CompareFileNames(path, source.GetFsPath()) == 0) {
        source.MessageBox_Error(QtDiagnosticText(
            QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Cannot copy files onto itself")));
        return;
    }
    CRecordVector<UInt32> indices;
    source.Get_ItemIndices_OperSmart(indices);
    if (indices.IsEmpty())
        return;

    auto request = std::make_shared<CopyRequest>();
    request->Source = sourceIndex;
    request->Destination = destinationIndex;
    request->SourcePath = source.GetCurrentFolderPrefix();
    request->DestinationPath = destination.GetCurrentFolderPrefix();
    source.SaveSelectedState(request->SourceSelection);
    destination.SaveSelectedState(request->DestinationSelection);
    request->SourceSelection.PreserveAddress = true;
    request->DestinationSelection.PreserveAddress = true;
    _copyRequest = std::move(request);
    const auto route = !destination.IsArcFolder() ? QtCopyRoute::FileSystem
                       : source.Is_IO_FS_Folder() ? QtCopyRoute::DestinationPanel
                                                  : QtCopyRoute::StagedDestinationPanel;
    _presentation->ExecuteCopy(sourceIndex, QDir::fromNativeSeparators(ToQString(path)), indices,
                               route);
}

void CApp::CompleteCopy(bool preserveSourceSelection, bool restoreSourceFocus) {
    auto request = std::move(_copyRequest);
    if (!request || _qtOperations.closed())
        return;
    // The original post-operation body runs after Qt publishes both panels.
    CPanel &srcPanel = Panels[request->Source];
    CPanel &destPanel = Panels[request->Destination];
    const bool sameSource = srcPanel.GetCurrentFolderPrefix() == request->SourcePath;
    const bool sameDestination = destPanel.GetCurrentFolderPrefix() == request->DestinationPath;
    CPanel::CDisableNotify disableNotify1(destPanel);
    CPanel::CDisableNotify disableNotify2(srcPanel);
    RefreshTitleAlways();
    if (sameSource && preserveSourceSelection)
        srcPanel.RestoreLoadedSelection(request->SourceSelection,
                                        !request->SourceSelection.KeepViewport);
    if (sameDestination)
        destPanel.RestoreLoadedSelection(request->DestinationSelection,
                                         !request->DestinationSelection.KeepViewport);
    if (sameSource && !preserveSourceSelection)
        srcPanel.KillSelection();
    disableNotify1.Restore();
    disableNotify2.Restore();
    if (sameSource && restoreSourceFocus)
        srcPanel.SetFocusToList();
}

bool CApp::RefreshCopyPanel(unsigned index) {
    const auto request = _copyRequest;
    if (!request || _qtOperations.closed() || index >= kNumPanelsMax)
        return false;
    // Synchronous publication can re-enter completion and release the owner.
    if (index == request->Source && Panels[index].GetCurrentFolderPrefix() == request->SourcePath)
        Panels[index].RefreshListCtrl(request->SourceSelection);
    else if (index == request->Destination &&
             Panels[index].GetCurrentFolderPrefix() == request->DestinationPath)
        Panels[index].RefreshListCtrl(request->DestinationSelection);
    return true;
}

QtArchiveTransferResult CApp::CopyArchiveToArchive(unsigned srcPanelIndex,
                                                   const CRecordVector<UInt32> &indices,
                                                   UStringVector *messages) {
    if (NumPanels != 2 || srcPanelIndex >= kNumPanelsMax || indices.IsEmpty())
        return {E_INVALIDARG, {}};
    const unsigned destPanelIndex = 1 - srcPanelIndex;
    CPanel &srcPanel = Panels[srcPanelIndex];
    CPanel &destPanel = Panels[destPanelIndex];
    CPanel::CDisableTimerProcessing disableTimerProcessing1(destPanel);
    CPanel::CDisableTimerProcessing disableTimerProcessing2(srcPanel);

    NWindows::NFile::NDir::CTempDir tempDirectory;
    if (!tempDirectory.Create(FTEXT("7zO")))
        return {E_FAIL, {}};
    FString tempDirPrefix = tempDirectory.GetPath();
    NWindows::NFile::NName::NormalizeDirPathPrefix(tempDirPrefix);

    CCopyToOptions options;
    options.folder = fs2us(tempDirPrefix);
    options.includeAltStreams = true;
    options.replaceAltStreamChars = false;
    options.showErrorMessages = true;
    QtArchiveExtractReport report;
    report.Purpose = QtArchiveExtractPurpose::ArchiveStaging;
    HRESULT result = srcPanel.CopyTo(options, indices, messages, &report);
    bool published = false;
    if (result == S_OK && report.HadErrors)
        result = E_FAIL;

    if (result == S_OK && (!messages || messages->IsEmpty())) {
        if (!report.Status || !report.Status->Complete || !report.Status->StagingCompatible)
            return {E_FAIL, QCoreApplication::translate(
                                "archive_transfer",
                                "Some selected items cannot be transferred without data or path "
                                "changes. Both archives were left unchanged.")};
        UStringVector filePaths;
        filePaths.ClearAndReserve(indices.Size());
        FOR_VECTOR(i, indices)
        filePaths.AddInReserved(srcPanel.GetItemName_for_Copy(indices[i]));
        auto *destination = dynamic_cast<CAgentFolder *>(destPanel.GetFolder());
        CMyComPtr<IUnknown> resourceOwner =
            destination ? destination->GetEngineResource() : nullptr;
        auto *resource = dynamic_cast<QtArchiveFileResource *>(resourceOwner.Interface());
        const auto reader = resource ? resource->NativeReaderLease() : nullptr;
        const auto *format = reader ? reader->formatInfo() : nullptr;
        const auto &inputs = report.Status->Inputs;
        const bool hasMetadata =
            inputs.SymLinks || inputs.HardLinks || !inputs.AltStreamPaths.isEmpty();
        if (hasMetadata && (!format || (inputs.SymLinks && !format->Flags_SymLinks()) ||
                            (inputs.HardLinks && !format->Flags_HardLinks()) ||
                            (!inputs.AltStreamPaths.isEmpty() && !format->Flags_AltStreams())))
            return {E_NOTIMPL, QCoreApplication::translate(
                                   "archive_transfer",
                                   "The destination format cannot preserve the selected links or "
                                   "alternate streams. Both archives were left unchanged.")};
        std::optional<QScopedValueRollback<std::optional<QtArchiveTransferInputs>>> transferInputs;
        if (resource)
            transferInputs.emplace(resource->TransferInputs(), inputs);
        result = destPanel.CopyFrom(false, fs2us(tempDirPrefix), filePaths, false, messages,
                                    nullptr, std::nullopt, &published);
    }
    return {result, {}, published};
}
