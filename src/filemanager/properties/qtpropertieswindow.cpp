#include "filemanager/properties/qtpropertieswindow.h"
#include "7zip/PropID.h"
#include "7zip/UI/FileManager/resource.h"
#include "Common/StringConvert.h"
#include "Windows/PropVariantConv.h"
#include "filemanager/FormatUtils.h"
#include "filemanager/properties/qtpropertyformat.h"
#include "localization/qtlangbuttonbox.h"
#include "localization/qtlangcontrols.h"
#include "platform/locale/qtregionalsettings.h"
#include "settings/ViewSettings.h"
#include "ui/controls/qtdisclosure.h"
#include "ui/controls/qtitemnames.h"
#include "ui/controls/qtsourcesummary.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/formatting/qtregionalformat.h"
#include "ui/theme/qtcommandicons.h"
#include "ui/theme/qtuitheme.h"
#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QPointer>
#include <QPushButton>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>

namespace {
constexpr int kCaptionWidth = 130;
using Scope = QtPropertyReport::Scope;
QString text(const char *source) { return QCoreApplication::translate("PropertiesWindow", source); }
QString available(const QString &value) {
    return value.isEmpty() ? text(QT_TRANSLATE_NOOP("PropertiesWindow", "Not available")) : value;
}
QtDisclosure *addSection(QVBoxLayout &layout, QWidget *content, QWidget *parent,
                         bool expanded = true) {
    auto *section = new QtDisclosure(content, parent);
    auto *heading = section->button();
    heading->setFont(QtUiTheme::emphasizedText(heading->font()));
    section->setExpanded(expanded);
    layout.addWidget(section);
    return section;
}
QString scopeName(const QtPropertyReport::Group &group) {
    switch (group.scope) {
    case Scope::Selection:
        return "propertiesSelection";
    case Scope::Folder:
        return "propertiesFolder";
    case Scope::Archive:
        return QString("propertiesArchive%1").arg(group.level);
    case Scope::ArchiveLink:
        return QString("propertiesArchiveEntry%1").arg(group.level);
    case Scope::UnopenedArchive:
        return "propertiesUnopenedArchive";
    case Scope::Checksums:
        return "propertiesChecksums";
    }
    return {};
}
} // namespace

