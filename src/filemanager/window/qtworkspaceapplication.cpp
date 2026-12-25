#include "filemanager/window/qtworkspaceapplication.h"

#include "filemanager/panels/qtpaneladdressedit.h"
#include "filemanager/qtfilemanagerstartup.h"
#include "filemanager/rename/qtrenamecontroller.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtwindowworkspace.h"
#include "settings/RegistryUtils.h"
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#ifdef Q_OS_MACOS
#include "filemanager/window/qtmacwindowtabs.h"
#include <QWindow>
#endif

namespace {
void PrepareWorkspaceLayout(QtFileManagerStartup &startup, const QJsonObject &state) {
    startup.InitialPanelLoad = QtFileManagerStartup::PanelLoad::DeferAll;
    startup.WorkspacePanelCount = qBound(1, state.value("count").toInt(1), 2);
    startup.WorkspaceFocusedPanel = qBound(0, state.value("focused").toInt(), 1);
}

QJsonObject ConfiguredStartPanel() {
    QtNewWindowSettings settings;
    settings.Load(FmSettingsPath());
    using Location = QtNewWindowSettings::Location;
    if (settings.location == Location::Current)
        return {};
    if (settings.location == Location::Computer)
        return {{"nativePlace", "computer"}};

    QString path = QDir::homePath();
    const QString custom = QDir::fromNativeSeparators(settings.path);
    if (settings.location == Location::Custom && !custom.contains(QChar::Null) &&
        QDir::isAbsolutePath(custom) && QFileInfo(custom).isDir())
        path = custom;
    return {{"path", path}, {"diskFolder", true}};
}
} // namespace

void QtWorkspaceApplication::PublishArchiveChange(MainWindow *standalone, const QString &archive,
                                                  const CPanel *updated) {
    if (auto *application = Find())
        application->ArchivePublished(archive, updated);
    else if (standalone)
        standalone->ArchivePublished(archive, updated);
}

void QtWorkspaceApplication::ArchivePublished(const QString &archive, const CPanel *updated) {
    for (const auto &window : windows_)
        if (window && !window->app_.QtOperations().closed())
            window->ArchivePublished(archive, updated);
}

void QtWorkspaceApplication::FilesystemPublished(const QStringList &directories,
                                                 const MainWindow *exclude) {
    for (const auto &window : windows_)
        if (window && window != exclude && !window->app_.QtOperations().closed() &&
            window->guiOutputRefresh_)
            window->guiOutputRefresh_->Enqueue(directories, {});
}

void QtWorkspaceApplication::FileListSettingsChanged(const MainWindow &source) {
    for (const auto &window : windows_) {
        if (window && window != &source && !window->app_.QtOperations().closed())
            window->workspace_->WhenReady(
                [window] {
                    if (window)
                        window->applyFileListSettings();
                },
                {}, false, [window] { return window && !window->renameController_->Pending(); });
    }
}

QtWorkspaceApplication::QtWorkspaceApplication(QApplication &application) : QObject(&application) {
    setObjectName(QStringLiteral("pocketzipWorkspaceApplication"));
    connect(&application, &QCoreApplication::aboutToQuit, this, [this] { Save(); });
#ifdef Q_OS_MACOS
    nativeTabsEnabled_ = application.platformName() == QStringLiteral("cocoa");
#endif
    InitializeTaskResults();
}

QtWorkspaceApplication *QtWorkspaceApplication::Find() {
    return dynamic_cast<QtWorkspaceApplication *>(
        qApp->findChild<QObject *>(QStringLiteral("pocketzipWorkspaceApplication")));
}

void QtWorkspaceApplication::Register(MainWindow &window) {
    for (const auto &existing : windows_)
        if (existing == &window)
            return;
    windows_.push_back(&window);
#ifdef Q_OS_MACOS
    if (nativeTabsEnabled_) {
        QtConfigureMacWindowTabs(window, *window.findChild<QAction *>("newTabAction"));
        window.workspace_->Refresh();
    }
#endif
    // A newly requested file context resumes ordinary session persistence.
    quitting_ = false;
}

