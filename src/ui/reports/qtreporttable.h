#pragma once
#include <QTreeWidget>

class QDialog;

struct QtReportRow {
    QString label;
    QString value;
    bool operator==(const QtReportRow &) const = default;
};

class QtReportTable final : public QTreeWidget {
    Q_OBJECT
  public:
    explicit QtReportTable(QWidget *parent = nullptr);
    void SetRows(const QList<QtReportRow> &rows);
    void FitDialog(QDialog &dialog, const QSize &preferred);
    QString ReportText() const;
    static QList<QtReportRow> MessageRows(const QString &text);

  protected:
    void changeEvent(QEvent *event) override;

  private:
    void updateHeaders();
    void copySelection() const;
    QList<QtReportRow> rows_;
};
