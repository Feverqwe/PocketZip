// Adapted from 7-Zip RegistryUtils.cpp (0766b733fe3e06dd2a7f9a3cfbf2108ac73abd17).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// QSettings replaces the current-user File Manager registry key.
#include "settings/RegistryUtils.h"
#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QStringView>
#ifdef Q_OS_WIN
#include "Windows/FileFind.h"
#elif defined(Q_OS_MACOS)
#include <QFile>
#include <sys/stat.h>
#endif

static void SaveCuString(const QString &settingsPath, const char *valuePath, const UString &value) {
    if (settingsPath.isEmpty())
        return;
    QSettings key(settingsPath, QSettings::IniFormat);
    key.beginGroup("FM");
    key.setValue(QString::fromLatin1(valuePath), QString::fromWCharArray(value.Ptr()));
}

static void ReadCuString(const QString &settingsPath, const char *valuePath, UString &res) {
    res.Empty();
    if (settingsPath.isEmpty())
        return;
    QSettings key(settingsPath, QSettings::IniFormat);
    key.beginGroup("FM");
    const auto value = key.value(QString::fromLatin1(valuePath)).toString().toStdWString();
    res = value.c_str();
}

void SaveRegLang(const UString &path, const QString &settingsPath) {
    SaveCuString(settingsPath, "Lang", path);
}

void ReadRegLang(UString &path, const QString &settingsPath) {
    ReadCuString(settingsPath, "Lang", path);
}

QString FmSettingsPath() {
    const QString overridden = qEnvironmentVariable("POCKETZIP_SETTINGS_PATH");
    if (!overridden.isEmpty())
        return overridden;
#ifdef _WIN32
    // Explorer has no project QCoreApplication identity. Keep the application
    // and its in-process shell DLL on the same project settings owner.
    const QString directory =
        QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
            .filePath("PocketZip");
#else
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
#endif
    QDir().mkpath(directory);
    return QDir(directory).filePath("toolbar.ini");
}

static const char *const kShowHiddenFolders = "ShowHiddenFolders";
static const char *const kHideSystemFiles = "HideSystemFiles";

static void SaveOption(QSettings &key, const char *name, bool enabled) {
    key.setValue(QString::fromLatin1(name), enabled);
}

static void ReadOption(QSettings &key, const char *name, bool &dest) {
    const QVariant value = key.value(QString::fromLatin1(name));
    // Registry GetValue_bool_IfOk preserves the default for invalid values.
    if (value.toString() == "true")
        dest = true;
    else if (value.toString() == "false")
        dest = false;
    else {
        bool ok = false;
        const qulonglong number = value.toString().toULongLong(&ok);
        if (ok && number <= 0xFFFFFFFFu)
            dest = number != 0;
    }
}

void SaveLockMemoryEnable(bool enable, const QString &settingsPath) {
    QSettings key(settingsPath, QSettings::IniFormat);
    key.beginGroup("Options");
    SaveOption(key, "LargePages", enable);
}

bool ReadLockMemoryEnable(const QString &settingsPath) {
    bool enabled = false;
    QSettings key(settingsPath, QSettings::IniFormat);
    key.beginGroup("Options");
    ReadOption(key, "LargePages", enabled);
    return enabled;
}

void QtNewWindowSettings::Save(const QString &settingsPath) const {
    QSettings key(settingsPath, QSettings::IniFormat);
    key.setValue("workspace/newWindowLocation", int(location));
    key.setValue("workspace/newWindowPath", path);
}

void QtNewWindowSettings::Load(const QString &settingsPath) {
    const QSettings key(settingsPath, QSettings::IniFormat);
    bool valid = false;
    const int value = key.value("workspace/newWindowLocation").toInt(&valid);
    location = valid && value >= int(Location::Current) && value <= int(Location::Custom)
                   ? Location(value)
                   : Location::Computer;
    path = key.value("workspace/newWindowPath").toString();
}

void CFmSettings::Save(const QString &settingsPath) const {
    QSettings key(settingsPath, QSettings::IniFormat);
    key.beginGroup("FM");
    SaveOption(key, kShowHiddenFolders, ShowHiddenFolders);
    SaveOption(key, kHideSystemFiles, HideSystemFiles);
    key.setValue("ColorScheme", int(ColorScheme));
}

void CFmSettings::Load(const QString &settingsPath) {
    ShowHiddenFolders = true;
    HideSystemFiles = false;

    QSettings key(settingsPath, QSettings::IniFormat);
    key.beginGroup("FM");
    ReadOption(key, kShowHiddenFolders, ShowHiddenFolders);
    ReadOption(key, kHideSystemFiles, HideSystemFiles);
    bool valid = false;
    const int scheme = key.value("ColorScheme").toInt(&valid);
    ColorScheme =
        valid && (scheme == int(Qt::ColorScheme::Light) || scheme == int(Qt::ColorScheme::Dark))
            ? Qt::ColorScheme(scheme)
            : Qt::ColorScheme::Unknown;
}

static bool IsSystemEntry(const QFileInfo &file) {
#ifdef Q_OS_WIN
    const auto path = QDir::toNativeSeparators(file.absoluteFilePath()).toStdWString();
    const DWORD attributes = NWindows::NFile::NFind::GetFileAttrib(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_SYSTEM);
#elif defined(Q_OS_MACOS)
    const auto name = file.fileName();
    const QStringView entryName(name);
    if (entryName == u".DS_Store" || entryName == u".Spotlight-V100" ||
        entryName == u".fseventsd" || entryName == u".Trashes" || entryName == u".VolumeIcon.icns")
        return true;
    const auto path = file.absoluteFilePath();
    if (path == QStringLiteral("/dev") || path == QStringLiteral("/private"))
        return true;
    struct stat status{};
    return lstat(QFile::encodeName(path).constData(), &status) == 0 &&
           (status.st_flags & SF_RESTRICTED);
#elif defined(Q_OS_LINUX)
    // Linux has no system attribute. Match system locations at the root, so
    // user folders with names such as "bin" and "lib" stay visible.
    const auto path = file.absoluteFilePath();
    const QStringView entryPath(path);
    return entryPath == u"/boot" || entryPath == u"/dev" || entryPath == u"/proc" ||
           entryPath == u"/run" || entryPath == u"/sys" || entryPath == u"/etc" ||
           entryPath == u"/usr" || entryPath == u"/var" || entryPath == u"/bin" ||
           entryPath == u"/sbin" || entryPath == u"/lib" || entryPath == u"/lib32" ||
           entryPath == u"/lib64" || entryPath == u"/libx32";
#else
    Q_UNUSED(file);
    return false;
#endif
}

bool CFmSettings::ShowsFilesystemEntry(const QFileInfo &file) const {
    return (ShowHiddenFolders || !file.isHidden()) && (!HideSystemFiles || !IsSystemEntry(file));
}
