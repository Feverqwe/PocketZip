#include "filemanager/window/mainwindow.h"
#include "ui/controls/qtapplicationkeys.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/dialogs/qtdialogscreenservices.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QShortcut>
#include <QStackedLayout>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace {
QString PaletteText(const char *text) {
    return QCoreApplication::translate("CommandPalette", text);
}

QString CommandLabel(const QAction &action) {
    static const QRegularExpression mnemonic(QStringLiteral("&&|&"));
    QString label;
    qsizetype start = 0;
    const QString text = action.text();
    auto matches = mnemonic.globalMatch(text);
    while (matches.hasNext()) {
        const auto match = matches.next();
        label += QStringView(text).sliced(start, match.capturedStart() - start);
        if (match.capturedLength() == 2)
            label += u'&';
        start = match.capturedEnd();
    }
    return label + QStringView(text).sliced(start);
}

struct PaletteCommand {
    QPointer<QAction> action;
    QString label;
    QString shortcut;
};

void CollectCommands(const QList<QAction *> &actions, const QString &prefix, QSet<QAction *> &seen,
                     QList<PaletteCommand> &commands, bool shortcutsOnly) {
    for (QAction *action : actions) {
        if (!action || action->isSeparator() || !action->isVisible() || seen.contains(action) ||
            (!shortcutsOnly &&
             (!action->isEnabled() || action->objectName() == "commandPaletteAction")))
            continue;
        const QString label = prefix + CommandLabel(*action);
        if (QMenu *menu = action->menu()) {
            CollectCommands(menu->actions(), label + QStringLiteral(" › "), seen, commands,
                            shortcutsOnly);
        } else if (!action->text().isEmpty() &&
                   (!shortcutsOnly || (!action->shortcut().isEmpty() &&
                                       !action->objectName().startsWith("openBookmark")))) {
            seen.insert(action);
            commands.append({action, label, action->shortcut().toString(QKeySequence::NativeText)});
        }
    }
}
} // namespace

void MainWindow::showCommandBrowser(bool shortcutsOnly) {
    if (QApplication::activeModalWidget() || app_.QtOperations().closed() ||
        app_.QtOperations().blocking() || app_.QtOperations().callActive() ||
        isPanelEditorFocused())
        return;
    refreshActions();
    QList<PaletteCommand> commands;
    QSet<QAction *> seen;
    CollectCommands(menuBar()->actions(), {}, seen, commands, shortcutsOnly);
    CollectCommands({foldersHistory_, findChild<QAction *>("focusPathAction")}, {}, seen, commands,
                    shortcutsOnly);
    if (shortcutsOnly) {
        const auto add = [&](const char *label, const QKeySequence &key) {
            commands.append({{}, PaletteText(label), key.toString(QKeySequence::NativeText)});
        };
        add("Switch file panel", QKeySequence(QtApplicationKeys::SwitchPanel));
        add("Open file context menu", QKeySequence(QtApplicationKeys::ContextMenu));
        add("Preview › Find", QKeySequence::keyBindings(QKeySequence::Find).value(0));
        add("Preview › Go to offset", QKeySequence(QtApplicationKeys::PreviewOffset));
        const auto first = openBookmarks_[0]->shortcut().toString(QKeySequence::NativeText);
        const auto last = openBookmarks_[9]->shortcut().toString(QKeySequence::NativeText);
        commands.append(
            {{}, PaletteText("Open numbered bookmark"), first + QStringLiteral(" … ") + last});
    }
    std::ranges::sort(commands, [](const auto &left, const auto &right) {
        return QString::localeAwareCompare(left.label, right.label) < 0;
    });

    QDialog dialog(this);
    dialog.setObjectName(shortcutsOnly ? "keyboardShortcuts" : "commandPalette");
    dialog.setWindowTitle(PaletteText(shortcutsOnly ? "Keyboard Shortcuts" : "Command Palette"));
    auto *buttons =
        shortcutsOnly ? new QDialogButtonBox(QDialogButtonBox::Close, &dialog) : nullptr;
    auto *layout = buttons ? QtCreateDialogLayout(dialog, *buttons)
                           : QtCreateDialogLayout(dialog, QtDialogContent::Fixed);
    auto *search = new QLineEdit(&dialog);
    search->setAccessibleName(PaletteText(shortcutsOnly ? "Search shortcuts" : "Search commands"));
    search->setPlaceholderText(search->accessibleName());
    layout->addWidget(search);
    auto *list = new QTreeWidget(&dialog);
    list->setAccessibleName(PaletteText("Commands"));
    list->setColumnCount(2);
    list->setHeaderLabels({PaletteText("Command"), PaletteText("Shortcut")});
    list->setHeaderHidden(!shortcutsOnly);
    list->setRootIsDecorated(false);
    list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    list->header()->setStretchLastSection(false);
    auto *results = new QStackedLayout;
    results->addWidget(list);
    auto *empty = new QtWrappingLabel(PaletteText("No matches"), &dialog);
    empty->setTextFormat(Qt::PlainText);
    empty->setWordWrap(true);
    empty->setAlignment(Qt::AlignCenter);
    results->addWidget(empty);
    layout->addLayout(results, 1);
    if (buttons) {
        buttons->button(QDialogButtonBox::Close)->setAutoDefault(false);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    }
    dialog.resize(520, 360);
    QtNormalizeDialogSize(dialog, true);

    for (qsizetype i = 0; i < commands.size(); ++i) {
        const auto &command = commands.at(i);
        auto *item = new QTreeWidgetItem(list, {command.label, command.shortcut});
        item->setToolTip(0, command.label);
        item->setData(0, Qt::UserRole, i);
    }
    const auto filter = [list, results, empty](const QString &query) {
        const auto words = query.split(u' ', Qt::SkipEmptyParts);
        QTreeWidgetItem *first = nullptr;
        for (int i = 0; i < list->topLevelItemCount(); ++i) {
            auto *item = list->topLevelItem(i);
            const auto label = item->text(0) + u' ' + item->text(1);
            const bool match = std::ranges::all_of(words, [&label](const QString &word) {
                return label.contains(word, Qt::CaseInsensitive);
            });
            item->setHidden(!match);
            if (match && !first)
                first = item;
        }
        list->setCurrentItem(first);
        results->setCurrentWidget(first ? static_cast<QWidget *>(list) : empty);
    };
    connect(search, &QLineEdit::textChanged, &dialog, filter);
    filter(search->text());
    for (const Qt::Key key : {Qt::Key_Up, Qt::Key_Down})
        new QShortcut(
            QKeySequence(key), search, list,
            [list, key] {
                if (auto *current = list->currentItem()) {
                    auto *next =
                        key == Qt::Key_Up ? list->itemAbove(current) : list->itemBelow(current);
                    if (next)
                        list->setCurrentItem(next);
                }
            },
            Qt::WidgetShortcut);
    QPointer<QAction> selected;
    const auto choose = [&](QTreeWidgetItem *item) {
        if (shortcutsOnly || !item || item->isHidden())
            return;
        selected = commands.at(item->data(0, Qt::UserRole).toLongLong()).action;
        if (selected)
            dialog.accept();
    };
    connect(search, &QLineEdit::returnPressed, &dialog, [&] { choose(list->currentItem()); });
    connect(list, &QTreeWidget::itemActivated, &dialog, choose);
    search->setFocus();
    if (dialog.exec() == QDialog::Accepted && selected && selected->isEnabled())
        selected->trigger();
}
