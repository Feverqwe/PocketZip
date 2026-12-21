#include "archive/resources/archiveinputpath.h"
#include "filemanager/window/mainwindow.h"
#include <QDir>
#include <QFileInfo>

QString MainWindow::sourcePathFromDisplayPath(QString path) const {
    // A display separator follows the archive, including a nested archive
    // already open in this panel. Spaces in actual path components survive.
    const QString separator = QStringLiteral(" / ");
    for (int pos = path.indexOf(separator); pos >= 0;
         pos = path.indexOf(separator, pos + separator.size()))
        if (IsArchiveFileOrPackage(QFileInfo(path.left(pos))) ||
            (projectedUi().state == State::Viewing &&
             QDir::fromNativeSeparators(path.left(pos)) == projectedUi().displayArchive)) {
            path.replace(pos, separator.size(), QStringLiteral("/"));
            break;
        }
    return path;
}
