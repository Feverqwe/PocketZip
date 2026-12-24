// Adapted from 7-Zip CPP/7zip/UI/FileManager/MyLoadMenu.cpp (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Menu activation, captions and file-menu policy use Qt presentation services.
// Command execution lives with the typed command-services boundary.
#include "filemanager/MyLoadMenu.h"
#include "7zip/PropID.h"
#include "7zip/UI/FileManager/PropertyNameRes.h"
#include "7zip/UI/FileManager/resource.h"
#include "Windows/FileFind.h"
#include "filemanager/App.h"
#include "filemanager/qtfilemenuservices.h"
#include "localization/LangUtils.h"
#include <QAction>
#include <QMenu>
#include <QMenuBar>
#include <QVariant>

#ifndef IDCLOSE
static const unsigned IDCLOSE = 8;
#endif
unsigned GetSortControlID(PROPID propID) {
    switch (propID) {
    case kpidName:
        return IDM_VIEW_ARANGE_BY_NAME;
    case kpidExtension:
        return IDM_VIEW_ARANGE_BY_TYPE;
    case kpidMTime:
        return IDM_VIEW_ARANGE_BY_DATE;
    case kpidSize:
        return IDM_VIEW_ARANGE_BY_SIZE;
    }
    return 0; // A native metadata column need not have a matching workspace menu item.
}

// MyChangeMenu retains the upstream popup/ID/special-caption/shortcut flow.
// Qt preserves QAction identity; English resource lookup replaces LoadMenu's
// reset to the original English resource before applying a partial language.
static const UInt32 k_LangID_TopMenuItems[] = {IDM_FILE, IDM_EDIT, IDM_VIEW, IDM_FAVORITES,
                                               IDM_TOOLS};
static const CIDLangPair kIDLangPairs[] = {{IDCLOSE, 557},
                                           {IDM_VIEW_ARANGE_BY_NAME, IDS_PROP_NAME},
                                           {IDM_VIEW_ARANGE_BY_TYPE, IDS_PROP_FILE_TYPE},
                                           {IDM_VIEW_ARANGE_BY_DATE, IDS_PROP_MTIME},
                                           {IDM_VIEW_ARANGE_BY_SIZE, IDS_PROP_SIZE}};
static int FindLangItem(unsigned controlID) {
    for (unsigned i = 0; i < Z7_ARRAY_SIZE(kIDLangPairs); i++)
        if (kIDLangPairs[i].ControlID == controlID)
            return (int)i;
    return -1;
}
static void MenuLangString(UInt32 id, UString &dest) {
    LangString_OnlyFromLangFile(id, dest);
    if (dest.IsEmpty())
        NWindows::MyLoadString(id, dest);
}
static void MyChangeMenu(const QList<QAction *> &menu, unsigned level) {
    for (unsigned i = 0; i < unsigned(menu.size()); i++) {
        QAction *item = menu[int(i)];
        const UInt32 id = item->property("nativeCommandID").toUInt();
        const UString oldString(item->text().toStdWString().c_str());
        UString newString;
        if (QMenu *subMenu = item->menu()) {
            UInt32 langID = id;
            if (langID >= (1 << 16))
                continue;
            if (langID == 0 && level == 0 && i < Z7_ARRAY_SIZE(k_LangID_TopMenuItems))
                langID = k_LangID_TopMenuItems[i];
            MyChangeMenu(subMenu->actions(), level + 1);
            if (langID == 0)
                continue;
            MenuLangString(langID, newString);
            if (newString.IsEmpty())
                continue;
        } else {
            if (item->isSeparator() || oldString.IsEmpty())
                continue;
            const int langPos = FindLangItem(id);
            const UInt32 langID = langPos >= 0 ? kIDLangPairs[langPos].LangID : id;
            if (langID == 0)
                continue;
            if (id >= kMenuCmdID_Toolbar_Start && id < kMenuCmdID_Toolbar_End) {
                // Toolbar commands also appear in the redesigned Archive menu;
                // their command IDs are not language resource IDs.
                SetButtonText(id, newString);
            } else if (langID == IDM_OPEN_INSIDE_ONE || langID == IDM_OPEN_INSIDE_PARSER) {
                MenuLangString(IDM_OPEN_INSIDE, newString);
                if (newString.IsEmpty())
                    continue;
                newString.Replace(L"&", L"");
                const int tabPos = newString.Find(L'\t');
                if (tabPos >= 0)
                    newString.DeleteFrom(tabPos);
                newString += (langID == IDM_OPEN_INSIDE_ONE ? " *" : " #");
            } else
                MenuLangString(langID, newString);
            if (newString.IsEmpty())
                continue;
            const int tabPos = oldString.ReverseFind(L'\t');
            if (tabPos >= 0)
                newString += oldString.Ptr(tabPos);
        }
        item->setText(QString::fromWCharArray(newString));
    }
}

