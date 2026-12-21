#include "ui/controls/qtstatuslabel.h"
#include <QHelpEvent>
#include <QPainter>
#include <QTextDocument>
#include <QToolTip>

QtStatusLabel::QtStatusLabel(QWidget *parent, Qt::TextElideMode elideMode)
    : QLabel(parent), elideMode_(elideMode) {
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
}

QSize QtStatusLabel::minimumSizeHint() const {
    return QSize(0, QLabel::minimumSizeHint().height());
}

void QtStatusLabel::paintEvent(QPaintEvent *event) {
    if (sizeHint().width() <= width()) {
        QLabel::paintEvent(event);
        return;
    }
    QPainter painter(this);
    painter.setPen(palette().color(QPalette::WindowText));
    painter.drawText(contentsRect(), alignment(),
                     fontMetrics().elidedText(text(), elideMode_, contentsRect().width()));
}

bool QtStatusLabel::event(QEvent *event) {
    if (event->type() == QEvent::ToolTip) {
        auto *help = static_cast<QHelpEvent *>(event);
        QToolTip::showText(help->globalPos(), Qt::convertFromPlainText(text(), Qt::WhiteSpacePre),
                           this);
        return true;
    }
    return QLabel::event(event);
}
