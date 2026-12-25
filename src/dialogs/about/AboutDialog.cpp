// Adapted from 7-Zip AboutDialog.cpp (0766b733fe3e06dd2a7f9a3cfbf2108ac73abd17).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Original versions and attribution; project-owned Qt presentation.
#include "dialogs/about/AboutDialog.h"
#include "7zip/MyVersion.h"
#include "ui/controls/qtsourcesummary.h"
#include "ui/dialogs/qtdialoglayout.h"
#include <QCoreApplication>
#include <QEvent>
#include <QLabel>

CAboutDialog::CAboutDialog(QWidget *parent) : QDialog(parent) {
    setObjectName("aboutDialog");
    QtUseContextDialogModality(*this);
    BuildPresentation();
    RefreshBuildText();
    ensurePolished();
    resize(QSize(520, sizeHint().height()).expandedTo(minimumSizeHint()));
    QtKeepScrollableDialogCompact(*this);
    QtFitScrollableDialog(*this);
}

QString CAboutDialog::ValueOrUnknown(const QString &value) const {
    return value.isEmpty() ? QCoreApplication::translate("AboutDialog", "Unknown") : value;
}

void CAboutDialog::RefreshBuildText() {
    identity_->SetDescription(
        QCoreApplication::translate("AboutDialog", "Version %1").arg(POCKETZIP_VERSION));
    for (const auto &detail : buildDetails_)
        detail.label->setText(ValueOrUnknown(detail.value));
}

void CAboutDialog::changeEvent(QEvent *event) {
    QDialog::changeEvent(event);
    if (event->type() == QEvent::LanguageChange && identity_)
        RefreshBuildText();
}
