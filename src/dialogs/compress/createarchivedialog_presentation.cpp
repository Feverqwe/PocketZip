#include "Windows/FileName.h"
#include "archive/codecs/archivecodeccatalog.h"
#include "dialogs/browse/BrowseDialog.h"
#include "dialogs/compress/createarchivedialog.h"
#include "localization/qtlangbuttonbox.h"
#include "localization/qtlangcontrols.h"
#include "settings/ViewSettings.h"
#include "ui/controls/qtformcontrols.h"
#include "ui/dialogs/qtdialoglayout.h"
#include <QEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyle>

QPushButton *CreateArchiveDialog::createArchiveDestination(QFormLayout *fieldLayout) {
    auto *archiveField = fieldLayout->parentWidget();
    archiveFolder_ = new QtFormLineEdit(archiveField);
#ifdef Q_OS_MACOS
    archiveFolder_->setAttribute(Qt::WA_LayoutUsesWidgetRect);
#endif
    archiveFolder_->setText(QDir::toNativeSeparators(archiveNameState_.DirPrefix));
    archiveFolder_->setObjectName("archiveFolder");
    archiveFolder_->setToolTip(archiveFolder_->text());
    connect(archiveFolder_, &QLineEdit::textChanged, this, [this](const QString &folder) {
        archiveNameState_.DirPrefix = QDir::fromNativeSeparators(folder);
        archiveFolder_->setToolTip(folder);
    });
    auto *archiveRow = new QWidget(this);
    archiveRow->setObjectName("archivePathRow");
    auto *archiveLayout = new QHBoxLayout(archiveRow);
    archiveLayout->setContentsMargins(0, 0, 0, 0);
    auto *editable = new QtFormComboBox(this);
    editable->enableTextEditing();
    archivePath_ = editable;
    archivePath_->setObjectName("archivePath");
    archivePath_->setCompleter(nullptr);
    archivePath_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    archivePath_->setMinimumContentsLength(20);
    archivePath_->setInsertPolicy(QComboBox::NoInsert);
    for (unsigned i = 0; i < m_RegistryInfo.ArcPaths.Size() && i < 20; i++)
        archivePath_->addItem(m_RegistryInfo.ArcPaths[i]);
    name_ = archivePath_->lineEdit();
    name_->setObjectName("archiveName");
    connect(name_, &QLineEdit::textChanged, this,
            [this](const QString &name) { archiveNameState_.m_ArchivePath = name; });
    archiveLayout->addWidget(archivePath_, 1);
    auto *folderRow = new QWidget(archiveField);
    auto *folderLayout = new QHBoxLayout(folderRow);
    folderLayout->setContentsMargins(0, 0, 0, 0);
    folderLayout->addWidget(archiveFolder_, 1);
    auto *browse = new QPushButton(folderRow);
    browse->setObjectName("archiveBrowse");
    browse->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    QtBindLocalText(browse, "ArchiveRedesign", QT_TRANSLATE_NOOP("ArchiveRedesign", "Browse…"));
    folderLayout->addWidget(browse);
    archiveRow->setFocusProxy(archivePath_);
    auto *archiveLabel = new QLabel("&Archive:", this);
    archiveLabel->setObjectName("archiveLabel");
    archiveLabel->setBuddy(archivePath_);
    archiveLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    auto *folderLabel = new QLabel(archiveField);
    folderLabel->setObjectName("archiveFolderLabel");
    folderLabel->setBuddy(archiveFolder_);
    QtBindLocalText(folderLabel, "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Destination folder"));
    QtBindLocalText(archiveFolder_, "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Destination folder"), true);
    fieldLayout->addRow(archiveLabel, archiveRow);
    fieldLayout->addRow(folderLabel, folderRow);
    QWidget::setTabOrder(archivePath_, archiveFolder_);
    QWidget::setTabOrder(archiveFolder_, browse);
    return browse;
}

void CreateArchiveDialog::configureFormMetrics() {
#ifdef Q_OS_MACOS
    for (auto *check : findChildren<QCheckBox *>())
        check->setMinimumHeight(check->sizeHint().height());
#endif
    for (auto *combo : findChildren<QComboBox *>())
        combo->setMinimumHeight(combo->minimumSizeHint().height());
    modeButton_->setMinimumWidth(modeButton_->sizeHint().width());
}

