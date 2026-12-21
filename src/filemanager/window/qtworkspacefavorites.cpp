#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtfavoritestore.h"
#include "filemanager/window/qtmainwindowchrome.h"
#include "filemanager/window/qtwindowworkspace.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtmenutext.h"
#include "ui/dialogs/qtdialoglayout.h"
#include <QDialog>
#include <QDialogButtonBox>
#include <QHash>
#include <QListView>
#include <QStackedWidget>

void QtWindowWorkspace::AttachFavoritesMenu(QMenu &menu) {
    favoritesMenu_ = &menu;
    auto *manage = menu.addAction(QString());
    manage->setObjectName("manageFavoritesAction");
    manage->setMenuRole(QAction::NoRole);
    QtBindLocalText(manage, "QtWindowWorkspace",
                    QT_TRANSLATE_NOOP("QtWindowWorkspace", "Manage Favorites…"));
    connect(manage, &QAction::triggered, this, &QtWindowWorkspace::ShowFavoritesManager);
    auto *separator = menu.addSeparator();
    const auto update = [this, &menu, separator] {
        QHash<QString, QAction *> existing;
        for (auto *action : menu.actions())
            if (action->data().isValid())
                existing.insert(action->data().toString(), action);
        separator->setVisible(favorites_->rowCount() > 0);
        for (int row = 0; row < favorites_->rowCount(); ++row) {
            const auto entry = favorites_->Favorite(row);
            auto *action = existing.take(entry.id);
            if (!action) {
                action = menu.addAction(QString());
                action->setData(entry.id);
                action->setMenuRole(QAction::NoRole);
                connect(action, &QAction::triggered, this, [this, id = entry.id] {
                    const auto index = favorites_->IndexForId(id);
                    if (index.isValid())
                        OpenFavorite(favorites_->Favorite(index.row()));
                });
            }
            action->setText(QtLiteralMenuText(entry.label));
            action->setToolTip(QtLiteralToolTip(entry.path));
        }
        qDeleteAll(existing);
        RefreshFavoriteControls();
    };
    connect(favorites_, &QAbstractItemModel::rowsInserted, &menu, update);
    connect(favorites_, &QAbstractItemModel::rowsRemoved, &menu, update);
    connect(favorites_, &QAbstractItemModel::dataChanged, &menu, update);
    connect(&menu, &QMenu::aboutToShow, this, &QtWindowWorkspace::RefreshFavoriteControls);
    menu.setToolTipsVisible(true);
    update();
}

void QtWindowWorkspace::AttachFavoriteButton(unsigned panel, QHBoxLayout &layout) {
    auto *button = new QToolButton;
    button->setObjectName(QStringLiteral("panelFavoriteButton%1").arg(panel));
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::TabFocus);
    button->setCheckable(true);
    QtConfigureChromeToolButton(*button);
    button->setIcon(QtCommandSymbol(QtCommandIcon::Favorite, button));
    panels_[panel].favoriteButton = button;
    layout.addWidget(button);
    connect(button, &QToolButton::clicked, this, [this, panel] { ToggleFavorite(panel); });
}

void QtWindowWorkspace::RefreshFavoriteControls() {
    const auto &operations = window_.app_.QtOperations();
    const bool available = !operations.closed() && !operations.active();
    if (favoritesMenu_)
        for (auto *action : favoritesMenu_->actions())
            if (action->data().isValid())
                action->setEnabled(available);
    for (unsigned panel = 0; panel < panels_.size(); ++panel) {
        auto *button = panels_[panel].favoriteButton.data();
        if (!button)
            continue;
        const auto &location = panels_[panel].location;
        const bool saved =
            favorites_->IndexForLocation(location.path, location.nativePlaceIdentity).isValid();
        button->setChecked(saved);
        const auto label = saved ? tr("Remove from Favorites") : tr("Add to Favorites");
        button->setAccessibleName(label);
        button->setToolTip(label);
        const auto &ui = window_.panelUi_[panel];
        button->setEnabled(
            available && !ui.scanningDisk && !ui.scanningArchive &&
            (saved || (!ui.locationUnavailable &&
                       (!location.path.isEmpty() || !location.nativePlaceIdentity.isEmpty()))));
    }
}

void QtWindowWorkspace::ToggleFavorite(unsigned panel) {
    if (Ready()) {
        Capture(panel, false);
        const auto &location = panels_[panel].location;
        const auto index =
            favorites_->IndexForLocation(location.path, location.nativePlaceIdentity);
        if (index.isValid())
            favorites_->removeRow(index.row());
        else if (!window_.panelUi_[panel].locationUnavailable)
            favorites_->Add(location.path, {}, location.nativePlaceIdentity,
                            location.archiveLocation, location.diskFolder);
    }
    RefreshFavoriteControls();
}

