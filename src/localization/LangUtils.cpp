// Adapted from 7-Zip LangUtils.cpp (0766b733fe3e06dd2a7f9a3cfbf2108ac73abd17).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Loads the configured Qt catalog for the application and its native shell host.
#include "localization/LangUtils.h"
#include "localization/qtlanguageservices.h"
#include "settings/RegistryUtils.h"
#include <QMutexLocker>
#include <QRecursiveMutex>
#ifdef _WIN32
#include "Common/StringConvert.h"
#include "platform/loader/DLL.h"
#endif

UString g_LangID;
static bool g_Loaded = false;
static QRecursiveMutex g_CriticalSection;

void LoadLangOneTime() {
    QMutexLocker lock(&g_CriticalSection);
    if (g_Loaded)
        return;
    g_Loaded = true;
    ReloadLang();
}

void ReloadLang(const QString &settingsPath, const QString &directory) {
    QMutexLocker lock(&g_CriticalSection);
    UString requested;
    ReadRegLang(requested, settingsPath.isEmpty() ? FmSettingsPath() : settingsPath);
    QString catalogDirectory = directory;
#ifdef _WIN32
    if (catalogDirectory.isEmpty() && !QCoreApplication::instance())
        catalogDirectory =
            QString::fromWCharArray(fs2us(NWindows::NDLL::GetModuleDirPrefix())) + "translations";
#endif
    const QString selected =
        QtLoadTranslation(QString::fromWCharArray(requested), catalogDirectory);
    g_LangID = selected.toStdWString().c_str();
}
