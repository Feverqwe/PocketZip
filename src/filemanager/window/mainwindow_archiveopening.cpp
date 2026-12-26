#include "localization/qttranslationcatalog.h"
#include "7zip/PropID.h"
#include "7zip/UI/FileManager/resourceGui.h"
#include "7zip/UI/GUI/ExtractRes.h"
#include "Common/StringConvert.h"
#include "Windows/PropVariant.h"
#include "archive/password/archivepassword.h"
#include "archive/resources/archiveinputpath.h"
#include "archive/resources/archivenativeopen.h"
#include "archive/resources/qtarchivefileresource.h"
#include "dialogs/browse/BrowseDialog.h"
#include "filemanager/FormatUtils.h"
#include "filemanager/panels/qtpaneladdressedit.h"
#include "filemanager/panels/qtpanellocationtransaction.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtapppresentation.h"
#include "filemanager/window/qtwindowworkspace.h"
#include "localization/qtlangcontrols.h"
#include "ui/progress/ProgressDialog2.h"
#include <QScopeGuard>
#include <QScopedValueRollback>

bool MainWindow::canHandleExternalUpdate() const {
    return !app_.QtOperations().active() && !app_.QtOperations().closed() &&
           !sourceArchiveProgress_ && !backend_->busy() && !QApplication::activeModalWidget();
}

bool MainWindow::runExternalArchiveUpdate(CPanel &panel, const QtArchiveUpdateBody &body) {
    if (!canHandleExternalUpdate())
        return false;
    if (&app_.Panels[0] != &panel && &app_.Panels[1] != &panel)
        return false;
    QtAppOperationState::CallScope call(app_.QtOperations());
    const QPointer<QWidget> focused = focusWidget();
    std::optional<CSelectedState> selection;
    bool result;
    {
        QScopedValueRollback<bool> owner(sourceArchiveProgress_, true);
        app_.QtOperations().Begin(QtAppOperationState::Kind::Operation);
        const auto finish = qScopeGuard([&] { app_.QtOperations().End(); });
        result = body(selection);
    }
    if (selection)
        panel.RefreshListCtrl(*selection);
    refreshActions();
    // Qt can clear the window's remembered focus when its address control is
    // disabled during modal progress. Restore it after terminal publication.
    appPresentation_->RestoreWidgetFocus(focused);
    return result;
}

void MainWindow::openArchive(const QString &path) { openArchiveAs(path, {}); }

QString MainWindow::currentZstdArchivePath() const {
    if (projectedUi().state != State::Viewing || app_.QtOperations().callActive())
        return {};
    const auto &panel = app_.Panels[app_.GetFocusedPanelIndex()];
    if (panel.GetParentFolders().Size() != 1)
        return {};
    const auto *folder = dynamic_cast<const CAgentFolder *>(panel.GetFolder());
    const auto *resource =
        folder ? dynamic_cast<const QtArchiveFileResource *>(folder->GetEngineResource()) : nullptr;
    const auto reader = resource ? resource->NativeReaderLease() : nullptr;
    const auto *format = reader ? reader->formatInfo() : nullptr;
    if (!format || resource->HasStreamInput() || !format->Name.IsEqualTo_Ascii_NoCase("zstd"))
        return {};
    return resource->EnginePath;
}

void MainWindow::chooseCurrentZstdDictionary() {
    const auto path = currentZstdArchivePath();
    if (path.isEmpty())
        return;
    const auto dictionary = BrowseForExistingFile(
        this, QCoreApplication::translate("ZstdDictionary", "Choose Zstandard dictionary"),
        QFileInfo(path).absolutePath(), QString());
    if (!dictionary.isEmpty())
        openArchiveAs(path, QStringLiteral("zstd"), dictionary);
}

