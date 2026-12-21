#pragma once

#include <QIcon>

namespace NDesktopIdentity {
// Keep the desktop-entry identity used by existing Linux associations.
inline constexpr const char *kFileName = "pocketzip_desktop";
} // namespace NDesktopIdentity

QIcon PocketZipIcon();
