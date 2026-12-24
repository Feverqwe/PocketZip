#pragma once
#include <span>

// Narrow presentation/workflow boundary for the original command switch.
// The CApp command owner supplies capability policy before invoking a workflow.
class IQtFileManagerCommandServices {
  public:
    virtual ~IQtFileManagerCommandServices() = default;
    virtual bool CanExecuteCommand(unsigned id) = 0;
    virtual void InvokePluginCommand(unsigned id) = 0;
    virtual void ReleasePluginMenus() = 0;
    virtual void OpenItem() = 0;
    virtual void OpenItemInside(const wchar_t *type) = 0;
    virtual void OpenItemOutside() = 0;
    virtual void EditItem(bool useEditor) = 0;
    virtual void Rename() = 0;
    virtual void MoveToTrash() = 0;
    virtual void CalculateCrc(const char *methodName) = 0;
    virtual void Properties() = 0;
    virtual void CreateFolder() = 0;
    virtual void AddToArchive() = 0;
    virtual void ExtractArchives() = 0;
    virtual void TestArchives() = 0;
    virtual bool ExecuteExtensionCommand(unsigned id) = 0;
    virtual void CloseWindow() = 0;
    virtual void SelectAll(bool select) = 0;
    virtual void Refresh_StatusBar() = 0;
    virtual void SetListViewMode(unsigned index) = 0;
    virtual void SortItemsWithPropID(unsigned propID) = 0;
    virtual void OpenRootFolder() = 0;
    virtual void OpenParentFolder() = 0;
    virtual void RefreshView() = 0;
    virtual void SwitchOnOffOnePanel() = 0;
    virtual void OptionsDialog() = 0;
    virtual void AboutDialog() = 0;
};

struct QtHashCommand {
    unsigned id;
    const char *method;
    const char *label;
};

std::span<const QtHashCommand> QtHashCommands();
const QtHashCommand *FindQtHashCommand(unsigned id);