HRESULT MainWindow::openArchiveAs(const QString &path, const QString &type,
                                  const QString &zstdDictionary) {
    if (app_.QtOperations().closed() || projectedUi().state == State::Loading ||
        projectedUi().state == State::Operating)
        return E_ABORT;
    const QFileInfo file(path);
    if (!IsArchiveFileOrPackage(file)) {
        showStatusMessage(
            QCoreApplication::translate("mainwindow_archiveopening", "File not found: ") + path);
        return E_INVALIDARG;
    }
    return workspace_->Navigate([&] { return openArchiveAsImpl(file, type, zstdDictionary); });
}

HRESULT MainWindow::openArchiveAsImpl(const QFileInfo &file, const QString &type,
                                      const QString &zstdDictionary) {
    workspace_->CancelListFocus();
    const QPointer<QWidget> focused = focusWidget();
    const auto index = projectedPanel_;
    const auto interaction = workspace_->InteractionRevision();
    const bool listFocused = focused && focused == projectedUi().viewStack->currentWidget();
    const auto restoreFocus = qScopeGuard([this, focused, index, interaction, listFocused] {
        if (projectedPanel_ != index || workspace_->InteractionRevision() != interaction)
            return;
        if (listFocused) {
            workspace_->RequestListFocus(index);
            return;
        }
        // Modal archive progress can clear Qt's remembered address focus.
        // Restore the selected control after the operation call scope ends.
        appPresentation_->RestoreWidgetFocus(focused);
    });
    QtAppOperationState::CallScope call(app_.QtOperations());
    const auto pendingSelection = projectedUi().pendingSelection;
    const auto &pendingViewport = projectedUi().pendingViewport;
    const auto previousViewport =
        pendingViewport && pendingViewport->view == projectedUi().viewStack->currentWidget() &&
                pendingViewport->directory == projectedUi().directory
            ? *pendingViewport
            : captureListViewport();
    const auto addressDraft = projectedUi().path->isModified()
                                  ? std::optional(QtAddressDraft(*projectedUi().path))
                                  : std::nullopt;
    cancelListPublication();
    if (projectedUi().state == State::Filesystem)
        projectedUi().returnDirectory = projectedUi().directory;
    auto &panel = app_.GetFocusedPanel();
    CSelectedState previousSelection;
    if (pendingSelection)
        previousSelection = *pendingSelection;
    else
        panel.SaveSelectedState(previousSelection);
    QString message;
    HRESULT result;
    const PROPID previousSort = panel.GetSortID();
    const bool previousAscending = panel._ascending;
    const UInt32 previousMode = panel.GetListViewMode();
    {
        result = tryOpenPhysicalArchive(file, type, zstdDictionary, message);
        if (result == S_OK) {
            setState(State::Viewing);
        } else {
            panel._sortID = previousSort;
            panel._ascending = previousAscending;
            panel.SetListViewMode(previousMode);
            renderBoundFolder(!addressDraft);
            if (addressDraft)
                addressDraft->Restore(*projectedUi().path);
            restoreListSelection(previousSelection);
        }
    }
    if (result == E_ABORT)
        message = QCoreApplication::translate("mainwindow_archiveopening", "Operation canceled.");
    else if (message.isEmpty() && result != S_OK) {
        message = ToQString(QtTranslatedUString(
            "PocketZipDiagnostics",
            QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Cannot open file '%1' as archive"),
            ToUString(file.absoluteFilePath())));
        message += '\n' + ToQString(HResultToMessage(result));
    }
    showStatusMessage(message);
    if (result != S_OK && result != E_ABORT) {
        const QString path = file.absoluteFilePath();
        const QString fallback = ToQString(QtTranslatedUString(
            "PocketZipDiagnostics",
            QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Cannot open file '%1' as archive"),
            ToUString(path)));
        QString diagnostic = message;
        const auto firstBreak = diagnostic.indexOf(u'\n');
        if (firstBreak >= 0 &&
            QDir::fromNativeSeparators(diagnostic.first(firstBreak)) == path)
            diagnostic.remove(0, firstBreak + 1);
        else if (diagnostic.startsWith(fallback))
            diagnostic.remove(0, fallback.size());
        diagnostic = diagnostic.trimmed();
        QString context = file.fileName();
        if (!diagnostic.isEmpty())
            context += QStringLiteral("\n\n") + diagnostic;
        QMessageBox warning(
            QMessageBox::Warning, QStringLiteral("PocketZip"),
            QCoreApplication::translate("mainwindow_archiveopening", "Could not open archive"),
            QMessageBox::Ok, this);
        warning.setTextFormat(Qt::PlainText);
        warning.setInformativeText(context);
        warning.exec();
    }
    // Acknowledging the error is part of this transition. Only later input
    // should supersede the restored source's scroll position.
    if (result != S_OK) {
        if (projectedUi().scanningList())
            projectedUi().pendingViewport = previousViewport;
        else
            restoreListViewport(previousViewport);
    }
    return panel.IsArcFolder() ? result : result == S_OK ? S_FALSE : result;
}

