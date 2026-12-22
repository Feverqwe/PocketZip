#include "ui/controls/qtformcontrols.h"
#include <QWheelEvent>

void QtApplyEditorInsets(QLineEdit &editor, QtEditorPlacement placement) {
#ifdef Q_OS_MACOS
    // Cocoa's line-edit frame leaves little space at the edges. Compound
    // controls already inset their child editor inside the outer frame.
    const int inset = placement == QtEditorPlacement::Standalone ? 5 : 3;
    editor.setTextMargins(inset, 0, inset, 0);
#else
    Q_UNUSED(editor);
    Q_UNUSED(placement);
#endif
}

QtFormLineEdit::QtFormLineEdit(QWidget *parent) : QtFormLineEdit(QString(), parent) {}

QtFormLineEdit::QtFormLineEdit(const QString &text, QWidget *parent) : QLineEdit(text, parent) {
    QtApplyEditorInsets(*this, QtEditorPlacement::Standalone);
}

QtFormComboBox::QtFormComboBox(QWidget *parent) : QComboBox(parent) {
    if (focusPolicy() == Qt::WheelFocus)
        setFocusPolicy(Qt::StrongFocus);
}

void QtFormComboBox::enableTextEditing() {
    setEditable(true);
    QtApplyEditorInsets(*lineEdit(), QtEditorPlacement::Embedded);
}

void QtFormComboBox::wheelEvent(QWheelEvent *event) {
    if (hasFocus() || (lineEdit() && lineEdit()->hasFocus()))
        QComboBox::wheelEvent(event);
    else
        event->ignore();
}

QtFormSpinBox::QtFormSpinBox(QWidget *parent) : QSpinBox(parent) {
    if (focusPolicy() == Qt::WheelFocus)
        setFocusPolicy(Qt::StrongFocus);
    QtApplyEditorInsets(*lineEdit(), QtEditorPlacement::Embedded);
}

void QtFormSpinBox::wheelEvent(QWheelEvent *event) {
    if (hasFocus() || lineEdit()->hasFocus())
        QSpinBox::wheelEvent(event);
    else
        event->ignore();
}
