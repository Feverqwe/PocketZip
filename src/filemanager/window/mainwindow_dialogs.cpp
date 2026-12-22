#include "7zip/PropID.h"
#include "7zip/UI/FileManager/resource.h"
#include "Common/StringConvert.h"
#include "Windows/PropVariantConv.h"
#include "archive/agent/Agent.h"
#include "archive/hashing/HashCalc.h"
#include "archive/hashing/qtfilecrc.h"
#include "archive/resources/qtarchivedirectoryread.h"
#include "filemanager/properties/qtpropertieswindow.h"
#include "filemanager/providers/FSFolder.h"
#include "filemanager/window/mainwindow.h"
#include "localization/qtlangcontrols.h"
#include "ui/progress/ProgressDialog2.h"
#include "ui/progress/archiveprogresstransport.h"
#include <QFileInfo>
#include <QPointer>
#include <QScopedValueRollback>
#include <QStackedWidget>
#include <limits>
#include <utility>

namespace {
bool AddItemSize(IFolderFolder &folder, UInt32 index, UInt64 &total) {
    NWindows::NCOM::CPropVariant property;
    UInt64 bytes = 0;
    if (folder.GetProperty(index, kpidSize, &property) != S_OK ||
        !ConvertPropVariantToUInt64(property, bytes) ||
        bytes > std::numeric_limits<UInt64>::max() - total)
        return false;
    total += bytes;
    return true;
}

QtPropertiesWindow::CalculateSize FilesystemSizeCalculation(NFsFolder::CFSFolder &folder,
                                                           const CUIntVector &indices,
                                                           const UString &path) {
    FStringVector directories;
    UInt64 knownSize = 0;
    if (indices.IsEmpty()) {
        if (path.IsEmpty())
            return {};
        directories.Add(us2fs(path));
    }
    FOR_VECTOR(i, indices) {
        const auto index = indices[i];
        if (folder.CanCalculateItemFullSize(index))
            directories.Add(folder.ItemFullSizePath(index));
        else if (!AddItemSize(folder, index, knownSize))
            return {};
    }
    return [directories, knownSize](QWidget *parent, UInt64 &size) {
        size = knownSize;
        return CPanel::MeasureFilesystemFolders(directories, parent, size);
    };
}
} // namespace

void MainWindow::showSelectedProperties() {
    const unsigned owner = app_.GetFocusedPanelIndex();
    CPanel &panel = app_.Panels[owner];
    panel.LoadFullPath();
    CRecordVector<UInt32> indices;
    panel.Get_ItemIndices_Operated(indices);
    const bool canChecksum =
        indices.Size() == 1 && !panel.IsItem_Folder(indices[0]) &&
        (panel.IsFSFolder() || panel.IsArcFolder()) && panel.DoesItSupportOperations() &&
        (!panel.IsFSFolder() || QFileInfo(ToQString(panel.GetItemFullPath(indices[0]))).isFile());
    auto *fsFolder = dynamic_cast<NFsFolder::CFSFolder *>(panel.GetFolder());
    auto *archiveFolder = dynamic_cast<CAgentFolder *>(panel.GetFolder());
#ifdef _WIN32
    const bool usesPocketZipProperties = archiveFolder;
#else
    const bool usesPocketZipProperties = archiveFolder || fsFolder;
#endif
    if (!canChecksum && !usesPocketZipProperties) {
        panel.Properties();
        return;
    }

    const UInt32 index = canChecksum ? indices[0] : 0;
    const auto revision = panel.FolderBindingRevision();
    const auto relative = canChecksum ? panel.GetItemRelPath(index) : UString();
    const auto base = panel.IsFSFolder() ? panel.GetFsPath() : UString();
    const auto operationBlocked = [this] {
        return app_.QtOperations().closed() || app_.QtOperations().blocking() ||
               (backend_->busy() && !backend_->discoveringCodecs()) || sourceArchiveProgress_;
    };
    QtPropertiesWindow::CalculateSize measure;
    if (fsFolder) {
        measure = FilesystemSizeCalculation(*fsFolder, indices, base);
    } else if (archiveFolder && !canChecksum) {
        UStringVector paths;
        FOR_VECTOR(i, indices) {
            paths.Add(panel.GetItemRelPath(indices[i]));
        }
        measure = [this, owner, revision, indices, paths = std::move(paths)](
                      QWidget *parent, UInt64 &size) -> HRESULT {
            auto &source = app_.Panels[owner];
            if (source.FolderBindingRevision() != revision || source.ArchiveContextOutdated())
                return E_FAIL;
            CMyComPtr<IFolderFolder> binding = source.GetFolder();
            auto &folder = *static_cast<CAgentFolder *>(binding.Interface());
            if (indices.IsEmpty()) {
                RINOK(ReadArchiveDirectory(folder, true, parent, toolbarSettingsPath()))
                NWindows::NCOM::CPropVariant property;
                RINOK(folder.GetFolderProperty(kpidSize, &property))
                return ConvertPropVariantToUInt64(property, size) ? S_OK : E_FAIL;
            }
            CUIntVector directories;
            FOR_VECTOR(i, indices) {
                if (indices[i] >= source.GetLoadedItemCount() ||
                    source.GetItemRelPath(indices[i]) != paths[i])
                    return E_FAIL;
                if (!source.IsItem_Folder(indices[i]))
                    continue;
                const int nativeIndex = folder.GetRealIndex(indices[i]);
                if (nativeIndex >= 0 && !folder.DirectoryItemSubtreeComplete(UInt32(nativeIndex)))
                    directories.Add(indices[i]);
            }
            RINOK(CalculateArchiveDirectorySizes(folder, directories, parent, toolbarSettingsPath()))
            FOR_VECTOR(i, indices) {
                if (AddItemSize(folder, indices[i], size))
                    continue;
                if (!source.IsItem_Folder(indices[i]))
                    return E_FAIL;
                CMyComPtr<IFolderFolder> child;
                RINOK(folder.BindToFolder(indices[i], &child))
                NWindows::NCOM::CPropVariant property;
                UInt64 bytes = 0;
                RINOK(child->GetFolderProperty(kpidSize, &property))
                if (!ConvertPropVariantToUInt64(property, bytes) ||
                    bytes > std::numeric_limits<UInt64>::max() - size)
                    return E_FAIL;
                size += bytes;
            }
            return S_OK;
        };
    }
    if (measure) {
        measure = [this, operationBlocked, run = std::move(measure)](QWidget *parent, UInt64 &size) {
            if (operationBlocked())
                return E_ABORT;
            QtAppOperationState::CallScope call(app_.QtOperations());
            const QScopedValueRollback<bool> active(sourceArchiveProgress_, true);
            return run(parent, size);
        };
    }
    const auto calculate = [this, owner, index, revision, relative, base, operationBlocked](
                               const QString &method, QWidget *parent) -> std::optional<QString> {
        if (operationBlocked())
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
        canChecksum ? backend_->availableHashMethods() : QStringList{}, calculate,
        std::move(measure));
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
