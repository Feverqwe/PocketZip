#pragma once
#include "archive/password/archivepassword.h"
#include <optional>
struct QtOperationResult;
class QtWindowStatusBar;

#include "archive/agent/Agent.h"
#include "archive/backend/archivebackend.h"
#include "devices/deviceselectiondialog.h"
#include "dialogs/compress/createarchivedialog.h"
#include "filemanager/App.h"
#include "filemanager/external/qtexternalapplications.h"
#include "filemanager/providers/qtfolderprojection.h"
#include "filemanager/qtfilemanagersplitter.h"
#include "filemanager/views/filetable.h"
#include "filemanager/window/qtguioutputrefresh.h"
#include "filemanager/panels/qtpaneladdressedit.h"
#include "fileops/scanner/filesystemscanner.h"
#include "fileops/transfer/filetransferoperation.h"
#include "settings/dialog_alias.h"
#include "ui/progress/qtprogresstransport.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QDeadlineTimer>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFile>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QListView>
#include <QListWidget>
#include <QMainWindow>
#include <QMap>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMimeData>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStringView>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>
#include <QWidget>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

class QtNavigationBar;
class QtPanelDirectoryWatch;
class QtWindowWorkspace;
class QtLocalFileTask;
class QtFileClipboard;
class CProgressDialog;
class IQtTrashService;
struct QtFileManagerStartup;

class MainWindow : public QMainWindow {
  public:
    void ArchivePublished(const QString &archive, const CPanel *updated = nullptr);
    explicit MainWindow(ArchiveBackend *backend = nullptr,
                        std::function<bool(const QUrl &)> fileOpener = {},
                        IQtTrashService *trashService = nullptr,
                        const QtFileManagerStartup *startup = nullptr,
                        DeviceSelectionServices deviceServices = DeviceSelectionServices::system(),
                        QtKnownAssociationOpener knownFileOpener = {});

    void openArchive(const QString &path);
    void openPath(const QString &path);

    void extractTo(const QString &destination, bool onlySelected = false,
                   const QString &password = {}, const ExtractionOptions &options = {});

    void testArchive();

  private:
    struct WindowProgress {
        QPointer<CProgressDialog> dialog;
        std::unique_ptr<IQtProgressTransport> transport;
        ArchivePassword passwordBeforeOperation;
        QString filesystemOutput;
    };
    DeviceSelectionServices deviceServices_;
    QtWindowStatusBar *statusStrip_ = nullptr;
    friend class QtAppPresentation;
    friend class QtFileManagerWindowServices;
    friend class QtFileManagerCommands;
    friend class QtFileManagerDrag;
    friend class QtFileManagerShellMenu;
    friend class QtProgramFileMenu;
    friend class QtPanelContextMenu;
    friend class QtFileManagerInitServices;
    friend class QtRenameController;
    friend class QtWindowWorkspace;
    friend class QtWorkspaceApplication;
    friend class QtFileClipboard;
    void initializeFileManagerWindow(const QtFileManagerStartup *startup);
    void createFileManagerWindow(const QtFileManagerStartup *startup, bool panelsDefined,
                                 UInt32 splitterPos);
    HRESULT openArchiveAs(const QString &path, const QString &type,
                          const QString &zstdDictionary = {});
    HRESULT openArchiveAsImpl(const QFileInfo &file, const QString &type,
                              const QString &zstdDictionary);
    QString currentZstdArchivePath() const;
    void chooseCurrentZstdDictionary();
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;
    void reloadLangItems();
    void quiesceOperations();
    QWidget *applicationQuitBlocker() const;
    bool canHandleExternalUpdate() const;
    bool runExternalArchiveUpdate(CPanel &panel, const QtArchiveUpdateBody &body);
    QMenu *createMenus();
    void createFileActions(QMenu *menu);
    void createFileExtras(QMenu *menu);
    void createViewModes(QMenu *viewMenu);
    void createViewOptions(QMenu *viewMenu);
    void populateSourceMenus();
    void createFilePanel(QMenu *editMenu, unsigned index);
    void activatePanelUi(unsigned index);
    void withPanelProjection(unsigned index, const std::function<void()> &body);
    unsigned scanningPanelMask() const;
    unsigned panelIndexFor(QObject *object) const;
    void togglePanels();
    bool transferToArchivePanel(const QString &destination,
                                const CRecordVector<UInt32> &indices);
    bool transferBetweenArchivePanels(const QString &destination,
                                      const CRecordVector<UInt32> &indices);
    void refreshArchiveTransferDestination(unsigned index, const CSelectedState &selection);
    void transferFromArchive(const QString &destination, const CRecordVector<UInt32> &indices);
    void createFileTable(QWidget *central);
    void configureColumns();
    void updateIconColumn();
    void saveColumns();
    void redrawSourceProperties();
    void createPanelActions(QMenu *editMenu);
    void createIconList(QWidget *central);
    void connectFileView(QAbstractItemView &view);
    void connectFilesystemScanner();
    void connectFilesystemScanner(unsigned index);
    void filesystemScanFolderReady(unsigned index, IFolderFolder *folder);
    void filesystemScanBatchReady(unsigned index, quint32 firstSourceIndex, quint32 count);
    void filesystemScanCompleted(unsigned index);
    void filesystemScanFailed(unsigned index, qint32 result);
    void cancelListPublication();
    void failFilesystemListing(HRESULT result);
    void connectBackend();
    void backendFinished(bool ok, const QString &message, HRESULT result,
                         bool messageDisplayed = false,
                         std::optional<QtArchiveExtractStatus> extraction = std::nullopt,
                         const QString &filesystemOutput = {});
    void extractOpenArchive(const QString &destination, const QString &password,
                            const ExtractionOptions &options, const CRecordVector<UInt32> &selected,
                            bool panelTransfer = false);
    bool extractWithSource(const QString &destination, const QString &password,
                           const ExtractionOptions &options, const CRecordVector<UInt32> &selected,
                           const QStringList &names, bool panelTransfer);
    void extractWithBackend(const QString &destination, const QStringList &names,
                            const QString &password, const ExtractionOptions &options);
    void beginBackendArchiveOperation(const QString &label, const QString &destination = {});
    void closeProgressDialog(bool finished = false);

