// Command dispatch adapted from 7-Zip MyLoadMenu.cpp.
// Original baseline: b88c6bc09339de32f7d18bbab900686b244f42ba.
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
#include "7zip/PropID.h"
#include "7zip/UI/FileManager/resource.h"
#include "Common/MyWindows.h"
#include "filemanager/App.h"
#include "filemanager/panels/panelmenuids.h"
#include "filemanager/qtfilemanagercommandservices.h"

#ifndef IDCLOSE
static const unsigned IDCLOSE = 8;
#endif

std::span<const QtHashCommand> QtHashCommands() {
    static constexpr QtHashCommand commands[] = {{IDM_CRC32, "CRC32", "CRC-32"},
                                                 {IDM_CRC64, "CRC64", "CRC-64"},
                                                 {IDM_XXH64, "XXH64", "XXH64"},
                                                 {IDM_MD5, "MD5", "MD5"},
                                                 {IDM_SHA1, "SHA1", "SHA-1"},
                                                 {IDM_SHA256, "SHA256", "SHA-256"},
                                                 {IDM_SHA384, "SHA384", "SHA-384"},
                                                 {IDM_SHA512, "SHA512", "SHA-512"},
                                                 {IDM_SHA3_256, "SHA3-256", "SHA3-256"},
                                                 {IDM_BLAKE2SP, "BLAKE2sp", "BLAKE2sp"}};
    return commands;
}

const QtHashCommand *FindQtHashCommand(unsigned id) {
    for (const auto &command : QtHashCommands())
        if (command.id == id)
            return &command;
    return nullptr;
}

bool CApp::ExecuteCommand(unsigned id) {
    // A queued action can outlive the availability published to the UI.
    if (_qtOperations.closed() || !_qtCommandServices || !_qtCommandServices->CanExecuteCommand(id))
        return false;
    auto &commands = *_qtCommandServices;
    // Closing must be able to release the window synchronously. All other
    // commands keep the source panels alive until their call returns.
    if (id == IDCLOSE) {
        commands.CloseWindow();
        return true;
    }
    QtAppOperationState::CallScope call(_qtOperations);
    if (id >= kMenuCmdID_Plugin_Start) {
        commands.InvokePluginCommand(id);
        commands.ReleasePluginMenus();
        return true;
    }
    if (const auto *hash = FindQtHashCommand(id)) {
        commands.CalculateCrc(hash->method);
        return true;
    }
    switch (id) {
    case IDM_OPEN:
        commands.OpenItem();
        break;
    case IDM_OPEN_INSIDE:
        commands.OpenItemInside(NULL);
        break;
    case IDM_OPEN_INSIDE_ONE:
        commands.OpenItemInside(L"*");
        break;
    case IDM_OPEN_INSIDE_PARSER:
        commands.OpenItemInside(L"#");
        break;
    case IDM_OPEN_OUTSIDE:
        commands.OpenItemOutside();
        break;
    case IDM_FILE_VIEW:
        commands.EditItem(false);
        break;
    case IDM_RENAME:
        commands.Rename();
        break;
    case IDM_DELETE:
        commands.MoveToTrash();
        break;
    case IDM_PROPERTIES:
        commands.Properties();
        break;
    case IDM_CREATE_FOLDER:
        commands.CreateFolder();
        break;
    case kMenuCmdID_Toolbar_Add:
        commands.AddToArchive();
        break;
    case kMenuCmdID_Toolbar_Extract:
        commands.ExtractArchives();
        break;
    case kMenuCmdID_Toolbar_Test:
        commands.TestArchives();
        break;
    case IDM_SELECT_ALL:
        commands.SelectAll(true);
        commands.Refresh_StatusBar();
        break;
    case IDM_DESELECT_ALL:
        commands.SelectAll(false);
        commands.Refresh_StatusBar();
        break;
    case IDM_VIEW_LARGE_ICONS:
    case IDM_VIEW_DETAILS:
        commands.SetListViewMode(id - IDM_VIEW_LARGE_ICONS);
        break;
    case IDM_VIEW_ARANGE_BY_NAME:
        commands.SortItemsWithPropID(kpidName);
        break;
    case IDM_VIEW_ARANGE_BY_TYPE:
        commands.SortItemsWithPropID(kpidExtension);
        break;
    case IDM_VIEW_ARANGE_BY_DATE:
        commands.SortItemsWithPropID(kpidMTime);
        break;
    case IDM_VIEW_ARANGE_BY_SIZE:
        commands.SortItemsWithPropID(kpidSize);
        break;
    case IDM_OPEN_ROOT_FOLDER:
        commands.OpenRootFolder();
        break;
    case IDM_OPEN_PARENT_FOLDER:
        commands.OpenParentFolder();
        break;
    case IDM_VIEW_REFRESH:
        commands.RefreshView();
        break;
    case IDM_VIEW_TWO_PANELS:
        commands.SwitchOnOffOnePanel();
        break;
    case IDM_OPTIONS:
        commands.OptionsDialog();
        break;
    case IDM_ABOUT:
        commands.AboutDialog();
        break;
    default:
        return commands.ExecuteExtensionCommand(id);
    }
    return true;
}
