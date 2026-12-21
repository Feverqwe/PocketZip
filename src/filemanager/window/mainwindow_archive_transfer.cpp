#include "7zip/UI/FileManager/resource.h"
#include "7zip/UI/FileManager/resourceGui.h"
#include "7zip/UI/GUI/ExtractRes.h"
#include "archive/agent/Agent.h"
#include "filemanager/panels/Panel.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtapppresentation.h"
#include "filemanager/window/qtworkspaceapplication.h"
#include "localization/qtlangcontrols.h"
#include "ui/progress/ProgressDialog2.h"
#include <QScopedValueRollback>

void MainWindow::transferFromArchive(const QString &destination,
                                     const CRecordVector<UInt32> &indices) {
    const QStringList paths = archivePathsForIndices(indices);
    if (paths.isEmpty())
        return;
    ExtractionOptions options;
    options.pathMode = ExtractionOptions::PathMode::CurrentPaths;
    options.currentFolder = projectedUi().archiveFolder;
    options.overwriteMode = ExtractionOptions::OverwriteMode::Ask;
    if (extractWithSource(destination, true, {}, options, paths, &indices))
        return;
    previousState_ = projectedUi().state;
    setState(State::Operating);
    begin(QtLangText(IDS_PROGRESS_EXTRACTING), projectedUi().archive, destination);
    progress_->filesystemOutput = destination;
    backend_->extract(projectedUi().archive, destination, paths,
                      projectedUi().archivePassword.toQString(), options);
}

void MainWindow::refreshArchiveTransferDestination(unsigned index,
                                                   const CSelectedState &selection) {
    auto preserved = selection;
    preserved.PreserveAddress = true;
    withPanelProjection(index, [&] {
        app_.Panels[index].RefreshListCtrl(preserved);
        appPresentation_->CopyDestinationRefreshed(index);
    });
}

bool MainWindow::transferBetweenArchivePanels(const QString &destination,
                                              const CRecordVector<UInt32> &indices) {
    if (app_.NumPanels != 2 || projectedUi().state != State::Viewing)
        return false;
    const unsigned sourceIndex = app_.GetFocusedPanelIndex();
    const unsigned destinationIndex = 1 - sourceIndex;
    CPanel &source = app_.Panels[sourceIndex];
    CPanel &target = app_.Panels[destinationIndex];
    if (panelUi_[destinationIndex].state != State::Viewing ||
        QDir::cleanPath(destination) != QDir::cleanPath(ToQString(target.GetFsPath())))
        return false;
    if (source.GetParentFolders().Size() != 1 || target.GetParentFolders().Size() != 1 ||
        QDir::cleanPath(projectedUi().archive) ==
            QDir::cleanPath(panelUi_[destinationIndex].archive) ||
        target.IsThereReadOnlyFolder()) {
        QMessageBox::warning(
            this, QtLangText(IDS_COPYING),
            QCoreApplication::translate("mainwindow_archive_transfer",
                                        "Transfer between these archives is unavailable."));
        appPresentation_->CopyFinished(true);
        return true;
    }
    if (indices.IsEmpty())
        return true;
    const QString sourceLocation = ToQString(source.GetCurrentFolderPrefix());
    const QString destinationLocation = ToQString(target.GetCurrentFolderPrefix());
    CSelectedState destinationSelection;
    target.SaveSelectedState(destinationSelection);
    UStringVector messages;
    const QString destinationArchive = panelUi_[destinationIndex].archive;
    QScopedValueRollback<bool> progressOwner(sourceArchiveProgress_, true);
    const auto transfer = app_.CopyArchiveToArchive(sourceIndex, indices, &messages);
    const bool success = transfer.Result == S_OK && messages.IsEmpty();
    if (app_.QtOperations().kind() == QtAppOperationState::Kind::Operation)
        app_.QtOperations().End();
    if (success)
        refreshArchiveTransferDestination(destinationIndex, destinationSelection);
    if (transfer.Published) {
        const auto *updated = success ? &target : nullptr;
        if (auto *application = QtWorkspaceApplication::Find())
            application->ArchivePublished(destinationArchive, updated);
        else
            ArchivePublished(destinationArchive, updated);
    }
    if (success) {
        showStatusMessage(QCoreApplication::translate("mainwindow_archive_transfer",
                                                       "Items copied into the archive."));
    } else {
        appPresentation_->CopyFinished(true);
        QStringList diagnostics;
        FOR_VECTOR(i, messages)
        diagnostics.append(ToQString(messages[i]));
        if (!transfer.Error.isEmpty())
            diagnostics.append(transfer.Error);
        CProgressDialog::PresentResult(this, {.title = QtLangText(IDS_COPYING),
                                              .result = transfer.Result,
                                              .diagnostics = diagnostics,
                                              .source = sourceLocation,
                                              .destination = destinationLocation,
                                              .partial = transfer.Result == S_OK});
    }
    return true;
}
