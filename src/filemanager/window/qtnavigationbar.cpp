#include "filemanager/window/qtnavigationbar.h"
#include "filemanager/window/qtmainwindowchrome.h"
#include "filemanager/window/qtworkspacetheme.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtapplicationkeys.h"
#include "ui/controls/qtmenutext.h"
#include "ui/theme/qtcommandicons.h"
#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QCompleter>
#include <QDir>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QStackedWidget>
#include <QStringListModel>
#include <QTimer>
#include <QToolButton>

namespace {
class AddressButton : public QToolButton {
  public:
    explicit AddressButton(QWidget *parent) : QToolButton(parent) {
        setAutoRaise(true);
        QtConfigureChromeToolButton(*this, QtChromeButtonSurface::AddressBar);
        setFocusPolicy(Qt::TabFocus);
    }

    std::function<void()> openFolders;

  protected:
    void keyPressEvent(QKeyEvent *event) override {
        if (event->key() == Qt::Key_Down && openFolders) {
            if (!event->isAutoRepeat())
                openFolders();
            return;
        }
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            if (!event->isAutoRepeat())
                click();
            return;
        }
        QToolButton::keyPressEvent(event);
    }
};
} // namespace

class QtNavigationBar::CrumbButton final : public AddressButton {
    QString label_;

    int Padding() const { return 12 + (icon().isNull() ? 0 : 20); }

  public:
    CrumbButton(const QString &label, QWidget *parent)
        : AddressButton(parent), label_(QtSingleLineCaption(label)) {
        setText(QtLiteralMenuText(label_));
    }
    int FullWidth() const { return qMax(20, fontMetrics().horizontalAdvance(label_) + Padding()); }
    void FitWidth(int available) {
        const int width = qBound(20, available, FullWidth());
        setFixedWidth(width);
        const QString caption =
            width == FullWidth()
                ? label_
                : fontMetrics().elidedText(label_, Qt::ElideMiddle, qMax(0, width - Padding()));
        const QString text = QtLiteralMenuText(caption);
        if (this->text() != text)
            setText(text);
    }
};

QtNavigationRow::QtNavigationRow(QWidget *parent) : QWidget(parent) {
    QtWorkspaceTheme::pane(*this);
}

void QtNavigationRow::SetActivePane(bool active) {
    if (active_ == active)
        return;
    active_ = active;
    update();
}

void QtNavigationRow::paintEvent(QPaintEvent *) {
    if (active_) {
        QPainter painter(this);
        painter.fillRect(0, height() - 2, width(), 2, QtWorkspaceTheme::colors().accent);
    }
}

QtNavigationBar::QtNavigationBar(QComboBox &address, std::function<void(const QString &)> navigate,
                                 QWidget *parent, std::function<void()> beginEdit)
    : QWidget(parent), address_(address), stack_(new QStackedWidget(this)),
      crumbs_(new QWidget(stack_)), layout_(new QHBoxLayout(crumbs_)),
      navigate_(std::move(navigate)), beginEdit_(std::move(beginEdit)) {
    setMinimumWidth(80);
    setMinimumHeight(QtWorkspaceTheme::metric(*this, 32));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto *outer = new QHBoxLayout(this);
    outer->setContentsMargins(1, 1, 1, 1);
    outer->setSpacing(0);
    layout_->setContentsMargins(4, 0, 4, 0);
    layout_->setSpacing(2);
    stack_->addWidget(crumbs_);
    stack_->addWidget(&address_);
    stack_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    outer->addWidget(stack_);
    address_.lineEdit()->installEventFilter(this);
    SetLocation({});
}

