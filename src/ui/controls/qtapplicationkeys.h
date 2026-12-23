#pragma once

#include <QKeySequence>

namespace QtApplicationKeys {
inline constexpr QKeyCombination EditPath(Qt::ControlModifier, Qt::Key_L);
inline constexpr QKeyCombination SwitchPanel(Qt::Key_Tab);
inline constexpr QKeyCombination ContextMenu(Qt::ShiftModifier, Qt::Key_F10);
inline constexpr QKeyCombination CreateFolder(Qt::ControlModifier | Qt::ShiftModifier, Qt::Key_N);
inline constexpr QKeyCombination Refresh(Qt::ControlModifier, Qt::Key_R);
inline constexpr QKeyCombination PreviewOffset(Qt::ControlModifier, Qt::Key_G);
#ifdef Q_OS_MACOS
inline constexpr QKeyCombination ParentFolder(Qt::ControlModifier, Qt::Key_Up);
inline constexpr auto OpenFolderInNewWindow = Qt::AltModifier;
#else
inline constexpr QKeyCombination ParentFolder(Qt::AltModifier, Qt::Key_Up);
inline constexpr auto OpenFolderInNewWindow = Qt::ShiftModifier;
#endif
} // namespace QtApplicationKeys
