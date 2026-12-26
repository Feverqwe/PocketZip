// Adapted from 7-Zip CPP/7zip/UI/FileManager/LangUtils.h (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Loads the configured Qt catalog for the application and its native shell host.
#ifndef ZIP7_INC_LANG_UTILS_H
#define ZIP7_INC_LANG_UTILS_H

#include "Common/MyString.h"
#include "Common/MyWindows.h"
#include <QString>

extern UString g_LangID;
void LoadLangOneTime();
void ReloadLang(const QString &settingsPath = {}, const QString &directory = {});

#endif
