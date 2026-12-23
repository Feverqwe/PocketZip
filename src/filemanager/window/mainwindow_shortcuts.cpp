#include "filemanager/panels/qtnativepanelkeys.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtfileclipboard.h"
#include "filemanager/window/qtnavigationbar.h"
#include "filemanager/window/qtwindowworkspace.h"
#include "filemanager/window/qtworkspaceapplication.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtapplicationkeys.h"

void MainWindow::configureShortcuts() {
    const auto bindPanel = [this](QAction *action, const QList<QKeySequence> &keys) {
        action->setShortcuts(keys);
        action->setShortcutContext(Qt::WidgetShortcut);
        panelShortcutActions_.append(action);
    };
    const auto modern = [](Qt::Key key) { return QKeySequence(Qt::CTRL | Qt::SHIFT | key); };
    bindPanel(toolbarAdd_, {modern(Qt::Key_A)});
    bindPanel(extract_, {modern(Qt::Key_E)});
    bindPanel(test_, {modern(Qt::Key_T)});
    bindPanel(createFolder_, {QKeySequence(QtApplicationKeys::CreateFolder)});
    bindPanel(selectAll_, {QKeySequence(Qt::CTRL | Qt::Key_A)});
    bindPanel(clipboard_->cut, {QKeySequence(Qt::CTRL | Qt::Key_X)});
    bindPanel(clipboard_->copy, {QKeySequence(Qt::CTRL | Qt::Key_C)});
    bindPanel(clipboard_->paste, {QKeySequence(Qt::CTRL | Qt::Key_V)});
    auto *edit = findChild<QMenu *>("editMenu");
    for (auto *action : {clipboard_->paste, clipboard_->copy, clipboard_->cut})
        edit->insertAction(edit->actions().first(), action);
    bindPanel(openInside_, {modern(Qt::Key_O)});
    bindPanel(openOutside_, {QKeySequence(Qt::SHIFT | Qt::Key_Return)});
    auto *preview = findChild<QAction *>("previewFocusedFileAction");
    bindPanel(preview, {QKeySequence(Qt::Key_Space)});
    preview->setAutoRepeat(false);
    auto *calculateSize = findChild<QAction *>("calculateDirectorySizeAction");
    bindPanel(calculateSize, {modern(Qt::Key_S)});
    calculateSize->setAutoRepeat(false);
#ifdef Q_OS_MACOS
    bindPanel(rename_, {QKeySequence(Qt::CTRL | Qt::Key_Return)});
    bindPanel(remove_, {QKeySequence(Qt::CTRL | Qt::Key_Backspace)});
    bindPanel(properties_, {QKeySequence(Qt::CTRL | Qt::Key_I)});
    bindPanel(back_, {QKeySequence(Qt::CTRL | Qt::Key_BracketLeft)});
    bindPanel(forward_, {QKeySequence(Qt::CTRL | Qt::Key_BracketRight)});
#else
    bindPanel(rename_, {QKeySequence(Qt::Key_F2)});
    bindPanel(remove_, {QKeySequence(Qt::Key_Delete)});
    bindPanel(properties_, {QKeySequence(Qt::ALT | Qt::Key_Return)});
    bindPanel(back_, {QKeySequence(Qt::ALT | Qt::Key_Left)});
    bindPanel(forward_, {QKeySequence(Qt::ALT | Qt::Key_Right)});
#endif
    bindPanel(up_, {QKeySequence(QtApplicationKeys::ParentFolder)});
    bindPanel(openItem_, {QKeySequence(Qt::Key_Return)});
    twoPanelsAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Backslash));
    refresh_->setShortcut(QKeySequence(QtApplicationKeys::Refresh));
    panelShortcutActions_.append(refresh_);
    settingsAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_Comma));
    settingsAction_->setMenuRole(QAction::PreferencesRole);
    findChild<QAction *>("openArchiveAction")
        ->setShortcuts(QKeySequence::keyBindings(QKeySequence::Open));
    exitAction_->setShortcuts(QKeySequence::keyBindings(QKeySequence::Quit));
    for (int i : {0, 3})
        viewActions_[i]->setShortcut(QKeySequence(Qt::CTRL | (Qt::Key_1 + i)));
    auto *focusPath = new QAction(this);
    focusPath->setObjectName("focusPathAction");
    QtBindLocalText(focusPath, "CommandPalette", QT_TRANSLATE_NOOP("CommandPalette", "Edit path"));
    focusPath->setShortcut(QKeySequence(QtApplicationKeys::EditPath));