void CreateArchiveDialog::createArchiveForm(QVBoxLayout *layout) {
    auto *basic = new QWidget(layout->parentWidget());
    auto *form = QtCreateDialogForm();
    basic->setLayout(form);
    auto *browse = createArchiveDestination(form);
    format_ = new QtFormComboBox(basic);
    format_->setObjectName("archiveFormat");
    populateArchiveFormats();
    if (!codecs_) {
        const int savedFormat = format_->findText(m_RegistryInfo.ArcType, Qt::MatchFixedString);
        format_->setCurrentIndex(savedFormat >= 0 ? savedFormat : 0);
    }
    if (codecs_ && codecs_->result() != S_OK)
        format_->setToolTip(codecs_->error());
    configureArchiveName(format_->currentText());
    archiveNameState_.SetArchiveName(suggestedArchiveName_);
    name_->setText(archiveNameState_.m_ArchivePath);
    {
        updateMode_ = new QtFormComboBox(this);
        updateMode_->setObjectName("archiveUpdateMode");
        updateMode_->addItem("Add and replace files", int(NCompressDialog::NUpdateMode::kAdd));
        updateMode_->addItem("Update and add files", int(NCompressDialog::NUpdateMode::kUpdate));
        updateMode_->addItem("Freshen existing files", int(NCompressDialog::NUpdateMode::kFresh));
    }
    pathMode_ = new QtFormComboBox(this);
    pathMode_->setObjectName("archivePathMode");
    pathMode_->addItem("Relative pathnames", int(NWildcard::k_RelatPath));
    pathMode_->addItem("Full pathnames", int(NWildcard::k_FullPath));
    pathMode_->addItem("Absolute paths", int(NWildcard::k_AbsPath));
    layout->addWidget(basic);
    createOptionSections(layout, form);
    for (auto *combo : findChildren<QComboBox *>())
        connect(combo, &QComboBox::currentTextChanged, this,
                &CreateArchiveDialog::updateRedesignSummary);
    for (auto *edit : findChildren<QLineEdit *>())
        connect(edit, &QLineEdit::textChanged, this, &CreateArchiveDialog::updateRedesignSummary);
    for (auto *check : findChildren<QCheckBox *>())
        connect(check, &QCheckBox::toggled, this, &CreateArchiveDialog::updateRedesignSummary);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString resolved = archivePath();
        UString draft = ToUString(QDir::toNativeSeparators(name_->text()));
        draft.Trim();
        const UString leaf(draft.Ptr(unsigned(draft.ReverseFind_PathSepar() + 1)));
        const bool directoryDraft = !name_->text().contains(QChar::Null) &&
                                    (leaf.IsEmpty() || leaf.IsEqualTo(".") || leaf.IsEqualTo(".."));
        const bool nameIncludesPath = NWindows::NFile::NName::GetRootPrefixSize(draft) != 0 ||
                                      NWindows::NFile::NName::FindSepar(draft) >= 0;
        const QFileInfo target(resolved);
        const QString initial = resolved.isEmpty() ? archiveNameState_.StartDirPrefix
                                : directoryDraft   ? target.absoluteFilePath()
                                                   : target.absolutePath();
        UString folder;
        if (MyBrowseForFolder(
                this,
                ToUString(QCoreApplication::translate("ArchiveRedesign", "Destination folder")),
                ToUString(initial), folder)) {
            archiveFolder_->setText(QDir::toNativeSeparators(ToQString(folder)));
            if (directoryDraft) {
                name_->clear();
                name_->setFocus();
                return;
            }
            if (nameIncludesPath) {
                const QString enteredName = QDir::fromNativeSeparators(name_->text());
                const QString filename = resolved.isEmpty()
                                             ? enteredName.mid(enteredName.lastIndexOf(u'/') + 1)
                                             : target.fileName();
                if (!filename.isEmpty())
                    name_->setText(filename);
            }
            archiveFolder_->setFocus();
            validateBrowsedDestination();
        } else {
            archiveFolder_->setFocus();
        }
    });
    connect(archivePath_, &QComboBox::activated, this, [this](int index) {
        CCompressDialog path = archiveNameState_;
        const QString selectedPath = archivePath_->itemText(index);
        path.Format = format_->currentText();
        path.ArcPath_WasChanged(selectedPath);
        format_->setCurrentText(path.Format);
        path.SetArcPathFields(selectedPath);
        archiveNameState_.DirPrefix = path.DirPrefix;
        archiveFolder_->setText(QDir::toNativeSeparators(path.DirPrefix));
        name_->setText(path.m_ArchivePath);
    });
}

void CreateArchiveDialog::createFooter(QVBoxLayout *layout) {
    auto *buttons = new QtLangButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons_ = buttons;
    buttons->SetAcceptText("ArchiveRedesign",
                           QT_TRANSLATE_NOOP("ArchiveRedesign", "Create archive"));
    auto *footer = new QWidget(this);
    auto *row = new QHBoxLayout(footer);
    row->setContentsMargins(0, 0, 0, 0);
    modeButton_ = new QPushButton(footer);
    modeButton_->setObjectName("archiveExpertOptions");
    modeButton_->setAutoDefault(false);
    QtBindLocalText(modeButton_, "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Expert mode"));
    connect(modeButton_, &QPushButton::clicked, this, [this] { setExpertMode(!expertMode_); });
    row->addWidget(modeButton_);
    row->addStretch();
    row->addWidget(buttons_);
    layout->addWidget(footer);

    connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons_, &QDialogButtonBox::accepted, this, &CreateArchiveDialog::validateAndAccept);
}
