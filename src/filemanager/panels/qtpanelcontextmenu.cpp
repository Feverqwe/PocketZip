#include "filemanager/panels/qtpanelcontextmenu.h"
#include "7zip/UI/FileManager/resource.h"
#include "archive/codecs/archivecodeccatalog.h"
#include "archive/opening/archiveformatprobe.h"
#include "filemanager/qtfilemanagercommands.h"
#include "filemanager/qtfilemanagershellmenu.h"
#include "filemanager/qtfilemenuprojection.h"
#include "filemanager/qtprogramfilemenu.h"
#include "filemanager/views/filetable.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtapppresentation.h"
#include "filemanager/window/qtfileclipboard.h"
#include "localization/qtlangcontrols.h"
#include "ui/dialogs/qtdialogscreenservices.h"
#include <QClipboard>
#include <QFileInfo>
#include <QKeyEvent>
#include <algorithm>
#include <span>

namespace {
class FolderOpenMenu final : public QMenu {
    QAction *open_ = nullptr;
    QString openText_;
    QList<QKeySequence> openKeys_;
    unsigned openCommand_ = IDM_OPEN;

    void SetAlternate(bool alternate) {
        open_->setText(alternate
                           ? QCoreApplication::translate("QtWindowWorkspace", "Open in new window")
                           : openText_);
        open_->setShortcuts(alternate ? QList<QKeySequence>{} : openKeys_);
        const unsigned command =
            alternate ? unsigned(QtFileManagerCommands::OpenFolderInNewWindow) : openCommand_;
        open_->setProperty("nativeCommandID", command);
    }

  public:
    using QMenu::QMenu;

    void EnableAlternateOpen(QAction &open) {
        open_ = &open;
#ifdef Q_OS_MACOS
        openText_ = QCoreApplication::translate("QtWindowWorkspace", "Open in new tab");
        openCommand_ = QtFileManagerCommands::OpenFolderInNewTab;
#else
        openText_ = open.text();
        openKeys_ = open.shortcuts();
#endif
        SetAlternate(QApplication::keyboardModifiers().testFlag(Qt::AltModifier));
        qApp->installEventFilter(this);
    }

  protected:
    bool eventFilter(QObject *watched, QEvent *event) override {
        if (open_ && isVisible() &&
            (event->type() == QEvent::KeyPress || event->type() == QEvent::KeyRelease)) {
            if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Alt) {
                SetAlternate(event->type() == QEvent::KeyPress);
                return true;
            }
        }
        return QMenu::eventFilter(watched, event);
    }
};
} // namespace

struct QtPanelContextMenu::Impl {
    MainWindow &window;
    QAbstractItemView &view;
    QtAppOperationState::CallScope call;
    FolderOpenMenu popup;
    QtDialogScreenServices screen;
    QtFileMenuProjection projection;
    QtFileManagerShellMenu shell;
    QHash<unsigned, QAction *> actions;
    unsigned pluginID = 0;
    Impl(MainWindow &owner, QAbstractItemView &control)
        : window(owner), view(control), call(owner.app_.QtOperations()), popup(&owner),
          screen(&owner), shell(owner, popup, [this](unsigned id) { pluginID = id; }) {
        popup.setObjectName("panelContextMenu");
    }
};

QtPanelContextMenu::QtPanelContextMenu(MainWindow &window, QAbstractItemView &view)
    : impl_(std::make_unique<Impl>(window, view)) {}
