#include "localization/qttranslationcatalog.h"
#include "localization/qtlanguageservices.h"
#include "7zip/UI/GUI/CompressDialogRes.h"
#include "archive/callbacks/qtguimessages.h"
#include "dialogs/compress/createarchivedialog.h"
#include "filemanager/FormatUtils.h"
#include "filemanager/SplitUtils.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtdisclosure.h"
#include "ui/controls/qtformcontrols.h"
#include <QLabel>
#include <QMenu>

void CreateArchiveDialog::createVolumeOptions(QFormLayout *form) {
    auto *label = new QLabel(this);
    auto *row = new QHBoxLayout;
    volume_ = new QtFormLineEdit(this);
    volume_->setObjectName("archiveVolumeSize");
    const auto caption = QT_TRANSLATE_NOOP("ArchiveRedesign", "Volume size");
    QtBindLocalText(label, "ArchiveRedesign", caption);
    QtBindLocalText(volume_, "ArchiveRedesign", caption, true);
    label->setBuddy(volume_);
    volume_->setPlaceholderText(QStringLiteral("10M 20M"));
    QtBindLocalToolTip(
        volume_, "createarchivedialog_volumes",
        QT_TRANSLATE_NOOP("createarchivedialog_volumes",
                          "For example: 10M or 10M 20M. Leave empty for a single archive."));
    row->addWidget(volume_, 1);
    auto *presets = new QPushButton(this);
    presets->setObjectName("archiveVolumePresets");
    presets->setAutoDefault(false);
    QtBindLocalText(presets, "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Presets"));
    auto *menu = new QMenu(presets);
    for (const QString &value : VolumeSizePresets()) {
        auto *action = menu->addAction(value);
        connect(action, &QAction::triggered, this, [this, value] { volume_->setText(value); });
    }
    presets->setMenu(menu);
    row->addWidget(presets);
    form->addRow(label, row);
}

bool CreateArchiveDialog::checkVolumeSizes(CCompressDialog::EVolumeResult result,
                                           const NCompressDialog::CInfo &info) {
    if (result == CCompressDialog::kIncorrectVolumeSize) {
        setExpertMode(true);
        ShowErrorMessageQt(this, QtTranslatedUString("CompressionDialog",
                                                     QT_TRANSLATE_NOOP("CompressionDialog",
                                                                       "Incorrect volume size")));
        revealField(*volume_);
        volume_->selectAll();
        return false;
    }
    if (result == CCompressDialog::kConfirmSmallVolume &&
        QMessageBox::question(
            this, "PocketZip",
            QtTranslatedQuantity(
                "CompressionDialog",
                QT_TRANSLATE_N_NOOP("CompressionDialog",
                                    "Specified volume size: %Ln bytes.\n"
                                    "Are you sure you want to split archive into such volumes?"),
                QT_TRANSLATE_NOOP("LargeQuantity",
                                  "Specified volume size: %1 B.\n"
                                  "Are you sure you want to split archive into such volumes?"),
                info.VolumeSizes.Back()),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel) != QMessageBox::Yes) {
        setExpertMode(true);
        revealField(*volume_);
        volume_->selectAll();
        return false;
    }
    return true;
}
