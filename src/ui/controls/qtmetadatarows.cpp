#include "ui/controls/qtmetadatarows.h"
#include "localization/qtlangcontrols.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/theme/qtuitheme.h"
#include <QEvent>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>

QtMetadataRows::QtMetadataRows(QWidget *parent, int captionWidth, RowStyle rowStyle)
    : QWidget(parent), rows_(new QGridLayout(this)), captionWidth_(captionWidth),
      rowStyle_(rowStyle) {
    const int inset = rowStyle_ == RowStyle::Alternating ? QtUiTheme::relatedSpacing : 0;
    rows_->setContentsMargins(inset, 0, inset, 0);
    rows_->setHorizontalSpacing(12);
    rows_->setVerticalSpacing(rowStyle_ == RowStyle::Alternating ? 6 : QtUiTheme::relatedSpacing);
    rows_->setColumnStretch(1, 1);
}

QLabel *QtMetadataRows::AddRow(const char *context, const char *caption, const QString &value,
                               const QString &name, ValueLayout layout, QWidget *action) {
    const auto row = AddLiteralRow({}, value, name, layout, action);
    QtBindLocalText(row.caption, context, caption);
    return row.value;
}

QtMetadataRows::Row QtMetadataRows::AddLiteralRow(const QString &caption, const QString &value,
                                                  const QString &name, ValueLayout layout,
                                                  QWidget *action) {
    auto *label = new QtWrappingLabel(this);
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setForegroundRole(QPalette::PlaceholderText);
    label->setText(caption);
    auto *text = new QtWrappingLabel(value, this);
    text->setObjectName(name);
    text->setAccessibleName(caption);
    text->setTextFormat(Qt::PlainText);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    text->setWordWrap(true);
    if (captionWidth_ > 0 && layout == ValueLayout::Inline)
        label->setFixedWidth(captionWidth_);
    text->setAlignment(Qt::AlignLeading | Qt::AlignTop);
    text->setMinimumWidth(0);
    auto policy = text->sizePolicy();
    policy.setHorizontalPolicy(QSizePolicy::Ignored);
    text->setSizePolicy(policy);
    text->installEventFilter(this);
    label->setBuddy(text);
    const int row = rows_->rowCount();
    if (rowStyle_ == RowStyle::Alternating)
        rowStarts_.append(row);
    if (layout == ValueLayout::Stacked) {
        rows_->addWidget(label, row, 0, 1, 2, Qt::AlignTop);
        rows_->addWidget(text, row + 1, 0, 1, 2);
    } else {
        rows_->addWidget(label, row, 0, Qt::AlignTop);
        if (action) {
            auto *valueRow = new QHBoxLayout;
            text->setSizePolicy(QSizePolicy::Preferred, policy.verticalPolicy());
            valueRow->addWidget(text);
            valueRow->addWidget(action);
            valueRow->addStretch();
            rows_->addLayout(valueRow, row, 1);
        } else {
            rows_->addWidget(text, row, 1);
        }
    }
    return {label, text};
}

void QtMetadataRows::paintEvent(QPaintEvent *event) {
    QWidget::paintEvent(event);
    if (rowStarts_.size() < 2)
        return;

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);
    QColor shade = palette().color(QPalette::WindowText);
    shade.setAlphaF(.055);
    painter.setBrush(shade);
    for (qsizetype i = 1; i < rowStarts_.size(); i += 2) {
        const int first = rowStarts_[i];
        const int last = i + 1 < rowStarts_.size() ? rowStarts_[i + 1] - 1
                                                   : rows_->rowCount() - 1;
        const QRect bounds = rows_->itemAtPosition(first, 0)->geometry().united(
            rows_->itemAtPosition(last, 1)->geometry());
        const QRect band(0, bounds.top() - 2, width(), bounds.height() + 4);
        painter.drawRoundedRect(band.intersected(rect()), 5, 5);
    }
}

bool QtMetadataRows::eventFilter(QObject *object, QEvent *event) {
    if (event->type() == QEvent::Resize)
        if (auto *value = qobject_cast<QLabel *>(object))
            value->setMinimumHeight(value->heightForWidth(value->width()));
    return QWidget::eventFilter(object, event);
}
