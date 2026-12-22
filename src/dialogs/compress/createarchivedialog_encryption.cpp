// Qt presentation for CompressDialog.cpp password/encryption controls (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
#include "dialogs/compress/createarchivedialog.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtdisclosure.h"
#include "ui/controls/qtsecretedit.h"
#include "ui/dialogs/qtdialoglayout.h"
#include <QToolButton>

void CreateArchiveDialog::createEncryptionOptions(QVBoxLayout *form) {
    passwordEnabled_ = new QCheckBox(form->parentWidget());
    passwordEnabled_->setObjectName("archivePasswordEnabled");
    QtBindLocalText(passwordEnabled_, "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Protect with a password"));
    auto *content = new QWidget(form->parentWidget());
    auto *section = QtCreateDisclosureLayout();
    content->setLayout(section);
    section->addWidget(passwordEnabled_);
    protectionWarning_ = new QtWrappingLabel(form->parentWidget());
    protectionWarning_->setObjectName("archiveProtectionWarning");
    protectionWarning_->setTextFormat(Qt::PlainText);
    protectionWarning_->setWordWrap(true);
    protectionWarning_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    QtBindLocalText(
        protectionWarning_, "ArchiveRedesign",
        QT_TRANSLATE_NOOP("ArchiveRedesign",
                          "This format does not support password protection. Choose another "
                          "format or turn off password protection."));
    form->addWidget(protectionWarning_);
    auto *group = new QGroupBox(this);
    group->setObjectName("archiveEncryptionGroup");
    group->setFlat(true);
    QtBindLocalText(group, "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Protect with a password"), true);
    encryptionForm_ = QtCreateDialogForm();
    group->setLayout(encryptionForm_);
    auto *password = new QtSecretEdit(group);
    password_ = password;
    password_->setObjectName("archivePassword");
    encryptionForm_->addRow("Password", password_);
    auto *confirmation = new QtSecretEdit(group);
    passwordConfirmation_ = confirmation;
    passwordConfirmation_->setObjectName("archivePasswordConfirmation");
    encryptionForm_->addRow("Reenter password:", passwordConfirmation_);
    showPassword_ = new QCheckBox("&Show password", group);
    showPassword_->setObjectName("archiveShowPassword");
    showPassword_->setChecked(m_RegistryInfo.ShowPassword);
    password->BindRevealControl(*showPassword_);
    confirmation->BindRevealControl(*showPassword_);
    encryptionForm_->addRow(showPassword_);
    encryption_ = new QComboBox(group);
    encryption_->setObjectName("archiveEncryption");
    encryptionForm_->addRow("Encryption method:", encryption_);
    auto *methodLabel = qobject_cast<QLabel *>(encryptionForm_->labelForField(encryption_));
    methodLabel->setObjectName("archiveEncryptionMethodLabel");
    encryptHeaders_ = new QCheckBox("Encrypt file &names", group);
    encryptHeaders_->setObjectName("archiveEncryptHeaders");
    encryptHeaders_->setChecked(m_RegistryInfo.EncryptHeaders);
    encryptionForm_->addRow(encryptHeaders_);
    section->addWidget(group);
    passwordSection_ = new QtDisclosure(content, form->parentWidget());
    passwordSection_->setObjectName("archivePasswordSection");
    QtBindLocalText(passwordSection_->button(), "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Password"));
    form->insertWidget(0, passwordSection_);
    group->hide();
    connect(passwordEnabled_, &QCheckBox::toggled, this, [this] { updateProtectionControls(); });
    // A source-supplied password or programmatic restoration must never stay
    // active in an invisible section. Unchecking keeps the draft, but excludes it.
    connect(password_, &QLineEdit::textChanged, this, [this](const QString &value) {
        if (!value.isEmpty())
            passwordEnabled_->setChecked(true);
    });
    connect(passwordEnabled_, &QCheckBox::clicked, this, [this](bool enabled) {
        if (enabled && password_->isVisible())
            revealField(*password_);
    });
    connect(showPassword_, &QCheckBox::toggled, this, &CreateArchiveDialog::UpdatePasswordControl);
    connect(encryption_, &QComboBox::currentIndexChanged, this,
            &CreateArchiveDialog::updateProtectionControls);
    SetEncryptionMethod();
    UpdatePasswordControl();
}

void CreateArchiveDialog::SetEncryptionMethod() {
    CCompressDialog dialog;
    dialog.Format = format_->currentText();
    dialog.SetEncryptionMethod(m_RegistryInfo);
    encryption_->clear();
    encryption_->addItems(dialog._encryptionMethod);
    encryption_->setCurrentIndex(dialog._encryptionMethod_Index);
    const auto &fi = NCompressDialog::GetFormatInfo(format_->currentText());
    encryptionForm_->setRowVisible(encryption_, encryption_->count() > 1);
    encryptHeaders_->setEnabled(fi.EncryptFileNames_());
    encryptHeaders_->setVisible(fi.EncryptFileNames_());
    updateProtectionControls();
}

bool CreateArchiveDialog::updateProtectionControls() {
    const bool supported = NCompressDialog::GetFormatInfo(format_->currentText()).Encrypt_();
    const bool requested = passwordEnabled_->isChecked();
    const bool unavailable = requested && !supported;
    auto *passwordFields = password_->parentWidget();
    const bool showFields = supported && requested;
    passwordSection_->setVisible(supported || requested);
    if (unavailable)
        passwordSection_->setExpanded(true);
    passwordEnabled_->setVisible(supported || requested);
    passwordFields->setEnabled(showFields);
    passwordFields->setVisible(showFields);
    protectionWarning_->setVisible(unavailable);
    QString summary;
    if (showFields) {
        summary = QCoreApplication::translate("ArchiveRedesign", "Enabled");
        if (!encryption_->currentText().isEmpty())
            summary += QStringLiteral(" · ") + encryption_->currentText();
    }
    passwordSection_->setSummary(summary);
    if (buttons_)
        buttons_->button(QDialogButtonBox::Ok)
            ->setEnabled(format_->currentIndex() >= 0 && !unavailable);
    return !unavailable;
}

QString CreateArchiveDialog::GetEncryptionMethodSpec() const {
    CCompressDialog dialog;
    dialog.Format = registryFormat_;
    dialog.SetEncryptionMethod(m_RegistryInfo);
    dialog._encryptionMethod_Index = encryption_->currentIndex();
    return dialog.GetEncryptionMethodSpec();
}

void CreateArchiveDialog::UpdatePasswordControl() {
    const bool showPassword = showPassword_->isChecked();
    encryptionForm_->setRowVisible(passwordConfirmation_, !showPassword);
}
