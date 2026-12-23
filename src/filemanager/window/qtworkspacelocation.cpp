#include "filemanager/panels/qtpaneladdressedit.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtnativeplaces.h"
#include "filemanager/window/qtnavigationbar.h"
#include "filemanager/window/qtwindowworkspace.h"
#include "fileops/volumes/qtvolumemounts.h"
#include "ui/controls/qtwindowstatusbar.h"
#include <QDir>
#include <QFileInfo>
#include <QScopedValueRollback>
#include <QScrollBar>
#include <utility>

QtNavigationFolders QtWindowWorkspace::BrowseNavigationFolders(unsigned index, const QString &path,
                                                               bool menu) {
    auto &source = window_.app_.Panels[index];
    const auto &ui = window_.panelUi_[index];
    if (!Ready() || ui.locationUnavailable || ui.scanningArchive)
        return std::nullopt;
    QString target = QDir::fromNativeSeparators(path);
    if (!menu && ui.state == MainWindow::State::Viewing && QDir::isRelativePath(target))
        target = QDir::fromNativeSeparators(ToQString(source.GetCurrentFolderPrefix())) + target;
    const auto &archives = source.GetParentFolders();
    for (unsigned layer = archives.Size(); layer > 0; --layer) {
        const QString root = QDir::fromNativeSeparators(ToQString(archives[layer - 1].VirtualPath));
        if (target == root + QStringLiteral(" /"))
            target = root + u'/'; // The editable display uses " / " at the archive boundary.
        if (target.startsWith(root + QStringLiteral(" / ")))
            target.replace(root.size(), 3, QStringLiteral("/"));
        if (target == root || target.startsWith(root + u'/'))
            return BrowseArchiveFolders(index, layer - 1, target.mid(root.size() + 1), target,
                                        menu);
    }

    QList<QtNavigationFolder> folders;
    if (target.isEmpty() && menu && source.IsRootFolder()) {
        nativePlaces_->Refresh();
        for (int row = 0; row < nativePlaces_->rowCount(); ++row) {
            const auto place = nativePlaces_->index(row, 0);
            const auto address = place.data(QtPlaceRoles::Path).toString();
            if (!address.isEmpty())
                folders.append({place.data().toString(), address});
        }
        return folders;
    }
    if (menu && QtNativePlaces::RootIdentity(source) == QStringLiteral("computer") &&
        target == QDir::fromNativeSeparators(ToQString(source.GetCurrentFolderPrefix()))) {
#ifdef Q_OS_WIN
        for (const auto &volume : QDir::drives()) {
            const auto address = QDir::toNativeSeparators(volume.absoluteFilePath());
            folders.append({address, address});
        }
#else
        for (const auto &volume : QtSystemVolumeMounts())
            folders.append({volume.path, volume.path});
#endif
        return folders;
    }
    if (QDir::isRelativePath(target)) {
        if (ui.state != MainWindow::State::Filesystem)
            return std::nullopt;
        target = QDir(ui.directory).absoluteFilePath(target);
    }
    const QFileInfo directory(target);
    if (!directory.isDir() || !directory.isReadable())
        return std::nullopt;
    const QDir folder(target);
    const auto filters = QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System;
    for (const auto &entry : folder.entryInfoList(filters, QDir::Name | QDir::IgnoreCase))
        if (entry.isDir() && window_.fileListSettings_.ShowsFilesystemEntry(entry))
            folders.append({entry.fileName(), QDir::toNativeSeparators(entry.absoluteFilePath())});
    return folders;
}

