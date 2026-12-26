#pragma once

#include "localization/qttranslationcatalog.h"
#include <QCoreApplication>

namespace QtShellMenuText {
inline constexpr auto Folder = QT_TRANSLATE_NOOP("ShellMenu", "<Folder>");
inline constexpr auto Archive = QT_TRANSLATE_NOOP("ShellMenu", "<Archive>");
inline constexpr auto Open = QT_TRANSLATE_NOOP("ShellMenu", "Open archive");
inline constexpr auto Extract = QT_TRANSLATE_NOOP("ShellMenu", "Extract files...");
inline constexpr auto Add = QT_TRANSLATE_NOOP("ShellMenu", "Add to archive...");
inline constexpr auto Test = QT_TRANSLATE_NOOP("ShellMenu", "Test archive");
inline constexpr auto ExtractHere = QT_TRANSLATE_NOOP("ShellMenu", "Extract Here");
inline constexpr auto ExtractTo = QT_TRANSLATE_NOOP("ShellMenu", "Extract to %1");
inline constexpr auto AddTo = QT_TRANSLATE_NOOP("ShellMenu", "Add to %1");
inline constexpr auto CompressEmail = QT_TRANSLATE_NOOP("ShellMenu", "Compress and email...");
inline constexpr auto CompressToEmail =
    QT_TRANSLATE_NOOP("ShellMenu", "Compress to %1 and email");

inline QString Translate(const char *source) {
    return QtTranslatedApplicationText("ShellMenu", source);
}
} // namespace QtShellMenuText