void QtNavigationBar::SetFolderBrowser(
    std::function<QtNavigationFolders(const QString &, bool)> browse) {
    browse_ = std::move(browse);
    suggestions_ = new QStringListModel(this);
    completion_ = new QCompleter(suggestions_, this);
    completion_->setWidget(address_.lineEdit());
    completion_->setCompletionMode(QCompleter::UnfilteredPopupCompletion);
    completionDelay_ = new QTimer(this);
    completionDelay_->setSingleShot(true);
    completionDelay_->setInterval(120);
    connect(completionDelay_, &QTimer::timeout, this, &QtNavigationBar::CompletePath);
    connect(address_.lineEdit(), &QLineEdit::textEdited, this, [this] {
        completion_->popup()->hide();
        completionDelay_->start();
    });
    connect(completion_, qOverload<const QString &>(&QCompleter::activated), this,
            [this](const QString &path) {
                auto *line = address_.lineEdit();
                line->selectAll();
                line->insert(path);
                completionDelay_->stop();
            });
    Rebuild();
}

void QtNavigationBar::CompletePath() {
    auto *line = address_.lineEdit();
    if (stack_->currentWidget() != &address_ || !line->hasFocus() || line->hasSelectedText() ||
        line->cursorPosition() != line->text().size() || address_.view()->isVisible())
        return;
    const QString text = QDir::fromNativeSeparators(line->text());
    if (text.isEmpty() || text.contains(QChar::Null))
        return;
    const auto slash = text.lastIndexOf(u'/');
    QString prefix = text.mid(slash + 1);
    if (slash > 0 && text[slash - 1] == u' ' && prefix.startsWith(u' '))
        prefix.removeFirst();
    const auto folders = browse_(text.left(slash + 1), false);
    if (!folders)
        return;
    QStringList matches;
    for (const auto &folder : *folders) {
        if (folder.label.startsWith(prefix, Qt::CaseInsensitive) && folder.target != line->text())
            matches.append(folder.target);
        if (matches.size() == 50)
            break;
    }
    if (!matches.isEmpty()) {
        suggestions_->setStringList(matches);
        completion_->complete();
    }
}

void QtNavigationBar::paintEvent(QPaintEvent *) {
    const auto c = QtWorkspaceTheme::colors();
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(c.stroke);
    painter.setBrush(c.surface);
    painter.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 4, 4);
}

void QtNavigationBar::SetLocation(const QString &path,
                                  const std::vector<QtAddressSegment> &segments) {
    const QString rootLabel = QCoreApplication::translate("QtWindowWorkspace", "Locations");
    if (path_ == path && segments_ == segments && rootLabel_ == rootLabel && layout_->count())
        return;
    if (completion_ && path_ != path) {
        completionDelay_->stop();
        completion_->popup()->hide();
    }
    path_ = path;
    segments_ = segments;
    setToolTip(QtLiteralToolTip(path));
    rootLabel_ = rootLabel;
    Rebuild();
}

