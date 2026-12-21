#include "filemanager/panels/qtnativepanelkeys.h"
#include "filemanager/panels/qtpaneladdresscombo.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtfileclipboard.h"
#include "filemanager/window/qtnavigationbar.h"
#include "filemanager/window/qtwindowworkspace.h"
#include "ui/controls/qtapplicationkeys.h"
#include <QContextMenuEvent>
#include <QMouseEvent>

static bool IsPanelContextMenuKey(const QKeyEvent &key) {
    return key.keyCombination() == QtApplicationKeys::ContextMenu;
}

static bool IsPanelTab(const QKeyEvent &key) {
    return (key.key() == QtApplicationKeys::SwitchPanel.key() || key.key() == Qt::Key_Backtab) &&
           !(key.modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
}

static bool IsAddressEditKey(const QKeyEvent &key) {
    return !(key.modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) &&
           (key.key() == Qt::Key_Return || key.key() == Qt::Key_Enter ||
            key.key() == Qt::Key_Escape);
}

MainWindow::PanelInputTarget MainWindow::panelInputTarget(QObject *object, unsigned panel) const {
    const auto &ui = panelUi_[panel];
    if (object == ui.path || object == ui.pathCombo)
        return PanelInputTarget::Address;
    if (object == ui.table || object == ui.iconList)
        return PanelInputTarget::List;
    if ((ui.table && object == ui.table->viewport()) ||
        (ui.iconList && object == ui.iconList->viewport()))
        return PanelInputTarget::ListViewport;
    return PanelInputTarget::Other;
}

unsigned MainWindow::panelIndexFor(QObject *object) const {
    for (unsigned index = 0; index < kNumPanelsMax; ++index)
        if (panelUi_[index].container && panelInputTarget(object, index) != PanelInputTarget::Other)
            return index;
    return kNumPanelsMax;
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event) {
    if (watched == this && event->type() == QEvent::Resize && workspace_)
        workspace_->Refresh();
    if (event->type() == QEvent::FocusOut) {
        const unsigned panel = panelIndexFor(watched);
        if (panel < kNumPanelsMax && panelInputTarget(watched, panel) == PanelInputTarget::List)
            static_cast<QAbstractItemView *>(watched)->keyboardSearch({});
    }
    if (!panelProjectionDepth_ &&
        (event->type() == QEvent::FocusIn || event->type() == QEvent::MouseButtonPress ||
         event->type() == QEvent::MouseButtonDblClick || event->type() == QEvent::KeyPress)) {
        const unsigned panelIndex = panelIndexFor(watched);
        if (panelIndex < kNumPanelsMax && panelIndex != projectedPanel_ && app_.NumPanels == 2)
            activatePanelUi(panelIndex);
    }
    // FM.cpp WM_SETFOCUS delegates to the application owner.
    if (watched == this && event->type() == QEvent::FocusIn) {
        app_.SetFocusToLastItem();
        return true;
    }
    // Activation can be refused while an operation owns the source panel.
    // Classify against the resulting projection before delivering the event.
    const auto target = panelInputTarget(watched, projectedPanel_);
    const unsigned inputPanel = panelIndexFor(watched);
    if (inputPanel < kNumPanelsMax && panelUi_[inputPanel].scanningDisk &&
        panelUi_[inputPanel].refreshingDisk &&
        panelInputTarget(watched, inputPanel) != PanelInputTarget::Address) {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::MouseMove:
        case QEvent::ContextMenu:
            event->ignore();
            return true;
        default:
            break;
        }
    }
    if (target == PanelInputTarget::ListViewport &&
        (event->type() == QEvent::MouseButtonPress ||
         event->type() == QEvent::MouseButtonDblClick)) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        // Qt can emit doubleClicked for buttons that do not open files.
        if (event->type() == QEvent::MouseButtonDblClick && mouse->button() != Qt::LeftButton)
            return true;
        selectionClickModifiers_ = mouse->modifiers();
        auto *table = projectedUi().table;
        if (event->type() == QEvent::MouseButtonDblClick && watched == table->viewport() &&
            table->isEnabled() && !isPanelEditorFocused()) {
            const auto index = table->indexAt(mouse->position().toPoint());
            if (index.isValid()) {
                activateRow(index.row(), mouse->modifiers());
                return true;
            }
        }
    }
    if (target == PanelInputTarget::Address && event->type() == QEvent::ShortcutOverride) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (IsAddressEditKey(*key)) {
            event->accept();
            return true;
        }
    }
    const bool list = target == PanelInputTarget::List || target == PanelInputTarget::ListViewport;
    if (list && event->type() == QEvent::ContextMenu &&
        static_cast<QContextMenuEvent *>(event)->reason() == QContextMenuEvent::Keyboard) {
        auto *view = static_cast<QAbstractItemView *>(projectedUi().viewStack->currentWidget());
        showItemContextMenu(projectedPanel_, view, QPoint(-1, -1));
        event->accept();
        return true;
    }
    if (list && !isPanelEditorFocused() && event->type() == QEvent::ShortcutOverride) {
        const auto *key = static_cast<QKeyEvent *>(event);
        if (projectedUi().scanningDisk && projectedUi().refreshingDisk &&
            key->key() != Qt::Key_Tab && key->key() != Qt::Key_Backtab)
            return false;
        if (overridePanelKey(*key)) {
            event->accept();
            return true;
        }
    }
    if (event->type() == QEvent::KeyPress &&
        handlePanelKey(target, static_cast<QKeyEvent *>(event)))
        return true;
    return QMainWindow::eventFilter(watched, event);
}

