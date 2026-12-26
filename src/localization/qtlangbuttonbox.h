#pragma once
#include <QByteArray>
#include <QDialogButtonBox>

class QtLangButtonBox final : public QDialogButtonBox {
  public:
    QtLangButtonBox(StandardButtons buttons, QWidget *parent);
    void SetAcceptText(const char *context, const char *source);

  protected:
    void changeEvent(QEvent *event) override;

  private:
    void ReloadText();
    void UpdateButtonWidths();
    QByteArray acceptContext_;
    QByteArray acceptSource_;
};
