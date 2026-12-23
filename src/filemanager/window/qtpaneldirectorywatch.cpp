#include "filemanager/window/qtpaneldirectorywatch.h"
#include "platform/temp/qtownedtempidentity.h"
#include <QHash>
#include <atomic>
#include <efsw/efsw.hpp>
#include <utility>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#endif

struct QtPanelDirectoryWatch::State final : efsw::FileWatchListener {
    struct Registry {
        Registry() { watcher.watch(); }

        efsw::FileWatcher watcher;
        QHash<QString, std::weak_ptr<QtPanelDirectoryWatch>> directories;
    };

    State(std::shared_ptr<Registry> registry, const QString &path, const QString &identity)
        : registry(std::move(registry)), path(path), identity(identity) {}

    ~State() override { Stop(); }

    void Stop() {
        if (id > 0) {
            registry->watcher.removeWatch(id);
            registry->directories.remove(path);
            id = 0;
        }
    }

    void handleFileAction(efsw::WatchID, const std::string &, const std::string &,
                          efsw::Action, const std::string &) override {
        ++revision;
    }

    void handleMissedFileActions(efsw::WatchID, const std::string &) override { ++revision; }

    const std::shared_ptr<Registry> registry;
    const QString path;
    const QString identity;
    efsw::WatchID id = 0;
    std::atomic<quint64> revision{0};
};

QtPanelDirectoryWatch::QtPanelDirectoryWatch(std::unique_ptr<State> state)
    : state_(std::move(state)) {}

QtPanelDirectoryWatch::~QtPanelDirectoryWatch() = default;

std::shared_ptr<QtPanelDirectoryWatch> QtPanelDirectoryWatch::Open(const QString &path) {
    const QString identity = QtOwnedTempLegacyIdentity(path);
    if (identity.isEmpty())
        return {};

    // The file manager's UI thread owns registrations. Callbacks on the library
    // thread only publish a revision, which each panel consumes independently.
    static std::weak_ptr<State::Registry> sharedRegistry;
    auto registry = sharedRegistry.lock();
    if (!registry) {
        registry = std::make_shared<State::Registry>();
        sharedRegistry = registry;
    }
    if (auto existing = registry->directories.value(path).lock()) {
        if (existing->state_->identity == identity)
            return existing;
        existing->state_->Stop();
    }

    auto state = std::make_unique<State>(registry, path, identity);
    std::vector<efsw::WatcherOption> options;
#ifdef Q_OS_WIN
    options.emplace_back(efsw::Option::WinNotifyFilter,
                         FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME |
                             FILE_NOTIFY_CHANGE_ATTRIBUTES | FILE_NOTIFY_CHANGE_SIZE |
                             FILE_NOTIFY_CHANGE_LAST_WRITE);
#endif
    state->id = registry->watcher.addWatch(path.toStdString(), state.get(), false, options);
    if (state->id <= 0)
        return {};

    auto watch = std::shared_ptr<QtPanelDirectoryWatch>(new QtPanelDirectoryWatch(std::move(state)));
    registry->directories.insert(path, watch);
    return watch;
}

bool QtPanelDirectoryWatch::TracksDirectory() const {
    return state_->id > 0 && QtOwnedTempLegacyIdentity(state_->path) == state_->identity;
}

quint64 QtPanelDirectoryWatch::Revision() const { return state_->revision.load(); }
