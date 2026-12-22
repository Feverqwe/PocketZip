#include "7zip/UI/GUI/CompressDialogRes.h"
#include "archive/callbacks/qtguimessages.h"
#include "dialogs/compress/createarchivedialog.h"
#include "filemanager/FormatUtils.h"
#include "filemanager/SplitUtils.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtdisclosure.h"
#include "ui/controls/qtformcontrols.h"
#include <QLineEdit>

void CreateArchiveDialog::createVolumeOptions(QFormLayout *form) {
    auto *editable = new QtFormComboBox(this);
    editable->enableTextEditing();
    volume_ = editable;
    volume_->setObjectName("archiveVolumeSize");
    volume_->setCompleter(nullptr);
    volume_->setInsertPolicy(QComboBox::NoInsert);
    AddVolumeItems(*volume_);
    volume_->setCurrentIndex(-1);
    QtBindLocalToolTip(
        volume_, "createarchivedialog_volumes",
        QT_TRANSLATE_NOOP("createarchivedialog_volumes",
                          "For example: 10M or 10M 20M. Leave empty for a single archive."));
    form->addRow("Split to volumes, bytes:", volume_);
}

bool CreateArchiveDialog::checkVolumeSizes(CCompressDialog::EVolumeResult result,
                                           const NCompressDialog::CInfo &info) {
    if (result == CCompressDialog::kIncorrectVolumeSize) {
        setExpertMode(true);
        ShowErrorMessageHwndResQt(this, IDS_INCORRECT_VOLUME_SIZE);
        revealField(*volume_);
        volume_->lineEdit()->selectAll();
        return false;
    }
    if (result == CCompressDialog::kConfirmSmallVolume &&
        QMessageBox::question(
            this, "PocketZip",
            QString::fromWCharArray(MyFormatNew(IDS_SPLIT_CONFIRM, info.VolumeSizes.Back())),
            QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel) != QMessageBox::Yes) {
        setExpertMode(true);
        revealField(*volume_);
        volume_->lineEdit()->selectAll();
        return false;
    }
    return true;
}
