#pragma once

#include "localization/qttranslationcatalog.h"
#include <QCoreApplication>

namespace QtShellMenuText {
inline constexpr auto Archive = QT_TRANSLATE_NOOP("ShellMenu", "<Archive>");
inline constexpr auto Open = QT_TRANSLATE_NOOP("ShellMenu", "Open archive");
inline constexpr auto Extract = QT_TRANSLATE_NOOP("ShellMenu", "Extract…");
inline constexpr auto Add = QT_TRANSLATE_NOOP("ShellMenu", "Add to archive…");
inline constexpr auto Test = QT_TRANSLATE_NOOP("ShellMenu", "Test archive");
inline constexpr auto ExtractHere = QT_TRANSLATE_NOOP("ShellMenu", "Extract here");
inline constexpr auto ExtractTo = QT_TRANSLATE_NOOP("ShellMenu", "Extract to %1");
inline constexpr auto AddTo = QT_TRANSLATE_NOOP("ShellMenu", "Compress to %1");

inline QString Translate(const char *source) {
    return QtTranslatedApplicationText("ShellMenu", source);
}
} // namespace QtShellMenuText
