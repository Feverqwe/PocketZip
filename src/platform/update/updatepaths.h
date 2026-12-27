#pragma once

// Paths relative to the installed package root.
namespace PocketZipUpdate {
#if defined(_WIN32)
inline constexpr char Executable[] = "pocketzip.exe";
inline constexpr char Helper[] = "pocketzip-updater.exe";
#elif defined(__APPLE__)
inline constexpr char Executable[] = "Contents/MacOS/PocketZip";
inline constexpr char Helper[] = "Contents/MacOS/pocketzip-updater";
#else
inline constexpr char Executable[] = "bin/pocketzip";
inline constexpr char Helper[] = "bin/pocketzip-updater";
#endif

#if defined(__APPLE__)
inline constexpr char VersionFile[] = "Contents/Resources/pocketzip-release-version";
#else
inline constexpr char VersionFile[] = "pocketzip-release-version";
#endif
inline constexpr char ErrorEnvironment[] = "POCKETZIP_UPDATE_ERROR";
}
