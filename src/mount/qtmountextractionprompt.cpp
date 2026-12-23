#include "mount/qtmountextractionprompt.h"
#include "localization/qtlangbuttonbox.h"
#include "localization/qtlangcontrols.h"
#include "platform/locale/qtregionalsettings.h"
#include "ui/controls/qtmetadatarows.h"
#include "ui/controls/qtsourcesummary.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/formatting/qtregionalformat.h"
#include "ui/theme/qtcommandicons.h"
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QPushButton>
#include <QVBoxLayout>

QtMountExtractionPrompt::QtMountExtractionPrompt(const QString &source, const QString &path,
                                                 quint64 size, ArchiveMountDecisionPtr decision,
                                                 QWidget *parent, bool unverified)
    : QDialog(parent), decision_(std::move(decision)) {
    setObjectName("mountExtractionPrompt");
    QtBindLocalText(this, "QtMountExtractionPrompt",
                    unverified ? QT_TR_NOOP("Use unverified extracted data")
                               : QT_TR_NOOP("Extract files for this mount"));
    auto *buttons = new QtLangButtonBox(
        unverified ? QDialogButtonBox::Cancel : QDialogButtonBox::NoButton, this);
    auto *layout = QtCreateDialogLayout(*this, *buttons, QtDialogContent::KeyboardScrollable);
    const auto addText = [this, layout](const char *text) {
        auto *label = new QtWrappingLabel(this);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        QtBindLocalText(label, "QtMountExtractionPrompt", text);
        layout->addWidget(label);
    };
    addText(unverified ? QT_TR_NOOP("The reader reported damaged or incomplete data. Use the "
                                    "readable output for this mount?")
                       : QT_TR_NOOP("Allow PocketZip to extract files as you open them?"));
    auto *summary = new QtSourceSummary(QtCommandSymbol(QtCommandIcon::File, this),
                                        QFileInfo(path).fileName(), source + '\n' + path, this);
    summary->setObjectName("mountExtractionSource");
    layout->addWidget(summary);
    auto *metadata = new QtMetadataRows(this);
    auto *amount = metadata->AddRow("QtMountExtractionPrompt",
                                    unverified ? QT_TR_NOOP("Available data") : QT_TR_NOOP("Size"),
                                    {}, "mountExtractionSize");
    const auto refreshSize = [amount, size] {
        amount->setText(QtRegionalFormat::bytes(size));
        amount->setToolTip(QtRegionalFormat::exactBytes(size));
    };
    refreshSize();
    QtRegionalSettings::Observe(*this, refreshSize);
    layout->addWidget(metadata);
    addText(
        unverified
            ? QT_TR_NOOP("Data may be incomplete or have checksum errors. This choice does "
                         "not repair or verify it. The source remains read-only.")
            : QT_TR_NOOP("PocketZip keeps temporary copies as needed. This choice applies "
                         "to the whole mount until you reconnect. The source stays read-only."));
    auto *extract = buttons->addButton(QString(), QDialogButtonBox::AcceptRole);
    QtBindLocalText(extract, "QtMountExtractionPrompt",
                    unverified ? QT_TR_NOOP("Use Unverified Data")
                               : QT_TR_NOOP("Allow Extraction"));
    extract->setObjectName("extractForMountButton");
    extract->setAutoDefault(false);
    auto *decline = buttons->button(QDialogButtonBox::Cancel);
    if (!unverified) {
        decline = buttons->addButton(QString(), QDialogButtonBox::RejectRole);
        QtBindLocalText(decline, "QtMountExtractionPrompt", QT_TR_NOOP("Don't Allow"));
    }
    decline->setDefault(true);
    QtUseContextDialogModality(*this);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        decision_->answer(true);
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(this, &QDialog::finished, this, [this] { decision_->answer(false); });
    resize(520, minimumSizeHint().height());
    QtKeepScrollableDialogCompact(*this);
}
QtMountExtractionPrompt::~QtMountExtractionPrompt() { decision_->answer(false); }
