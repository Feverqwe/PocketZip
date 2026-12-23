#pragma once
#include "operations/qtoperationregistry.h"
#include "ui/reports/qtreporttable.h"
#include <QDialog>

class QtTaskResultDialog final : public QDialog {
    Q_OBJECT
  public:
    explicit QtTaskResultDialog(const QtOperationReview &review);
    QtTaskResultDialog(const char *summaryText, const QList<QtReportRow> &rows,
                       QWidget *parent = nullptr);
};