void QtNavigationBar::Rebuild() {
    while (auto *item = layout_->takeAt(0)) {
        if (item->widget()) {
            item->widget()->hide();
            item->widget()->deleteLater();
        }
        delete item;
    }
    crumbButtons_.clear();
    ancestors_ = new AddressButton(crumbs_);
    ancestors_->setText(QStringLiteral("…"));
    ancestors_->setProperty("languageToolTip", true);
    QtBindLocalText(ancestors_, "QtNavigationBar",
                    QT_TRANSLATE_NOOP("QtNavigationBar", "Parent folders"), true);
    ancestors_->setPopupMode(QToolButton::InstantPopup);
    auto *menu = new QMenu(ancestors_);
    ancestors_->setMenu(menu);
    layout_->addWidget(ancestors_);
    const auto add = [this, menu](const QString &label, const QString &target, bool archive,
                                  bool current, const QString &next) {
        auto *button = new CrumbButton(label, crumbs_);
        if (current)
            button->setFont(QtUiTheme::emphasizedText(button->font()));
        button->setToolTip(QtLiteralToolTip(target));
        button->setAccessibleName(target);
        connect(button, &QToolButton::clicked, this, [this, target] { navigate_(target); });
        layout_->addWidget(button);
        auto *arrow = new AddressButton(crumbs_);
        arrow->setObjectName(QStringLiteral("breadcrumbFoldersButton"));
        arrow->setText(QStringLiteral("›"));
        arrow->setFont(QtUiTheme::emphasizedText(arrow->font()));
        arrow->setFixedWidth(QtWorkspaceTheme::metric(*arrow, 21));
        const QString description = tr("Show subfolders of %1").arg(QtSingleLineCaption(label));
        arrow->setAccessibleName(description);
        arrow->setToolTip(QtLiteralToolTip(description));
        if (browse_) {
            arrow->openFolders = [this, arrow, target, next] { ShowFolders(*arrow, target, next); };
            button->openFolders = arrow->openFolders;
            connect(arrow, &QToolButton::clicked, this, arrow->openFolders);
        }
        layout_->addWidget(arrow);
        auto *ancestor = menu->addAction(QtLiteralMenuText(label));
        ancestor->setToolTip(QtLiteralToolTip(target));
        connect(ancestor, &QAction::triggered, this, [this, target] { navigate_(target); });
        if (archive) {
            ancestor->setIcon(QtCommandSymbol(QtCommandIcon::Archive));
            button->setIcon(QtCommandSymbol(QtCommandIcon::Archive, this));
            button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        }
        crumbButtons_.push_back({button, arrow, ancestor});
    };
    if (segments_.empty())
        add(path_.isEmpty() ? rootLabel_ : path_, path_, false, true, {});
    for (size_t i = 0; i < segments_.size(); ++i) {
        const auto &segment = segments_[i];
        const QString target = QString::fromWCharArray(segment.target);
        const QString label =
            segment.label.IsEmpty() ? QStringLiteral("/") : QString::fromWCharArray(segment.label);
        const bool current = i + 1 == segments_.size();
        add(label, target, segment.kind == QtAddressSegmentKind::Archive, current,
            current ? QString() : QString::fromWCharArray(segments_[i + 1].target));
    }
    auto *edit = new AddressButton(crumbs_);
    edit->setObjectName("editLocationButton");
    edit->setIcon(QtCommandSymbol(QtCommandIcon::EditLocation, this));
    QtBindLocalText(edit, "QtNavigationBar", QT_TRANSLATE_NOOP("QtNavigationBar", "Edit location"),
                    true);
    edit->setProperty(
        "languageToolTipSuffix",
        QStringLiteral(" (%1)").arg(
            QKeySequence(QtApplicationKeys::EditPath).toString(QKeySequence::NativeText)));
    QtBindLocalToolTip(edit, "QtNavigationBar",
                       QT_TRANSLATE_NOOP("QtNavigationBar", "Edit location"));
    connect(edit, &QToolButton::clicked, this, &QtNavigationBar::Edit);
    editArea_ = new QWidget(crumbs_);
    editArea_->setCursor(Qt::IBeamCursor);
    editArea_->installEventFilter(this);
    layout_->addWidget(editArea_, 1);
    layout_->addWidget(edit);
    edit_ = edit;
    edit_->show();
    if (browse_) {
        const auto margins = layout_->contentsMargins();
        const auto frame = this->layout()->contentsMargins();
        const int controls = edit_->sizeHint().width() + ancestors_->sizeHint().width() +
                             crumbButtons_.back().arrow->width();
        setMinimumWidth(frame.left() + frame.right() + margins.left() + margins.right() +
                        controls + 20 + 4 * layout_->spacing());
    }
    FitCrumbs();
}

void QtNavigationBar::ShowFolders(QToolButton &arrow, const QString &target, const QString &next) {
    const QPointer<QToolButton> anchor(&arrow);
    const auto folders = browse_(target, true);
    if (!anchor || !anchor->isVisible())
        return;
    auto *menu = new QMenu(anchor);
    anchor->setDown(true);
    connect(menu, &QMenu::aboutToHide, anchor, [anchor] { anchor->setDown(false); });
    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
    if (!folders || folders->isEmpty()) {
        auto *message = menu->addAction(folders ? tr("No subfolders") : tr("Folder unavailable"));
        message->setEnabled(false);
    } else {
        const QString currentBranch = next.isEmpty() ? QString() : QDir::cleanPath(next);
        for (const auto &folder : *folders) {
            auto *action = menu->addAction(QtLiteralMenuText(QtSingleLineCaption(folder.label)));
            if (QDir::cleanPath(folder.target) == currentBranch) {
                action->setCheckable(true);
                action->setChecked(true);
            }
            connect(action, &QAction::triggered, this,
                    [this, path = folder.target] { navigate_(path); });
        }
    }
    menu->popup(anchor->mapToGlobal(QPoint(0, anchor->height())));
}

