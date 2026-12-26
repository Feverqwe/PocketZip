// Adapted from 7-Zip FoldersPage.cpp (0766b733fe3e06dd2a7f9a3cfbf2108ac73abd17).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Original work-mode/state/apply bodies; Qt replaces property-page controls.
#include "settings/FoldersPage.h"

#include "7zip/UI/FileManager/FoldersPageRes.h"
#include "Common/StringConvert.h"
#include "Windows/ErrorMsg.h"
#include "archive/operations/ZipRegistry.h"
#include "dialogs/browse/BrowseDialog.h"
#include "filemanager/panels/Panel.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtformcontrols.h"
#include "ui/dialogs/qtdialogunits.h"
#include <QButtonGroup>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>

static const unsigned kWorkModeButtons[] = {IDR_FOLDERS_WORK_SYSTEM, IDR_FOLDERS_WORK_SPECIFIED};
static const unsigned kNumWorkModeButtons = Z7_ARRAY_SIZE(kWorkModeButtons);
static constexpr auto workingFolder = QT_TRANSLATE_NOOP("WorkingFolders", "&Working folder");
static constexpr auto specifiedFolder = QT_TRANSLATE_NOOP("WorkingFolders", "Specified:");

static QString BrowseTitle() {
    return QCoreApplication::translate("WorkingFolders",
                                       "Specify a location for temporary archive files.");
}

CFoldersPage::CFoldersPage(const QString &settingsPath, QWidget *parent)
    : QWidget(parent), _settingsPath(settingsPath) {
    setObjectName("foldersPage");
    auto *layout = new QGridLayout(this);
    // FoldersPage2.rc places the 10-DLU radio buttons at 14-DLU intervals.
    layout->setVerticalSpacing(QtDialogUnits(font()).pixels(QSize(0, 4)).height());
    auto *workingLabel = new QLabel(this);
    QtBindLocalText(workingLabel, "WorkingFolders", workingFolder);
    layout->addWidget(workingLabel, 0, 0, 1, 2);
    _workModes = new QButtonGroup(this);
    const char *labels[] = {QT_TRANSLATE_NOOP("WorkingFolders", "&System temp folder"),
                            specifiedFolder};
    const char *names[] = {"workSystem", "workSpecified"};
    for (unsigned i = 0; i < kNumWorkModeButtons; ++i) {
        auto *button = new QRadioButton(labels[i], this);
        button->setObjectName(names[i]);
        button->setProperty("sourceControlID", kWorkModeButtons[i]);
        QtBindLocalText(button, "WorkingFolders", labels[i]);
        _workModes->addButton(button, int(kWorkModeButtons[i]));
        layout->addWidget(button, int(i) + 1, 0, 1, 2);
    }
    m_WorkPath = new QtFormLineEdit(this);
    workingLabel->setBuddy(_workModes->button(IDR_FOLDERS_WORK_SYSTEM));
    m_WorkPath->setObjectName("workPath");
    QtBindLocalText(m_WorkPath, "WorkingFolders", specifiedFolder, true);
    _workBrowse = new QPushButton("…", this);
    _workBrowse->setObjectName("workPathBrowse");
    QtBindLocalText(_workBrowse, "WorkingFolders", workingFolder, true);
    _workBrowse->setFixedWidth(_workBrowse->sizeHint().height() * 2);
    layout->addWidget(m_WorkPath, 3, 0);
    layout->addWidget(_workBrowse, 3, 1);
    layout->setColumnStretch(0, 1);
    layout->setRowStretch(4, 1);
    LoadSettings();
    connect(_workModes, &QButtonGroup::idClicked, this, [this] {
        MyEnableControls();
        ModifiedEvent();
    });
    connect(_workBrowse, &QPushButton::clicked, this, &CFoldersPage::OnFoldersWorkButtonPath);
    connect(m_WorkPath, &QLineEdit::textChanged, this, &CFoldersPage::ModifiedEvent);
}

void CFoldersPage::LoadSettings() {
    NWorkDir::CInfo workDirInfo;
    workDirInfo.Load(_settingsPath);
    _workModes
        ->button(workDirInfo.Mode == NWorkDir::NMode::kSpecified ? IDR_FOLDERS_WORK_SPECIFIED
                                                                 : IDR_FOLDERS_WORK_SYSTEM)
        ->setChecked(true);
    m_WorkPath->setText(ToQString(fs2us(workDirInfo.Path)));
    MyEnableControls();
}

bool CFoldersPage::UsesSpecifiedPath() const {
    return _workModes->checkedId() == IDR_FOLDERS_WORK_SPECIFIED;
}

void CFoldersPage::MyEnableControls() {
    const bool enablePath = UsesSpecifiedPath();
    m_WorkPath->setEnabled(enablePath);
    _workBrowse->setEnabled(enablePath);
}

void CFoldersPage::ModifiedEvent() {
    _needSave = true;
    emit Changed();
}

void CFoldersPage::OnFoldersWorkButtonPath() {
    UString currentPath;
    if (!ReadPath(currentPath))
        return;
    UString resultPath;
    if (MyBrowseForFolder(this, ToUString(BrowseTitle()), currentPath, resultPath))
        m_WorkPath->setText(ToQString(resultPath));
}

bool CFoldersPage::ReadPath(UString &path) {
    const QString text = m_WorkPath->text();
    if (text.contains(QChar::Null)) {
        QMessageBox::critical(this, BrowseTitle(),
                              ToQString(NWindows::NError::MyFormatMessage(E_INVALIDARG)));
        m_WorkPath->setFocus();
        return false;
    }
    path = ToUString(text);
    return true;
}

long CFoldersPage::OnApply() {
    if (_needSave) {
        NWorkDir::CInfo workDirInfo;
        UString s;
        if (!ReadPath(s))
            return 1;
        workDirInfo.Path = us2fs(s);
        workDirInfo.Mode =
            UsesSpecifiedPath() ? NWorkDir::NMode::kSpecified : NWorkDir::NMode::kSystem;
        workDirInfo.Save(_settingsPath);
        _needSave = false;
    }
    return 0;
}
