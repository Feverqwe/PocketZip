#include "filemanager/qtfilemanagerdrag.h"
#include "filemanager/window/mainwindow.h"
#include "operations/qtoperationlauncher.h"
#include "platform/shell/qtshellmenutext.h"
#include <QEventLoop>
#include <QFileInfo>
#include <QScopedValueRollback>

QtFileManagerDrag::DroppedPathAction
QtFileManagerDrag::ChooseDroppedPathAction(const QString &path, const QString &archiveAction,
                                           bool canCopy) {
    const QFileInfo target(path);
    QMessageBox dialog(
        QMessageBox::Question, QCoreApplication::translate("DroppedPath", "Choose an action"),
        QCoreApplication::translate("DroppedPath", "What would you like to do?"),
        QMessageBox::Open | QMessageBox::Cancel, &window_);
    dialog.setObjectName("droppedPathAction");
    dialog.setTextFormat(Qt::PlainText);
    dialog.setInformativeText(target.fileName());
    dialog.button(QMessageBox::Open)
        ->setText(target.isDir()
                      ? QCoreApplication::translate("DroppedPath", "Open folder")
                      : QCoreApplication::translate("DroppedPath", "Open archive"));
    QPushButton *copy = nullptr;
    if (canCopy) {
        copy = dialog.addButton(QCoreApplication::translate("DroppedPath", "Copy here"),
                                QMessageBox::ActionRole);
        copy->setObjectName("copyDroppedPath");
    }
    QPushButton *compress = nullptr;
    if (!archiveAction.isEmpty()) {
        compress = dialog.addButton(archiveAction, QMessageBox::ActionRole);
        compress->setObjectName("compressDroppedPath");
    }
    dialog.setDefaultButton(QMessageBox::Cancel);
    dialog.setEscapeButton(QMessageBox::Cancel);
    dialog.exec();
    if (dialog.clickedButton() == dialog.button(QMessageBox::Open))
        return DroppedPathAction::Open;
    if (copy && dialog.clickedButton() == copy)
        return DroppedPathAction::CopyHere;
    if (compress && dialog.clickedButton() == compress)
        return DroppedPathAction::Compress;
    return DroppedPathAction::Cancel;
}

bool QtFileManagerDrag::ConfirmCopyToArchive(CPanel &panel, DWORD effect) {
    const QString destination = effect == DROPEFFECT_MOVE
                                    ? QCoreApplication::translate("FileDrag", "Move to:")
                                    : QCoreApplication::translate("FileDrag", "Copy to:");
    const QString question =
        QCoreApplication::translate("FileDrag", "Are you sure you want to copy files to archive");
    const QString text = destination + '\n' + ToQString(panel.GetFsPath()) + '\n' + question + " ?";
    QMessageBox dialog(QMessageBox::Question,
                       QCoreApplication::translate("FileDrag", "Confirm File Copy"), text,
                       QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, &window_);
    dialog.setTextFormat(Qt::PlainText);
    return dialog.exec() == QMessageBox::Yes;
}
UInt32 QtFileManagerDrag::Drag_OnContextMenu(int x, int y, UInt32 mask, DWORD allowedEffects) {
    struct Pair {
        UInt32 command;
        const char *caption;
    };
    const Pair pairs[] = {{NDragMenu::k_Copy_Base | NDragMenu::k_MenuFlag_Copy,
                           QT_TRANSLATE_NOOP("FileDrag", "Copy")},
                          {NDragMenu::k_Copy_Base | NDragMenu::k_MenuFlag_Move,
                           QT_TRANSLATE_NOOP("FileDrag", "Move")},
                          {NDragMenu::k_Copy_ToArc | NDragMenu::k_MenuFlag_Copy,
                           QT_TRANSLATE_NOOP("FileDrag", "Copy to:")},
                          {NDragMenu::k_AddToArc | NDragMenu::k_MenuFlag_Copy, nullptr},
                          {NDragMenu::k_Cancel, QT_TRANSLATE_NOOP("FileDrag", "Cancel")}};
    QMenu menu(&window_);
    menu.setObjectName("dragContextMenu");
    for (const auto &pair : pairs) {
        const UInt32 cmd = pair.command & NDragMenu::k_MenuFlags_CmdMask;
        if (cmd != NDragMenu::k_Cancel) {
            const DWORD effect =
                pair.command & NDragMenu::k_MenuFlag_Move ? DROPEFFECT_MOVE : DROPEFFECT_COPY;
            if (!(mask & (UInt32(1) << cmd)) || !(allowedEffects & effect))
                continue;
        }
        QString name = cmd == NDragMenu::k_AddToArc
                           ? QtShellMenuText::Translate(QtShellMenuText::Add)
                           : QCoreApplication::translate("FileDrag", pair.caption);
        if (cmd == NDragMenu::k_Copy_ToArc)
            name += ' ' + QtShellMenuText::Translate(QtShellMenuText::Archive);
        if (cmd == NDragMenu::k_Cancel)
            menu.addSeparator();
        menu.addAction(name)->setData(pair.command);
    }
    QAction *chosen = menu.exec({x, y});
    return chosen ? chosen->data().toUInt() : UInt32(NDragMenu::k_Cancel);
}
HRESULT QtFileManagerDrag::CompressFiles(CPanel &, const UString &folder, const UString &name,
                                         const UStringVector &paths, bool waitFinish) {
    QStringList inputs;
    FOR_VECTOR(i, paths)
    inputs.append(ToQString(paths[i]));
    QString error;
    auto *operation =
        window_.backend_->startGuiCompress(QFileInfo(ToQString(folder + name)).absoluteFilePath(),
                                           {}, true, inputs, false, true, error);
    const HRESULT launched = window_.observeGuiArchiveOperation(operation, error);
    if (!operation || !waitFinish)
        return launched;

    // PanelDrag keeps temporary sources alive until this call returns. Preserve
    // CompressCall's waitFinish branch while servicing the independent child.
    // Prevent manager teardown/reentrant commands from releasing that source.
    QtAppOperationState::CallScope call(window_.app_.QtOperations());
    QScopedValueRollback<bool> progressOwner(window_.sourceArchiveProgress_, true);
    QEventLoop wait;
    QtOperationResult result;
    connect(operation, &QtOperationLauncher::finished, &wait,
            [&](const QtOperationResult &finished) {
                result = finished;
                wait.quit();
            });
    wait.exec(QEventLoop::ExcludeUserInputEvents);
    using Outcome = QtOperationResult::Outcome;
    if (result.Status == Outcome::Cancelled)
        return E_ABORT;
    return result.Status == Outcome::Success ? S_OK : E_FAIL;
}
