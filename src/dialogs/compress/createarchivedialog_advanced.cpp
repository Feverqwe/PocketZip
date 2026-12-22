#include "7zip/PropID.h"
#include "7zip/UI/GUI/CompressDialogRes.h"
#include "archive/codecs/archivecodeccatalog.h"
#include "dialogs/compress/createarchivedialog.h"
#include "dialogs/compress/qtcompressoptionsdialog.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtdisclosure.h"
#include "ui/controls/qtresponsiverow.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/theme/qtuitheme.h"
#include <QPlainTextEdit>
#include <QToolButton>

void CreateArchiveDialog::createOptionSections(QVBoxLayout *layout, QFormLayout *basic) {
    basic->addRow("Archive format:", format_);

    simpleContent_ = new QWidget(layout->parentWidget());
    auto *simple = QtCreateDisclosureLayout();
    simpleContent_->setLayout(simple);
    layout->addWidget(simpleContent_);
    createEncryptionOptions(simple);

    auto *levelField = new QWidget(simpleContent_);
    simpleCompression_ = QtCreateDialogForm(levelField);
    simpleCompression_->setContentsMargins(0, 0, 0, 0);
    additionalOptions_ = new QtDisclosure(levelField, simpleContent_);
    additionalOptions_->setObjectName("archiveAdditionalSection");
    QtBindLocalText(additionalOptions_->button(), "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Compression level"));
    simple->addWidget(additionalOptions_);
    expertSummary_ = new QtWrappingLabel(simpleContent_);
    expertSummary_->setWordWrap(true);
    expertSummary_->setTextFormat(Qt::PlainText);
    expertSummary_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    simple->addWidget(expertSummary_);

    expertContent_ = new QWidget(layout->parentWidget());
    expertContent_->setObjectName("archiveExpertContent");
    auto *expert = QtCreateDisclosureLayout();
    expertContent_->setLayout(expert);
    auto *compression = new QGroupBox(expertContent_);
    compression->setObjectName("archiveCompressionColumn");
    QtBindLocalText(compression, "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Compression settings"));
    expertCompression_ = QtCreateDialogForm(compression);
    createCompressionOptions(expertCompression_);
    const auto level = expertCompression_->takeRow(level_);
    levelLabel_ = level.labelItem->widget();
    levelLabel_->hide();
    simpleCompression_->addRow(level.fieldItem->widget());
    delete level.labelItem;
    delete level.fieldItem;

    auto *right = new QWidget(expertContent_);
    expertRight_ = QtCreateDisclosureLayout();
    right->setLayout(expertRight_);
    expertRight_->setAlignment(Qt::AlignTop);
    auto *files = new QGroupBox(right);
    files->setObjectName("archiveFilesSection");
    QtBindLocalText(files, "ArchiveRedesign", QT_TRANSLATE_NOOP("ArchiveRedesign", "File settings"));
    auto *fileForm = QtCreateDialogForm(files);
    fileForm->addRow("Update mode:", updateMode_);
    fileForm->addRow("Path mode:", pathMode_);
    createLifecycleOptions(fileForm);
    createVolumeOptions(fileForm);
    const auto volumeCaption = QT_TRANSLATE_NOOP("ArchiveRedesign", "Volume size");
    QtBindLocalText(fileForm->labelForField(volume_), "ArchiveRedesign", volumeCaption);
    QtBindLocalText(volume_, "ArchiveRedesign", volumeCaption, true);
    expertRight_->addWidget(files);

    auto *details = new QWidget(expertContent_);
    auto *detailForm = QtCreateDialogForm(details);
    detailForm->setContentsMargins(0, 0, 0, 0);
    createCommandLineOptions(detailForm);
    expertRight_->addWidget(details);
    auto *metadata = new QPushButton(expertContent_);
    metadata->setObjectName("archiveMetadataOptions");
    metadata->setAutoDefault(false);
    QtBindLocalText(metadata, "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Metadata and time…"));
    connect(metadata, &QPushButton::clicked, this, &CreateArchiveDialog::editMetadata);
    connect(format_, &QComboBox::currentIndexChanged, metadata,
            [metadata](int index) { metadata->setEnabled(index >= 0); });
    metadata->setEnabled(format_->currentIndex() >= 0);
    expertRight_->addWidget(metadata, 0, Qt::AlignLeading);
    if (!selected_.isEmpty())
        expertRight_->addWidget(createSourcesSection(right));
    auto *columns = new QtResponsiveRow({compression, right}, expertContent_);
    columns->layout()->setSpacing(QtUiTheme::sectionSpacing);
    columns->layout()->setAlignment(compression, Qt::AlignTop);
    expert->addWidget(columns);
    layout->addWidget(expertContent_);
    expertContent_->hide();
}

