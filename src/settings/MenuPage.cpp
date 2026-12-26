// Adapted from 7-Zip MenuPage.cpp (0766b733fe3e06dd2a7f9a3cfbf2108ac73abd17).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Source menu state/list/apply bodies; Qt replaces property-page services.
// Shell discovery and registration use IQtMenuPageServices.
#include "filemanager/PropertyName.h"
#include "settings/MenuPage.h"

#include "7zip/UI/Explorer/ContextMenuFlags.h"
#include "7zip/UI/Explorer/resource.h"
#include "7zip/UI/FileManager/MenuPageRes.h"
#include "7zip/UI/GUI/ExtractDialogRes.h"
#include "Common/StringConvert.h"
#include "archive/operations/ZipRegistry.h"
#include "localization/qtlangcontrols.h"
#include "platform/shell/qtmenupageservices.h"
#include "platform/shell/qtnativemenupageservices.h"
#include "platform/shell/qtshellmenutext.h"
#include "platform/shell/qtshellregistryservices.h"
#include <QCheckBox>
#include <QComboBox>
#include <QListWidget>

using namespace NContextMenuFlags;

struct CContextMenuItem {
    const char *Caption;
    UInt32 Flag;
};
static const CContextMenuItem kMenuItems[] = {
    {QtShellMenuText::Open, kOpen},
    {QtShellMenuText::Open, kOpenAs},
    {QtShellMenuText::Extract, kExtract},
    {QtShellMenuText::ExtractHere, kExtractHere},
    {QtShellMenuText::ExtractTo, kExtractTo},
    {QtShellMenuText::Test, kTest},
    {QtShellMenuText::Add, kCompress},
    {nullptr, kCompressTo7z | kCompressToZip},
    {QtShellMenuText::CompressEmail, kCompressEmail},
    {QtShellMenuText::CompressToEmail, kCompressTo7zEmail},
    {QtShellMenuText::CompressToEmail, kCompressToZipEmail},
    {nullptr, kCRC},
    {nullptr, kCRC_Cascaded},
};

bool IsZonePropagationSupported() {
#ifdef _WIN32
    return true;
#else
    return false;
#endif
}

CMenuPage::CMenuPage(const QString &settingsPath, QWidget *parent, bool zoneSupported,
                     std::shared_ptr<IQtMenuPageServices> services)
    : QWidget(parent), _settingsPath(settingsPath),
      _services(services ? std::move(services) : CreateNativeMenuPageServices()) {
    BuildPresentation(zoneSupported);
    LoadSettings();
    ReloadLangItems();
}

void CMenuPage::Clear_MenuChanged() {
    _cascaded_Changed = false;
    _menuIcons_Changed = false;
    _elimDup_Changed = false;
    _writeZone_Changed = false;
    _flags_Changed = false;
}

bool CMenuPage::IsModified() const {
    for (const auto &dll : _dlls)
        if (dll.wasChanged)
            return true;
    return _cascaded_Changed || _menuIcons_Changed || _elimDup_Changed || _writeZone_Changed ||
           _flags_Changed;
}

bool CMenuPage::IntegrationSupported() const {
    return _services && _services->ShellIntegrationSupported();
}

QCheckBox *CMenuPage::ShellControl(unsigned id) const {
    return findChild<QCheckBox *>(id == IDX_SYSTEM_INTEGRATE_TO_MENU ? "shellIntegration"
                                                                     : "shellIntegration32");
}

static QString GetZoneItemText(unsigned val) {
    switch (val) {
    case 0:
        return "* " + QCoreApplication::translate("MenuPage", "&No").remove('&');
    case 1:
        return QCoreApplication::translate("MenuPage", "&Yes").remove('&');
    case 2:
        return QCoreApplication::translate("MenuPage", "For Office files");
    default:
        return QString::number(val);
    }
}

