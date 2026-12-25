#pragma once
#include "filemanager/window/qtsavedlocation.h"
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QStringList>
#include <QUuid>
#include <array>
#include <functional>
#include <optional>
#include <vector>

class MainWindow;
class CPanel;
class QApplication;
class QtTaskResultDialog;
class QWidget;
struct QtFileManagerStartup;

// One application owner writes the complete window session, so closing one
// window cannot overwrite its neighbours' tabs with legacy panel preferences.
class QtWorkspaceApplication final : public QObject {
  public:
    explicit QtWorkspaceApplication(QApplication &application);
    ~QtWorkspaceApplication() override;
    static QtWorkspaceApplication *Find();
    void Register(MainWindow &window);
    void Closing(MainWindow &window);
    void RestoreInitialGeometry(MainWindow &first);
    void PrepareStartup(QtFileManagerStartup &startup) const;
    void Restore(MainWindow &first);
    bool StartWithoutPath(MainWindow &first, bool showWhenReady = false);
    void NewWindowFrom(MainWindow &source, bool asTab = false, std::optional<quint32> folder = {});
#ifdef Q_OS_MACOS
    bool NativeTabsEnabled() const { return nativeTabsEnabled_; }
#endif
    void Save();
    static void PublishArchiveChange(MainWindow *standalone, const QString &archive,
                                     const CPanel *updated);
    void ArchivePublished(const QString &archive, const CPanel *updated = nullptr);
    void FilesystemPublished(const QStringList &directories, const MainWindow *exclude = nullptr);
    void FileListSettingsChanged(const MainWindow &source);
    void Quit();

  private:
    bool Restore(MainWindow &first, const QJsonObject &startPanel, bool showWhenReady = false);
    void OpenWindow(const QJsonObject &state, std::array<QtArchiveLocation, 2> archives = {},
                    MainWindow *tabSource = nullptr, bool separateWindow = false);
#ifdef Q_OS_MACOS
    bool nativeTabsEnabled_ = false;
#endif
    void ApplyWhenReady(MainWindow &window, const QJsonObject &state,
                        const std::array<QtArchiveLocation, 2> &archives, bool showWhenReady);
    std::vector<QPointer<MainWindow>> windows_;
    QJsonArray ReadSession() const;
    bool restoring_ = false;
    bool quitting_ = false;
    unsigned pendingRestores_ = 0;
    void InitializeTaskResults();
    void ShowTaskReview(const QUuid &id, bool activate);
    bool eventFilter(QObject *object, QEvent *event) override;
    void PresentTaskReviews();
    QPointer<QWidget> reviewModal_;
    QHash<QUuid, QPointer<QtTaskResultDialog>> taskResults_;
};
