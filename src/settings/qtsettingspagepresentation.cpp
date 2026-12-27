#include "dialogs/browse/BrowseDialog.h"
#include "localization/qtlangcontrols.h"
#include "settings/SettingsPage.h"
#include "settings/ViewSettings.h"
#include "ui/controls/qtformcontrols.h"
#include "ui/controls/qtmemorylimitspin.h"
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

void CSettingsPage::BuildControls() {
    setObjectName("settingsPage");
    QtBindLocalText(this, "SettingsRedesign", QT_TRANSLATE_NOOP("SettingsRedesign", "Settings"));
    auto *layout = new QVBoxLayout(this);
    const auto group = [this, layout](QWidget *&content) {
        content = new QWidget(this);
        auto *fields = new QVBoxLayout(content);
        fields->setContentsMargins(0, 0, 0, 0);
        fields->setSpacing(8);
        layout->addWidget(content);
        return fields;
    };
    auto *appearanceLayout = group(_appearanceControls);
    auto *appearanceLabel = new QLabel(this);
    appearanceLabel->setObjectName("appearanceLabel");
    QtBindLocalText(appearanceLabel, "SettingsRedesign",
                    QT_TRANSLATE_NOOP("SettingsRedesign", "Appearance"));
    _appearance = new QtFormComboBox(this);
    _appearance->setObjectName("appearanceChoice");
    appearanceLabel->setBuddy(_appearance);
    reloadAppearanceText();
    appearanceLayout->addWidget(appearanceLabel);
    appearanceLayout->addWidget(_appearance);
    connect(_appearance, &QComboBox::currentIndexChanged, this, [this] {
        if (!_initMode) {
            _appearanceChanged = true;
            Changed();
        }
    });
    auto *archiveFormatLabel = new QLabel(this);
    archiveFormatLabel->setObjectName("defaultArchiveFormatLabel");
    archiveFormatLabel->setWordWrap(true);
    QtBindLocalText(archiveFormatLabel, "SettingsRedesign",
                    QT_TRANSLATE_NOOP("SettingsRedesign", "Default archive format"));
    _archiveFormat = new QtFormComboBox(this);
    _archiveFormat->setObjectName("defaultArchiveFormat");
    _archiveFormat->addItem("ZIP", QStringLiteral("zip"));
    _archiveFormat->addItem("7z", QStringLiteral("7z"));
    archiveFormatLabel->setBuddy(_archiveFormat);
    appearanceLayout->addWidget(archiveFormatLabel);
    appearanceLayout->addWidget(_archiveFormat);
    connect(_archiveFormat, &QComboBox::currentIndexChanged, this, [this] {
        if (!_initMode) {
            _archiveFormatChanged = true;
            Changed();
        }
    });
    BuildNewWindowControls(appearanceLayout);
    _automaticUpdates = new QCheckBox(this);
    _automaticUpdates->setObjectName("automaticUpdateChecksOption");
    QtBindLocalText(_automaticUpdates, "ApplicationUpdate",
                    QT_TRANSLATE_NOOP("ApplicationUpdate", "Check for Updates Automatically"));
    appearanceLayout->addWidget(_automaticUpdates);
    connect(_automaticUpdates, &QCheckBox::toggled, this, [this] {
        if (!_initMode) {
            _automaticUpdatesChanged = true;
            Changed();
        }
    });
    auto *listLayout = group(_listControls);
    _showHiddenFolders = new QCheckBox(this);
    _showHiddenFolders->setObjectName("showHiddenFoldersOption");
    QtBindLocalText(_showHiddenFolders, "SettingsRedesign",
                    QT_TRANSLATE_NOOP("SettingsRedesign", "Show hidden files and folders"));
    listLayout->addWidget(_showHiddenFolders);
    connect(_showHiddenFolders, &QCheckBox::toggled, this, &CSettingsPage::OnButtonClicked);
    _hideSystemFiles = new QCheckBox(this);
    _hideSystemFiles->setObjectName("hideSystemFilesOption");
    QtBindLocalText(_hideSystemFiles, "SettingsRedesign",
                    QT_TRANSLATE_NOOP("SettingsRedesign", "Hide system files"));
    listLayout->addWidget(_hideSystemFiles);
    connect(_hideSystemFiles, &QCheckBox::toggled, this, &CSettingsPage::OnButtonClicked);
    auto *memoryLayout = group(_memoryControls);
    auto *memoryLabel = new QLabel(this);
    constexpr auto memoryLimitCaption = QT_TRANSLATE_NOOP(
        "SettingsRedesign", "Maximum amount of RAM memory usage allowed to unpack archives:");
    QtBindLocalText(memoryLabel, "SettingsRedesign", memoryLimitCaption);
    memoryLabel->setObjectName("extractMemoryLabel");
    memoryLabel->setWordWrap(true);
    memoryLayout->addWidget(memoryLabel);
    auto *memoryRow = new QHBoxLayout;
    memoryRow->setSpacing(12);
    _memSet = new QCheckBox(":", this);
    _memSet->setObjectName("extractMemorySet");
    QtBindLocalText(_memSet, "SettingsRedesign", memoryLimitCaption, true);
    _memSpin = new QtMemoryLimitSpin(this);
    _memSpin->setObjectName("extractMemorySpin");
    QtBindLocalText(_memSpin, "SettingsRedesign", memoryLimitCaption, true);
    _memSpin->setFixedWidth(90);
    setFocusProxy(_memSpin);
    auto *ramLabel = new QLabel(this);
    ramLabel->setObjectName("extractMemoryRam");
    memoryRow->addWidget(_memSet);
    memoryRow->addWidget(_memSpin);
    memoryRow->addWidget(ramLabel);
    memoryRow->addStretch();
    memoryLayout->addLayout(memoryRow);
    // Keep the source settings and memory rows together when the sheet grows.
    layout->addStretch();
    connect(_memSet, &QCheckBox::toggled, this, [this](bool checked) {
        if (!_initMode) {
            _memx_wasChanged = true;
            _memSpin->setEnabled(checked);
            Changed();
        }
    });
    connect(_memSpin, &QtMemoryLimitSpin::textChanged, this, [this] {
        if (!_initMode) {
            _memx_wasChanged = true;
            Changed();
        }
    });
}