QtPropertiesWindow::QtPropertiesWindow(QtPropertyReport report, QWidget *parent,
                                       std::function<QWidget *()> returnFocus,
                                       const QStringList &checksumMethods,
                                       QtPropertiesChecksums::Calculate calculate,
                                       CalculateSize calculateSize)
    : QDialog(parent, Qt::Window), report_(std::move(report)),
      returnFocus_(std::move(returnFocus)) {
    setObjectName("selectedPropertiesDialog");
    setWindowModality(Qt::NonModal);
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    QtBindLangText(this, IDS_PROPERTIES);
    auto *buttons = new QtLangButtonBox(QDialogButtonBox::NoButton, this);
    buttons->setObjectName("propertiesActions");
    auto *copy = buttons->addButton(QString(), QDialogButtonBox::ActionRole);
    copy->setObjectName("propertiesCopyInformation");
    copy->setAutoDefault(false);
    QtBindLocalText(copy, "PropertiesWindow",
                    QT_TRANSLATE_NOOP("PropertiesWindow", "Copy information"));
    connect(copy, &QPushButton::clicked, this,
            [this] { QApplication::clipboard()->setText(Information()); });
    auto *layout = QtCreateDialogLayout(*this, *buttons, QtDialogContent::KeyboardScrollable);
    const bool directory =
        report_.items.isEmpty() ||
        (report_.items.size() == 1 && report_.items.first().directory.value_or(false));
    summary_ = new QtSourceSummary(
        QtCommandSymbol(directory ? QtCommandIcon::Folder : QtCommandIcon::File, this), {}, {},
        this);
    summary_->setObjectName("propertiesIdentity");
    summary_->SetIdentityPresentation(36, 1.25);
    summary_->SetSelectable(true);
    layout->addWidget(summary_);
    auto *primary = new QtMetadataRows(this, kCaptionWidth);
    primary->setObjectName("propertiesPrimary");
    if (calculateSize && ReportedSize().isEmpty()) {
        calculateSize_ = new QPushButton(primary);
        calculateSize_->setObjectName("calculatePropertiesSize");
        calculateSize_->setAutoDefault(false);
        QtBindLocalText(calculateSize_, "PropertiesWindow",
                        QT_TRANSLATE_NOOP("PropertiesWindow", "Calculate"));
        connect(calculateSize_, &QPushButton::clicked, this,
                [this, calculateSize = std::move(calculateSize)] {
                    const QPointer<QtPropertiesWindow> owner(this);
                    calculateSize_->setEnabled(false);
                    UInt64 bytes = 0;
                    const HRESULT result = calculateSize(this, bytes);
                    if (!owner)
                        return;
                    calculateSize_->setEnabled(true);
                    if (result == S_OK) {
                        calculatedSize_ = bytes;
                        Refresh();
                        size_->setFocus();
                        return;
                    }
                    calculateSize_->setFocus();
                    if (result != E_ABORT)
                        QToolTip::showText(
                            calculateSize_->mapToGlobal(calculateSize_->rect().bottomLeft()),
                            text(QT_TRANSLATE_NOOP("PropertiesWindow", "Calculation failed")),
                            calculateSize_);
                });
    }
    size_ = primary->AddRow("PropertiesWindow", QT_TRANSLATE_NOOP("PropertiesWindow", "Size"), {},
                            "propertiesSize", QtMetadataRows::ValueLayout::Inline, calculateSize_);
    modified_ =
        primary->AddRow("PropertiesWindow", QT_TRANSLATE_NOOP("PropertiesWindow", "Modified"), {},
                        "propertiesModified");
    location_ =
        primary->AddRow("PropertiesWindow", QT_TRANSLATE_NOOP("PropertiesWindow", "Location"), {},
                        "propertiesLocation", QtMetadataRows::ValueLayout::Stacked);
    for (const auto &group : report_.groups)
        for (const auto row : group.rows)
            if (IsPrimaryComment(group.scope, row))
                AddPropertyRow(*primary, group.scope, row, QtMetadataRows::ValueLayout::Stacked);
    auto *general = addSection(*layout, primary, this);
    QtBindLocalText(general->button(), "PropertiesWindow",
                    QT_TRANSLATE_NOOP("PropertiesWindow", "General"));
    if (report_.items.size() > 1) {
        auto *list = new QtItemNames(QAbstractItemView::ExtendedSelection, this);
        selectedNames_ = list;
        list->setObjectName("propertiesSelectedNames");
        list->WrapEntries();
        QtKeepScrollBarsOutside(*list);
        auto *section = addSection(*layout, list, this);
        section->setObjectName("propertiesSelectedObjects");
        QtBindLocalText(section->button(), "PropertiesWindow",
                        QT_TRANSLATE_NOOP("PropertiesWindow", "Selected objects"));
    }
    for (qsizetype i = 0; i < report_.groups.size(); ++i)
        BuildGroup(i, *layout);
    if (!checksumMethods.isEmpty() && calculate) {
        checksums_ =
            new QtPropertiesChecksums(checksumMethods, std::move(calculate), this, kCaptionWidth);
        auto *section = addSection(*layout, checksums_, this, false);
        section->setObjectName("propertiesChecksumActions");
        QtBindLocalText(section->button(), "CommandMenus",
                        QT_TRANSLATE_NOOP("CommandMenus", "Checksums"));
    }
    Refresh();
    resize(460, sizeHint().height());
    QtTrackScrollableDialogHeight(*this);
    QtRegionalSettings::Observe(*this, [this] { Refresh(); });
}

bool QtPropertiesWindow::IsPrimaryComment(Scope scope, unsigned row) const {
    return report_.PropertyID(row) == kpidComment &&
           (scope == Scope::Selection || (scope == Scope::Folder && report_.items.isEmpty()));
}

void QtPropertiesWindow::AddPropertyRow(QtMetadataRows &values, Scope scope, unsigned row,
                                         QtMetadataRows::ValueLayout layout) {
    const auto controls = values.AddLiteralRow(Caption(row, scope, true), Value(row), {}, layout);
    controls.value->setObjectName(QString("propertyValue%1").arg(row));
    rows_.append({row, scope, controls});
}

