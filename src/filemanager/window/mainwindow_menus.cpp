#include "7zip/UI/FileManager/resource.h"
#include "Windows/PropVariant.h"
#include "Windows/PropVariantConv.h"
#include "Windows/TimeUtils.h"
#include "filemanager/MyLoadMenu.h"
#include "filemanager/qtfilemanagercommandservices.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtwindowworkspace.h"
#include "localization/qtlangcontrols.h"
#include "platform/update/qtapplicationupdate.h"
#include "ui/theme/qtcommandicons.h"

QMenu *MainWindow::createMenus() {
    auto *menu = menuBar()->addMenu("&File");
    menu->setObjectName("fileMenu");
    QtBindLocalText(menu->menuAction(), "MainMenu", QT_TRANSLATE_NOOP("MainMenu", "&File"));
    createFileActions(menu);
    createFileExtras(menu);
    auto *editMenu = menuBar()->addMenu("&Edit");
    editMenu->setObjectName("editMenu");
    QtBindLocalText(editMenu->menuAction(), "MainMenu", QT_TRANSLATE_NOOP("MainMenu", "&Edit"));
    auto *viewMenu = menuBar()->addMenu("&View");
    viewMenu->setObjectName("viewMenu");
    QtBindLocalText(viewMenu->menuAction(), "MainMenu", QT_TRANSLATE_NOOP("MainMenu", "&View"));
    createViewModes(viewMenu);
    auto *favoritesMenu = menuBar()->addMenu("F&avorites");
    favoritesMenu->setObjectName("favoritesMenu");
    QtBindLocalText(favoritesMenu->menuAction(), "MainMenu",
                    QT_TRANSLATE_NOOP("MainMenu", "F&avorites"));
    workspace_->AttachFavoritesMenu(*favoritesMenu);
    auto *toolsMenu = menuBar()->addMenu("&Tools");
    toolsMenu->setObjectName("toolsMenu");
    QtBindLocalText(toolsMenu->menuAction(), "MainMenu", QT_TRANSLATE_NOOP("MainMenu", "&Tools"));
    settingsAction_ = new QAction("&Options...", toolsMenu);
    settingsAction_->setObjectName("settingsAction");
    QtBindLocalText(settingsAction_, "FileCommands",
                    QT_TRANSLATE_NOOP("FileCommands", "&Options..."));
    createViewOptions(viewMenu);
    return editMenu;
}

void MainWindow::createFileActions(QMenu *menu) {
    back_ = new QAction("Back", this);
    back_->setObjectName("backAction");
    QtBindLocalText(back_, "mainwindow_menus", QT_TRANSLATE_NOOP("mainwindow_menus", "Back"));
    forward_ = new QAction("Forward", this);
    forward_->setObjectName("forwardAction");
    QtBindLocalText(forward_, "mainwindow_menus", QT_TRANSLATE_NOOP("mainwindow_menus", "Forward"));
    up_ = new QAction("Up", this);
    up_->setObjectName("upAction");
    QtBindLocalText(up_, "CommandMenus", QT_TRANSLATE_NOOP("CommandMenus", "Up one level"));
    openItem_ = new QAction("&Open", this);
    openItem_->setObjectName("openItemAction");
    QtBindLocalText(openItem_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "&Open"));
    openInside_ = new QAction("Open &Inside", menu);
    openInside_->setObjectName("openInsideAction");
    QtBindLocalText(openInside_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "Open &Inside"));
    openOutside_ = new QAction("Open O&utside", menu);
    openOutside_->setObjectName("openOutsideAction");
    QtBindLocalText(openOutside_, "FileCommands",
                    QT_TRANSLATE_NOOP("FileCommands", "Open O&utside"));
    toolbarAdd_ = new QAction("Add", menu);
    toolbarAdd_->setObjectName("toolbarAddAction");
    QtBindLocalText(toolbarAdd_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "Add"));
    extract_ = new QAction("Extract", menu);
    extract_->setObjectName("extractArchiveAction");
    QtBindLocalText(extract_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "Extract"));
    test_ = new QAction("Test", menu);
    test_->setObjectName("testArchiveAction");
    QtBindLocalText(test_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "Test"));
    copyToPeer_ = new QAction(menu);
    copyToPeer_->setObjectName("copyToPeerAction");
    QtBindLocalText(copyToPeer_, "CommandMenus",
                    QT_TRANSLATE_NOOP("CommandMenus", "Copy to other panel"));
    remove_ = new QAction("&Delete", menu);
    remove_->setObjectName("deleteAction");
    QtBindLocalText(remove_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "&Delete"));
    rename_ = new QAction("Rena&me", menu);
    rename_->setObjectName("renameAction");
    QtBindLocalText(rename_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "Rena&me"));
    viewFile_ = new QAction("View", menu);
    viewFile_->setObjectName("viewFileAction");
    QtBindLocalText(viewFile_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "&View"));
    properties_ = new QAction("P&roperties", menu);
    properties_->setObjectName("selectedPropertiesAction");
    QtBindLocalText(properties_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "P&roperties"));
    exitAction_ = new QAction("E&xit", this);
    exitAction_->setObjectName("exitAction");
    QtBindLocalText(exitAction_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "E&xit"));
    exitAction_->setMenuRole(QAction::QuitRole);
}