QtPanelContextMenu::~QtPanelContextMenu() {
    auto &window = impl_->window;
    // Native popup focus events can project disabled actions while source
    // notification guards are held. Recompute after popup and CallScope end.
    impl_.reset();
    window.refreshActions();
}
bool QtPanelContextMenu::IsHeader(QWidget *handle) const {
    auto *table = qobject_cast<QTableView *>(&impl_->view);
    return table && handle == table->horizontalHeader();
}
bool QtPanelContextMenu::IsList(QWidget *handle) const { return handle == &impl_->view; }
void QtPanelContextMenu::ShowColumnsContextMenu(int x, int y) {
    auto &window = impl_->window;
    auto *table = qobject_cast<FileTable *>(&impl_->view);
    auto &panel = *table->sourcePanel;
    // Some Qt platforms restore peer focus before QAction::toggled. Keep
    // the source column mutation on the header's captured owner until return.
    CPanel::CDisableNotify left(window.app_.Panels[0]);
    CPanel::CDisableNotify right(window.app_.Panels[1]);
    const CPropColumns &columns = panel.GetColumns();
    QMenu menu(&window);
    FOR_VECTOR(i, columns) {
        const CPropColumn &prop = columns[i];
        const int column = table->columnForCatalogProperty(i);
        if (column < 0)
            continue;
        QAction *option = menu.addAction(ToQString(prop.Name));
        option->setCheckable(true);
        option->setChecked(prop.IsVisible);
        option->setEnabled(i != 0);
        QObject::connect(
            option, &QAction::toggled, &window, [&window, table, &panel, index = i](bool) {
                const PROPID previousSort = panel.GetSortID();
                const int removed = panel.GetColumns()[index].IsVisible
                                        ? panel.GetVisibleColumns().FindItem_for_PropID(
                                              panel.GetColumns()[index].ID)
                                        : -1;
                panel.ShowColumnsContextMenu(index);
                const bool visible = panel.GetColumns()[index].IsVisible;
                {
                    const QSignalBlocker blocker(table->horizontalHeader());
                    if (visible)
                        table->appendSourceColumn(index);
                    else if (removed >= 0)
                        table->removeSourceColumn(unsigned(removed));
                }
                table->sourceColumnVisibilityChanged();
                window.updateIconColumn();
                const int column = table->columnForProperty(panel._sortID);
                const Qt::SortOrder order =
                    panel._ascending ? Qt::AscendingOrder : Qt::DescendingOrder;
                {
                    const QSignalBlocker blocker(table->horizontalHeader());
                    table->horizontalHeader()->setSortIndicator(column, order);
                    if (panel.GetSortID() != previousSort) {
                        panel.SetSortRawStatus();
                        table->sortItems(column, order);
                    }
                }
                window.saveColumns();
            });
    }
    table->appendPresentationColumnActions(menu);
    menu.exec(QPoint(x, y));
}
bool QtPanelContextMenu::GetItemRect(int index, QRect &rect) const {
    const QModelIndex item = impl_->view.currentIndex().siblingAtRow(index);
    if (!item.isValid())
        return false;
    const QRect viewport = impl_->view.viewport()->rect();
    rect = impl_->view.visualRect(item).intersected(viewport);
    if (rect.isEmpty())
        rect = QRect(viewport.topLeft(), QSize(1, 1));
    return true;
}
void QtPanelContextMenu::ClientToScreen(int &x, int &y) const {
    const QPoint point = impl_->view.viewport()->mapToGlobal(QPoint(x, y));
    x = point.x();
    y = point.y();
}
void QtPanelContextMenu::CreatePopup() {
    auto &state = *impl_;
    state.projection.screenServices = &state.screen;
    for (QAction *action : state.window.programFileMenu_->SourceActions()) {
        if (action->property("workspaceCommand").toBool())
            continue;
        const bool separator = action->isSeparator();
        const unsigned id = action->menu() ? 0u : action->property("nativeCommandID").toUInt();
        state.projection.sourceItems.append({id, separator});
        if (!separator && !action->menu())
            state.actions.insert(id, action);
    }
}
IQtFileMenuServices &QtPanelContextMenu::Menu() { return impl_->projection; }
IQtPanelPluginMenuServices &QtPanelContextMenu::Plugins() { return impl_->shell; }

static QAction *CopyCommand(QMenu &menu, const QAction &source) {
    auto *action = new QAction(source.text(), &menu);
    action->setObjectName(source.objectName());
    action->setProperty("nativeCommandID", source.property("nativeCommandID"));
    action->setShortcuts(source.shortcuts());
    action->setShortcutVisibleInContextMenu(source.isShortcutVisibleInContextMenu());
    action->setShortcutContext(Qt::WidgetShortcut);
    action->setCheckable(source.isCheckable());
    action->setChecked(source.isChecked());
    return action;
}