static QString GetMenuItemText(const CContextMenuItem &menuItem) {
    switch (menuItem.Flag) {
    case kCompressTo7z | kCompressToZip:
        return QCoreApplication::translate("SettingsRedesign", "Compress in default format");
    case kCRC:
        return QStringLiteral("CRC SHA >");
    case kCRC_Cascaded:
        return QStringLiteral("PocketZip > CRC SHA >");
    case kOpenAs:
        return QtShellMenuText::Translate(menuItem.Caption) + " >";
    case kExtractTo:
        return QtShellMenuText::Translate(menuItem.Caption)
            .arg(QtShellMenuText::Translate(QtShellMenuText::Folder));
    case kCompressTo7zEmail:
    case kCompressToZipEmail:
        return QtShellMenuText::Translate(menuItem.Caption)
            .arg(QtShellMenuText::Translate(QtShellMenuText::Archive) +
                 (menuItem.Flag == kCompressTo7zEmail ? ".7z" : ".zip"));
    default:
        return QtShellMenuText::Translate(menuItem.Caption);
    }
}

void CMenuPage::ReloadLangItems() {
    QString bitness = QString::fromWCharArray(GetNameOfProperty(kpidBit64));
    if (_services ? _services->Is64Bit() : sizeof(void *) == 8)
        bitness.replace("64", "32");
    ShellControl(IDX_SYSTEM_INTEGRATE_TO_MENU_2)
        ->setProperty("languageSuffix", QStringLiteral(" (%1)").arg(bitness));
    QtReloadLangTexts(*this);
    for (unsigned i = 0; i < Z7_ARRAY_SIZE(kMenuItems); i++)
        _listView->item(int(i))->setText(GetMenuItemText(kMenuItems[i]));
    for (int i = 0; i < _zoneCombo->count(); i++) {
        const unsigned val = _zoneCombo->itemData(i).toUInt();
        _zoneCombo->setItemText(i, GetZoneItemText(val));
    }
}

void CMenuPage::LoadSettings() {
    _dlls[0].ctrl = IDX_SYSTEM_INTEGRATE_TO_MENU;
    _dlls[1].ctrl = IDX_SYSTEM_INTEGRATE_TO_MENU_2;
    _dlls[0].wow = 0;
    _dlls[1].wow =
        _services && _services->Is64Bit() ? NQtShellRegistry::kWow32 : NQtShellRegistry::kWow64;
    const FString prefix = _services ? _services->GetModuleDirPrefix() : FString();
    for (unsigned d = 0; d < 2; d++) {
        CShellDll &dll = _dlls[d];
        dll.wasChanged = false;
        auto *control = ShellControl(dll.ctrl);
        if (!_services || !_services->ShellIntegrationSupported() ||
            (!_services->Is64Bit() && d != 0 && !_services->OtherBitnessAvailable())) {
            control->hide();
            dll.Path.Empty();
            continue;
        }
        dll.Path = prefix;
        dll.Path += _services->GetDllName(d);
        const bool available = _services->DoesFileExist(dll.Path);
        control->setVisible(d == 0 || available);
        if (!available) {
            dll.Path.Empty();
            control->setEnabled(false);
        } else {
            dll.prevValue = _services->CheckContextMenuHandler(fs2us(dll.Path), dll.wow);
            control->setChecked(dll.prevValue);
            control->setEnabled(true);
            QtBindLocalToolTip(control);
        }
    }
    CContextMenuInfo ci;
    ci.Load(_settingsPath);
    _cascaded->setChecked(ci.Cascaded.Val);
    _menuIcons->setChecked(ci.MenuIcons.Val);
    _elimDup->setChecked(ci.ElimDup.Val);
    _zoneCombo->clear();
    _listView->clear();
    {
        unsigned wz = ci.WriteZone;
        if (wz == (UInt32)(Int32)-1)
            wz = 0;
        for (unsigned i = 0; i <= 3; i++) {
            unsigned val = i;
            if (i == 3) {
                if (wz < 3)
                    break;
                val = wz;
            }
            const int index = _zoneCombo->count();
            _zoneCombo->addItem(GetZoneItemText(val), val);
            if (val == wz)
                _zoneCombo->setCurrentIndex(index);
        }
    }
    for (unsigned i = 0; i < Z7_ARRAY_SIZE(kMenuItems); i++) {
        const CContextMenuItem &menuItem = kMenuItems[i];
        auto *item = new QListWidgetItem(GetMenuItemText(menuItem), _listView);
        item->setData(Qt::UserRole, menuItem.Flag);
        item->setCheckState((ci.Flags & menuItem.Flag) != 0 ? Qt::Checked : Qt::Unchecked);
        item->setData(Qt::UserRole + 1, item->checkState());
    }
    _initMode = false;
}

