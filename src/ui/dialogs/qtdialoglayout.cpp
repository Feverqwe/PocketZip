#include "ui/dialogs/qtdialoglayout.h"
#include "ui/dialogs/qtdialogsurface.h"
#include "ui/theme/qtuitheme.h"
#include <QAbstractButton>
#include <QAbstractTextDocumentLayout>
#include <QDialog>
#include <QEvent>
#include <QFormLayout>
#include <QPainter>
#include <QProxyStyle>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>
#include <QTextDocument>
#include <QTextOption>
#include <QVBoxLayout>
#include <QWidget>
#include <QWindow>
#include <QtMath>
#include <memory>

namespace {
class NonOverlayScrollStyle final : public QProxyStyle {
  public:
    int styleHint(StyleHint hint, const QStyleOption *option, const QWidget *widget,
                  QStyleHintReturn *data) const override {
        return hint == SH_ScrollBar_Transient ? false
                                              : QProxyStyle::styleHint(hint, option, widget, data);
    }

    int pixelMetric(PixelMetric metric, const QStyleOption *option,
                    const QWidget *widget) const override {
        return metric == PM_ScrollView_ScrollBarOverlap
                   ? 0
                   : QProxyStyle::pixelMetric(metric, option, widget);
    }
};

bool WrapPlainText(const QLabel &label) {
    return label.wordWrap() && label.textFormat() == Qt::PlainText && !label.text().isEmpty() &&
           !label.buddy() && label.frameWidth() == 0 && label.margin() == 0 &&
           label.indent() <= 0 &&
           !(label.textInteractionFlags() &
             (Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard));
}

std::unique_ptr<QTextDocument> WrappedDocument(const QLabel &label, int width) {
    auto document = std::make_unique<QTextDocument>();
    document->documentLayout()->setPaintDevice(const_cast<QLabel *>(&label));
    document->setDocumentMargin(0);
    document->setDefaultFont(label.font());
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    auto direction = Qt::LeftToRight;
    if (label.text().isRightToLeft())
        direction = Qt::RightToLeft;
    option.setTextDirection(direction);
    option.setAlignment(QStyle::visualAlignment(direction, label.alignment()) &
                        Qt::AlignHorizontal_Mask);
    document->setDefaultTextOption(option);
    document->setPlainText(label.text());
    document->setTextWidth(qMax(1, width));
    return document;
}

class DialogBody final : public QWidget {
  public:
    using QWidget::QWidget;
    int heightForWidth(int width) const override {
        const int minimum = layout() ? layout()->minimumHeightForWidth(width) : -1;
        return minimum >= 0 ? minimum : QWidget::heightForWidth(width);
    }
};

class DialogBodySpacer final : public QSpacerItem {
  public:
    explicit DialogBodySpacer(QLayout &content)
        : QSpacerItem(0, 0, QSizePolicy::Minimum, QSizePolicy::Expanding), content_(content) {}

    QSize maximumSize() const override {
        return contentExpands() ? QSize(0, 0) : QSpacerItem::maximumSize();
    }

    Qt::Orientations expandingDirections() const override {
        return contentExpands() ? Qt::Orientations{} : Qt::Vertical;
    }

  private:
    bool contentExpands() const { return content_.expandingDirections().testFlag(Qt::Vertical); }