void CSettingsPage::reloadAppearanceText() {
    const QSignalBlocker blocked(_appearance);
    const QVariant selected = _appearance->currentData();
    _appearance->clear();
    _appearance->addItem(QCoreApplication::translate("SettingsRedesign", "Follow system"),
                         int(Qt::ColorScheme::Unknown));
    _appearance->addItem(QCoreApplication::translate("SettingsRedesign", "Light"),
                         int(Qt::ColorScheme::Light));
    _appearance->addItem(QCoreApplication::translate("SettingsRedesign", "Dark"),
                         int(Qt::ColorScheme::Dark));
    if (selected.isValid())
        _appearance->setCurrentIndex(_appearance->findData(selected));
}

void CSettingsPage::BuildNewWindowControls(QVBoxLayout *layout) {
    auto *label = new QLabel(this);
    label->setWordWrap(true);
    QtBindLocalText(label, "SettingsRedesign",
                    QT_TRANSLATE_NOOP("SettingsRedesign", "Startup folder"));
    _newWindowLocation = new QtFormComboBox(this);
    _newWindowLocation->setObjectName("newWindowLocationChoice");
    label->setBuddy(_newWindowLocation);
    using Location = QtNewWindowSettings::Location;
    for (auto location : {Location::Current, Location::Computer, Location::Home, Location::Custom})
        _newWindowLocation->addItem({}, int(location));
    auto *pathRow = new QWidget(this);
    auto *pathLayout = new QHBoxLayout(pathRow);
    pathLayout->setContentsMargins(0, 0, 0, 0);
    _newWindowPath = new QtFormLineEdit(pathRow);
    _newWindowPath->setObjectName("newWindowFolderPath");
    _newWindowPath->setProperty("languagePlaceholder", true);
    QtBindLocalText(_newWindowPath, "SettingsRedesign",
                    QT_TRANSLATE_NOOP("SettingsRedesign", "Absolute folder path"), true);
    QtBindLocalToolTip(
        _newWindowPath, "SettingsRedesign",
        QT_TRANSLATE_NOOP("SettingsRedesign", "If the folder is missing, open the home folder."));
    pathLayout->addWidget(_newWindowPath, 1);
    auto *browse = new QPushButton(pathRow);
    browse->setAutoDefault(false);
    QtBindLocalText(browse, "ArchiveRedesign", QT_TRANSLATE_NOOP("ArchiveRedesign", "Browse…"));
    pathLayout->addWidget(browse);
    pathRow->hide();
    layout->addWidget(label);
    layout->addWidget(_newWindowLocation);
    layout->addWidget(pathRow);
    connect(browse, &QPushButton::clicked, this, [this, label] {
        const QString path = _newWindowPath->text();
        UString selected;
        if (MyBrowseForFolder(this, ToUString(label->text()), ToUString(path), selected))
            _newWindowPath->setText(ToQString(selected));
    });
    reloadNewWindowText();

    const auto changed = [this] {
        if (!_initMode) {
            _newWindowChanged = true;
            Changed();
        }
    };
    connect(_newWindowLocation, &QComboBox::currentIndexChanged, this, [this, changed, pathRow] {
        pathRow->setVisible(_newWindowLocation->currentData().toInt() == int(Location::Custom));
        changed();
    });
    connect(_newWindowPath, &QLineEdit::textChanged, this, changed);
}

void CSettingsPage::reloadNewWindowText() {
    using Location = QtNewWindowSettings::Location;
    const auto setText = [this](Location location, const char *text) {
        _newWindowLocation->setItemText(_newWindowLocation->findData(int(location)),
                                        QCoreApplication::translate("SettingsRedesign", text));
    };
    setText(Location::Current, QT_TRANSLATE_NOOP("SettingsRedesign", "Resume last session"));
    setText(Location::Computer, QT_TRANSLATE_NOOP("SettingsRedesign", "Computer"));
    setText(Location::Home, QT_TRANSLATE_NOOP("SettingsRedesign", "Home folder"));
    setText(Location::Custom, QT_TRANSLATE_NOOP("SettingsRedesign", "Custom folder"));
}

void CSettingsPage::changeEvent(QEvent *event) {
    QWidget::changeEvent(event);
    if (event->type() == QEvent::LanguageChange) {
        reloadAppearanceText();
        reloadNewWindowText();
    }
}
