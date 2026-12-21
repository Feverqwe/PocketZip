#include "7zip/UI/FileManager/resource.h"
#include "Common/StringConvert.h"
#include "archive/hashing/HashCalc.h"
#include "archive/hashing/qtfilecrc.h"
#include "filemanager/properties/qtpropertieswindow.h"
#include "filemanager/window/mainwindow.h"
#include "localization/qtlangcontrols.h"
#include "ui/progress/ProgressDialog2.h"
#include "ui/progress/archiveprogresstransport.h"
#include <QFileInfo>
#include <QPointer>
#include <QScopedValueRollback>
#include <QStackedWidget>
#include <utility>

void MainWindow::showSelectedProperties() {
    const unsigned owner = app_.GetFocusedPanelIndex();
    CPanel &panel = app_.Panels[owner];
    panel.LoadFullPath();
    CRecordVector<UInt32> indices;
    panel.Get_ItemIndices_Operated(indices);
    if (indices.Size() != 1 || panel.IsItem_Folder(indices[0]) ||
        (!panel.IsFSFolder() && !panel.IsArcFolder()) || !panel.DoesItSupportOperations() ||
        (panel.IsFSFolder() && !QFileInfo(ToQString(panel.GetItemFullPath(indices[0]))).isFile())) {
        panel.Properties();
        return;
    }

    const UInt32 index = indices[0];
    const auto revision = panel.FolderBindingRevision();
    const auto relative = panel.GetItemRelPath(index);
    const auto base = panel.IsFSFolder() ? panel.GetFsPath() : UString();
    const auto calculate = [this, owner, index, revision, relative, base](
                               const QString &method, QWidget *parent) -> std::optional<QString> {
        if (app_.QtOperations().closed() || app_.QtOperations().blocking() ||
            (backend_->busy() && !backend_->discoveringCodecs()) || sourceArchiveProgress_)
            return {};
        auto &source = app_.Panels[owner];
        if (base.IsEmpty() &&
            (source.FolderBindingRevision() != revision || source.ArchiveContextOutdated() ||
             index >= source.GetLoadedItemCount() || source.GetItemRelPath(index) != relative))
            return QString();

        QtAppOperationState::CallScope call(app_.QtOperations());
        const QScopedValueRollback<bool> active(sourceArchiveProgress_, true);
        const auto catalog = backend_->codecCatalog();
        CExternalCodecs providers;
        if (backend_->loadHashProviders(providers) != S_OK)
            return QString();

        QString digest;
        const auto present = [&digest](const CHashBundle &hash) {
            if (hash.NumErrors || hash.NumFiles != 1 || hash.NumDirs || hash.Hashers.Size() != 1)
                return false;
            char value[(k_HashCalc_DigestSize_Max + k_HashCalc_ExtraSize) * 2 + 16];
            hash.Hashers[0].WriteToString(k_HashCalc_Index_DataSum, value);
            digest = QString::fromLatin1(value);
            return true;
        };
        HRESULT result = E_FAIL;
        if (!base.IsEmpty()) {
            UStringVector paths;
            paths.Add(relative);
            result = CalculateFileCrc(ToUString(method), &providers, base, paths, false, parent,
                                      nullptr, present);
        } else {
            CRecordVector<UInt32> item;
            item.Add(index);
            withPanelProjection(owner, [&] {
                result =
                    source.CalculateArchiveChecksums(ToUString(method), &providers, item, present);
            });
        }
        if (result == E_ABORT)
            return {};
        return result == S_OK ? digest : QString();
    };
    QtPropertyReport report;
    panel.Properties(indices, report);
    const QPointer<QStackedWidget> stack(panelUi_[owner].viewStack);
    auto *dialog = new QtPropertiesWindow(
        std::move(report), this, [stack] { return stack ? stack->currentWidget() : nullptr; },
        backend_->availableHashMethods(), calculate);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void MainWindow::begin(const QString &label, const QString &source, const QString &destination) {
    auto progress = createProgressDialog(label, source, destination);
    progress->passwordBeforeOperation = projectedUi().archivePassword;
    auto transport = std::make_unique<ArchiveProgressTransport>(*progress->dialog, *backend_);
    connect(backend_, &ArchiveBackend::progress, transport.get(),
            [this, label](int, const QString &path) {
                if (!app_.QtOperations().closed() && !path.isEmpty())
                    showStatusMessage(label + ": " + path);
            });
    progress->transport = std::move(transport);
    progress_ = std::move(progress);
    progressDialog()->OnInit();
    progressDialog()->show();
}

std::unique_ptr<MainWindow::WindowProgress>
MainWindow::createProgressDialog(const QString &label, const QString &source,
                                 const QString &destination) {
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
    return progress;
}

CProgressDialog *MainWindow::progressDialog() const {
    return progress_ ? progress_->dialog.data() : nullptr;
}
