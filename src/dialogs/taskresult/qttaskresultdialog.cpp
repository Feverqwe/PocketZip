#include "dialogs/taskresult/qttaskresultdialog.h"
#include "localization/qtlangbuttonbox.h"
#include "localization/qtlangcontrols.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/lifecycle/qttaskpresentation.h"
#include <QDialogButtonBox>
#include <QVBoxLayout>

namespace {
QList<QtReportRow> ReviewEntries(const QtOperationReview &review) {
    QList<QtReportRow> rows;
    const auto section = [&rows](const QString &heading, const QStringList &paths) {
        for (qsizetype i = 0; i < paths.size(); ++i)
            rows.append({i == 0 ? heading : QString(), paths[i]});
    };
    section(QtTaskResultDialog::tr("Selected items"), review.Job.Paths);
    if (!review.Job.ArchivePath.isEmpty())
        section(QtTaskResultDialog::tr("Requested archive"), {review.Job.ArchivePath});
    if (!review.Job.Destination.isEmpty())
        section(QtTaskResultDialog::tr("Requested destination"), {review.Job.Destination});
    section(QtTaskResultDialog::tr("Reported output folders"), review.Result.ChangedDirectories);
    section(QtTaskResultDialog::tr("Reported output archives"), review.Result.ChangedArchives);
    rows.append(QtReportTable::MessageRows(review.Result.Error));
    return rows;
}
} // namespace

QtTaskResultDialog::QtTaskResultDialog(const QtOperationReview &review)
    : QtTaskResultDialog(
          review.Result.Status == QtOperationResult::Outcome::Cancelled
              ? QT_TRANSLATE_NOOP("QtTaskResultDialog", "The operation was cancelled.")
              : QT_TRANSLATE_NOOP("QtTaskResultDialog",
                                  "The operation result could not be verified."),
          ReviewEntries(review)) {}

QtTaskResultDialog::QtTaskResultDialog(const char *summaryText, const QList<QtReportRow> &rows,
                                       QWidget *parent)
    : QDialog(parent) {
    setObjectName("independentTaskResultDialog");
    setAttribute(Qt::WA_DeleteOnClose);
    setAttribute(Qt::WA_ShowWithoutActivating);
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    QtTaskPresentation::Watch(*this, QtOperationPhase::Reviewing);
    QtBindLocalText(this, "QtTaskResultDialog",
                    QT_TRANSLATE_NOOP("QtTaskResultDialog", "Operation result"));
    auto *actions = new QtLangButtonBox(QDialogButtonBox::Close, this);
    actions->setObjectName("taskResultActions");
    auto *body = QtCreateDialogLayout(*this, *actions,
                                      rows.isEmpty() ? QtDialogContent::KeyboardScrollable
                                                     : QtDialogContent::Fixed);
    auto *summary = new QtWrappingLabel(this);
    summary->setObjectName("taskResultSummary");
    summary->setTextFormat(Qt::PlainText);
    summary->setWordWrap(true);
    QtBindLocalText(summary, "QtTaskResultDialog", summaryText);
    body->addWidget(summary);
    if (!rows.isEmpty()) {
        auto *report = new QtReportTable(this);
        report->setObjectName("taskResultReport");
        report->SetRows(rows);
        body->addWidget(report, 1);
        report->FitDialog(*this, QSize(600, 380));
    } else
        QtKeepScrollableDialogCompact(*this);
    connect(actions, &QDialogButtonBox::rejected, this, &QDialog::reject);
}