    const QLayout &content_;
};

class DialogForm final : public QFormLayout {
  public:
    using QFormLayout::QFormLayout;
    void setGeometry(const QRect &rect) override {
        int labelWidth = 0;
        int fieldWidth = 0;
        for (int row = 0; row < rowCount(); ++row) {
            const auto *label = itemAt(row, LabelRole);
            const auto *field = itemAt(row, FieldRole);
            if (label && field && !label->isEmpty() && !field->isEmpty()) {
                const auto *caption = qobject_cast<const QLabel *>(label->widget());
                const int width = caption ? caption->fontMetrics()
                                                    .size(Qt::TextShowMnemonic, caption->text())
                                                    .width() +
                                                caption->contentsMargins().left() +
                                                caption->contentsMargins().right() +
                                                2 * caption->margin()
                                          : label->sizeHint().width();
                labelWidth = qMax(labelWidth, width);
                const int minimum = field->minimumSize().width();
                const int extra = caption ? 10 * caption->fontMetrics().averageCharWidth() : 0;
                // Preserve some editing space beyond the native minimum. In a
                // compound path field that minimum may mostly be the Browse button.
                const int usableWidth = qBound(minimum, field->sizeHint().width(), minimum + extra);
                fieldWidth = qMax(fieldWidth, usableWidth);
            }
        }
        const int availableWidth = rect.marginsRemoved(contentsMargins()).width();
        const int spacing = qMax(0, horizontalSpacing());
        const auto policy =
            availableWidth < labelWidth + spacing + fieldWidth ? WrapAllRows : WrapLongRows;
        if (rowWrapPolicy() != policy)
            setRowWrapPolicy(policy);
        // A wrapped label can still be assigned its natural width by the form.
        const int captionMaximum =
            policy == WrapAllRows ? qMax(0, availableWidth) : QWIDGETSIZE_MAX;
        for (int row = 0; row < rowCount(); ++row)
            if (auto *label = itemAt(row, LabelRole)) {
                if (auto *caption = label->widget(); caption) {
                    if (caption->maximumWidth() != captionMaximum)
                        caption->setMaximumWidth(captionMaximum);
                    if (auto *text = qobject_cast<QLabel *>(caption);
                        text && text->wordWrap() != (policy == WrapAllRows))
                        text->setWordWrap(policy == WrapAllRows);
                }
            }
        QFormLayout::setGeometry(rect);
    }
};

class DialogContentScroll final : public QScrollArea {
    const bool keyboardScrollable_;

    int scrollbarExtent() const {
        const auto *bar = verticalScrollBar();
        return qMax(bar->sizeHint().width(),
                    style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, bar));
    }

    bool eventFilter(QObject *object, QEvent *event) override {
        const bool result = QScrollArea::eventFilter(object, event);
        if (object == widget() && event->type() == QEvent::LayoutRequest) {
            // Disclosures and live translation can change the content minimum
            // after show. Propagate it to the enclosing form before clipping.
            updateGeometry();
            if (window()->layout())
                window()->layout()->invalidate();
        }
        return result;
    }
    void updateScrollbarSpace() {
        auto *bar = verticalScrollBar();
        int overlap = style()->pixelMetric(QStyle::PM_ScrollView_ScrollBarOverlap, nullptr, bar);
        if (style()->styleHint(QStyle::SH_ScrollBar_Transient, nullptr, bar))
            overlap = qMax(overlap, scrollbarExtent());
        const bool canScroll = bar->maximum() > bar->minimum();
        const int space = canScroll ? qMax(0, overlap) : 0;
        if (keyboardScrollable_)
            setFocusPolicy(canScroll ? Qt::TabFocus : Qt::NoFocus);
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        const QMargins margins(rtl ? space : 0, 0, rtl ? 0 : space, 0);
        if (viewportMargins() != margins)
            setViewportMargins(margins);
    }
    void changeEvent(QEvent *event) override {
        QScrollArea::changeEvent(event);
        if (event->type() == QEvent::StyleChange || event->type() == QEvent::FontChange ||
            event->type() == QEvent::LayoutDirectionChange)
            updateScrollbarSpace();
    }

  public:
    DialogContentScroll(QWidget *parent, bool keyboardScrollable)
        : QScrollArea(parent), keyboardScrollable_(keyboardScrollable) {
        connect(verticalScrollBar(), &QScrollBar::rangeChanged, this,
                [this] { updateScrollbarSpace(); }, Qt::QueuedConnection);
    }
    QSize minimumSizeHint() const override {
        QSize hint = QScrollArea::minimumSizeHint();
        if (!widget())
            return hint;
        const int contentWidth = widget()->minimumSizeHint().width() +
                                 2 * frameWidth() + scrollbarExtent();
        const int workWidth = window()->screen()->availableGeometry().width() -
                              2 * QtUiTheme::dialogInset -
                              (window()->frameGeometry().width() - window()->width());
        hint.setWidth(qMax(hint.width(), qMin(contentWidth, workWidth)));
        return hint;
    }

