// Adapted from 7-Zip CPP/7zip/UI/FileManager/MyLoadMenu.cpp (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Menu activation, captions and file-menu policy use Qt presentation services.
// Command execution lives with the typed command-services boundary.
#include "filemanager/MyLoadMenu.h"
#include "7zip/PropID.h"
#include "7zip/UI/FileManager/resource.h"
#include "Windows/FileFind.h"
#include "filemanager/App.h"
#include "filemanager/PropertyName.h"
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
