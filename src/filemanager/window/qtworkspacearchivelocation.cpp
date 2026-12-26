#include "localization/qttranslationcatalog.h"
#include "7zip/PropID.h"
#include "7zip/UI/GUI/ExtractRes.h"
#include "Windows/FileName.h"
#include "Windows/PropVariant.h"
#include "archive/resources/qtarchivedirectoryread.h"
#include "filemanager/FormatUtils.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtwindowworkspace.h"
#include <QScopeGuard>
#include <QScopedValueRollback>
#include <algorithm>

namespace {
HRESULT ReadDirectory(CPanel &source, QWidget *parent, const QString &settings,
                      bool interactive = true) {
    // The joined worker owns provider reads only within this scope. Release
    // the guard before render can replace retained scan-operation guards.
    const CPanel::CDisableNotify notifications(source);
    return ReadArchiveDirectory(*static_cast<CAgentFolder *>(source.GetFolder()), false, parent,
                                settings, !interactive);
}

HRESULT FollowDirectories(CPanel &source, const QList<QtArchiveLocation::Directory> &directories,
                          const QString &folder, QWidget *parent, const QString &settings,
                          bool interactive = true) {
    const unsigned depth = source.GetParentFolders().Size();
    for (const auto &directory : directories) {
        if (directory.name.isEmpty() || directory.target.isEmpty())
            return E_INVALIDARG;
        HRESULT read = ReadDirectory(source, parent, settings, interactive);
        if (read != S_OK)
            return read;
        {
            const CPanel::CDisableNotify notifications(source);
            CMyComPtr<IFolderFolder> child;
            read = source.GetFolder()->BindToFolder(ToUString(directory.name), &child);
            if (read != S_OK)
                return read;
            if (!child)
                return E_INVALIDARG;
            source.SetNewFolder(child);
            source.LoadFullPath();
        }
        if (!source.IsArcFolder() || source.GetParentFolders().Size() != depth ||
            ToQString(source.GetCurrentFolderPrefix()) != directory.target)
            return E_FAIL;
    }
    if (ToQString(GetFolderPath(source.GetFolder())) != folder)
        return E_FAIL;
    return ReadDirectory(source, parent, settings, interactive);
}
} // namespace

QtNavigationFolders QtWindowWorkspace::BrowseArchiveFolders(unsigned panel, unsigned layer,
                                                            const QString &relative,
                                                            const QString &target, bool menu) {
    auto &source = window_.app_.Panels[panel];
    const auto &archives = source.GetParentFolders();
    const auto &physical = archives.Front().VirtualPath;
    bool device = false;
#ifdef Q_OS_WIN
    device = NWindows::NFile::NName::IsDevicePath(us2fs(physical));
#endif
    if (!device && !QFileInfo::exists(ToQString(physical)))
        return std::nullopt;
    IFolderFolder *bound = layer + 1 == archives.Size()
                               ? source.GetFolder()
                               : static_cast<IFolderFolder *>(archives[layer + 1].ParentFolder);
    auto *archive = dynamic_cast<CAgentFolder *>(bound);
    CMyComPtr<IFolderFolder> folder;
    if (!archive || archive->BindToDirectoryView(&folder) != S_OK)
        return std::nullopt;

    const CPanel::CDisableNotify notifications(source);
    const QScopedValueRollback<bool> progress(window_.sourceArchiveProgress_, true);
    const auto read = [this, menu](IFolderFolder *directory) {
        auto &native = *static_cast<CAgentFolder *>(directory);
        if (!native.DirectoryItemsNeedLoad(false))
            return true;
        return menu && ReadArchiveDirectory(native, false, &window_, window_.toolbarSettingsPath(),
                                            true) == S_OK;
    };

    const auto parts = relative.split(u'/', Qt::SkipEmptyParts);
    const auto folderParts = [](IFolderFolder *directory) {
        return QDir::fromNativeSeparators(ToQString(GetFolderPath(directory)))
            .split(u'/', Qt::SkipEmptyParts);
    };
    auto prefix = folderParts(folder);
    while (prefix.size() > parts.size() || prefix != parts.first(prefix.size())) {
        CMyComPtr<IFolderFolder> parent;
        if (folder->BindToParentFolder(&parent) != S_OK || !parent)
            return std::nullopt;
        folder = parent;
        prefix = folderParts(folder);
    }
    for (qsizetype i = prefix.size(); i < parts.size(); ++i) {
        CMyComPtr<IFolderFolder> child;
        if (!read(folder) || folder->BindToFolder(ToUString(parts[i]), &child) != S_OK || !child)
            return std::nullopt;
        folder = child;
    }
    UInt32 count = 0;
    if (!read(folder) || folder->GetNumberOfItems(&count) != S_OK)
        return std::nullopt;
    QList<QtNavigationFolder> folders;
    const QString base = target.endsWith(u'/') ? target : target + u'/';
    for (UInt32 i = 0; i < count; ++i) {
        NWindows::NCOM::CPropVariant directory, name;
        if (folder->GetProperty(i, kpidIsDir, &directory) == S_OK && directory.vt == VT_BOOL &&
            directory.boolVal != VARIANT_FALSE && folder->GetProperty(i, kpidName, &name) == S_OK &&
            name.vt == VT_BSTR) {
            const QString label = ToQString(UString(name.bstrVal));
            folders.append({label, QDir::toNativeSeparators(base + label + u'/')});
        }
    }
    std::ranges::sort(folders, [](const auto &left, const auto &right) {
        return QString::localeAwareCompare(left.label, right.label) < 0;
    });
    return folders;
}