static void CollectShellRows(QMenu &source, QHash<QString, QAction *> &rows) {
    for (auto *action : source.actions()) {
        source.removeAction(action);
        if (action->isSeparator() || !action->isEnabled() || !action->isVisible())
            continue;
        if (auto *child = action->menu()) {
            CollectShellRows(*child, rows);
            continue;
        }
        action->setIcon({});
        rows.insert(action->property("shellVerb").toString(), action);
    }
}

static void AppendSection(QMenu &menu, const QList<QAction *> &rows) {
    if (rows.isEmpty())
        return;
    if (!menu.actions().isEmpty())
        menu.addSeparator();
    menu.addActions(rows);
}

static QList<QAction *> ClipboardRows(QMenu &menu, QtFileClipboard &clipboard, unsigned owner,
                                      bool onItem, const QString &pasteFolder) {
    const auto available = clipboard.AvailabilityForPanel(owner, pasteFolder);
    const auto create = [&](QAction *source) {
        auto *local = CopyCommand(menu, *source);
        local->setProperty("fileClipboard", QVariant::fromValue(source));
        return local;
    };
    QList<QAction *> rows;
    if (available.cut)
        rows.append(create(clipboard.cut));
    if (available.copy)
        rows.append(create(clipboard.copy));
    if (onItem && pasteFolder.isEmpty())
        return rows;
    // Keep the Paste action available for clipboard changes during QMenu::exec.
    auto *paste = create(clipboard.paste);
    if (onItem) {
        // The panel shortcut pastes into the current location, not the selected folder.
        paste->setShortcut({});
        paste->setText(QCoreApplication::translate("CommandMenus", "Paste into folder"));
        paste->setProperty("pasteFolder", pasteFolder);
    }
    paste->setVisible(available.paste);
    QObject::connect(QApplication::clipboard(), &QClipboard::dataChanged, paste,
                     [&clipboard, paste, owner, pasteFolder] {
                         paste->setVisible(
                             clipboard.AvailabilityForPanel(owner, pasteFolder).paste);
                     });
    rows.append(paste);
    return rows;
}

