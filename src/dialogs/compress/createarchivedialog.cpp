#include "dialogs/compress/createarchivedialog.h"
#include "settings/RegistryUtils.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/lifecycle/qttaskpresentation.h"

CreateArchiveDialog::CreateArchiveDialog(const QString &directory,
                                         const QStringList &initialSources, QWidget *parent,
                                         std::shared_ptr<const ArchiveCodecCatalog> codecs,
                                         const CCompressDialog *sourceDialog)
    : QDialog(parent), codecs_(std::move(codecs)) {
    // The full archive form needs the whole work area even when its owner sits
    // low on screen. exec() keeps it modal as a separate desktop dialog.
    setWindowModality(Qt::ApplicationModal);
    QtTaskPresentation::Watch(*this, QtOperationPhase::Draft);
    setObjectName("createArchiveDialog");
    auto *contentLayout = QtCreateDialogLayout(*this, QtDialogContent::Scrollable);
    createFooter(static_cast<QVBoxLayout *>(layout()));
    m_RegistryInfo.Load(compressionSettingsPath());
    m_RegistryInfo.ArcType = NCompression::ReadDefaultFormat(FmSettingsPath());
    fixedSources_ = sourceDialog != nullptr;
    if (sourceDialog)
        archiveNameState_ = *sourceDialog;
    else
        archiveNameState_.DirPrefix = directory;
    archiveNameState_.StartDirPrefix = directory;
    prepareInitialSources(initialSources);
    createArchiveForm(contentLayout);
    // Cocoa layout-item margins can extend a combo or group frame past its
    // allocated column/scroll area. Keep the complete source controls exposed.
    for (auto *combo : findChildren<QComboBox *>())
        combo->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    for (auto *combo : {format_, level_, method_, dictionary_, wordSize_, solidBlock_, threads_,
                        memUse_, updateMode_, pathMode_, encryption_}) {
        combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        combo->setMinimumContentsLength(combo == memUse_ ? 6 : 10);
    }
    for (auto *group : findChildren<QGroupBox *>())
        group->setAttribute(Qt::WA_LayoutUsesWidgetRect);
#ifdef Q_OS_MACOS
    // Cocoa checkbox layout-item margins can extend a spanning form row
    // beyond its group and scroll viewport.
    for (auto *check : findChildren<QCheckBox *>())
        check->setAttribute(Qt::WA_LayoutUsesWidgetRect);
#endif
    // Source MY_CHECKBOX/PushButton controls participate in Tab traversal.
    // QMacStyle otherwise gives buttons only the restricted TabFocus policy.
    for (auto *button : findChildren<QAbstractButton *>())
        button->setFocusPolicy(Qt::StrongFocus);
    BindLanguage();
    if (fixedSources_)
        initializeSourceControls(sourceDialog->Info);
    updateRedesignSummary();
    configureFormMetrics();
    resize(qMax(510, minimumSizeHint().width()), sizeHint().height());
    QtTrackScrollableDialogHeight(*this);
    name_->setFocus(Qt::OtherFocusReason);
    const QString name = QDir::fromNativeSeparators(name_->text());
    const qsizetype start = name.lastIndexOf(u'/') + 1;
    const qsizetype dot = name.lastIndexOf(u'.');
    const qsizetype end = dot > start ? dot : name.size();
    name_->setSelection(int(start), int(end - start));
}
