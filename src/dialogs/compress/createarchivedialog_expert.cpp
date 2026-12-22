#include "dialogs/compress/createarchivedialog.h"
#include "dialogs/compress/qtcompressoptionsdialog.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtdisclosure.h"
#include "ui/theme/qtuitheme.h"
#include <QScrollArea>
#include <QToolButton>

void CreateArchiveDialog::setExpertMode(bool expert) {
    if (expertMode_ == expert)
        return;

    auto &previousWidth = expertMode_ ? expertWidth_ : simpleWidth_;
    previousWidth = width();
    if (expert)
        passwordExpanded_ = passwordSection_->isExpanded();
    expertMode_ = expert;

    auto *from = expert ? simpleCompression_ : expertCompression_;
    auto *to = expert ? expertCompression_ : simpleCompression_;
    const auto level = from->takeRow(level_);
    if (expert) {
        to->insertRow(0, levelLabel_, level_);
        levelLabel_->show();
    } else {
        to->addRow(level_);
        levelLabel_->hide();
    }
    delete level.labelItem;
    delete level.fieldItem;
    level_->show();

    if (expert) {
        expertRight_->insertWidget(1, passwordSection_);
        expertRight_->insertWidget(2, protectionWarning_);
    } else {
        auto *simple = static_cast<QVBoxLayout *>(simpleContent_->layout());
        simple->insertWidget(0, passwordSection_);
        simple->insertWidget(1, protectionWarning_);
    }
    passwordSection_->button()->setVisible(!expert);
    passwordSection_->setExpanded(expert || passwordExpanded_);
    updateProtectionControls();
    simpleContent_->setVisible(!expert);
    expertContent_->setVisible(expert);

    QtBindLocalText(modeButton_, "ArchiveRedesign",
                    expert ? QT_TRANSLATE_NOOP("ArchiveRedesign", "Simple mode")
                           : QT_TRANSLATE_NOOP("ArchiveRedesign", "Expert mode"));
    configureFormMetrics();
    setTabOrder(format_, expert ? static_cast<QWidget *>(level_) : passwordSection_->button());
    setTabOrder(level_, method_);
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
