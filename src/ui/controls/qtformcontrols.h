#pragma once

#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>

enum class QtEditorPlacement { Standalone, Embedded };

void QtApplyEditorInsets(QLineEdit &editor, QtEditorPlacement placement);

class QtFormLineEdit : public QLineEdit {
  public:
    explicit QtFormLineEdit(QWidget *parent = nullptr);
    QtFormLineEdit(const QString &text, QWidget *parent);
};

// The wheel can scroll the surrounding form until the user focuses this field.
class QtFormComboBox final : public QComboBox {
  public:
    explicit QtFormComboBox(QWidget *parent = nullptr);
    void enableTextEditing();

  protected:
    void wheelEvent(QWheelEvent *event) override;
};

class QtFormSpinBox final : public QSpinBox {
  public:
    explicit QtFormSpinBox(QWidget *parent = nullptr);

  protected:
    void wheelEvent(QWheelEvent *event) override;
};
