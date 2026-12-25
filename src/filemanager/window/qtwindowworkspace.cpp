#include "filemanager/window/qtwindowworkspace.h"
#include "filemanager/panels/qtpaneladdressedit.h"
#include "filemanager/qtfilemanagerdrag.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtapppresentation.h"
#include "filemanager/window/qtfavoritestore.h"
#include "filemanager/window/qtnativeplaces.h"
#include "filemanager/window/qtnavigationbar.h"
#ifdef Q_OS_MACOS
#include "filemanager/window/qtmacwindowtabs.h"
#include "filemanager/window/qtworkspaceapplication.h"
#endif
#include <QScrollBar>

QtWindowWorkspace::QtWindowWorkspace(MainWindow &window) : QObject(&window), window_(window) {
    qApp->installEventFilter(this);
    for (auto *object : qApp->children()) {
        if (auto *places = dynamic_cast<QtNativePlaces *>(object))
            nativePlaces_ = places;
        if (auto *store = dynamic_cast<QtFavoriteStore *>(object);
            store && store->property("settingsPath").toString() == window.toolbarSettingsPath())
            favorites_ = store;
    }
    if (!nativePlaces_)
        nativePlaces_ = new QtNativePlaces(qApp);
    if (!favorites_) {
        favorites_ = new QtFavoriteStore(window.toolbarSettingsPath(), qApp);
        favorites_->setProperty("settingsPath", window.toolbarSettingsPath());
    }
}

bool QtWindowWorkspace::Ready(bool allowSourceCall) const {
    return !changing_ && !window_.app_.QtOperations().closed() &&
           !window_.app_.QtOperations().active() &&
           (allowSourceCall || !window_.app_.QtOperations().callActive()) &&
           !window_.sourceArchiveProgress_ && !QApplication::activeModalWidget() &&
           !window_.backend_->busy() && (!window_.drag_ || !window_.drag_->Active()) &&
           (!window_.appPresentation_ || !window_.appPresentation_->IsCopyPending());
}

void QtWindowWorkspace::AttachPanel(unsigned panel, QVBoxLayout &layout) {
    CreateActions(panel, layout);
}

void QtWindowWorkspace::Capture(unsigned panel, bool retainView) {
    if (!window_.panelUi_[panel].table)
        return;
    auto &locationState = panels_[panel].location;
    auto &source = window_.app_.Panels[panel];
    if (source.ShouldProcessNotifications() &&
        locationState.archiveRevision != locationState.archiveApplied &&
        !source.ArchiveContextOutdated() &&
        (!source.IsArcFolder() || source.GetParentFolders().IsEmpty() ||
         ToQString(source.GetParentFolders().Front().VirtualPath) !=
             locationState.archiveLocation.physicalPath))
        locationState.archiveApplied = locationState.archiveRevision;
    if (!window_.panelUi_[panel].locationUnavailable && source.ShouldProcessNotifications()) {
        locationState.unavailable = false;
        locationState.diskFolder = source.IsFSFolder();
        source.LoadFullPath();
        locationState.path = ToQString(source.GetCurrentFolderPrefix());
        locationState.nativePlaceIdentity = QtNativePlaces::RootIdentity(source);
        if (source.IsArcFolder())
            locationState.archiveLocation = QtArchiveLocation::Capture(
                source, window_.panelUi_[panel].path
                            ->LocationSegments());
        else
            locationState.archiveLocation = {};
        if (retainView)
            source.SaveSelectedState(locationState.selection);
        locationState.viewMode = int(source.GetListViewMode());
        locationState.sort = source.GetSortID();
        locationState.ascending = source._ascending;
        if (retainView)
            if (auto *view = qobject_cast<QAbstractItemView *>(
                    window_.panelUi_[panel].viewStack->currentWidget()))
                locationState.scroll = {view->horizontalScrollBar()->value(),
                                        view->verticalScrollBar()->value()};
    }
}

void QtWindowWorkspace::Refresh() {
    if (changing_)
        return;
    nativePlaces_->Refresh();
    for (unsigned panel = 0; panel < 2; ++panel) {
        if (!window_.panelUi_[panel].viewStack)
            continue;
        Capture(panel, false);
        auto &locationState = panels_[panel].location;
        auto &ui = window_.panelUi_[panel];
        if (locationState.unavailable)
            ui.navigation->SetLocation(locationState.path);
        else if (window_.app_.Panels[panel].ShouldProcessNotifications()) {
            auto *address = ui.path;
            ui.navigation->SetLocation(locationState.path, address->LocationSegments());
        }
    }
    window_.app_.RefreshTitle();
#ifdef Q_OS_MACOS
    if (auto *application = QtWorkspaceApplication::Find();
        application && application->NativeTabsEnabled()) {
        const unsigned panel = window_.statusPanel_;
        auto *address = window_.panelUi_[panel].path;
        if (address && window_.app_.Panels[panel].ShouldProcessNotifications()) {
            const auto &segments = address->LocationSegments();
            const QString title = segments.empty() ? QStringLiteral("PocketZip")
                                  : segments.back().label.IsEmpty()
                                      ? ToQString(segments.back().target)
                                      : ToQString(segments.back().label);
            QtSetMacWindowTabTitle(window_, title);
        }
    }
#endif
    RefreshChrome();
}

void QtWindowWorkspace::EditLocation() { window_.projectedUi().navigation->Edit(); }