void QtWindowWorkspace::NavigateBreadcrumb(unsigned index, const QString &path) {
    CancelListFocus();
    window_.activatePanelUi(index);
    if (window_.projectedPanel_ != index)
        return;
    const auto &panel = window_.app_.GetFocusedPanel();
    const bool current = !window_.projectedUi().locationUnavailable && panel.GetFolder() &&
                         path == ToQString(panel.GetCurrentFolderPrefix());
    const auto &ui = window_.projectedUi();
    const QString target = QDir::cleanPath(path);
    bool immediateParent = !ui.locationUnavailable && ui.state == MainWindow::State::Filesystem &&
                           target != ui.directory &&
                           target == QFileInfo(ui.directory).absolutePath();
    QString branch;
    if (!ui.locationUnavailable && ui.state == MainWindow::State::Viewing) {
        if (!ui.archiveFolder.isEmpty()) {
            const auto &segments =
                ui.path->LocationSegments();
            for (size_t i = segments.size(); i > 1; --i) {
                if (segments[i - 1].kind == QtAddressSegmentKind::Archive)
                    break;
                const auto &ancestor = segments[i - 2];
                if (path != ToQString(ancestor.target))
                    continue;
                immediateParent = i == segments.size();
                if (!immediateParent)
                    branch = ToQString(segments[i - 1].label);
                break;
            }
        } else {
            const auto &archives = panel.GetParentFolders();
            immediateParent =
                archives.Size() == 1 &&
                target == QDir::cleanPath(ToQString(archives.Front().ParentFolderPath));
            if (archives.Size() > 1) {
                UString nestedRoot = ToUString(path);
                nestedRoot += archives.Back().RelPath;
                nestedRoot.Add_PathSepar();
                immediateParent = nestedRoot == panel.GetCurrentFolderPrefix();
            }
        }
    }
    if (!current && !immediateParent && !ui.locationUnavailable && branch.isEmpty() &&
        QDir::isAbsolutePath(target)) {
        QString origin;
        if (ui.state == MainWindow::State::Filesystem)
            origin = ui.directory;
        else if (ui.state == MainWindow::State::Viewing && !panel.GetParentFolders().IsEmpty())
            origin =
                QDir::fromNativeSeparators(ToQString(panel.GetParentFolders().Front().VirtualPath));
        const QString prefix = target.endsWith(u'/') ? target : target + u'/';
        if (origin.startsWith(prefix))
            branch = origin.mid(prefix.size()).section(u'/', 0, 0);
    }
    const HRESULT result = current           ? S_OK
                           : immediateParent ? Navigate([this] { return window_.goParentImpl(); })
                                             : window_.navigateTo(path, true);
    if (result == S_OK) {
        const bool reachedTarget =
            (ui.state == MainWindow::State::Filesystem && ui.directory == target) ||
            (ui.state == MainWindow::State::Viewing &&
             path == ToQString(panel.GetCurrentFolderPrefix()));
        if (!branch.isEmpty() && reachedTarget) {
            CSelectedState selection;
            selection.FocusedName = ToUString(branch);
            selection.FocusedName_Defined = true;
            window_.restoreListSelection(selection);
        }
        RequestListFocus(index);
    }
}

bool QtWindowWorkspace::CanOpenFolderInNewWindow(unsigned source, UInt32 item) const {
    const auto &ui = window_.panelUi_[source];
    const auto &panel = window_.app_.Panels[source];
    return Ready(true) && !ui.scanningDisk && !ui.scanningArchive && !ui.locationUnavailable &&
           panel.ShouldProcessNotifications() && (panel.IsFSFolder() || panel.IsArcFolder()) &&
           item < panel.GetLoadedItemCount() && panel.CanOpenItemAsFolder(item);
}

std::optional<QtWindowWorkspace::Visit>
QtWindowWorkspace::FolderTarget(unsigned source, std::optional<UInt32> item) {
    auto target = CaptureVisit(source);
    const auto &panel = window_.app_.Panels[source];
    if (item && panel.IsFSFolder()) {
        target.path += ToQString(panel.GetItemRelPath(*item));
    } else if (item) {
        auto &archive = target.archiveLocation;
        if (archive.physicalPath.isEmpty() || !QFileInfo::exists(archive.physicalPath)) {
            window_.showStatusMessage(tr("Location unavailable: %1").arg(target.path));
            return std::nullopt;
        }
        if (*item == UInt32(-1))
            target.path = archive.MoveToParent();
        else {
            UString path = ToUString(target.path);
            UString folder = ToUString(archive.folder);
            const auto relative =
                QDir::fromNativeSeparators(ToQString(panel.GetItemRelPath(*item)));
            for (const auto &component : relative.split(u'/', Qt::SkipEmptyParts)) {
                path += ToUString(component);
                path.Add_PathSepar();
                folder += ToUString(component);
                folder.Add_PathSepar();
                archive.directories.append({component, ToQString(path)});
            }
            target.path = ToQString(path);
            archive.folder = ToQString(folder);
        }
    }
    if (target.diskFolder && !QFileInfo(QDir::cleanPath(target.path)).isDir()) {
        window_.showStatusMessage(tr("Location unavailable: %1").arg(target.path));
        return std::nullopt;
    }
    return target;
}