    enum class State { Filesystem, Namespace, Loading, Viewing, Operating };
    void setViewMode(int mode);

  public:
    ~MainWindow() override;

  private:
    void showItemContextMenu(unsigned owner, QAbstractItemView *view, const QPoint &pos);
    void applySortMode(bool enableSorting = false);
    void sortIndicatorChanged(unsigned panel, int column, Qt::SortOrder order,
                              bool headerClick = false);
    static QString toolbarSettingsPath();
    QString sourcePathFromDisplayPath(QString path) const;
    void showSettings();
    void applyFileListSettings();
    void fileListSettingsChanged();
    enum class PanelInputTarget { Other, Address, List, ListViewport };
    PanelInputTarget panelInputTarget(QObject *object, unsigned panel) const;
    bool eventFilter(QObject *watched, QEvent *event) override;
    bool handlePanelKey(PanelInputTarget target, QKeyEvent *key);
    bool handlePanelListKey(QKeyEvent *key);
    bool overridePanelKey(const QKeyEvent &key) const;
    void configureShortcuts();
    void showCommandBrowser(bool shortcutsOnly);
    QAction *panelShortcut(const QKeyEvent &key) const;
    bool isPanelEditorFocused() const;
    QList<QAction *> panelShortcutActions_;
    HRESULT showDirectory(const QString &path, bool sourceAlreadyBound = false,
                          bool updateAddress = true, bool refreshing = false);
    HRESULT renderRootFolder(bool updateAddress = true);
    HRESULT appendFilesystemEntry(const QString &baseDirectory, quint32 sourceIndex);
    void completeListSelection();
    void refreshCurrent(const CSelectedState *preserved = nullptr);
    HRESULT reloadPanelPresentation(unsigned index, const CSelectedState &selection);
    HRESULT reloadProjectedPanel(const CSelectedState &selection);
    HRESULT startFilesystemListing(bool sourceAlreadyBound, bool updateAddress, bool refreshing);
    HRESULT finishSynchronousFilesystemListing(HRESULT result);
    HRESULT startFilesystemScan(IFolderFolder *folder, bool refreshing);
    struct ListViewport {
        ListViewport(QAbstractItemView *source, const QString &folder, const QStringList &visible,
                     const QPoint &position, int offset)
            : view(source), directory(folder), visiblePaths(visible), scrollPosition(position),
              topOffset(offset) {}
        QPointer<QAbstractItemView> view;
        QString directory;
        QStringList visiblePaths;
        QPoint scrollPosition;
        int topOffset;
        int cursorColumn = -1;
        PROPID cursorProperty = kpidNoProperty;
        bool cursorRawProperty = false;
        bool keepVertical = true;
    };
    ListViewport captureListViewport();
    void restoreListViewport(const ListViewport &viewport);
    HRESULT refreshFilesystem(const CSelectedState &selection, bool sourceAlreadyBound,
                              std::optional<ListViewport> viewport = std::nullopt);
    void restoreListSelection(const CSelectedState &selection);
    struct FilesystemSignature;
    void resetFolderAutoRefresh();
    void pollAutoRefresh();
    void checkPanelForFilesystemChanges(unsigned index);
    void completeListViewport();
    static FilesystemSignature filesystemSignature(const QString &path);
    void SelectAll(bool select);
    HRESULT navigateTo(const QString &path, bool sourceAddress = false);
    HRESULT navigateToImpl(const QString &path, bool sourceAddress);
    QString resolveFilesystemAddress(const QString &path) const;
    void activateRow(int row, Qt::KeyboardModifiers modifiers);
    void activateItems(Qt::KeyboardModifiers modifiers);
    void goBack();
    void goParent();
    HRESULT goParentImpl();
    void goComputer();
    QString archiveDisplayPath() const;
    HRESULT renderBoundFolder(bool updateAddress = true);
    HRESULT tryOpenPhysicalArchive(const QFileInfo &file, const QString &type,
                                   const QString &zstdDictionary, QString &message);
    HRESULT renderArchiveFolder(bool updateAddress = true);
    HRESULT appendArchiveEntry(CAgentFolder &folder, unsigned index);
    void setState(State state);
    void refreshActions();
    void refreshSelectionActions();
    void refreshPanelStatus();
    void showPanelStatus(unsigned panel, const CPanelStatus &status);
    void showStatusMessage(const QString &message, int timeout = 5000);
    void clearStatusMessage();
    QString recordFilesystemReadError();
    void clearFilesystemReadError();
    void showSelectedProperties();
    void calculateHash(const QString &method);
    CProgressDialog *progressDialog() const;
    void extractArchives();
    void runArchiveBatchCommand(bool test);
    bool ensureArchiveCodecs();
    HRESULT launchGuiArchiveTest(const UStringVector &paths, bool hashMode);
    bool canLaunchGuiFilesystemOperation();
    HRESULT launchGuiHash(const UStringVector &paths, const UString &method,
                          const UString &basePrefix = UString(), bool enterToDirs = true);
    HRESULT launchGuiArchiveCompress(const UString &folder, const UString &name,
                                     const UString &type, bool addExtension,
                                     const UStringVector &paths, bool email, bool showDialog);
    HRESULT launchGuiArchiveExtract(const UStringVector &paths, const UString &folder,
                                    bool showDialog, bool elimDup, UInt32 writeZone);
    HRESULT observeGuiArchiveOperation(QtOperationLauncher *operation, const QString &error);
    void refreshGuiOutputPanel(unsigned index, const QtGuiOutputRefresh::Outputs &output);
    void createDialog();
    void transferFiles(const QStringList &sources, const QString &destination, bool move,
                       std::function<void(const QStringList &)> transferOutput = {});
    void executeCopyDestination(unsigned sourceIndex,
                                const QString &destination, const CRecordVector<UInt32> &indices,
                                QtCopyRoute route);
    QStringList archivePathsForIndices(const CRecordVector<UInt32> &indices);
    CRecordVector<UInt32> sourceOperatedIndices();