void QtNavigationBar::FitCrumbs() {
    if (crumbButtons_.empty())
        return;
    const int spacing = layout_->spacing();
    const int arrowWidth = browse_ ? crumbButtons_.front().arrow->width() + spacing : 0;
    const int segmentSpacing = arrowWidth + spacing;
    const auto outerMargins = layout()->contentsMargins();
    const auto innerMargins = layout_->contentsMargins();
    const int available = width() - outerMargins.left() - outerMargins.right() -
                          innerMargins.left() - innerMargins.right() - edit_->sizeHint().width() -
                          2 * spacing;
    int used = -spacing;
    for (const auto &crumb : crumbButtons_)
        used += segmentSpacing + crumb.button->FullWidth();

    size_t first = 0;
    QIcon hiddenArchive;
    if (used > available && crumbButtons_.size() > 1) {
        // Reserve the menu and its separator before fitting the visible suffix.
        ancestors_->setIcon({});
        used += ancestors_->sizeHint().width() + spacing;
        while (used > available && first + 1 < crumbButtons_.size()) {
            const auto &crumb = crumbButtons_[first++];
            used -= segmentSpacing + crumb.button->FullWidth();
            if (hiddenArchive.isNull() && !crumb.ancestor->icon().isNull()) {
                used -= ancestors_->sizeHint().width();
                hiddenArchive = crumb.ancestor->icon();
                ancestors_->setIcon(hiddenArchive);
                used += ancestors_->sizeHint().width();
            }
        }
    }
    ancestors_->setIcon(hiddenArchive);
    ancestors_->setVisible(first != 0);
    for (size_t i = 0; i < crumbButtons_.size(); ++i) {
        const auto &crumb = crumbButtons_[i];
        if (i >= first) {
            const int excess = i + 1 == crumbButtons_.size() ? qMax(0, used - available) : 0;
            crumb.button->FitWidth(crumb.button->FullWidth() - excess);
        }
        crumb.button->setVisible(i >= first);
        crumb.arrow->setVisible(i >= first && bool(browse_));
        crumb.ancestor->setVisible(i < first);
    }
    layout_->activate();
}

void QtNavigationBar::resizeEvent(QResizeEvent *event) {
    QWidget::resizeEvent(event);
    FitCrumbs();
}

void QtNavigationBar::Edit() {
    if (beginEdit_)
        beginEdit_();
    ResumeEditing();
    address_.lineEdit()->setFocus();
    address_.lineEdit()->selectAll();
}

void QtNavigationBar::ResumeEditing() {
    stack_->setCurrentWidget(&address_);
    if (window()->isActiveWindow())
        address_.lineEdit()->setFocus();
}

void QtNavigationBar::FinishEditing() {
    if (completion_) {
        completionDelay_->stop();
        completion_->popup()->hide();
    }
    stack_->setCurrentWidget(crumbs_);
}

bool QtNavigationBar::eventFilter(QObject *object, QEvent *event) {
    if (object == editArea_ && event->type() == QEvent::MouseButtonPress &&
        static_cast<QMouseEvent *>(event)->button() == Qt::LeftButton) {
        Edit();
        return true;
    }
    if (object == address_.lineEdit() && event->type() == QEvent::FocusIn)
        stack_->setCurrentWidget(&address_);
    if (object == address_.lineEdit() && event->type() == QEvent::FocusOut)
        QTimer::singleShot(0, this, [this] {
            if (window()->isActiveWindow() && !QApplication::activeModalWidget() &&
                !address_.hasFocus() && !address_.lineEdit()->hasFocus() &&
                !address_.view()->isVisible() &&
                (!completion_ || !completion_->popup()->isVisible()))
                FinishEditing();
        });
    return QWidget::eventFilter(object, event);
}