void QtWindowWorkspace::ShowFavoritesManager() {
    if (favoritesManager_) {
        favoritesManager_->raise();
        favoritesManager_->activateWindow();
        return;
    }
    auto *dialog = new QDialog(&window_);
    favoritesManager_ = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setObjectName("favoritesManager");
    QtBindLocalText(dialog, "QtWindowWorkspace",
                    QT_TRANSLATE_NOOP("QtWindowWorkspace", "Manage Favorites"));

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    auto *remove = buttons->addButton(QString(), QDialogButtonBox::DestructiveRole);
    QtBindLocalText(remove, "QtWindowWorkspace",
                    QT_TRANSLATE_NOOP("QtWindowWorkspace", "Remove from Favorites"));
    remove->setAutoDefault(false);
    auto *layout = QtCreateDialogLayout(*dialog, *buttons);

    auto *list = new QListView(dialog);
    QtBindLocalText(list, "QtWindowWorkspace", QT_TRANSLATE_NOOP("QtWindowWorkspace", "Favorites"),
                    true);
    list->setModel(favorites_);
    list->setTextElideMode(Qt::ElideMiddle);
    auto *empty = new QLabel(dialog);
    QtBindLocalText(empty, "QtWindowWorkspace",
                    QT_TRANSLATE_NOOP("QtWindowWorkspace", "No favorites yet"));
    empty->setAlignment(Qt::AlignCenter);
    auto *contents = new QStackedWidget(dialog);
    contents->addWidget(list);
    contents->addWidget(empty);
    layout->addWidget(contents, 1);

    auto *path = new QtWrappingLabel(dialog);
    path->setTextFormat(Qt::PlainText);
    path->setWordWrap(true);
    path->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(path);

    const auto refresh = [this, contents, list, empty, remove, path] {
        contents->setCurrentWidget(favorites_->rowCount() > 0 ? static_cast<QWidget *>(list)
                                                              : empty);
        const auto selection = list->selectionModel()->selectedIndexes();
        remove->setEnabled(!selection.isEmpty());
        path->setText(selection.value(0).data(QtFavoriteStore::PathRole).toString());
        path->setVisible(!path->text().isEmpty());
    };
    connect(list->selectionModel(), &QItemSelectionModel::selectionChanged, dialog, refresh);
    connect(favorites_, &QAbstractItemModel::rowsInserted, dialog, refresh);
    connect(favorites_, &QAbstractItemModel::rowsRemoved, dialog, refresh);
    connect(remove, &QPushButton::clicked, dialog, [this, list] {
        const auto selection = list->selectionModel()->selectedIndexes();
        if (!selection.isEmpty())
            favorites_->removeRow(selection.first().row());
    });
    connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::close);
    refresh();
    dialog->resize(480, 320);
    dialog->show();
}

void QtWindowWorkspace::RefreshFavoriteLabels() { favorites_->RefreshLabels(); }

void QtWindowWorkspace::OpenFavorite(const QtFavorite &favorite) {
    if (!Ready())
        return;
    const unsigned panel = window_.projectedPanel_;
    const auto interaction = interactionRevision_;
    const auto failure = std::make_shared<QString>();
    const auto previous =
        !window_.projectedUi().locationUnavailable && window_.app_.Panels[panel].GetFolder()
            ? std::optional(CaptureVisit(panel))
            : std::nullopt;
    Navigate(
        [&]() -> HRESULT {
            if (favorite.diskFolder && !QFileInfo(QDir::cleanPath(favorite.path)).isDir())
                return S_FALSE;
            return OpenRecordedLocation(panel, favorite.path, favorite.nativeIdentity,
                                        favorite.archive, failure.get());
        },
        [this, panel, favorite, previous, interaction, failure](HRESULT result) {
            if (result == E_ABORT || window_.app_.QtOperations().closed())
                return;
            if (result == S_OK) {
                FocusListAfterLocationOpen(panel, interaction);
                return;
            }
            auto &location = panels_[panel].location;
            if (previous) {
                if (location.cursor < 0) {
                    location.visits.push_back(*previous);
                    location.cursor = 0;
                } else if (location.visits[location.cursor].SameLocation(*previous))
                    location.visits[location.cursor] = *previous;
            }
            location.nativePlaceIdentity = favorite.nativeIdentity;
            location.archiveLocation = favorite.archive;
            location.diskFolder = favorite.diskFolder;
            CompleteLocationOpen(panel, favorite.path, result, *failure);
            window_.refreshActions();
            FocusListAfterLocationOpen(panel, interaction);
        });
}
