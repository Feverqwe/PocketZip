#pragma once
#include <QIcon>

class QWidget;

enum class QtCommandIcon {
    Add,
    Extract,
    Test,
    Copy,
    Delete,
    Parent,
    NewFolder,
    Refresh,
    Cut,
    Paste,
    Rename,
    Back,
    Forward,
    EditLocation,
    Archive,
    File,
    Folder,
    Computer,
    Network,
    Volumes,
    Operations,
    Favorite,
    WrapLines
};

// Vector chrome graphics; file-list and application icons stay native.
QIcon QtCommandSymbol(QtCommandIcon command, const QWidget *surface = nullptr);