bool MainWindow::overridePanelKey(const QKeyEvent &key) const {
    return IsPanelContextMenuKey(key) || panelShortcut(key) || IsPanelTab(key);
}

bool MainWindow::handlePanelKey(PanelInputTarget target, QKeyEvent *key) {
    if (target == PanelInputTarget::Other)
        return false;
    if (target == PanelInputTarget::Address) {
        if (IsAddressEditKey(*key)) {
            if (auto *header = dynamic_cast<IQtPanelAddressCombo *>(projectedUi().pathCombo)) {
                const bool completed = app_.GetFocusedPanel().OnNotifyComboBoxEndEdit(
                    key->key() == Qt::Key_Escape ? QtAddressEditReason::Escape
                                                 : QtAddressEditReason::Return,
                    *header);
                if (!completed)
                    projectedUi().navigation->ResumeEditing();
                return true;
            }
        }
        // The source address command focuses its own list. Qt may need to
        // wait for publication or use the unavailable-location control.
        if (IsPanelTab(*key)) {
            workspace_->RequestListFocus(projectedPanel_);
            return true;
        }
        return false;
    }
    return !isPanelEditorFocused() && handlePanelListKey(key);
}

bool MainWindow::handlePanelListKey(QKeyEvent *key) {
    if (app_.QtOperations().closed() || app_.QtOperations().blocking() ||
        app_.QtOperations().callActive() || sourceArchiveProgress_ ||
        projectedUi().scanningArchive || QApplication::activeModalWidget())
        return true;
    if (IsPanelTab(*key)) {
        if (app_.NumPanels == 2)
            workspace_->RequestListFocus(1 - projectedPanel_, true);
        return true;
    }
    if (projectedUi().scanningDisk)
        return true;
    CPanel &panel = app_.GetFocusedPanel();
    // Original Panel.cpp::OnNotify suppresses LVN_KEYDOWN with other list
    // notifications while a source reload/update owns the provider.
    if (!panel.ShouldProcessNotifications())
        return true;
    if (IsPanelContextMenuKey(*key)) {
        auto *view = static_cast<QAbstractItemView *>(projectedUi().viewStack->currentWidget());
        showItemContextMenu(projectedPanel_, view, QPoint(-1, -1));
        return true;
    }
    if (QAction *action = panelShortcut(*key)) {
        if (key->isAutoRepeat() && !action->autoRepeat())
            return true;
        if (action->property("workspaceViewContext").toBool()) {
            // The View menu keeps its source pane until its selected action
            // is delivered. Keyboard navigation belongs to the focused list.
            app_.ExecuteCommand(action->property("nativeCommandID").toUInt());
            return true;
        }
        // Folder permissions can change between file list updates.
        if (clipboard_ && (action == clipboard_->paste || action == clipboard_->cut) &&
            !action->isEnabled())
            clipboard_->Refresh();
        if (action->isEnabled() && action->isVisible())
            action->trigger();
        return true;
    }
    switch (key->key()) {
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_Left:
    case Qt::Key_Right:
    case Qt::Key_Home:
    case Qt::Key_End:
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
        static_cast<QAbstractItemView *>(projectedUi().viewStack->currentWidget())
            ->keyboardSearch({});
        break;
    }
    return false;
}
