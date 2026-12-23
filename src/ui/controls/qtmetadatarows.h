#pragma once
#include <QList>
#include <QWidget>

class QGridLayout;
class QLabel;

// Read-only contextual values. Captions use the ordinary live-language binding;
// values remain literal, selectable text, including archive entry names/paths.
class QtMetadataRows : public QWidget {
  public:
    enum class ValueLayout { Inline, Stacked };
    enum class RowStyle { Plain, Alternating };
    struct Row {
        QLabel *caption;
        QLabel *value;
    };
    explicit QtMetadataRows(QWidget *parent = nullptr, int captionWidth = 0,
                            RowStyle rowStyle = RowStyle::Plain);
    Row AddLiteralRow(const QString &caption, const QString &value, const QString &name = {},
                      ValueLayout layout = ValueLayout::Inline, QWidget *action = nullptr);
    QLabel *AddRow(const char *context, const char *caption, const QString &value,
                   const QString &name = {}, ValueLayout layout = ValueLayout::Inline,
                   QWidget *action = nullptr);

  protected:
    void paintEvent(QPaintEvent *event) override;

  private:
    QGridLayout *rows_;
    int captionWidth_;
    RowStyle rowStyle_;
    QList<int> rowStarts_;
    bool eventFilter(QObject *object, QEvent *event) override;
};