void QtPanelContextMenu::Populate(unsigned owner) {
    auto &state = *impl_;
    auto &window = state.window;
    auto &panel = window.app_.Panels[owner];
    const auto availability = window.commands_->AvailabilityForPanel(owner);
    CUIntVector indices;
    panel.Get_ItemIndices_Operated(indices);
    const bool items = !indices.IsEmpty();
    const auto focus = panel.GetFocusState();
    const bool onItem = items || focus.Present;
    const bool filesystem = panel.IsFSFolder();
    const bool archive = panel.IsArcFolder();
    const auto catalog = window.backend_->codecCatalog();
    const auto selected = std::span(indices.ConstData(), indices.Size());
    const bool archiveCandidates =
        filesystem && items && std::all_of(selected.begin(), selected.end(), [&](UInt32 index) {
            const auto name = panel.GetItemName(index);
            if (panel.IsItem_Folder(index) || CPanel::DoItemAlwaysStart(name))
                return false;
            const QString suffix = QFileInfo(ToQString(name)).suffix();
            if (catalog && catalog->result() == S_OK)
                return catalog->nativeCodecs().FindFormatForExtension(ToUString(suffix)) >= 0;
            return HasBundledArchiveExtension(suffix);
        });
    const QString pasteFolder = filesystem && indices.Size() == 1 && panel.IsItem_Folder(indices[0])
                                    ? ToQString(panel.GetItemFullPath(indices[0]))
                                    : QString();

    // Native TrackPopupMenu owns separate rows and returns only a command ID.
    // Use availability for this panel independently of the program menu.
    QMenu &root = state.popup;
    auto *archiveMenu = new QMenu(&root);
    archiveMenu->setObjectName("archiveCommandsMenu");
    QtBindLocalText(archiveMenu->menuAction(), "QtWindowWorkspace",
                    QT_TRANSLATE_NOOP("QtWindowWorkspace", "Archive"));
    QAction *system = nullptr;
    QMenu shellRows;
    for (auto *action : root.actions()) {
        root.removeAction(action);
        if (action->objectName() == "systemContextGroup")
            system = action;
        else
            shellRows.addAction(action);
    }
    const bool writable = filesystem && availability.value(IDM_CREATE_FOLDER);
    QHash<QString, QAction *> shellCommands;
    CollectShellRows(shellRows, shellCommands);
    auto *extractTo = writable && archiveCandidates ? shellCommands.value("PocketZipExtractTo")
                                                     : nullptr;

    QList<QAction *> details;
    QAction *open = nullptr;
    QAction *preview = nullptr;
    QAction *openOutside = nullptr;
    QAction *createFolder = nullptr;
    QAction *copyTo = nullptr;
    QAction *rename = nullptr;
    QAction *remove = nullptr;
    QAction *properties = nullptr;
    const bool folderSize = availability.value(QtFileManagerCommands::CalculateDirectorySize);
    for (const auto &entry : state.projection.items) {
        const unsigned id = entry.source.wID;
        if (entry.source.IsSeparator() || !entry.enabled || !availability.value(id))
            continue;
        const auto *source = state.actions.value(id);
        if (!source)
            continue;
        switch (id) {
        case IDM_OPEN:
            open = CopyCommand(root, *source);
            break;
        case IDM_OPEN_OUTSIDE:
            if (indices.Size() == 1 && archiveCandidates)
                openOutside = CopyCommand(root, *source);
            break;
        case IDM_OPEN_INSIDE:
            if (indices.Size() == 1 && !archiveCandidates && !panel.IsItem_Folder(indices[0]))
                details.append(CopyCommand(*archiveMenu, *source));
            break;
        case IDM_RENAME:
            if (indices.Size() == 1)
                rename = CopyCommand(root, *source);
            break;
        case IDM_DELETE:
            remove = CopyCommand(root, *source);
            remove->setText(QCoreApplication::translate("DeleteRedesign", "Move to Trash"));
            break;
        case IDM_CREATE_FOLDER:
            if (!onItem)
                createFolder = CopyCommand(root, *source);
            break;
        case IDM_PROPERTIES:
            properties = CopyCommand(root, *source);
            break;
        case QtFileManagerCommands::CopyToPeer:
            copyTo = CopyCommand(root, *source);
            break;
        case IDM_FILE_VIEW:
            if (indices.Size() == 1 && !archiveCandidates && !panel.IsItem_Folder(indices[0])) {
                const auto focused = state.view.currentIndex();
                if (focused.isValid() &&
                    focused.data(QtPanelList::SourceIndexRole).toUInt() == indices[0] &&
                    availability.value(QtFileManagerCommands::PreviewFocusedFile))
                    preview =
                        CopyCommand(root, *window.findChild<QAction *>("previewFocusedFileAction"));
                else
                    preview = CopyCommand(root, *source);
                preview->setObjectName(source->objectName());
                preview->setText(QCoreApplication::translate("CommandMenus", "Preview"));
            }
            break;
        default:
            break;
        }
    }

    // Keep application commands available even if their Explorer entries are disabled.
    const auto archiveCommand = [&](const QString &verb, QAction *fallback,
                                    const QString &caption) -> QAction * {
        auto *action = shellCommands.value(verb);
        if (!action) {
            if (!availability.value(fallback->property("nativeCommandID").toUInt()))
                return nullptr;
            action = CopyCommand(*archiveMenu, *fallback);
        }
        action->setText(caption);
        return action;
    };
    if (writable && items && !archiveCandidates) {
        for (const auto *verb : {"PocketZipCompressToZip", "PocketZipCompressTo7z"})
            if (auto *quick = shellCommands.value(verb))
                archiveMenu->addAction(quick);
        if (auto *add = archiveCommand("PocketZipCompress", window.toolbarAdd_,
                                       QCoreApplication::translate("CommandMenus", "Add to archive…")))
            archiveMenu->addAction(add);
    }
    if (archive || archiveCandidates) {
        if (items) {
            if (auto *extract = archiveCommand("PocketZipExtract", window.extract_,
                                               QCoreApplication::translate("CommandMenus", "Extract…")))
                archiveMenu->addAction(extract);
            if (auto *here = shellCommands.value("PocketZipExtractHere"); writable && here)
                archiveMenu->addAction(here);
        }
        if (auto *test = archiveCommand("PocketZipTest", window.test_,
                                        QCoreApplication::translate("CommandMenus", "Test archive")))
            AppendSection(*archiveMenu, {test});
    }
    if (archive) {
        auto *mount = window.findChild<QAction *>("mountReadOnlyAction");
        if (mount && availability.value(mount->property("nativeCommandID").toUInt()))
            archiveMenu->addAction(CopyCommand(*archiveMenu, *mount));
    }
    AppendSection(*archiveMenu, details);
    QtClarifyOpenCommands(*archiveMenu);

    QList<QAction *> transfer = ClipboardRows(root, *window.clipboard_, owner, onItem, pasteFolder);
    if (copyTo) {
        const auto paste = std::find_if(transfer.cbegin(), transfer.cend(), [&](QAction *row) {
            return row->property("fileClipboard").value<QAction *>() == window.clipboard_->paste;
        });
        transfer.insert(paste - transfer.cbegin(), copyTo);
    }
    if (rename)
        transfer.append(rename);
    for (auto *action : {open, preview, extractTo, openOutside})
        if (action)
            root.addAction(action);
    QtClarifyOpenCommands(root);
    if (open && availability.value(QtFileManagerCommands::OpenFolderInNewWindow))
        state.popup.EnableAlternateOpen(*open);
    if (folderSize && onItem) {
        if (const auto *source = window.findChild<QAction *>("calculateDirectorySizeAction"))
            root.addAction(CopyCommand(root, *source));
    }
    if (onItem) {
        AppendSection(root, transfer);
    } else {
        if (createFolder)
            root.addAction(createFolder);
        root.addActions(transfer);
        if (availability.value(IDM_VIEW_REFRESH))
            AppendSection(root, {CopyCommand(root, *window.refresh_)});
    }
    QList<QAction *> groups;
    if (!archiveMenu->actions().isEmpty())
        groups.append(archiveMenu->menuAction());
    if (system) {
        system->setIcon({});
        groups.append(system);
    }
    AppendSection(root, groups);
    if (remove)
        AppendSection(root, {remove});
    if (properties)
        root.addAction(properties);
}