void MainWindow::createFileExtras(QMenu *menu) {
    auto *hashMenu = new QMenu("CRC", menu);
    hashMenu->setObjectName("hashMenu");
    hashMenu->menuAction()->setObjectName("hashMenu");
    QtBindLocalText(hashMenu->menuAction(), "CommandMenus",
                    QT_TRANSLATE_NOOP("CommandMenus", "Checksums"));
    for (const auto &hash : QtHashCommands()) {
        auto *action = hashMenu->addAction(QString::fromLatin1(hash.label));
        action->setObjectName(QStringLiteral("hash%1Action").arg(QString::fromLatin1(hash.method)));
        hashActions_.insert(hash.id, action);
    }
    createFolder_ = new QAction(menu);
    createFolder_->setObjectName("createFolderAction");
    QtBindLocalText(createFolder_, "FileCommands",
                    QT_TRANSLATE_NOOP("FileCommands", "Create folder"));
    toolbarAdd_->setIcon(QtCommandSymbol(QtCommandIcon::Add));
    extract_->setIcon(QtCommandSymbol(QtCommandIcon::Extract));
    test_->setIcon(QtCommandSymbol(QtCommandIcon::Test));
    remove_->setIcon(QtCommandSymbol(QtCommandIcon::Delete));
    for (auto *action : {toolbarAdd_, extract_, test_, remove_})
        action->setIconVisibleInMenu(false);
}

void MainWindow::createViewModes(QMenu *viewMenu) {
    auto *viewGroup = new QActionGroup(this);
    for (const auto &[index, label] : {std::pair{0, QT_TRANSLATE_NOOP("MainMenu", "Lar&ge Icons")},
                                       std::pair{3, QT_TRANSLATE_NOOP("MainMenu", "&Details")}}) {
        QAction *action = new QAction(viewMenu);
        QtBindLocalText(action, "MainMenu", label);
        action->setObjectName(QStringLiteral("viewMode%1Action").arg(index));
        action->setCheckable(true);
        action->setActionGroup(viewGroup);
        viewActions_[index] = action;
    }
}