HRESULT QtWindowWorkspace::OpenArchiveDirectory(unsigned panel, const QtArchiveLocation &location) {
    QtAppOperationState::CallScope call(window_.app_.QtOperations());
    const QScopedValueRollback<bool> progress(window_.sourceArchiveProgress_, true);
    auto &source = window_.app_.Panels[panel];
    window_.cancelListPublication();
    // Walk native parent interfaces without closing this archive's reader.
    for (;;) {
        CMyComPtr<IFolderFolder> parent;
        const HRESULT result = source.GetFolder()->BindToParentFolder(&parent);
        if (result != S_OK)
            return result;
        if (!parent)
            break;
        source.SetNewFolder(parent);
    }
    source.LoadFullPath();
    if (!GetFolderPath(source.GetFolder()).IsEmpty())
        return E_FAIL;
    HRESULT result = FollowDirectories(source, location.directories, location.folder, &window_,
                                       window_.toolbarSettingsPath());
    if (result == S_OK)
        result = window_.renderBoundFolder();
    if (result == S_OK && window_.panelUi_[panel].scanningArchive())
        result = window_.panelUi_[panel].listProjection->waitForFinished();
    return result;
}

HRESULT QtWindowWorkspace::OpenArchiveLocation(unsigned panel, const QtArchiveLocation &location,
                                               const std::vector<ReopenLayer> *layers,
                                               bool interactive, QString *failure) {
    QtAppOperationState::CallScope call(window_.app_.QtOperations());
    const QScopedValueRollback<bool> progress(window_.sourceArchiveProgress_, true);
    auto &source = window_.app_.Panels[panel];
    if (layers && layers->size() != size_t(location.nested.size() + 1))
        return E_INVALIDARG;
    const auto resetPassword = qScopeGuard([&] { source.SetArchiveOpenPassword(std::nullopt); });
    window_.cancelListPublication();
    // Retry can still display the old archive root while the candidate source
    // is in a subfolder. Bind the native source, bypassing display-path shortcuts.
    // Drop a previous failed candidate so Retry reads a replaced archive too.
    COpenResult reset;
    HRESULT result = source.BindToPath(UString(), UString(), reset);
    if (result != S_OK)
        return result;
    COpenResult physical;
    source.SetArchiveOpenPassword(layers ? layers->front().password : std::nullopt, interactive);
    result = source.BindToPath(ToUString(location.physicalPath),
                               layers ? ToUString(layers->front().format) : UString(), physical);
    if (result != S_OK) {
        if (failure && result != E_ABORT) {
            *failure = ToQString(
                physical.Encrypted && !physical.ArchiveIsOpened
                    ? QtTranslatedUString(
                          "PocketZipDiagnostics",
                          QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                            "Cannot open encrypted archive '%1'. Wrong password?"),
                          ToUString(location.physicalPath))
                    : physical.ErrorMessage);
        }
        return result;
    }

    const auto &parents = source.GetParentFolders();
    if (!source.IsArcFolder() || parents.Size() != 1 ||
        ToQString(parents.Front().VirtualPath) != location.physicalPath ||
        !GetFolderPath(source.GetFolder()).IsEmpty()) {
        if (failure) {
            if (QFileInfo::exists(location.physicalPath))
                *failure = ToQString(QtTranslatedUString(
                    "PocketZipDiagnostics",
                    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Cannot open file '%1' as archive"),
                    ToUString(location.physicalPath)));
            else
                *failure = QCoreApplication::translate("mainwindow_filelist", "Path not found: ") +
                           location.physicalPath;
        }
        return S_FALSE;
    }
    result = ReadDirectory(source, &window_, window_.toolbarSettingsPath(), interactive);
    if (result != S_OK)
        return result;

    // Each boundary comes from a recorded native link, not from splitting a
    // displayed archive path. The native opener retains stream/password/temp
    // policy and performs all archive decoding.
    unsigned level = 1;
    for (const auto &link : location.nested) {
        result = FollowDirectories(source, link.directories, link.parentFolder, &window_,
                                   window_.toolbarSettingsPath(), interactive);
        if (result != S_OK)
            return result;
        result = source.LoadListItems();
        if (result != S_OK)
            return result;
        std::optional<UInt32> entry;
        for (UInt32 index = 0; index < source.GetLoadedItemCount(); ++index)
            if (ToQString(source.GetItemRelPath(index)) == link.entry) {
                if (entry)
                    return E_INVALIDARG;
                entry = index;
            }
        if (!entry || source.IsItem_Folder(*entry)) {
            if (failure) {
                source.LoadFullPath();
                *failure = QCoreApplication::translate("mainwindow_filelist", "Path not found: ") +
                           ToQString(source.GetCurrentFolderPrefix()) + link.entry;
            }
            return E_INVALIDARG;
        }
        const unsigned depth = source.GetParentFolders().Size();
        source.LoadFullPath();
        source.SetArchiveOpenPassword(layers ? (*layers)[level].password : std::nullopt,
                                      interactive);
        const UString format = layers ? ToUString((*layers)[level].format) : UString();
        UString nestedFailure;
        result = source.OpenItemInArchiveInternal(*entry, layers ? format.Ptr() : nullptr, false,
                                                  failure ? &nestedFailure : nullptr);
        ++level;
        window_.cancelListPublication();
        if (result != S_OK) {
            if (failure)
                *failure = ToQString(nestedFailure);
            return result;
        }
        if (!source.IsArcFolder() || source.GetParentFolders().Size() != depth + 1 ||
            ToQString(source.GetParentFolders().Back().RelPath) != link.entry)
            return S_FALSE;
    }
    result = FollowDirectories(source, location.directories, location.folder, &window_,
                               window_.toolbarSettingsPath(), interactive);
    if (result != S_OK)
        return result;
    if (!source.IsArcFolder() || source.GetParentFolders().Size() != location.nested.size() + 1 ||
        ToQString(GetFolderPath(source.GetFolder())) != location.folder)
        return E_FAIL;
    result = window_.renderBoundFolder();
    if (result == S_OK && window_.panelUi_[panel].scanningArchive())
        result = window_.panelUi_[panel].listProjection->waitForFinished();
    return result;
}