    QSize sizeHint() const override {
        if (!widget())
            return QScrollArea::sizeHint();
        return (widget()->minimumSizeHint() + QSize(frameWidth() * 2, frameWidth() * 2))
            .expandedTo(minimumSizeHint());
    }
};

class DialogHeightController final : public QObject {
    QWidget &window_;
    const bool compact_;
    int userHeight_ = 0;
    bool pending_ = false;
    bool fitting_ = false;
    bool fitted_ = false;
    bool firstFramePending_ = false;
    QMetaObject::Connection workAreaConnection_;

    void watchScreen(QScreen *screen) {
        disconnect(workAreaConnection_);
        if (screen)
            workAreaConnection_ = connect(screen, &QScreen::availableGeometryChanged, this,
                                          &DialogHeightController::workAreaChanged);
        workAreaChanged();
    }

    void workAreaChanged() {
        firstFramePending_ = true;
        if (auto *scroll = window_.findChild<QScrollArea *>("dialogContentScroll",
                                                           Qt::FindDirectChildrenOnly))
            scroll->updateGeometry();
        schedule();
    }

    bool eventFilter(QObject *, QEvent *event) override {
        const auto type = event->type();
        if (type == QEvent::Show) {
            // Qt delivers this before mapping the native window. Measure the
            // body now, then settle any decoration or sheet offset once shown.
            firstFramePending_ = true;
            fit();
            if (auto *handle = window_.windowHandle()) {
                connect(handle, &QWindow::screenChanged, this,
                        &DialogHeightController::watchScreen, Qt::UniqueConnection);
                watchScreen(handle->screen());
            }
        }
        if (type == QEvent::WindowStateChange)
            firstFramePending_ = true;
        if (type == QEvent::Resize && !fitting_ && window_.isVisible() &&
            !window_.isMaximized() && !window_.isFullScreen()) {
            const auto *resize = static_cast<QResizeEvent *>(event);
            if (fitted_ && !compact_ && !firstFramePending_ &&
                resize->size().height() != resize->oldSize().height())
                userHeight_ = resize->size().height();
        }
        if (!fitting_ && (type == QEvent::Show || type == QEvent::LayoutRequest ||
                          type == QEvent::FontChange || type == QEvent::LanguageChange ||
                          type == QEvent::WindowStateChange || type == QEvent::Resize))
            schedule();
        return false;
    }

  public:
    DialogHeightController(QWidget &window, bool compact)
        : QObject(&window), window_(window), compact_(compact) {
        window_.setProperty("dialogHeightController",
                            QVariant::fromValue(static_cast<QObject *>(this)));
        window_.installEventFilter(this);
    }

    void fit(bool beforeShow = false);
    void refitForNewContent() {
        userHeight_ = 0;
        firstFramePending_ = true;
        schedule();
    }
    void schedule() {
        if (pending_)
            return;
        pending_ = true;
        QMetaObject::invokeMethod(this, [this] {
            pending_ = false;
            fit();
            firstFramePending_ = false;
        }, Qt::QueuedConnection);
    }
};

DialogHeightController *HeightController(QWidget &window) {
    return static_cast<DialogHeightController *>(
        window.property("dialogHeightController").value<QObject *>());
}
} // namespace

static QVBoxLayout *CreateDialogLayout(QWidget &window, QWidget *footer, QtDialogContent mode) {
    QtApplyDialogSurface(window);
    auto *frame = new QVBoxLayout(&window);
    constexpr int inset = QtUiTheme::dialogInset;
    frame->setContentsMargins(inset, inset, inset, inset);
    frame->setSpacing(QtUiTheme::sectionSpacing);
    auto *content = new QVBoxLayout;
    content->setSpacing(QtUiTheme::relatedSpacing);
    if (mode != QtDialogContent::Fixed) {
        auto *body = new DialogBody(&window);
        content->setContentsMargins(0, 0, 0, 0);
        auto *bodyLayout = new QVBoxLayout(body);
#ifdef Q_OS_MACOS
        // Cocoa draws the focus frame outside the control, in the viewport.
        // Keep room for it even when the form is scrolled to either end.
        const int focusHorizontal =
            body->style()->pixelMetric(QStyle::PM_FocusFrameHMargin, nullptr, body);
        const int focusVertical =
            body->style()->pixelMetric(QStyle::PM_FocusFrameVMargin, nullptr, body);
        bodyLayout->setContentsMargins(focusHorizontal, focusVertical,
                                       focusHorizontal, focusVertical);
#else
        bodyLayout->setContentsMargins(0, 0, 0, 0);
#endif
        bodyLayout->setSpacing(0);
        bodyLayout->setSizeConstraint(QLayout::SetMinAndMaxSize);
        bodyLayout->addLayout(content);
        // Keep forms top-aligned and let expanding views fill the viewport.
        bodyLayout->addSpacerItem(new DialogBodySpacer(*content));
        auto *scroll =
            new DialogContentScroll(&window, mode == QtDialogContent::KeyboardScrollable);
        scroll->setObjectName("dialogContentScroll");
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scroll->setFocusPolicy(Qt::NoFocus);
        scroll->setWidget(body);
        frame->addWidget(scroll, 1);
    } else {
        frame->addLayout(content, 1);
    }
    if (footer)
        frame->addWidget(footer);
    return content;
}

