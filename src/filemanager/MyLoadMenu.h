// Adapted from 7-Zip CPP/7zip/UI/FileManager/MyLoadMenu.h (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
#pragma once
#include "Common/MyString.h"
#include <QList>
class IQtFileMenuServices;
class QMenuBar;
class QAction;
class CPanel;
void MyLoadMenu(QMenuBar &menu, bool needResetMenu);
void MyReloadFileMenu(const QList<QAction *> &sourceActions);
unsigned GetSortControlID(PROPID propID);

struct CFileMenu {
    enum class CommandState { Hidden, Disabled, Enabled };
    bool programMenu;
    bool readOnly;
    bool isHashFolder;

    CFileMenu() : programMenu(false), readOnly(false), isHashFolder(false) {}
    static CFileMenu ForPanel(const CPanel &panel, bool programMenu);
    CommandState StateFor(unsigned id) const;
    void Load(IQtFileMenuServices &menu, unsigned startPos);
};
