// Qt presentation adapter for upstream NControl::CListView operations.
#pragma once
#include "settings/ViewSettings.h"
#include <QTreeWidget>

class CListView : public QTreeWidget {

  public:
    explicit CListView(QWidget *parent);
    int InsertItem(unsigned index, const UString &s) {
        auto *item = new QTreeWidgetItem;
        item->setText(0, ToQString(s));
        insertTopLevelItem((int)index, item);
        return indexOfTopLevelItem(topLevelItem(int(index)));
    }
    void SetSubItem(unsigned index, int column, const UString &s) {
        topLevelItem((int)index)->setText(column, ToQString(s));
    }
    int GetNextSelectedItem(int index) const {
        while (++index < topLevelItemCount())
            if (topLevelItem(index)->isSelected())
                return index;
        return -1;
    }
};