QJsonArray QtWorkspaceApplication::ReadSession() const {
    const QSettings settings(MainWindow::toolbarSettingsPath(), QSettings::IniFormat);
    return QJsonDocument::fromJson(settings.value("workspace/session").toByteArray()).array();
}

void QtWorkspaceApplication::Save() {
    if (restoring_ || quitting_)
        return;
    QJsonArray session;
    for (const auto &window : windows_)
        if (window && !window->app_.QtOperations().closed())
            session.append(window->workspace_->Save());
    // Last-window close has already saved its context before native teardown.
    if (session.isEmpty())
        return;
    QSettings settings(MainWindow::toolbarSettingsPath(), QSettings::IniFormat);
    settings.setValue("workspace/session", QJsonDocument(session).toJson(QJsonDocument::Compact));
}

void QtWorkspaceApplication::Closing(MainWindow &window) {
    if (restoring_ || quitting_)
        return;
    QJsonArray session;
    for (const auto &other : windows_)
        if (other && other != &window && !other->app_.QtOperations().closed())
            session.append(other->workspace_->Save());
    QSettings settings(MainWindow::toolbarSettingsPath(), QSettings::IniFormat);
    settings.setValue("workspace/session", QJsonDocument(session).toJson(QJsonDocument::Compact));
}

void QtWorkspaceApplication::ApplyWhenReady(MainWindow &window, const QJsonObject &state,
                                            const std::array<QtArchiveLocation, 2> &archives,
                                            bool showWhenReady) {
    ++pendingRestores_;
    restoring_ = true;
    const auto completed = std::make_shared<bool>(false);
    const QPointer<QtWorkspaceApplication> owner(this);
    const auto finish = [owner, completed] {
        if (owner && !std::exchange(*completed, true))
            owner->restoring_ = --owner->pendingRestores_ != 0;
    };
    connect(&window, &QObject::destroyed, this, finish);
    auto *timer = new QTimer(&window);
    timer->setInterval(25);
    connect(timer, &QTimer::timeout, &window,
            [&window, state, timer, finish, archives, showWhenReady] {
                if (window.app_.QtOperations().closed()) {
                    finish();
                    timer->deleteLater();
                    return;
                }
                if (window.app_.QtOperations().active() ||
                    window.app_.QtOperations().callActive() || window.backend_->busy())
                    return;
                timer->stop();
                timer->deleteLater();
                window.workspace_->Restore(state, finish, finish, archives, showWhenReady);
            });
    timer->start();
}

void QtWorkspaceApplication::NewWindowFrom(MainWindow &source, bool asTab,
                                           std::optional<quint32> folder) {
    const auto &ui = source.projectedUi();
    if (!source.workspace_->Ready(folder.has_value()) && !ui.scanningList())
        return;
    const unsigned focused = source.app_.GetFocusedPanelIndex();
    std::optional<QtWindowWorkspace::Visit> target;
    if (folder) {
        if (!source.workspace_->CanOpenFolderInNewWindow(focused, *folder))
            return;
        target = source.workspace_->FolderTarget(focused, folder);
        if (!target)
            return;
    }
    auto state = source.workspace_->Save();
    state.remove("geometry");
    auto panels = state.value("panels").toArray();
    std::array<QtArchiveLocation, 2> archives;
    for (unsigned index = 0; index < archives.size(); ++index) {
        if (!source.app_.IsPanelVisible(index))
            continue;
        const auto &panelUi = source.panelUi_[index];
        const auto &location = source.workspace_->panels_[index].location;
        auto panel = panels.at(index).toObject();
        if (target && index == focused) {
            archives[index] = target->archiveLocation;
            panel["path"] = target->path;
            panel["diskFolder"] = target->diskFolder;
            panel.remove("nativePlace");
        } else if (panelUi.scanningFilesystem()) {
            panel["path"] = panelUi.directory;
        } else if (panelUi.scanningArchive()) {
            const auto &sourcePanel = source.app_.Panels[index];
            auto *address = panelUi.path;
            archives[index] = QtArchiveLocation::Capture(sourcePanel, address->LocationSegments());
            if (!archives[index].physicalPath.isEmpty())
                panel["path"] = ToQString(sourcePanel.GetCurrentFolderPrefix());
        } else if (!location.archiveLocation.physicalPath.isEmpty()) {
            archives[index] = location.archiveLocation;
            panel["path"] = location.path;
        }
        panels.replace(index, panel);
    }
    state["panels"] = panels;
    OpenWindow(state, std::move(archives), asTab ? &source : nullptr, target && !asTab);
}