void MainWindow::createViewOptions(QMenu *viewMenu) {
    auto *sortGroup = new QActionGroup(this);
    const QStringList sortLabels = {"By Name", "By Type", "By Date", "By Size"};
    for (int index = 0; index < sortLabels.size(); ++index) {
        QAction *action = new QAction(sortLabels[index], viewMenu);
        action->setObjectName(QStringLiteral("sort%1Action").arg(index));
        action->setCheckable(true);
        action->setActionGroup(sortGroup);
        sortActions_[index] = action;
    }
    sortActions_[0]->setChecked(true);
    fileListSettings_.Load(toolbarSettingsPath());
    twoPanelsAction_ = new QAction(QStringLiteral("Two Panels"), viewMenu);
    twoPanelsAction_->setObjectName("twoPanelsAction");
    QtBindLocalText(twoPanelsAction_, "CommandMenus",
                    QT_TRANSLATE_NOOP("CommandMenus", "Two panels"));
    twoPanelsAction_->setCheckable(true);
    twoPanelsAction_->setChecked(app_.NumPanels == 2);
    root_ = new QAction("Open Root Folder", viewMenu);
    root_->setObjectName("openRootAction");
    QtBindLocalText(root_, "CommandMenus", QT_TRANSLATE_NOOP("CommandMenus", "Computer"));
    refresh_ = new QAction("&Refresh", viewMenu);
    refresh_->setObjectName("refreshAction");
    QtBindLocalText(refresh_, "FileCommands", QT_TRANSLATE_NOOP("FileCommands", "&Refresh"));
}