HRESULT MainWindow::tryOpenPhysicalArchive(const QFileInfo &file, const QString &type,
                                           const QString &zstdDictionary, QString &message) {
    const QScopedValueRollback<bool> pending(archiveLocationPending_, true);
    const auto completion = connect(backend_, &ArchiveBackend::finished, this,
                                    [&message](bool ok, const QString &text) {
                                        if (!ok)
                                            message = text;
                                    });
    const auto disconnectCompletion = qScopeGuard([&] { disconnect(completion); });
    setState(State::Loading);
    QScopedValueRollback<bool> source(sourceArchiveProgress_, true);
    auto &panel = app_.GetFocusedPanel();
    QtPanelLocationTransaction location(panel);
    // Projection retains the candidate provider. Release it before rollback
    // closes candidate libraries, including when binding or rendering throws.
    const auto cancelProjection = qScopeGuard([this] { cancelListPublication(); });
    COpenResult opened;
    HRESULT result = panel.BindToPath(ToUString(file.absoluteFilePath()), ToUString(type), opened,
                                      zstdDictionary);
    if (!opened.ArchiveIsOpened && !opened.ErrorMessage.IsEmpty())
        message = ToQString(opened.ErrorMessage);
    // A successful native fallback to the containing folder is still a refusal
    // of this archive-only request.
    if (result == S_OK && !opened.ArchiveIsOpened) {
        result = S_FALSE;
        if (message.isEmpty())
            message = ToQString(QtTranslatedUString(
                "PocketZipDiagnostics",
                opened.Encrypted
                    ? QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                        "Cannot open encrypted archive '%1'. Wrong password?")
                    : QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Cannot open file '%1' as archive"),
                ToUString(file.absoluteFilePath())));
    }
    if (result == S_OK) {
        result = renderBoundFolder();
        if (result == S_OK && projectedUi().scanningArchive()) {
            setState(State::Loading);
            result = projectedUi().listProjection->waitForFinished();
        }
        if (result != S_OK)
            message = ToQString(HResultToMessage(result));
    }
    setState(State::Loading);
    if (result == S_OK)
        location.Commit();
    else {
        cancelListPublication();
        location.Rollback();
    }
    return result;
}

