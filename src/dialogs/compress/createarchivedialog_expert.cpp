#include "dialogs/compress/createarchivedialog.h"
#include "dialogs/compress/qtcompressoptionsdialog.h"
#include "localization/qtlangcontrols.h"
#include "ui/theme/qtuitheme.h"
#include <QScrollArea>

void CreateArchiveDialog::setExpertMode(bool expert) {
    if (expertMode_ == expert)
        return;

    auto &previousWidth = expertMode_ ? expertWidth_ : simpleWidth_;
    previousWidth = width();
    expertMode_ = expert;

    auto *from = expert ? simpleCompression_ : expertCompression_;
    auto *to = expert ? expertCompression_ : simpleCompression_;
    const auto level = from->takeRow(level_);
    to->insertRow(expert ? 0 : to->rowCount(), level.labelItem->widget(),
                  level.fieldItem->widget());
    delete level.labelItem;
    delete level.fieldItem;
    to->setRowVisible(level_, level_->count() > 1);

    if (expert)
        expertRight_->insertWidget(1, passwordSection_);
    else
        static_cast<QVBoxLayout *>(simpleContent_->layout())->insertWidget(0, passwordSection_);
    updateProtectionControls();
    simpleContent_->setVisible(!expert);
    expertContent_->setVisible(expert);

    QtBindLocalText(modeButton_, "ArchiveRedesign",
                    expert ? QT_TRANSLATE_NOOP("ArchiveRedesign", "Simple mode")
                           : QT_TRANSLATE_NOOP("ArchiveRedesign", "Expert mode"));
    configureFormMetrics();
    setTabOrder(format_, level_);
    setTabOrder(level_, expert ? static_cast<QWidget *>(method_) : passwordEnabled_);
    const int expertPreferred = expertContent_->sizeHint().width() + 2 * QtUiTheme::dialogInset;
    const int preferredWidth = expert ? qMax(qMax(simpleWidth_, 850), expertPreferred) : 510;
    const int modeWidth = expert ? expertWidth_ : simpleWidth_;
    resize(modeWidth > 0 ? modeWidth : preferredWidth, height());
    updateRedesignSummary();
    modeButton_->setFocus(Qt::OtherFocusReason);
}

void CreateArchiveDialog::revealField(QWidget &field) {
    auto *scroll = findChild<QScrollArea *>("dialogContentScroll");
    field.setFocus(Qt::OtherFocusReason);
    QMetaObject::invokeMethod(scroll, [scroll, target = &field] {
        const QRect rect(target->mapTo(scroll->widget(), QPoint()), target->size());
        scroll->ensureVisible(rect.center().x(), rect.center().y(),
                              rect.width() / 2 + 8, rect.height() / 2 + 8);
    }, Qt::QueuedConnection);
}

void CreateArchiveDialog::editMetadata() {
    CCompressDialog source;
    configureMetadataSource(source);
    const CCompressDialog initial = source;
    auto profile = Get_FormatOptions();
    source.FormatOptions = &profile;
    COptionsDialog dialog(&source);
    if (dialog.Create(this) == QDialog::Accepted) {
        applyMetadataSource(source, initial, profile);
        updateAdvancedSummary();
    }
}
