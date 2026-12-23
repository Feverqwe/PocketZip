#pragma once
#include <QListView>

class QStringListModel;

class QtItemNames final : public QListView {
  public:
    explicit QtItemNames(SelectionMode selection, QWidget *parent = nullptr);
    void SetNames(const QStringList &names);
    void WrapEntries();

  protected:
    void keyPressEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;

  private:
    void copySelection();
    void revealCurrentRow();
    void updateHeight();
    QStringListModel *names_;
};