#ifdef Q_OS_WIN
    focusPath->setShortcuts(
        {QKeySequence(QtApplicationKeys::EditPath), QKeySequence(Qt::ALT | Qt::Key_D)});
#endif
    addAction(focusPath);
    connect(focusPath, &QAction::triggered, this, [this] {
        if (!app_.QtOperations().closed() && !app_.QtOperations().blocking() &&
            !QApplication::activeModalWidget()) {
            projectedUi().navigation->Edit();
        }
    });
    auto *newWindow = new QAction(tr("New window"), this);
    newWindow->setObjectName("newWindowAction");
    QtBindLocalText(newWindow, "QtWindowWorkspace",
                    QT_TRANSLATE_NOOP("QtWindowWorkspace", "New window"));
    newWindow->setProperty("workspaceCommand", true);
    newWindow->setShortcut(QKeySequence::New);
    panelShortcutActions_.append(newWindow);
    addAction(newWindow);
    connect(newWindow, &QAction::triggered, this, [this] {
        if (auto *application = QtWorkspaceApplication::Find()) {
            application->NewWindowFrom(*this);
        }
    });
    auto *closeWindow = new QAction(tr("Close window"), this);
    QtBindLocalText(closeWindow, "QtWindowWorkspace",
                    QT_TRANSLATE_NOOP("QtWindowWorkspace", "Close window"));
    closeWindow->setProperty("workspaceCommand", true);
    closeWindow->setObjectName("closeWindowAction");
    closeWindow->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_W));
    panelShortcutActions_.append(closeWindow);
    addAction(closeWindow);
    connect(closeWindow, &QAction::triggered, this, &QWidget::close);
    auto *file = findChild<QMenu *>("fileMenu");
    file->insertAction(file->actions().first(), newWindow);
    file->addAction(closeWindow);
#ifdef Q_OS_MACOS
    if (auto *application = QtWorkspaceApplication::Find();
        application && application->NativeTabsEnabled()) {
        auto *newTab = new QAction(this);
        newTab->setObjectName("newTabAction");
        QtBindLocalText(newTab, "QtWindowWorkspace",
                        QT_TRANSLATE_NOOP("QtWindowWorkspace", "New tab"));
        newTab->setProperty("workspaceCommand", true);
        newTab->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_T));
        panelShortcutActions_.append(newTab);
        addAction(newTab);
        file->insertAction(newWindow, newTab);
        connect(newTab, &QAction::triggered, this,
                [this, application] { application->NewWindowFrom(*this, true); });
    }
#endif
    if (auto *application = QtWorkspaceApplication::Find()) {
        disconnect(exitAction_, &QAction::triggered, this, nullptr);
        connect(exitAction_, &QAction::triggered, application, &QtWorkspaceApplication::Quit);
    }
    auto *palette = findChild<QAction *>("commandPaletteAction");
    palette->setShortcut(modern(Qt::Key_P));
    connect(palette, &QAction::triggered, this, [this] { showCommandBrowser(false); });
    connect(findChild<QAction *>("keyboardShortcutsAction"), &QAction::triggered, this,
            [this] { showCommandBrowser(true); });
    for (QAction *action : findChildren<QAction *>())
        if (!action->shortcuts().isEmpty())
            action->setShortcutVisibleInContextMenu(true);
    for (const auto &ui : panelUi_) {
        if (ui.table)
            ui.table->addActions(panelShortcutActions_);
        if (ui.iconList)
            ui.iconList->addActions(panelShortcutActions_);
    }
}

QAction *MainWindow::panelShortcut(const QKeyEvent &key) const {
    for (QAction *action : panelShortcutActions_)
        if (QtPanelShortcutMatches(key, action->shortcuts()))
            return action;
    return nullptr;
}

bool MainWindow::isPanelEditorFocused() const {
    QWidget *focus = QApplication::focusWidget();
    if (!focus)
        return false;
    const auto target = panelInputTarget(focus, projectedPanel_);
    return target != PanelInputTarget::List && target != PanelInputTarget::ListViewport &&
           ((projectedUi().table && projectedUi().table->isAncestorOf(focus)) ||
            (projectedUi().iconList && projectedUi().iconList->isAncestorOf(focus)));
}