unsigned QtPanelContextMenu::Track(int x, int y) {
    auto &state = *impl_;
    const unsigned owner = state.window.app_.GetFocusedPanelIndex();
    Populate(owner);
    const auto rows = state.popup.actions();
    if (std::none_of(rows.cbegin(), rows.cend(),
                     [](QAction *row) { return !row->isSeparator() && row->isVisible(); }))
        return 0;
    // OnContextMenu dispatches the chosen ID after the popup guards restore.
    QAction *chosen;
    {
        // Closing a Qt popup restores the previously focused peer widget.
        // Its synchronous FocusIn must not retarget this source command.
        CPanel::CDisableNotify left(state.window.app_.Panels[0]);
        CPanel::CDisableNotify right(state.window.app_.Panels[1]);
        chosen = state.popup.exec(QPoint(x, y));
    }
    state.window.app_.SetFocusedPanel(owner);
    if (chosen) {
        auto &clipboard = *state.window.clipboard_;
        if (auto *source = chosen->property("fileClipboard").value<QAction *>()) {
            if (source == clipboard.paste)
                clipboard.Paste(chosen->property("pasteFolder").toString());
            else
                clipboard.Copy(source == clipboard.cut);
            return 0;
        }
    }
    return state.pluginID ? state.pluginID
                          : (chosen ? chosen->property("nativeCommandID").toUInt() : 0u);
}
void QtPanelContextMenu::InvokePluginCommand(unsigned id) { impl_->shell.InvokePluginCommand(id); }
void QtPanelContextMenu::ExecuteFileCommand(unsigned id) { impl_->window.app_.ExecuteCommand(id); }