QtDisclosure *CreateArchiveDialog::createSourcesSection(QWidget *parent) {
    auto *sources = new QPlainTextEdit(selected_.join('\n'), parent);
    sources->setObjectName("archiveSources");
    sources->setReadOnly(true);
    sources->setMaximumHeight(fontMetrics().lineSpacing() * 6);
    QtBindLocalText(sources, "ArchiveRedesign", QT_TRANSLATE_NOOP("ArchiveRedesign", "Sources"),
                    true);
    auto *sourceSection = new QtDisclosure(sources, parent);
    sourceSection->setObjectName("archiveSourcesSection");
    QtBindLocalText(sourceSection->button(), "ArchiveRedesign",
                    QT_TRANSLATE_NOOP("ArchiveRedesign", "Sources"));
    return sourceSection;
}

void CreateArchiveDialog::createLifecycleOptions(QFormLayout *form) {
    // CompressDialog.rc: right-hand Options group, Shared, Delete,
    // preceding Encryption.
    auto *group = new QWidget(this);
    group->setObjectName("archiveLifecycleOptions");
    auto *layout = new QVBoxLayout(group);
    layout->setContentsMargins(0, 0, 0, 0);
    sharedFiles_ = new QCheckBox("Compress shared files", group);
    sharedFiles_->setObjectName("archiveSharedFiles");
#ifndef Q_OS_WIN
    sharedFiles_->setEnabled(false);
    sharedFiles_->hide();
    QtBindLocalToolTip(sharedFiles_, "createarchivedialog_advanced",
                       QT_TRANSLATE_NOOP("createarchivedialog_advanced",
                                         "File sharing restrictions apply only on Windows."));
#endif
    layout->addWidget(sharedFiles_);
    form->addRow(group);
    // OnInit leaves this checkbox available for all update modes. The original
    // UpdateArchive owner validates incompatible action sets after confirmation.
}

void CreateArchiveDialog::createCommandLineOptions(QFormLayout *form) {
    parameters_ = new QLineEdit(this);
    parameters_->setObjectName("archiveParameters");
    const auto &options = Get_FormatOptions().Options;
    parameters_->setText(QString::fromWCharArray(options.Ptr(), options.Len()));
    QtBindLocalToolTip(parameters_, "createarchivedialog_advanced",
                       QT_TRANSLATE_NOOP("createarchivedialog_advanced",
                                         "Method parameters, for example: tm=off or mt=2."));
    form->addRow("&Parameters:", parameters_);
}

void CreateArchiveDialog::configureMetadataSource(CCompressDialog &source) const {
    source.Format = registryFormat_;
    source.MethodID = archiveNameState_.GetMethodID();
#ifdef Q_OS_WIN
    source.PreserveATime.SetVal_as_Supported(m_RegistryInfo.PreserveATime.Val);
#endif
    source.ArcInfo.Name = registryFormat_.toStdWString().c_str();
    source.ArcInfo.Flags = NArcInfoFlags::kCTime | NArcInfoFlags::kATime | NArcInfoFlags::kMTime |
                           NArcInfoFlags::kMTime_Default;
    source.ArcInfo.TimeFlags = TIME_PREC_TO_ARC_FLAGS_MASK(NFileTimeType::kWindows) |
                               TIME_PREC_TO_ARC_FLAGS_TIME_DEFAULT(NFileTimeType::kWindows);
    if (registryFormat_ == "zip")
        source.ArcInfo.TimeFlags |= TIME_PREC_TO_ARC_FLAGS_MASK(NFileTimeType::kUnix) |
                                    TIME_PREC_TO_ARC_FLAGS_MASK(NFileTimeType::kDOS);
    prepareMetadataSource(source);
}