void MainWindow::populateSourceMenus() {
    // resource.rc IDM_MENU is the order/grouping contract. Keep existing Qt
    // actions so the source command dispatcher can reuse the menu actions.
    // Populate once after the first panel has created the selection actions.
    auto *file = findChild<QMenu *>("fileMenu");
    auto *openArchive = file->addAction(QString());
    openArchive->setObjectName("openArchiveAction");
    QtBindLocalText(openArchive, "mainwindow_menus",
                    QT_TRANSLATE_NOOP("mainwindow_menus", "Open archive…"));
    auto *openDevice = file->addAction(QString());
    openDevice->setObjectName("openDeviceAction");
    QtBindLocalText(openDevice, "mainwindow_menus",
                    QT_TRANSLATE_NOOP("mainwindow_menus", "Open device…"));
    file->addSeparator();
    for (QAction *action : {openItem_, openInside_, openOutside_})
        file->addAction(action);
    auto *preview = file->addAction(QString());
    preview->setObjectName("previewFocusedFileAction");
    QtBindLocalText(preview, "CommandPalette",
                    QT_TRANSLATE_NOOP("CommandPalette", "Preview focused file"));
    file->addAction(viewFile_);
    file->addSeparator();
    for (QAction *action : {rename_, copyToPeer_, remove_})
        file->addAction(action);
    file->addSeparator();
    file->addAction(properties_);
    file->addSeparator();
    file->addAction(createFolder_);
    file->addSeparator();
    file->addAction(exitAction_);
    auto *archives = file->addMenu(QString());
    archives->menuAction()->setObjectName("archiveCommandsMenu");
    QtBindLocalText(archives->menuAction(), "QtWindowWorkspace",
                    QT_TRANSLATE_NOOP("QtWindowWorkspace", "Archive"));
    archives->menuAction()->setProperty("workspaceCommand", true);
    for (auto *action : {toolbarAdd_, extract_, test_})
        archives->addAction(action);
    auto *dictionary = archives->addAction(QString(), this, &MainWindow::chooseCurrentZstdDictionary);
    QtBindLocalText(dictionary, "ZstdDictionary",
                    QT_TRANSLATE_NOOP("ZstdDictionary", "Choose dictionary…"));
    dictionary->setVisible(false);
    connect(archives, &QMenu::aboutToShow, this,
            [this, dictionary] { dictionary->setVisible(!currentZstdArchivePath().isEmpty()); });
    auto *edit = findChild<QMenu *>("editMenu");
    edit->addAction(selectAll_);
    edit->addAction(deselectAll_);

    auto *view = findChild<QMenu *>("viewMenu");
    auto *appearance = view->addMenu(QString());
    appearance->setObjectName("appearanceMenu");
    QtBindLocalText(appearance->menuAction(), "CommandMenus",
                    QT_TRANSLATE_NOOP("CommandMenus", "Presentation"));
    appearance->addAction(viewActions_[0]);
    appearance->addAction(viewActions_[3]);
    auto *sort = view->addMenu(QString());
    sort->setObjectName("sortMenu");
    QtBindLocalText(sort->menuAction(), "CommandMenus",
                    QT_TRANSLATE_NOOP("CommandMenus", "Sort by"));
    for (QAction *action : sortActions_)
        sort->addAction(action);
    sort->addSeparator();
    auto *direction = new QActionGroup(sort);
    for (const auto &[name, text] :
         {std::pair{"sortAscendingAction", QT_TRANSLATE_NOOP("CommandMenus", "Ascending")},
          std::pair{"sortDescendingAction", QT_TRANSLATE_NOOP("CommandMenus", "Descending")}}) {
        auto *action = sort->addAction(QString());
        action->setObjectName(QString::fromLatin1(name));
        QtBindLocalText(action, "CommandMenus", text);
        action->setCheckable(true);
        direction->addAction(action);
    }
    view->addSeparator();
    const auto visibilityAction = [this, view](const char *name, const char *text,
                                               bool CFmSettings::*setting) {
        auto *action = view->addAction(QString());
        action->setObjectName(QString::fromLatin1(name));
        QtBindLocalText(action, "SettingsRedesign", text);
        action->setCheckable(true);
        action->setChecked(fileListSettings_.*setting);
        connect(action, &QAction::triggered, this, [this, setting](bool checked) {
            CFmSettings settings;
            settings.Load(toolbarSettingsPath());
            settings.*setting = checked;
            settings.Save(toolbarSettingsPath());
            fileListSettingsChanged();
        });
        return action;
    };
    showHiddenFilesAction_ =
        visibilityAction("showHiddenFilesAction",
                         QT_TRANSLATE_NOOP("SettingsRedesign", "Show hidden files and folders"),
                         &CFmSettings::ShowHiddenFolders);
    hideSystemFilesAction_ = visibilityAction(
        "hideSystemFilesAction", QT_TRANSLATE_NOOP("SettingsRedesign", "Hide system files"),
        &CFmSettings::HideSystemFiles);
    view->addSeparator();
    view->addAction(twoPanelsAction_);
    auto *peerFolder = view->addAction(QString());
    peerFolder->setObjectName("openFolderInOtherPanelAction");
    QtBindLocalText(peerFolder, "CommandPalette",
                    QT_TRANSLATE_NOOP("CommandPalette", "Open current folder in other panel"));
    auto *peerSelected = view->addAction(QString());
    peerSelected->setObjectName("openSelectedFolderInOtherPanelAction");
    QtBindLocalText(peerSelected, "CommandPalette",
                    QT_TRANSLATE_NOOP("CommandPalette", "Open selected folder in other panel"));
    view->addSeparator();
    for (QAction *action : {back_, forward_, up_, root_})
        view->addAction(action);
    view->addSeparator();
    view->addAction(refresh_);

    auto *tools = findChild<QMenu *>("toolsMenu");
    auto *palette = tools->addAction(QString());
    palette->setObjectName("commandPaletteAction");
    QtBindLocalText(palette, "CommandPalette",
                    QT_TRANSLATE_NOOP("CommandPalette", "Command Palette…"));
    auto *shortcuts = tools->addAction(QString());
    shortcuts->setObjectName("keyboardShortcutsAction");
    QtBindLocalText(shortcuts, "CommandPalette",
                    QT_TRANSLATE_NOOP("CommandPalette", "Keyboard Shortcuts…"));
    tools->addAction(settingsAction_);
    tools->addSeparator();
    QtBindApplicationUpdateAction(*tools, *this);
    tools->addSeparator();
    auto *about = tools->addAction(QString());
    about->setObjectName("aboutAction");
    about->setProperty("nativeCommandID", IDM_ABOUT);
    about->setEnabled(false);
    QtBindLocalText(about, "AboutDialog", QT_TRANSLATE_NOOP("AboutDialog", "About PocketZip"));
}
