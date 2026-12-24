#include "7zip/UI/FileManager/resourceGui.h"
#include "Windows/ErrorMsg.h"
#include "archive/callbacks/IFileExtractCallback.h"
#include "archive/password/archivepassword.h"
#include "dialogs/overwrite/OverwriteDialog.h"
#include "dialogs/password/PasswordDialog.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtapppresentation.h"
#include "filemanager/window/qtworkspaceapplication.h"
#include "localization/qtlangcontrols.h"
#include "platform/trash/qttrashservice.h"
#include "ui/progress/ProgressDialog2.h"
#include "ui/progress/archiveprogresstransport.h"
#include <QCoreApplication>
#include <QScopedValueRollback>
#include <utility>

void MainWindow::beginBackendArchiveOperation(const QString &label, const QString &destination) {
    previousState_ = projectedUi().state;
    setState(State::Operating);
    const QString source = projectedUi().archive;
    closeProgressDialog();

    auto progress = std::make_unique<WindowProgress>();
    auto *dialog = new CProgressDialog(this, ToUString(label));
    dialog->MainWindow = this;
    dialog->MainTitle = "PocketZip";
    dialog->setWindowModality(Qt::ApplicationModal);
    dialog->SetLocations(source, destination);
    if (destination.isEmpty())
        dialog->Sync.Set_FilePath(ToUString(source));
    progress->dialog = dialog;
    progress->passwordBeforeOperation = projectedUi().archivePassword;
    progress->filesystemOutput = destination;
    auto transport = std::make_unique<ArchiveProgressTransport>(*dialog, *backend_);
    connect(backend_, &ArchiveBackend::progress, transport.get(),
            [this, label](int, const QString &path) {
                if (!app_.QtOperations().closed() && !path.isEmpty())
                    showStatusMessage(label + ": " + path);
            });
    progress->transport = std::move(transport);
    progress_ = std::move(progress);
    dialog->OnInit();
    dialog->show();
}

CProgressDialog *MainWindow::progressDialog() const {
    return progress_ ? progress_->dialog.data() : nullptr;
}

void MainWindow::connectBackend() {
    connect(backend_, &ArchiveBackend::overwriteRequired, this,
            [this](const OverwriteQuestion &question) {
                if (app_.QtOperations().closed() || sourceArchiveProgress_) {
                    backend_->provideOverwriteAnswer(NOverwriteAnswer::kCancel);
                    return;
                }
                COverwriteDialog dialog(this);
                overwriteDialog_ = &dialog;
                dialog.SetQuestion(question);
                connect(backend_, &ArchiveBackend::dismissOverwriteRequested, &dialog,
                        &QDialog::reject, Qt::QueuedConnection);
                const int answer = NOverwriteDialog::MapButtonResult(dialog.Create(this));
                overwriteDialog_ = nullptr;
                backend_->provideOverwriteAnswer(answer);
            });
    connect(backend_, &ArchiveBackend::passwordRequired, this, [this] {
        if (app_.QtOperations().closed() || sourceArchiveProgress_)
            return;
        CPasswordDialog dialog(this);
        const auto &ui = projectedUi();
        dialog.OnInit(ui.displayArchive.isEmpty() ? ui.archive : ui.displayArchive);
        if (dialog.exec() != QDialog::Accepted) {
            backend_->cancel();
            return;
        }
        projectedUi().archivePassword = ArchivePassword(dialog.Password);
        backend_->providePassword(projectedUi().archivePassword.toQString());
    });
    connect(backend_, &ArchiveBackend::outputReceived, this, [this](const QString &line) {
        if (!app_.QtOperations().closed()) {
            if (auto *progress = progressDialog();
                progress && (line.startsWith(QStringLiteral("ERROR:"), Qt::CaseInsensitive) ||
                             line.startsWith(QStringLiteral("WARNING:"), Qt::CaseInsensitive)))
                progress->Sync.AddError_Message(line.toStdWString().c_str());
        }
    });
    connect(backend_, &ArchiveBackend::finished, this, [this](bool ok, const QString &message) {
        const QString output = progress_ ? progress_->filesystemOutput : QString();
        backendFinished(ok, message, backend_->lastResult(), false, backend_->lastExtractStatus(),
                        output);
    });
}

void MainWindow::backendFinished(bool ok, const QString &message, HRESULT result,
                                 bool messageDisplayed,
                                 std::optional<QtArchiveExtractStatus> extraction,
                                 const QString &filesystemOutput) {
    if (app_.QtOperations().closed())
        return;
    QtAppOperationState::CallScope call(app_.QtOperations());
    if (sourceArchiveProgress_)
        return; // Source worker owns completion until its modal lifecycle joins.
    if (!filesystemOutput.isEmpty()) {
        if (auto *application = QtWorkspaceApplication::Find())
            application->FilesystemPublished({filesystemOutput});
        else
            guiOutputRefresh_->Enqueue({filesystemOutput}, {});
    }
    QString resultMessage = message;
    if (ok && extraction && !extraction->Complete)
        resultMessage = QCoreApplication::translate("ProgressRedesign",
                                                    "Completed with skipped items or messages");
    const bool canceled = result == E_ABORT;
    if (canceled && progress_)
        projectedUi().archivePassword = progress_->passwordBeforeOperation;
    else if (!ok && !canceled)
        projectedUi().archivePassword.clear();
    auto *progress = progressDialog();
    const bool hadProgress = progress != nullptr;
    if (progress)
        progress->SetOperationResult(result, extraction && !extraction->Complete);
    if (hadProgress && !ok && !canceled)
        progress->Sync.FinalMessage.ErrorMessage.Message = ToUString(resultMessage);
    closeProgressDialog(true);
    if (projectedUi().state == State::Loading && !ok)
        showDirectory(projectedUi().returnDirectory);
    else if (projectedUi().state == State::Operating)
        setState(previousState_ == State::Viewing ? State::Viewing : State::Filesystem);
    appPresentation_->CopyFinished(!ok || canceled || (extraction && !extraction->Complete));
    showStatusMessage(resultMessage);
    if (!ok && !hadProgress && !messageDisplayed && !canceled)
        QMessageBox::warning(this, "PocketZip", resultMessage);
}

void MainWindow::closeProgressDialog(bool finished) {
    const auto progress = std::move(progress_);
    if (!progress || !progress->dialog)
        return;
    CProgressDialog *completed = progress->dialog;
    completed->AttachTransport(nullptr);
    // Source progress is destroyed before OnCopy refreshes the title. Qt keeps
    // the completed dialog through queued close/error presentation; it must no
    // longer overwrite the application owner's restored title on destruction.
    completed->MainWindow = nullptr;
    progress->transport.reset();
    // The active path may be unchanged even though progress replaced its title.
    app_.RefreshTitle(true);
    if (!progress->dialog)
        return;
    if (finished) {
        completed->setObjectName("completedProgressDialog");
        connect(completed, &QDialog::finished, completed, &QObject::deleteLater);
        completed->ProcessWasFinished();
        // ArchiveBackend and Qt workers finish on the GUI event loop. Deliver
        // the source close/final-message transition before commands become
        // available for the next operation.
        if (progress->dialog)
            QCoreApplication::sendPostedEvents(completed, QEvent::MetaCall);
    } else {
        // QDialog::close routes through the source reject/cancel confirmation.
        // An already completed stage must be dismissed without a new prompt.
        completed->done(0);
        if (progress->dialog)
            completed->deleteLater();
    }
}
