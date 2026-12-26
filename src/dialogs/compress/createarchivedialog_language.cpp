// Qt presentation bindings for CompressDialog.cpp/CompressDialog.rc (0766b733).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
#include "7zip/UI/GUI/CompressDialogRes.h"
#include "7zip/UI/GUI/ExtractRes.h"
#include "dialogs/compress/createarchivedialog.h"
#include "localization/qtlangcontrols.h"
#include <QEvent>
#include <QSignalBlocker>

void CreateArchiveDialog::BindLanguage() {
    QtBindLocalText(this, "CompressionDialog",
                    QT_TRANSLATE_NOOP("CompressionDialog", "Add to archive"));
    const auto row = [this](QWidget *field, const char *caption) {
        if (!field)
            return;
        QtBindLocalText(field, "CompressionDialog", caption, true);
        for (auto *form : findChildren<QFormLayout *>())
            if (QWidget *label = form->labelForField(field))
                QtBindLocalText(label, "CompressionDialog", caption);
    };
    auto *archiveLabel = findChild<QWidget *>("archiveLabel");
    for (auto *widget : {static_cast<QWidget *>(name_), findChild<QWidget *>("archivePathRow"),
                         archiveLabel})
        QtBindLocalText(widget, "ArchiveRedesign",
                        QT_TRANSLATE_NOOP("ArchiveRedesign", "Archive name"),
                        widget != archiveLabel);
    row(format_, QT_TRANSLATE_NOOP("CompressionDialog", "Archive &format:"));
    row(updateMode_, QT_TRANSLATE_NOOP("CompressionDialog", "&Update mode:"));
    row(pathMode_, QT_TRANSLATE_NOOP("CompressionDialog", "Path mode:"));
    row(level_, QT_TRANSLATE_NOOP("CompressionDialog", "Compression &level:"));
    row(method_, QT_TRANSLATE_NOOP("CompressionDialog", "Compression &method:"));
    row(dictionary_, QT_TRANSLATE_NOOP("CompressionDialog", "&Dictionary size:"));
    row(wordSize_, QT_TRANSLATE_NOOP("CompressionDialog", "&Word size:"));
    row(solidBlock_, QT_TRANSLATE_NOOP("CompressionDialog", "&Solid Block size:"));
    row(threads_->parentWidget(),
        QT_TRANSLATE_NOOP("CompressionDialog", "Number of CPU &threads:"));
    QtBindLocalText(threads_, "CompressionDialog",
                    QT_TRANSLATE_NOOP("CompressionDialog", "Number of CPU &threads:"), true);
    QtBindLocalText(memUse_, "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Compression memory limit:"), true);
    QtBindLocalText(expertCompression_->labelForField(memUse_), "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Compression memory limit:"));
    row(parameters_, QT_TRANSLATE_NOOP("CompressionDialog", "Parameters:"));
    for (const auto &entry :
         {qMakePair(password_, QT_TRANSLATE_NOOP("ArchiveRedesign", "Password")),
          qMakePair(passwordConfirmation_,
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Repeat password"))}) {
        QtBindLocalText(entry.first, "ArchiveRedesign", entry.second, true);
        QtBindLocalText(encryptionForm_->labelForField(entry.first), "ArchiveRedesign",
                        entry.second);
    }
    row(encryption_, QT_TRANSLATE_NOOP("CompressionDialog", "&Encryption method:"));
    QtBindLocalText(sharedFiles_, "CompressionDialog",
                    QT_TRANSLATE_NOOP("CompressionDialog", "Compress shared files"));
    if (password_) {
        QtBindLocalText(showPassword_, "CompressionDialog",
                        QT_TRANSLATE_NOOP("CompressionDialog", "Show password"));
        QtBindLocalText(encryptHeaders_, "CompressionDialog",
                        QT_TRANSLATE_NOOP("CompressionDialog", "Encrypt file &names"));
    }
    ReloadLanguageItems();
}

QString CreateArchiveDialog::LevelText(unsigned level) {
    // The engine level remains in item data while the picker displays its name.
    const char *const levels[] = {QT_TRANSLATE_NOOP("CompressionDialog", "Store"),
                                  QT_TRANSLATE_NOOP("CompressionDialog", "Fastest"),
                                  nullptr,
                                  QT_TRANSLATE_NOOP("CompressionDialog", "Fast"),
                                  nullptr,
                                  QT_TRANSLATE_NOOP("CompressionDialog", "Normal"),
                                  nullptr,
                                  QT_TRANSLATE_NOOP("CompressionDialog", "Maximum"),
                                  nullptr,
                                  QT_TRANSLATE_NOOP("CompressionDialog", "Ultra")};
    if (level < Z7_ARRAY_SIZE(levels) && levels[level])
        return QCoreApplication::translate("CompressionDialog", levels[level]);
    return QString::number(level);
}

void CreateArchiveDialog::ReloadLanguageItems() {
    const QSignalBlocker levelBlock(level_), pathBlock(pathMode_);
    for (int i = 0; i < level_->count(); ++i)
        level_->setItemText(i, LevelText(level_->itemData(i).toUInt()));
    const char *const paths[] = {QT_TRANSLATE_NOOP("CompressionDialog", "Relative pathnames"),
                                 QT_TRANSLATE_NOOP("CompressionDialog", "Full pathnames"),
                                 QT_TRANSLATE_NOOP("CompressionDialog", "Absolute pathnames")};
    for (int i = 0; i < pathMode_->count(); ++i)
        pathMode_->setItemText(
            i, QCoreApplication::translate("CompressionDialog", paths[i]).remove('&'));
    {
        const QSignalBlocker block(solidBlock_);
        for (int i = 1; i < solidBlock_->count(); ++i) {
            const UInt32 log = solidBlock_->itemData(i).toUInt();
            if (log == 0 || log == 64)
                solidBlock_->setItemText(
                    i, QCoreApplication::translate(
                           "CompressionDialog",
                           log == 0 ? QT_TRANSLATE_NOOP("CompressionDialog", "Non-solid")
                                    : QT_TRANSLATE_NOOP("CompressionDialog", "Solid")));
        }
    }
    {
        const QSignalBlocker block(memUse_);
        int selected;
        const auto items = NCompressDialog::SetMemUseCombo(Get_FormatOptions().MemUse, &selected);
        if (!items.isEmpty() && memUse_->count())
            memUse_->setItemText(0, items.first().User);
    }
    if (updateMode_) {
        const QSignalBlocker updateBlock(updateMode_);
        const char *const captions[] = {
            QT_TRANSLATE_NOOP("CompressionDialog", "Add and replace files"),
            QT_TRANSLATE_NOOP("CompressionDialog", "Update and add files"),
            QT_TRANSLATE_NOOP("CompressionDialog", "Freshen existing files")};
        for (int i = 0; i < updateMode_->count(); ++i)
            updateMode_->setItemText(
                i, QCoreApplication::translate("CompressionDialog", captions[i]).remove('&'));
    }
}

void CreateArchiveDialog::changeEvent(QEvent *event) {
    if ((event->type() == QEvent::LanguageChange || event->type() == QEvent::FontChange) &&
        buttons_) {
        if (event->type() == QEvent::LanguageChange) {
            ReloadLanguageItems();
            SetMemoryUsage();
            updateRedesignSummary();
        }
        QMetaObject::invokeMethod(this, &CreateArchiveDialog::configureFormMetrics,
                                  Qt::QueuedConnection);
    }
    QDialog::changeEvent(event);
}