void CreateArchiveDialog::applyMetadataSource(CCompressDialog &source,
                                              const CCompressDialog &initial,
                                              const NCompression::CFormatOptions &profile) {
    // Publish only metadata. Method/resource edits still belong to their controls.
    auto &target = Get_FormatOptions();
    target.TimePrec = profile.TimePrec;
    target.MTime = profile.MTime;
    target.CTime = profile.CTime;
    target.ATime = profile.ATime;
    target.SetArcMTime = profile.SetArcMTime;
    auto converted = m_RegistryInfo;
    source.SaveMetadataOptions(converted);
    const auto publish = [&](const CBool1 &value, const CBool1 &before, CBoolPair &registry,
                             const CBoolPair &convertedRegistry, CBoolPair &request,
                             const CBoolPair &convertedRequest, const CBoolPair &initialRequest) {
        if (value.Val == before.Val)
            return;
        registry = convertedRegistry;
        if (fixedSources_) {
            request = convertedRequest;
            // Source acceptance normalizes false into an implicit request.
            // This form is read again: retain an explicit command override
            // so a saved true value cannot override the user's false choice.
            if (initialRequest.Def)
                request.Def = true;
        }
    };
    publish(source.SymLinks, initial.SymLinks, m_RegistryInfo.SymLinks, converted.SymLinks,
            archiveNameState_.Info.SymLinks, source.Info.SymLinks, initial.Info.SymLinks);
    publish(source.HardLinks, initial.HardLinks, m_RegistryInfo.HardLinks, converted.HardLinks,
            archiveNameState_.Info.HardLinks, source.Info.HardLinks, initial.Info.HardLinks);
    publish(source.AltStreams, initial.AltStreams, m_RegistryInfo.AltStreams, converted.AltStreams,
            archiveNameState_.Info.AltStreams, source.Info.AltStreams, initial.Info.AltStreams);
    publish(source.NtSecurity, initial.NtSecurity, m_RegistryInfo.NtSecurity, converted.NtSecurity,
            archiveNameState_.Info.NtSecurity, source.Info.NtSecurity, initial.Info.NtSecurity);
    if (source.PreserveATime.Supported && source.PreserveATime.Val != initial.PreserveATime.Val) {
        m_RegistryInfo.PreserveATime.Val = source.PreserveATime.Val;
        m_RegistryInfo.PreserveATime.Def = true;
    }
}

void CreateArchiveDialog::prepareMetadataSource(CCompressDialog &source) const {
    if (fixedSources_)
        source.Info = archiveNameState_.Info;
    if (codecs_ && codecs_->result() == S_OK) {
        const int index = codecs_->formatIndex(registryFormat_);
        if (index >= 0)
            source.ArcInfo = codecs_->nativeCodecs().Formats[unsigned(index)];
    }
    source.LoadMetadataOptions(m_RegistryInfo);
}

void CreateArchiveDialog::updateAdvancedSummary() {
    CCompressDialog source;
    prepareMetadataSource(source);
    source.FormatOptions = &Get_FormatOptions();
    source.ShowOptionsString();
    hasMetadataOptions_ = !source.OptionsString.IsEmpty();
    updateRedesignSummary();
}

void CreateArchiveDialog::updateRedesignSummary() {
    if (!additionalOptions_ || !volume_ || !parameters_)
        return;
    auto *levelForm = expertMode_ ? expertCompression_ : simpleCompression_;
    levelForm->setRowVisible(level_, level_->count() > 1);
    additionalOptions_->setVisible(level_->count() > 1);
    const bool nondefaultLevel = level_->count() > 1 && level_->currentData().toUInt() != 5;
    additionalOptions_->setSummary(nondefaultLevel ? level_->currentText() : QString());
    QStringList summary;
    if (updateMode_->currentData().toInt() != NCompressDialog::NUpdateMode::kAdd)
        summary.append(updateMode_->currentText());
    if (pathMode_->currentData().toInt() != NWildcard::k_RelatPath)
        summary.append(pathMode_->currentText());
    if (sharedFiles_->isEnabled() && sharedFiles_->isChecked())
        summary.append(sharedFiles_->text());
    if (volume_->isEnabled() && !volume_->currentText().trimmed().isEmpty())
        summary.append(QCoreApplication::translate("ArchiveRedesign", "Volumes enabled"));
    if (hasMetadataOptions_)
        summary.append(QCoreApplication::translate("ArchiveRedesign", "Metadata and time"));
    bool custom = memUse_->isEnabled() && Get_MemUse_Spec().IsDefined;
    for (auto *combo : {method_, dictionary_, wordSize_, solidBlock_, threads_})
        custom |= combo->isEnabled() && combo->currentIndex() > 0;
    // Method properties can contain arbitrary user text. Summarize their presence.
    if (custom || (parameters_->isEnabled() && !parameters_->text().trimmed().isEmpty()))
        summary.append(QCoreApplication::translate("ArchiveRedesign", "Custom compression settings"));
    expertSummary_->setText(summary.join(QStringLiteral(" · ")));
    expertSummary_->setVisible(!summary.isEmpty());
}
