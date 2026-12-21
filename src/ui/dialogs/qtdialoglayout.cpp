#include "ui/dialogs/qtdialoglayout.h"
#include "ui/dialogs/qtdialogscreenservices.h"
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
                window()->layout()->activate();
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
                [this] { updateScrollbarSpace(); });
    }
    QSize minimumSizeHint() const override {
        QSize hint = QScrollArea::minimumSizeHint();
        if (widget())
            hint.setWidth(qMax(hint.width(), widget()->minimumSizeHint().width() +
                                                 2 * frameWidth() + scrollbarExtent()));
        return hint;
    }
    QSize sizeHint() const override {
        if (!widget())
            return QScrollArea::sizeHint();
        return (widget()->minimumSizeHint() + QSize(frameWidth() * 2, frameWidth() * 2))
            .expandedTo(minimumSizeHint());
    }
};

class CompactDialogHeight final : public QObject {
    QWidget &window_;
    const int maximumHeight_;
    bool pending_ = false;

    bool eventFilter(QObject *, QEvent *event) override {
        const auto type = event->type();
        const bool widthChanged =
            type == QEvent::Resize && static_cast<QResizeEvent *>(event)->size().width() !=
                                          static_cast<QResizeEvent *>(event)->oldSize().width();
        if (!pending_ && (type == QEvent::Show || type == QEvent::FontChange ||
                          type == QEvent::LanguageChange || widthChanged)) {
            pending_ = true;
            QMetaObject::invokeMethod(
                this,
                [this] {
                    pending_ = false;
                    if (!window_.isVisible())
                        return;
                    window_.setMaximumHeight(QWIDGETSIZE_MAX);
                    QtFitScrollableDialog(window_, maximumHeight_);
                    window_.setMaximumHeight(window_.height());
                },
                Qt::QueuedConnection);
        }
        return false;
    }

  public:
    CompactDialogHeight(QWidget &window, int maximumHeight)
        : QObject(&window), window_(window), maximumHeight_(maximumHeight) {
        window_.installEventFilter(this);
    }
};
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
        bodyLayout->setContentsMargins(0, 0, 0, 0);
        bodyLayout->setSpacing(0);
        bodyLayout->setSizeConstraint(QLayout::SetMinAndMaxSize);
        bodyLayout->addLayout(content);
        bodyLayout->addStretch(1);
        auto *scroll =
            new DialogContentScroll(&window, mode == QtDialogContent::KeyboardScrollable);
        scroll->setObjectName("dialogContentScroll");
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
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

static void FitScrollableDialog(QWidget &window, int maximumHeight, int minimumHeight) {
    auto *scroll = window.findChild<QScrollArea *>("dialogContentScroll");
    if (!scroll || !scroll->widget())
        return;
    window.layout()->activate();
    scroll->widget()->resize(scroll->viewport()->width(), scroll->widget()->height());
    scroll->widget()->layout()->invalidate();
    scroll->widget()->layout()->activate();
    scroll->updateGeometry();
    window.layout()->invalidate();
    window.layout()->activate();
    const int bodyHeight = scroll->widget()->heightForWidth(scroll->viewport()->width());
    const QRect workArea = window.screen()->availableGeometry();
    const QRect frame = window.frameGeometry();
    const bool onScreen = window.isVisible() && workArea.intersects(frame);
    if (onScreen)
        maximumHeight = qMin(maximumHeight, workArea.height() - frame.height() + window.height());
    const int wanted = qMax(minimumHeight, bodyHeight + window.height() - scroll->height());
    const int height = qMin(maximumHeight, wanted);
    window.resize(window.width(), qMax(window.minimumSizeHint().height(), height));
    if (onScreen && window.frameGeometry().bottom() > workArea.bottom())
        window.move(window.x(), qMax(workArea.top(), window.y() + workArea.bottom() -
                                                         window.frameGeometry().bottom()));
    QtNormalizeDialogSize(window, false);
}

void QtFitScrollableDialog(QWidget &window, int maximumHeight) {
    FitScrollableDialog(window, maximumHeight, 0);
}

void QtRefitScrollableDialog(QWidget &window, QSize &defaultSize) {
    if (window.isVisible() && !window.isMaximized() && window.size() == defaultSize) {
        QtFitScrollableDialog(window);
        defaultSize = window.size();
    }
}

void QtRefitDialogOnToggle(QWidget &window, QAbstractButton &toggle) {
    QObject::connect(&toggle, &QAbstractButton::toggled, &window, [&window](bool expanded) {
        if (window.isVisible() && !window.isMaximized())
            FitScrollableDialog(window, QWIDGETSIZE_MAX, expanded ? window.height() : 0);
    });
}

void QtKeepScrollableDialogCompact(QWidget &window, int maximumHeight) {
    new CompactDialogHeight(window, maximumHeight);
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
