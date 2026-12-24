#pragma once
#include "filemanager/qtfilemenuservices.h"
#include <QList>

class IQtDialogScreenServices;

// Rows for the Qt File menu and panel context menu.
class QtFileMenuProjection final : public IQtFileMenuServices {
  public:
    struct Item {
        QtFileMenuItem source;
        bool enabled = true;
    };
    QList<QtFileMenuItem> sourceItems;
    QList<Item> items;
    bool normalScreen = true;
    const IQtDialogScreenServices *screenServices = nullptr;
    bool IsDialogSizeOK(unsigned width, unsigned height) const override;
    bool GetItem(unsigned index, QtFileMenuItem &item) const override;
    void CopyPopMenu_IfRequired(QtFileMenuItem &item) override;
    bool InsertItem(unsigned position, const QtFileMenuItem &item) override;
    void EnableItem(unsigned position, bool enabled) override;
    void RemoveAllItemsFrom(unsigned position) override;
};
