#pragma once

#include <QSettings>

namespace PocketZipUpdateSettings {
inline constexpr char AutomaticCheckKey[] = "updates/automaticCheck";

inline bool ReadAutomaticUpdateChecks(const QString &settingsPath) {
    const QSettings key(settingsPath, QSettings::IniFormat);
    return key.value(AutomaticCheckKey, false).toBool();
}

inline void SaveAutomaticUpdateChecks(bool enabled, const QString &settingsPath) {
    QSettings key(settingsPath, QSettings::IniFormat);
    key.setValue(AutomaticCheckKey, enabled);
}
}