    ArchiveBackend *backend_ = nullptr;
    std::unique_ptr<IQtTrashService> nativeTrashService_;
    IQtTrashService *trashService_ = nullptr;
    CMyComPtr<IFolderManager> folderManager_;
    std::unique_ptr<class QtAssociatedFileServices> associatedFileServices_;
    std::unique_ptr<class QtAppPresentation> appPresentation_;
    std::unique_ptr<class QtFileManagerDrag> drag_;
    std::unique_ptr<class QtFileManagerCommands> commands_;
    std::unique_ptr<class QtRenameController> renameController_;
    std::unique_ptr<QtWindowWorkspace> workspace_;
    std::unique_ptr<QtFileClipboard> clipboard_;
    std::unique_ptr<class QtProgramFileMenu> programFileMenu_;
    CApp app_;
    bool configuringColumns_ = false;
    QAction *sortActions_[4]{};
    QAction *viewActions_[4]{};
    QAction *twoPanelsAction_ = nullptr;
    QAction *showHiddenFilesAction_ = nullptr;
    QAction *hideSystemFilesAction_ = nullptr;
    struct FilesystemSignature {
        QDateTime modified;
        QDateTime metadataChanged;
        qint64 size = 0;
        bool exists = false;
        bool directory = false;
        bool operator==(const FilesystemSignature &other) const {
            return modified == other.modified && metadataChanged == other.metadataChanged &&
                   size == other.size && exists == other.exists && directory == other.directory;
        }
    };
    enum class ListLoad { Idle, Filesystem, FilesystemRefresh, Archive };
    struct PanelUiState {
        QWidget *container = nullptr;
        QtPanelAddressEdit *path = nullptr;
        QtNavigationBar *navigation = nullptr;
        QWidget *navigationNotice = nullptr;
        QLabel *navigationError = nullptr;
        FileTable *table = nullptr;
        QListView *iconList = nullptr;
        QStackedWidget *viewStack = nullptr;
        std::optional<std::pair<PROPID, bool>> tableCursorColumn;
        QLabel *readOnlyIndicator = nullptr;
        QString directory;
        QString filesystemReadError;
        QString returnDirectory;
        QString archive;
        QString displayArchive;
        ArchivePassword archivePassword;
        QString archiveFolder;
        State state = State::Filesystem;
        bool locationUnavailable = false;
        ListLoad listLoad = ListLoad::Idle;
        bool scanningList() const { return listLoad != ListLoad::Idle; }
        bool scanningFilesystem() const {
            return listLoad == ListLoad::Filesystem || listLoad == ListLoad::FilesystemRefresh;
        }
        bool refreshingFilesystem() const { return listLoad == ListLoad::FilesystemRefresh; }
        bool scanningArchive() const { return listLoad == ListLoad::Archive; }
        FilesystemScanner *filesystemScanner = nullptr;
        QtFolderProjection *listProjection = nullptr;
        QHash<QString, FilesystemSignature> autoRefreshSnapshot;
        QHash<QString, FilesystemSignature> autoRefreshUnwatched;
        std::shared_ptr<QtPanelDirectoryWatch> autoRefreshWatch;
        quint64 autoRefreshRevision = 0;
        QDeadlineTimer autoRefreshReconcile;
        enum class RefreshProbe { Pending, Unchanged, Changed };
        std::shared_ptr<std::atomic<RefreshProbe>> autoRefreshProbe;
        std::optional<ListViewport> pendingViewport;
        std::optional<CSelectedState> pendingSelection;
    };
    std::array<PanelUiState, 2> panelUi_;
    QtFileManagerSplitter *panelSplitter_ = nullptr;
    unsigned projectedPanel_ = 0;
    // Temporary command projections do not change the visible status owner.
    unsigned statusPanel_ = 0;
    unsigned panelProjectionDepth_ = 0;
    PanelUiState &projectedUi() { return panelUi_[projectedPanel_]; }
    const PanelUiState &projectedUi() const { return panelUi_[projectedPanel_]; }
    QTimer *autoRefreshTimer_ = nullptr;
    unsigned nextAutoRefreshPanel_ = 0;
    std::unique_ptr<QtGuiOutputRefresh> guiOutputRefresh_;
    State previousState_ = State::Filesystem;
    Qt::KeyboardModifiers selectionClickModifiers_ = Qt::NoModifier;
    std::unique_ptr<WindowProgress> progress_;
    bool sourceArchiveProgress_ = false;
    bool archiveLocationPending_ = false;
    QAction *toolbarAdd_ = nullptr;
    QAction *extract_ = nullptr;
    QAction *test_ = nullptr;
    QAction *back_ = nullptr;
    QAction *forward_ = nullptr;
    QAction *up_ = nullptr;
    QAction *root_ = nullptr;
    QAction *openItem_ = nullptr;
    QAction *openInside_ = nullptr;
    QAction *openOutside_ = nullptr;
    QAction *exitAction_ = nullptr;
    QAction *parent_ = nullptr;
    QAction *selectAll_ = nullptr;
    QAction *copyToPeer_ = nullptr;
    QAction *remove_ = nullptr;
    QAction *rename_ = nullptr;
    QPointer<QtLocalFileTask> fileTask_;
    QPointer<QDialog> overwriteDialog_;
    QAction *viewFile_ = nullptr;
    QAction *properties_ = nullptr;
    QHash<unsigned, QAction *> hashActions_;
    QAction *createFolder_ = nullptr;
    QAction *refresh_ = nullptr;
    QAction *settingsAction_ = nullptr;
    CFmSettings fileListSettings_;
    QAction *deselectAll_ = nullptr;
};
