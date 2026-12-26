// Qt presentation for the native MenuPage state/apply owner.
#include "7zip/UI/FileManager/MenuPageRes.h"
#include "7zip/UI/GUI/ExtractDialogRes.h"
#include "localization/qtlangcontrols.h"
#include "platform/shell/qtmenupageservices.h"
#include "settings/MenuPage.h"
#include "ui/controls/qtformcontrols.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/dialogs/qtdialogunits.h"
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>

void CMenuPage::BuildPresentation(bool zoneSupported) {
    setObjectName("menuPage");
    auto *layout = new QVBoxLayout(this);
    // MenuPage2.rc separates 10-DLU checkboxes by 4 DLU. Pixel spacing
    // compresses their native Cocoa widget frames into each other.
    layout->setSpacing(QtDialogUnits(font()).pixels(QSize(0, 4)).height());
    auto addCheck = [&](const char *text, const char *name, unsigned id) {
        auto *check = new QCheckBox(this);
        check->setObjectName(name);
        check->setProperty("sourceControlID", id);
        QtBindLocalText(check, "MenuPage", text);
        check->setEnabled(false);
        QtBindLocalToolTip(
            check, "MenuPage",
            QT_TRANSLATE_NOOP("MenuPage", "Shell integration is unavailable in this build."));
        layout->addWidget(check);
        connect(check, &QCheckBox::clicked, this, [this, id] { OnButtonClicked(id); });
        return check;
    };
    constexpr auto integration =
        QT_TRANSLATE_NOOP("MenuPage", "Integrate PocketZip to shell context menu");
    addCheck(integration, "shellIntegration", IDX_SYSTEM_INTEGRATE_TO_MENU);
    addCheck(integration, "shellIntegration32", IDX_SYSTEM_INTEGRATE_TO_MENU_2);
    _cascaded = addCheck(QT_TRANSLATE_NOOP("MenuPage", "Cascaded context menu"), "cascadedMenu",
                         IDX_SYSTEM_CASCADED_MENU);
    _menuIcons = addCheck(QT_TRANSLATE_NOOP("MenuPage", "Icons in context menu"), "menuIcons",
                          IDX_SYSTEM_ICON_IN_MENU);
    _elimDup = addCheck(QT_TRANSLATE_NOOP("MenuPage", "Eliminate duplication of root folder"),
                        "menuElimDup", IDX_EXTRACT_ELIM_DUP);
    const bool commandsAvailable = _services && _services->CommandsAvailable();
    for (auto *control : {_cascaded, _menuIcons, _elimDup}) {
        control->setEnabled(commandsAvailable);
        if (commandsAvailable)
            QtBindLocalToolTip(control);
    }
    auto *zoneLabel = new QtWrappingLabel(this);
    zoneLabel->setObjectName("menuZoneLabel");
    zoneLabel->setTextFormat(Qt::PlainText);
    zoneLabel->setWordWrap(true);
    zoneLabel->setProperty("sourceControlID", IDT_SYSTEM_ZONE);
    QtBindLocalText(zoneLabel, "MenuPage",
                    QT_TRANSLATE_NOOP("MenuPage", "Keep Zone.Identifier when extracting files:"));
    _zoneCombo = new QtFormComboBox(this);
    _zoneCombo->setObjectName("menuZone");
    _zoneCombo->setProperty("sourceControlID", IDC_SYSTEM_ZONE);
    _zoneCombo->setEnabled(zoneSupported);
    _zoneCombo->setVisible(zoneSupported);
    zoneLabel->setVisible(zoneSupported);
    if (!zoneSupported)
        QtBindLocalToolTip(
            _zoneCombo, "MenuPage",
            QT_TRANSLATE_NOOP("MenuPage", "Zone.Identifier propagation is available on Windows."));
    zoneLabel->setBuddy(_zoneCombo);
    layout->addWidget(zoneLabel);
    layout->addWidget(_zoneCombo);
    auto *itemsLabel = new QtWrappingLabel(this);
    itemsLabel->setObjectName("menuItemsLabel");
    itemsLabel->setTextFormat(Qt::PlainText);
    itemsLabel->setWordWrap(true);
    itemsLabel->setProperty("sourceControlID", IDT_SYSTEM_CONTEXT_MENU_ITEMS);
    QtBindLocalText(itemsLabel, "MenuPage", QT_TRANSLATE_NOOP("MenuPage", "Context menu items:"));
    layout->addWidget(itemsLabel);
    _listView = new QListWidget(this);
    _listView->setObjectName("menuItems");
    _listView->setProperty("sourceControlID", IDL_SYSTEM_OPTIONS);
    _listView->setEnabled(commandsAvailable);
    QtBindLocalToolTip(
        _listView, "MenuPage",
        QT_TRANSLATE_NOOP("MenuPage", "Shell integration is unavailable in this build."));
    if (commandsAvailable)
        QtBindLocalToolTip(_listView);
    _listView->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    layout->addWidget(_listView, 1);
    connect(_zoneCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (!_initMode && _zoneCombo->isEnabled()) {
            _writeZone_Changed = true;
            emit Changed();
        }
    });
    connect(_listView, &QListWidget::itemChanged, this, &CMenuPage::OnItemChanged);
}