HRESULT QtWindowWorkspace::OpenFolderInPeer(unsigned source, std::optional<UInt32> item) {
    const auto &ui = window_.panelUi_[source];
    const auto &operations = window_.app_.QtOperations();
    if (changing_ || operations.closed() || operations.blocking() ||
        window_.sourceArchiveProgress_ || QApplication::activeModalWidget() || ui.scanningDisk ||
        ui.scanningArchive || ui.locationUnavailable)
        return E_ABORT;
    const auto folder = FolderTarget(source, item);
    if (!folder)
        return S_FALSE;
    const auto &target = *folder;
    const unsigned peer = 1 - source;
    const auto interaction = InteractionRevision();
    const bool listFocused = window_.focusWidget() == ui.viewStack->currentWidget();
    HRESULT outcome = E_ABORT;
    window_.withPanelProjection(peer, [&] {
        auto &destination = window_.panelUi_[peer];
        auto *address = destination.path;
        const auto revision = address->UserEditRevision();
        const auto draft = destination.path->isModified()
                               ? std::optional(QtAddressDraft(*destination.path))
                               : std::nullopt;
        const auto failure = std::make_shared<QString>();
        outcome = Navigate(
            [&] {
                const HRESULT result =
                    OpenRecordedLocation(peer, target.path, target.nativePlaceIdentity,
                                         target.archiveLocation, failure.get());
                if (result == S_OK)
                    window_.restoreListSelection(CSelectedState());
                return result;
            },
            [this, source, peer, path = target.path, revision, draft, failure, interaction,
             listFocused](HRESULT result) {
                if (window_.app_.QtOperations().closed())
                    return;
                if (listFocused)
                    FocusListAfterLocationOpen(source, interaction);
                if (result != S_OK) {
                    auto &owner = window_.panelUi_[peer];
                    auto *address = owner.path;
                    const auto restored =
                        address->UserEditRevision() == revision ? draft : address->LastUserDraft();
                    if (restored) {
                        restored->Restore(*owner.path);
                        owner.path->setModified(true);
                    }
                }
                if (result != E_ABORT)
                    window_.statusStrip_->SetMessage(
                        &window_.app_.Panels[source],
                        result == S_OK        ? QString()
                        : !failure->isEmpty() ? *failure
                                              : tr("Location unavailable: %1").arg(path));
            });
    });
    return outcome;
}

HRESULT QtWindowWorkspace::OpenRecordedLocation(unsigned panel, const QString &path,
                                                const QString &nativeIdentity,
                                                const QtArchiveLocation &archive,
                                                QString *failure) {
    if (!archive.physicalPath.isEmpty()) {
        ProtectNavigation();
        const HRESULT result = OpenArchiveLocation(panel, archive, nullptr, true, failure);
        if (result == S_OK)
            window_.panelUi_[panel].locationUnavailable = false;
        return result;
    }
    QString target = window_.sourcePathFromDisplayPath(path);
    if (!nativeIdentity.isEmpty()) {
        nativePlaces_->Refresh();
        const auto place = nativePlaces_->FindIdentity(nativeIdentity);
        if (nativeIdentity == "locations")
            target.clear();
        else if (place.isValid())
            target = place.data(QtPlaceRoles::Path).toString();
        else
            return E_FAIL;
    }
    const HRESULT result = window_.navigateTo(target, true);
    if (result != S_OK)
        return result;
    if (!nativeIdentity.isEmpty())
        return QtNativePlaces::RootIdentity(window_.app_.Panels[panel]) == nativeIdentity ? S_OK
                                                                                          : S_FALSE;
    return LocationMatches(panel, target) ? S_OK : S_FALSE;
}

HRESULT QtWindowWorkspace::OpenPanelLocation(unsigned panel, QString *failure) {
    auto &locationState = panels_[panel].location;
    if (locationState.diskFolder && !QFileInfo(QDir::cleanPath(locationState.path)).isDir())
        return S_FALSE;
    const QString identity = locationState.nativePlaceIdentity;
    const bool recorded =
        !identity.isEmpty() || !locationState.archiveLocation.physicalPath.isEmpty();
    const HRESULT result = recorded ? OpenRecordedLocation(panel, locationState.path, identity,
                                                           locationState.archiveLocation, failure)
                                    : window_.navigateTo(locationState.path, true);
    if (!identity.isEmpty() && result == S_OK) {
        auto &source = window_.app_.Panels[panel];
        source.LoadFullPath();
        locationState.path = ToQString(source.GetCurrentFolderPrefix());
    }
    CompleteLocationOpen(panel, locationState.path, result);
    return locationState.unavailable && result == S_OK ? S_FALSE : result;
}