void QtPropertiesWindow::BuildGroup(qsizetype index, QVBoxLayout &layout) {
    const auto &group = report_.groups[index];
    auto *values = new QtMetadataRows(this, kCaptionWidth, QtMetadataRows::RowStyle::Alternating);
    values->setObjectName(scopeName(group));
    int count = 0;
    for (const auto row : group.rows) {
        if (report_.selectionSummaryRow == row)
            continue; // SourceSummary already owns the selected-object count.
        const auto property = report_.PropertyID(row);
        if (IsPrimaryComment(group.scope, row))
            continue;
        const auto valueLayout = property == kpidComment || property == kpidPath
                                     ? QtMetadataRows::ValueLayout::Stacked
                                     : QtMetadataRows::ValueLayout::Inline;
        AddPropertyRow(*values, group.scope, row, valueLayout);
        ++count;
    }
    if (!count) {
        delete values;
        return;
    }
    auto *section = addSection(layout, values, this);
    section->setObjectName(values->objectName() + "Disclosure");
    sections_.append({index, section});
}

QString QtPropertiesWindow::SummaryName() const {
    if (report_.items.size() == 1)
        return available(report_.items.first().name);
    if (report_.items.size() > 1)
        return QtSelectedItemsText(int(report_.items.size()));
    const QString name = QFileInfo(QDir::cleanPath(report_.location)).fileName();
    return name.isEmpty() ? available(report_.location) : name;
}
QString QtPropertiesWindow::SummaryType() const {
    if (report_.items.size() > 1) {
        int folders = 0;
        for (const auto &item : report_.items) {
            if (!item.directory)
                return QtSelectedItemsText(int(report_.items.size()));
            folders += *item.directory;
        }
        return text(QT_TRANSLATE_NOOP("PropertiesWindow", "Files: %1 · Folders: %2"))
            .arg(report_.items.size() - folders)
            .arg(folders);
    }
    if (report_.items.isEmpty() || report_.items.first().directory.value_or(false))
        return text(QT_TRANSLATE_NOOP("PropertiesWindow", "Folder"));
    for (const auto &group : report_.groups)
        if (group.scope == Scope::Selection) {
            const QString type = report_.Property(group, kpidType);
            if (!type.isEmpty())
                return type;
        }
    if (!report_.items.first().directory)
        return available({});
    for (const auto &group : report_.groups)
        if (group.scope == Scope::Archive)
            return text(QT_TRANSLATE_NOOP("PropertiesWindow", "File inside archive"));
    return text(QT_TRANSLATE_NOOP("PropertiesWindow", "File"));
}
QString QtPropertiesWindow::ReportedSize() const {
    const auto scope = report_.items.isEmpty() ? Scope::Folder : Scope::Selection;
    for (const auto &group : report_.groups)
        if (group.scope == scope) {
            const QString value = PropertyValue(group, kpidSize);
            if (!value.isEmpty())
                return value;
        }
    return {};
}
QString QtPropertiesWindow::SummarySize() const {
    if (calculatedSize_)
        return QtRegionalFormat::bytes(*calculatedSize_);
    const QString reported = ReportedSize();
    if (!reported.isEmpty())
        return reported;
    const bool folder = report_.items.isEmpty() || report_.items.first().directory.value_or(false);
    return folder || report_.items.size() > 1
               ? text(QT_TRANSLATE_NOOP("PropertiesWindow", "Not calculated"))
               : QtRegionalFormat::bytes(std::nullopt);
}
QString QtPropertiesWindow::SummaryModified() const {
    if (report_.items.size() > 1)
        return text(QT_TRANSLATE_NOOP("PropertiesWindow", "Not applicable"));
    const auto scope = report_.items.isEmpty() ? Scope::Folder : Scope::Selection;
    for (const auto &group : report_.groups)
        if (group.scope == scope) {
            const QString value = PropertyValue(group, kpidMTime);
            if (!value.isEmpty())
                return value;
        }
    return QString::fromUtf8("—");
}
QString QtPropertiesWindow::SummaryLocation() const {
    if (report_.items.size() == 1 && !report_.items.first().prefix.isEmpty())
        return QDir(report_.location).filePath(report_.items.first().prefix);
    return available(report_.location);
}
QString QtPropertiesWindow::GroupTitle(const QtPropertyReport::Group &group) const {
    QString title;
    switch (group.scope) {
    case Scope::Selection:
        title = report_.items.size() > 1
                    ? text(QT_TRANSLATE_NOOP("PropertiesWindow", "Source totals (may be partial)"))
                    : text(QT_TRANSLATE_NOOP("PropertiesWindow", "Technical information"));
        break;
    case Scope::Folder:
        title = text(QT_TRANSLATE_NOOP("PropertiesWindow", "Current folder"));
        break;
    case Scope::Archive:
        title = text(QT_TRANSLATE_NOOP("PropertiesWindow", "Archive %1")).arg(group.level + 1);
        break;
    case Scope::ArchiveLink:
        title = text(QT_TRANSLATE_NOOP("PropertiesWindow", "Parent archive entry %1"))
                    .arg(group.level + 1);
        break;
    case Scope::UnopenedArchive:
        title = text(QT_TRANSLATE_NOOP("PropertiesWindow", "Unopened archive"));
        break;
    case Scope::Checksums:
        title = text(QT_TRANSLATE_NOOP("PropertiesWindow", "Checksums"));
        break;
    }
    return title;
}
QString QtPropertiesWindow::Caption(unsigned row, Scope scope, bool compact) const {
    const auto native = report_.nativeValues.constFind(row);
    if (scope == Scope::Folder && native != report_.nativeValues.cend() && native->id == kpidPath)
        return text(QT_TRANSLATE_NOOP("PropertiesWindow", "Location"));
    const auto id = report_.PropertyID(row);
    if (compact && id == kpidChangeTime)
        return text(QT_TRANSLATE_NOOP("PropertiesWindow", "Metadata changed"));
    if (compact && scope == Scope::Selection && id == kpidPackSize)
        return text(QT_TRANSLATE_NOOP("PropertiesWindow", "Packed size"));
    if (scope == Scope::Selection && report_.items.size() > 1 && id == kpidSize &&
        native != report_.nativeValues.cend() &&
        native->availability != QtPropertyReport::Availability::Known)
        return text(QT_TRANSLATE_NOOP("PropertiesWindow", "Reported size (may be partial)"));
    if (compact && scope == Scope::Selection && id == kpidSize)
        return text(QT_TRANSLATE_NOOP("PropertiesWindow", "Size"));
    if (compact)
        return ToQString(report_.Strings[row]);
    if (id == kpidCRC || id == kpidChecksum)
        return ToQString(report_.Strings[row]) + " " +
               text(QT_TRANSLATE_NOOP("PropertiesWindow", "(stored metadata)"));
    if (scope == Scope::Selection && id == kpidPackSize)
        return text(QT_TRANSLATE_NOOP("PropertiesWindow", "Reported packed size (may be partial)"));
    return ToQString(report_.Strings[row]);
}
QString QtPropertiesWindow::Value(unsigned row) const {
    const auto source = report_.nativeValues.constFind(row);
    if (source != report_.nativeValues.cend() &&
        source->availability == QtPropertyReport::Availability::Unknown)
        return available({});
    if (source != report_.nativeValues.cend() &&
        source->availability == QtPropertyReport::Availability::Partial &&
        (source->id == kpidNumSubDirs || source->id == kpidNumSubFiles))
        return text(QT_TRANSLATE_NOOP("PropertiesWindow", "At least %1"))
            .arg(ToQString(report_.Values[row]));
    if (source != report_.nativeValues.cend() && IsByteSizeProp(source->id)) {
        if (const auto value = QtUnsignedPropertyValue(source->value))
            return QtRegionalFormat::exactBytes(*value);
    }
    if (source != report_.nativeValues.cend() && source->value.vt == VT_FILETIME)
        return QtFormatPropertyTime(source->value).detail;
    return ToQString(report_.Values[row]);
}
QString QtPropertiesWindow::PropertyValue(const QtPropertyReport::Group &group, UInt32 id,
                                          bool detail) const {
    for (const auto row : group.rows) {
        const auto source = report_.nativeValues.constFind(row);
        if (source == report_.nativeValues.cend() || source->id != id)
            continue;
        if (source->availability != QtPropertyReport::Availability::Known)
            break;
        if (detail)
            return Value(row);
        if (id == kpidMTime)
            return QtFormatPropertyTime(source->value).display;
        if (const auto value = QtUnsignedPropertyValue(source->value))
            return QtRegionalFormat::bytes(*value);
    }
    return {};
}
void QtPropertiesWindow::Refresh() {
    for (unsigned i = 0; i < report_.Strings.Size(); ++i)
        report_.RefreshRow(i);
    QString path = report_.location;
    if (!path.isEmpty() && report_.items.size() == 1)
        path = QDir(path).filePath(report_.items.first().prefix + report_.items.first().name);
    const QString name = SummaryName();
    const QString type = SummaryType();
    summary_->SetSource(name, path);
    summary_->SetDescription(report_.items.size() > 1 && type == name ? QString() : type);
    location_->setText(SummaryLocation());
    size_->setText(SummarySize());
    modified_->setText(SummaryModified());
    QString exactSize;
    modified_->setToolTip({});
    const auto primaryScope = report_.items.isEmpty() ? Scope::Folder : Scope::Selection;
    for (const auto &group : report_.groups)
        if (group.scope == primaryScope) {
            exactSize = PropertyValue(group, kpidSize, true);
            if (report_.items.size() <= 1)
                modified_->setToolTip(PropertyValue(group, kpidMTime, true));
        }
    if (calculateSize_) {
        calculateSize_->setAccessibleDescription(
            text(QT_TRANSLATE_NOOP("PropertiesWindow", "Size")));
        calculateSize_->setVisible(!calculatedSize_);
    }
    if (calculatedSize_)
        exactSize = QtRegionalFormat::exactBytes(*calculatedSize_);
    size_->setToolTip(exactSize);
    summary_->SetDetail(exactSize.isEmpty() ? QString() : size_->text(), exactSize);
    if (selectedNames_) {
        QStringList names;
        for (const auto &item : report_.items)
            names.append(item.prefix + available(item.name));
        selectedNames_->SetNames(names);
    }
    for (const auto &row : rows_) {
        const QString caption = Caption(row.source, row.scope, true);
        const QString fullCaption = Caption(row.source, row.scope);
        row.controls.caption->setText(caption);
        row.controls.caption->setToolTip(caption == fullCaption ? QString() : fullCaption);
        row.controls.value->setAccessibleName(fullCaption);
        row.controls.value->setText(Value(row.source));
    }
    for (const auto &section : sections_)
        section.control->button()->setText(
            GroupTitle(report_.groups[section.group]));
}
QString QtPropertiesWindow::Information() const {
    QStringList result{
        SummaryName(), SummaryType(),
        text(QT_TRANSLATE_NOOP("PropertiesWindow", "Location")) + ": " + SummaryLocation(),
        text(QT_TRANSLATE_NOOP("PropertiesWindow", "Size")) + ": " + SummarySize(),
        text(QT_TRANSLATE_NOOP("PropertiesWindow", "Modified")) + ": " + SummaryModified()};
    if (report_.items.size() > 1)
        for (const auto &item : report_.items)
            result.append(item.prefix + available(item.name));
    for (const auto &group : report_.groups) {
        if (group.rows.isEmpty())
            continue;
        result.append("\n" + GroupTitle(group));
        for (const auto row : group.rows)
            if (report_.selectionSummaryRow != row)
                result.append(Caption(row, group.scope) + ": " + Value(row));
    }
    if (checksums_) {
        const auto checksums = checksums_->Information();
        if (!checksums.isEmpty()) {
            result.append("\n" + QCoreApplication::translate("CommandMenus", "Checksums"));
            result.append(checksums);
        }
    }
    return result.join('\n') + '\n';
}
void QtPropertiesWindow::changeEvent(QEvent *event) {
    if ((event->type() == QEvent::LanguageChange || event->type() == QEvent::LocaleChange) &&
        summary_)
        Refresh();
    QDialog::changeEvent(event);
}
void QtPropertiesWindow::done(int result) {
    const bool restoreFocus = isActiveWindow();
    const auto returnFocus = returnFocus_;
    QDialog::done(result);
    if (!restoreFocus || !returnFocus)
        return;
    const QPointer<QWidget> focus = returnFocus();
    if (focus && focus->isVisible() && focus->isEnabled()) {
        focus->window()->activateWindow();
        if (focus)
            focus->setFocus(Qt::OtherFocusReason);
    }
}