QVBoxLayout *QtCreateDialogLayout(QWidget &window, QWidget &footer, QtDialogContent mode) {
    return CreateDialogLayout(window, &footer, mode);
}

QVBoxLayout *QtCreateDialogLayout(QWidget &window, QtDialogContent mode) {
    return CreateDialogLayout(window, nullptr, mode);
}

QFormLayout *QtCreateDialogForm(QWidget *parent) {
    auto *form = new DialogForm(parent);
    if (!parent)
        form->setContentsMargins(0, 0, 0, 0);
    form->setLabelAlignment(Qt::AlignLeading | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    return form;
}

void QtKeepScrollBarsOutside(QAbstractScrollArea &area) {
    auto *style = new NonOverlayScrollStyle;
    style->setParent(&area);
    area.setStyle(style);
    area.verticalScrollBar()->setStyle(style);
    area.horizontalScrollBar()->setStyle(style);
}

static void FitScrollableDialog(QWidget &window, int userHeight, bool compact = false) {
    auto *scroll = window.findChild<QScrollArea *>("dialogContentScroll",
                                                   Qt::FindDirectChildrenOnly);
    if (!scroll || !scroll->widget() || window.isMaximized() || window.isFullScreen())
        return;
    const QRect workArea = window.screen()->availableGeometry();
    const QRect frame = window.frameGeometry();
    const QSize decorations = frame.size() - window.size();
    if (workArea.isValid() && window.width() + decorations.width() > workArea.width())
        window.resize(workArea.width() - decorations.width(), window.height());

    window.layout()->activate();
    auto *body = scroll->widget();
    body->layout()->activate();
    const int bodyWidth = scroll->contentsRect().width();
    const int bodyHeight = qMax(body->heightForWidth(bodyWidth),
                               body->minimumSizeHint().height());

    bool sheet = false;
#ifdef Q_OS_MACOS
    sheet = window.parentWidget() &&
            (window.windowType() == Qt::Sheet || window.windowModality() == Qt::WindowModal);
#endif
    const auto *handle = window.windowHandle();
    const bool nativeVisible = handle && handle->isVisible();
    int maximumHeight = QWIDGETSIZE_MAX;
    if (workArea.isValid()) {
        int workHeight = workArea.height();
        if (sheet && nativeVisible)
            workHeight = workArea.bottom() + 1 - qMax(frame.top(), workArea.top());
        maximumHeight = workHeight - decorations.height();
    }
    const int horizontalBar = scroll->horizontalScrollBar()->isVisible()
                                  ? scroll->horizontalScrollBar()->height()
                                  : 0;
    const int naturalHeight = scroll->isHidden()
                                  ? window.layout()->minimumSize().height()
                                  : bodyHeight + window.height() - scroll->height() + horizontalBar;
    const int wanted = userHeight > 0 ? userHeight : naturalHeight;
    const int height = qMax(window.minimumSizeHint().height(), qMin(maximumHeight, wanted));
    if (compact) {
        if (window.minimumHeight() != height || window.maximumHeight() != height) {
            window.setMinimumHeight(qMin(window.minimumHeight(), height));
            window.setMaximumHeight(height);
            window.setMinimumHeight(height);
        }
    } else {
        window.resize(window.width(), height);
    }
    if (nativeVisible && workArea.isValid() && !sheet) {
        const QRect resized = window.frameGeometry();
        const int x = qBound(workArea.left(), resized.left(),
                             qMax(workArea.left(), workArea.right() + 1 - resized.width()));
        const int y = qBound(workArea.top(), resized.top(),
                             qMax(workArea.top(), workArea.bottom() + 1 - resized.height()));
        if (QPoint(x, y) != resized.topLeft())
            window.move(window.pos() + QPoint(x, y) - resized.topLeft());
    }
}

void DialogHeightController::fit(bool beforeShow) {
    if ((!window_.isVisible() && !beforeShow) || fitting_)
        return;
    fitting_ = true;
    FitScrollableDialog(window_, userHeight_, compact_);
    fitted_ = true;
    fitting_ = false;
}

void QtFitScrollableDialog(QWidget &window) {
    if (auto *controller = HeightController(window))
        controller->fit(true);
    else
        FitScrollableDialog(window, 0);
}

void QtTrackScrollableDialogHeight(QWidget &window) {
    if (!HeightController(window))
        (new DialogHeightController(window, false))->schedule();
}

void QtRefitDialogForNewContent(QWidget &window) {
    if (auto *controller = HeightController(window))
        controller->refitForNewContent();
}

void QtRefitDialogOnToggle(QWidget &window, QAbstractButton &toggle) {
    QtTrackScrollableDialogHeight(window);
    QObject::connect(&toggle, &QAbstractButton::toggled, &window,
                     [&window] { HeightController(window)->schedule(); });
}

void QtKeepScrollableDialogCompact(QWidget &window) {
    if (!HeightController(window))
        (new DialogHeightController(window, true))->schedule();
}

void QtSizeIconButton(QPushButton &button) {
    const QSize native = button.sizeHint();
    button.setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    button.setFixedWidth(qMax(native.width(), native.height()));
}

void QtUseContextDialogModality(QDialog &dialog) {
#ifdef Q_OS_MACOS
    if (dialog.parentWidget())
        dialog.setWindowModality(Qt::WindowModal);
#else
    Q_UNUSED(dialog);
#endif
}

QSize QtWrappingLabel::minimumSizeHint() const {
    QSize hint = QLabel::minimumSizeHint();
    if (WrapPlainText(*this))
        hint.setWidth(qMin(hint.width(), fontMetrics().maxWidth() + contentsMargins().left() +
                                             contentsMargins().right()));
    if (wordWrap() && testAttribute(Qt::WA_Resized))
        hint.setHeight(qMax(hint.height(), heightForWidth(width())));
    return hint;
}

int QtWrappingLabel::heightForWidth(int width) const {
    if (!WrapPlainText(*this))
        return QLabel::heightForWidth(width);
    const auto margins = contentsMargins();
    return qCeil(
               WrappedDocument(*this, width - margins.left() - margins.right())->size().height()) +
           margins.top() + margins.bottom();
}

void QtWrappingLabel::paintEvent(QPaintEvent *event) {
    if (!WrapPlainText(*this)) {
        QLabel::paintEvent(event);
        return;
    }
    QFrame::paintEvent(event);
    auto document = WrappedDocument(*this, contentsRect().width());
    const qreal height = document->size().height();
    qreal top = contentsRect().top();
    if (alignment().testFlag(Qt::AlignVCenter))
        top += (contentsRect().height() - height) / 2;
    else if (alignment().testFlag(Qt::AlignBottom))
        top += contentsRect().height() - height;
    QPainter painter(this);
    painter.translate(contentsRect().left(), top);
    QAbstractTextDocumentLayout::PaintContext context;
    context.palette = palette();
    context.palette.setColor(
        QPalette::Text,
        palette().color(isEnabled() ? palette().currentColorGroup() : QPalette::Disabled,
                        foregroundRole()));
    document->documentLayout()->draw(&painter, context);
}

void QtWrappingLabel::resizeEvent(QResizeEvent *event) {
    QLabel::resizeEvent(event);
    if (event->oldSize().width() != event->size().width())
        updateGeometry();
}