void QtWindowWorkspace::RestoreViewPosition(CPanel &source, QAbstractItemView &view,
                                            const Visit &visit) {
    const UInt64 revision = source.FolderBindingRevision();
    const auto interaction = interactionRevision_;
    auto restore = [this, owner = QPointer<CPanel>(&source),
                    target = QPointer<QAbstractItemView>(&view), position = visit.scroll,
                    cursorColumn = visit.cursorColumn, revision, interaction] {
        if (interactionRevision_ != interaction || !owner ||
            owner->FolderBindingRevision() != revision || !target || !target->isVisible())
            return;
        if (auto *table = qobject_cast<FileTable *>(target.data());
            table && cursorColumn && table->currentIndex().isValid()) {
            const auto [property, raw] = *cursorColumn;
            for (int column = 0; column < table->columnCount(); ++column)
                if (!table->isColumnHidden(column) && table->propertyId(column) == property &&
                    table->isRawProperty(column) == raw) {
                    table->selectionModel()->setCurrentIndex(
                        table->currentIndex().siblingAtColumn(column),
                        QItemSelectionModel::NoUpdate);
                    break;
                }
        }
        target->doItemsLayout();
        target->horizontalScrollBar()->setValue(position.x());
        target->verticalScrollBar()->setValue(position.y());
    };
    // Once the list is published, apply its viewport before another navigation
    // can capture this visit. A rollback can still have a reload in flight.
    if (view.isVisible() && view.isEnabled())
        restore();
    else
        WhenReady(std::move(restore));
}

bool QtWindowWorkspace::LocationMatches(unsigned panel, const QString &path) {
    auto &source = window_.app_.Panels[panel];
    source.LoadFullPath();
    const QString actual = ToQString(source.GetCurrentFolderPrefix());
    const auto normalized = [](const QString &value) {
        return value.isEmpty() ? QString() : QDir::cleanPath(QDir::fromNativeSeparators(value));
    };
    bool matched = normalized(actual) == normalized(path);
    if (!matched && QFileInfo(path).isDir())
        matched = QFileInfo(path).canonicalFilePath() == QFileInfo(actual).canonicalFilePath();
    return matched;
}

void QtWindowWorkspace::CompleteLocationOpen(unsigned panel, const QString &path, HRESULT result,
                                             const QString &failure) {
    auto &ui = window_.panelUi_[panel];
    auto &locationState = panels_[panel].location;
    locationState.unavailable = result != S_OK || !LocationMatches(panel, path);
    ui.locationUnavailable = locationState.unavailable;
    if (!locationState.unavailable)
        return;
    locationState.path = path;
    ui.filesystemScanner->cancelAndWait();
    window_.cancelListPublication();
    window_.setState(ui.state);
    ui.table->clearRows();
    window_.showPanelStatus(panel, {});
    ui.path->setText(path);
    ui.navigation->SetLocation(path);
    const QString message = result == E_ABORT   ? tr("Opening canceled: %1").arg(path)
                            : failure.isEmpty() ? tr("Location unavailable: %1").arg(path)
                                                : failure;
    ui.navigationError->setText(message);
    ui.navigationNotice->show();
    window_.showStatusMessage(message);
}

void QtWindowWorkspace::RetryLocation(unsigned panel, bool parent) {
    auto &locationState = panels_[panel].location;
    const bool archiveRetry =
        !parent && locationState.archiveRevision != locationState.archiveApplied;
    if (window_.app_.QtOperations().closed() || (!archiveRetry && !Ready()))
        return;
    window_.activatePanelUi(panel);
    if (parent && locationState.archiveRevision != locationState.archiveApplied) {
        window_.goParent();
        return;
    }
    if (archiveRetry) {
        RefreshPublishedArchive(panel, true);
        return;
    }
    if (parent) {
        if (!locationState.nativePlaceIdentity.isEmpty()) {
            locationState.path.clear();
            locationState.nativePlaceIdentity = QStringLiteral("locations");
        } else {
            locationState.path = locationState.archiveLocation.physicalPath.isEmpty()
                                     ? QFileInfo(QDir::cleanPath(locationState.path)).absolutePath()
                                     : locationState.archiveLocation.MoveToParent();
        }
        locationState.archiveApplied = locationState.archiveRevision;
    }
    const QString requested = locationState.path;
    const auto interaction = interactionRevision_;
    window_.withPanelProjection(panel, [this, panel, &requested, interaction] {
        QString failure;
        const HRESULT result = Navigate(
            [this, panel, &failure]() -> HRESULT {
                ProtectNavigation();
                const QScopedValueRollback<bool> changing(changing_, true);
                return OpenPanelLocation(panel, &failure);
            },
            [this, panel, interaction](HRESULT result) {
                if (result == S_OK) {
                    window_.statusStrip_->SetMessage(&window_.app_.Panels[panel], {});
                    FocusListAfterLocationOpen(panel, interaction);
                }
            });
        if (result != S_OK)
            CompleteLocationOpen(panel, requested, result, failure);
    });
    window_.refreshActions();
}