HRESULT MainWindow::renderBoundFolder(bool updateAddress) {
    if (app_.QtOperations().closed())
        return E_ABORT;
    QtAppOperationState::CallScope call(app_.QtOperations());
    auto &panel = app_.GetFocusedPanel();
    const auto selection = panel.TakeRefreshSelection();
    panel.LoadFullPath();
    if (panel.IsRootFolder() || panel.IsFSDrivesFolder() || panel.IsNetFolder() ||
        panel.IsAltStreamsFolder()) {
        const HRESULT loaded = renderRootFolder(updateAddress);
        if (loaded != S_OK)
            return loaded;
        if (selection) {
            panel.RestoreLoadedSelection(*selection);
            refreshActions();
        }
        return S_OK;
    }
    if (!panel.IsArcFolder()) {
        const QString directory = panel.GetFolder()
                                      ? QDir::cleanPath(ToQString(GetFolderPath(panel.GetFolder())))
                                      : projectedUi().returnDirectory;
        const HRESULT loaded =
            showDirectory(directory.isEmpty() ? projectedUi().returnDirectory : directory,
                          panel.GetFolder() && panel.IsFSFolder(), updateAddress);
        if (loaded == S_OK && selection)
            restoreListSelection(*selection);
        refreshActions();
        return loaded;
    }
    auto *folder = dynamic_cast<CAgentFolder *>(panel.GetFolder());
    if (!folder)
        return E_NOTIMPL;
    auto *resource = dynamic_cast<QtArchiveFileResource *>(folder->GetEngineResource());
    if (!resource)
        return E_NOTIMPL;
    projectedUi().archive = resource->EnginePath;
    const auto &parents = panel.GetParentFolders();
    projectedUi().archivePassword = parents.IsEmpty() ? ArchivePassword() : parents.Back().Password;
    const QString folderPrefix = QDir::fromNativeSeparators(ToQString(GetFolderPath(folder)));
    projectedUi().archiveFolder = folderPrefix;
    if (projectedUi().archiveFolder.endsWith('/'))
        projectedUi().archiveFolder.chop(1);
    projectedUi().displayArchive =
        QDir::fromNativeSeparators(ToQString(panel.GetCurrentFolderPrefix()));
    // LoadFullPath appends one separator after the archive, then the folder's
    // native prefix. That prefix already includes any directory or stream suffix.
    projectedUi().displayArchive.chop(folderPrefix.size() + 1);
    // Keep operation guards until rows and native selection agree. The enum
    // here selects Qt presentation; the app owner still blocks commands.
    projectedUi().state = State::Viewing;
    const HRESULT loaded = renderArchiveFolder(updateAddress);
    if (loaded == S_OK && selection)
        restoreListSelection(*selection);
    setState(State::Viewing);
    return loaded;
}

void MainWindow::goBack() { workspace_->Travel(-1); }

void MainWindow::goParent() {
    workspace_->NavigateToList([this] { return goParentImpl(); });
}

HRESULT MainWindow::goParentImpl() {
    if (app_.QtOperations().closed())
        return E_ABORT;
    QtAppOperationState::CallScope call(app_.QtOperations());
    auto &panel = app_.GetFocusedPanel();
    if (projectedUi().state != State::Viewing && projectedUi().state != State::Filesystem &&
        (projectedUi().state != State::Namespace || panel.IsRootFolder()))
        return S_FALSE;
    if (!panel.GetFolder())
        return S_FALSE;
    const QPointer<QWidget> focused = focusWidget();
    const bool restoreListFocus =
        focused &&
        (focused == projectedUi().table || projectedUi().table->isAncestorOf(focused) ||
         focused == projectedUi().iconList || projectedUi().iconList->isAncestorOf(focused));
    const unsigned panelIndex = app_.LastFocusedPanel;
    if (!panel.IsArcFolder() || !GetFolderPath(panel.GetFolder()).IsEmpty())
        workspace_->RetainNavigationFolder();
    const State previousState = projectedUi().state;
    setState(State::Operating);
    HRESULT result;
    {
        QScopedValueRollback<bool> source(sourceArchiveProgress_, true);
        result = panel.OpenParentFolder();
    }
    if (result != S_OK)
        setState(previousState);
    else if (const auto published = workspace_->NavigationPublication())
        result = *published;
    else if (!projectedUi().scanningList())
        result = renderBoundFolder();
    // Win32 keeps list focus while Parent refreshes its rows. Qt can clear it
    // when disabling that view; use the existing publication/input guard.
    if (restoreListFocus)
        workspace_->RequestListFocus(panelIndex);
    else
        appPresentation_->RestoreWidgetFocus(focused);
    return result;
}

QString MainWindow::archiveDisplayPath() const {
    if (projectedUi().displayArchive.isEmpty())
        return projectedUi().archiveFolder;
    return projectedUi().displayArchive +
           (projectedUi().archiveFolder.isEmpty()
                ? QString()
                : QStringLiteral(" / ") + projectedUi().archiveFolder);
}