void CMenuPage::Apply() {
    for (unsigned d = 2; d != 0;) {
        d--;
        CShellDll &dll = _dlls[d];
        if (dll.wasChanged && !dll.Path.IsEmpty()) {
            const bool newVal = ShellControl(dll.ctrl)->isChecked();
            const LONG res = _services->SetContextMenuHandler(newVal, fs2us(dll.Path), dll.wow);
            if (res != 0 && (dll.prevValue != newVal || newVal))
                _services->ShowMenuErrorMessage(res, this);
            dll.prevValue = _services->CheckContextMenuHandler(fs2us(dll.Path), dll.wow);
            ShellControl(dll.ctrl)->setChecked(dll.prevValue);
            dll.wasChanged = false;
        }
    }
    if (IsModified()) {
        CContextMenuInfo ci;
        ci.Cascaded.Val = _cascaded->isChecked();
        ci.Cascaded.Def = _cascaded_Changed;
        ci.MenuIcons.Val = _menuIcons->isChecked();
        ci.MenuIcons.Def = _menuIcons_Changed;
        ci.ElimDup.Val = _elimDup->isChecked();
        ci.ElimDup.Def = _elimDup_Changed;
        int zoneIndex = _zoneCombo->currentData().toInt();
        if (zoneIndex <= 0)
            zoneIndex = -1;
        ci.WriteZone = (UInt32)(Int32)zoneIndex;
        ci.Flags = 0;
        for (unsigned i = 0; i < Z7_ARRAY_SIZE(kMenuItems); i++)
            if (_listView->item(int(i))->checkState() == Qt::Checked)
                ci.Flags |= kMenuItems[i].Flag;
        ci.Flags_Def = _flags_Changed;
        ci.Save(_settingsPath);
        Clear_MenuChanged();
    }
}

void CMenuPage::OnButtonClicked(unsigned buttonID) {
    switch (buttonID) {
    case IDX_SYSTEM_INTEGRATE_TO_MENU:
    case IDX_SYSTEM_INTEGRATE_TO_MENU_2:
        for (unsigned d = 0; d < 2; d++) {
            CShellDll &dll = _dlls[d];
            if (buttonID == dll.ctrl && !dll.Path.IsEmpty())
                dll.wasChanged = true;
        }
        break;
    case IDX_SYSTEM_CASCADED_MENU:
        _cascaded_Changed = true;
        break;
    case IDX_SYSTEM_ICON_IN_MENU:
        _menuIcons_Changed = true;
        break;
    case IDX_EXTRACT_ELIM_DUP:
        _elimDup_Changed = true;
        break;
    default:
        return;
    }
    emit Changed();
}

void CMenuPage::OnItemChanged(QListWidgetItem *item) {
    if (_initMode)
        return;
    const int oldState = item->data(Qt::UserRole + 1).toInt();
    const int newState = item->checkState();
    if (oldState != newState) {
        item->setData(Qt::UserRole + 1, newState);
        if (_listView->isEnabled()) {
            _flags_Changed = true;
            emit Changed();
        }
    }
}