void QtWorkspaceApplication::OpenWindow(const QJsonObject &state,
                                        std::array<QtArchiveLocation, 2> archives,
                                        [[maybe_unused]] MainWindow *tabSource,
                                        [[maybe_unused]] bool separateWindow) {
    QtFileManagerStartup startup;
    PrepareWorkspaceLayout(startup, state);
    std::unique_ptr<ArchiveBackend> backend;
    for (const auto &existing : windows_)
        if (existing && !existing->app_.QtOperations().closed()) {
            backend.reset(existing->backend_->createIndependentBackend());
            break;
        }
    if (!backend)
        backend = std::make_unique<ArchiveBackend>();
    auto *window = new MainWindow(backend.get(), {}, nullptr, &startup);
    backend->setParent(window);
    backend.release();
    window->setAttribute(Qt::WA_DeleteOnClose);
#ifdef Q_OS_MACOS
    if (nativeTabsEnabled_ && separateWindow)
        QtKeepMacWindowSeparateOnShow(*window);
    if (nativeTabsEnabled_ && tabSource) {
        connect(window->windowHandle(), &QWindow::visibleChanged, window,
                [window, source = QPointer<MainWindow>(tabSource)](bool visible) {
                    if (visible && source && !source->app_.QtOperations().closed() &&
                        !window->app_.QtOperations().closed())
                        QtAddMacWindowTab(*source, *window);
                },
                Qt::ConnectionType(Qt::QueuedConnection | Qt::SingleShotConnection));
    }
#endif
    if (window->backend_->codecCatalog() || window->backend_->codecDiscoveryDeferred())
        ApplyWhenReady(*window, state, archives, true);
    else {
        connect(
            window->backend_, &ArchiveBackend::codecCatalogReady, window,
            [this, window, state, archives](bool, const QString &) {
                ApplyWhenReady(*window, state, archives, true);
            },
            Qt::SingleShotConnection);
        window->backend_->discoverCodecCatalog();
    }
}

void QtWorkspaceApplication::RestoreInitialGeometry(MainWindow &first) {
    const auto session = ReadSession();
    if (!session.isEmpty())
        first.workspace_->RestoreSavedGeometry(session.first().toObject());
}

void QtWorkspaceApplication::PrepareStartup(QtFileManagerStartup &startup) const {
    const auto session = ReadSession();
    if (!session.isEmpty())
        PrepareWorkspaceLayout(startup, session.first().toObject());
    else if (!ConfiguredStartPanel().isEmpty())
        startup.InitialPanelLoad = QtFileManagerStartup::PanelLoad::DeferFocused;
}

bool QtWorkspaceApplication::StartWithoutPath(MainWindow &first, bool showWhenReady) {
    return Restore(first, ConfiguredStartPanel(), showWhenReady);
}

void QtWorkspaceApplication::Restore(MainWindow &first) { Restore(first, {}); }

bool QtWorkspaceApplication::Restore(MainWindow &first, const QJsonObject &startPanel,
                                     bool showWhenReady) {
    const auto session = ReadSession();
    if (session.isEmpty() && startPanel.isEmpty())
        return false;

    auto state = session.isEmpty() ? first.workspace_->Save() : session.first().toObject();
    if (!startPanel.isEmpty()) {
        // Keep the saved layout and the other panel's location on a bare launch.
        const int focused = qBound(0, state.value("focused").toInt(), 1);
        auto panels = state.value("panels").toArray();
        while (panels.size() <= focused)
            panels.append(QJsonObject{});
        panels.replace(focused, startPanel);
        state["panels"] = panels;
    }
    ApplyWhenReady(first, state, {}, showWhenReady);
    for (int i = 1; i < session.size(); ++i) {
        OpenWindow(session[i].toObject(), {});
    }
    return true;
}