void MyLoadMenu(QMenuBar &menu, bool needResetMenu) {
    // A reset changes text in place rather than destroying HMENU/QAction
    // objects. This preserves active shortcuts, signals and current state.
    if (needResetMenu || g_LangID != L"-")
        MyChangeMenu(menu.actions(), 0);
}

void MyReloadFileMenu(const QList<QAction *> &sourceActions) { MyChangeMenu(sourceActions, 1); }

CFileMenu CFileMenu::ForPanel(const CPanel &panel, bool programMenu) {
    CFileMenu policy;
    policy.programMenu = programMenu;
    policy.readOnly = panel.IsThereReadOnlyFolder();
    policy.isHashFolder = panel.IsHashFolder();
    return policy;
}

CFileMenu::CommandState CFileMenu::StateFor(unsigned id) const {
    if ((!programMenu && id == IDCLOSE) || id == IDM_DIFF ||
        (id >= IDM_VER_EDIT && id <= IDM_VER_DIFF))
        return CommandState::Hidden;
    switch (id) {
    case IDM_BENCHMARK:
    case IDM_BENCHMARK2:
    case IDM_SPLIT:
    case IDM_COMBINE:
    case IDM_CREATE_FILE:
    case IDM_ALT_STREAMS:
    case IDM_COMMENT:
    case IDM_LINK:
        return CommandState::Hidden;
    case IDM_RENAME:
    case IDM_DELETE:
        return readOnly ? CommandState::Disabled : CommandState::Enabled;
    case IDM_CREATE_FOLDER:
        return readOnly || isHashFolder ? CommandState::Disabled : CommandState::Enabled;
    case IDM_OPEN:
    case IDM_OPEN_INSIDE:
    case IDM_OPEN_INSIDE_ONE:
    case IDM_OPEN_INSIDE_PARSER:
    case IDM_OPEN_OUTSIDE:
    case IDM_FILE_VIEW:
        return isHashFolder ? CommandState::Disabled : CommandState::Enabled;
    default:
        return CommandState::Enabled;
    }
}

void CFileMenu::Load(IQtFileMenuServices &destMenu, unsigned startPos) {
    unsigned numRealItems = startPos;
    const bool isBigScreen = destMenu.IsDialogSizeOK(40, 200);
    for (unsigned i = 0;; i++) {
        QtFileMenuItem item;
        if (!destMenu.GetItem(i, item))
            break;
        const auto state = StateFor(item.wID);
        if (state == CommandState::Hidden ||
            (!isBigScreen && (state == CommandState::Disabled || item.IsSeparator())))
            continue;
        destMenu.CopyPopMenu_IfRequired(item);
        if (destMenu.InsertItem(startPos, item)) {
            if (state == CommandState::Disabled)
                destMenu.EnableItem(startPos, false);
            startPos++;
        }
        if (!item.IsSeparator())
            numRealItems = startPos;
    }
    destMenu.RemoveAllItemsFrom(numRealItems);
}
