#include "app/desktopidentity.h"
#include "filemanager/qtfilemanagerstartup.h"
#include "filemanager/window/mainwindow.h"
#include "gui/qtguicommand.h"
#include "settings/RegistryUtils.h"

#include <QApplication>
#include <QFileInfo>
#include <QStyleHints>
#include <QTimer>

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    // Cocoa already loads the Dock and application icon from the bundle.
    if (QGuiApplication::platformName() != QStringLiteral("cocoa"))
        app.setWindowIcon(PocketZipIcon());
    app.setApplicationName("PocketZip"); // Existing settings and application data paths.
    app.setApplicationDisplayName("PocketZip");
    app.setApplicationVersion(QStringLiteral(POCKETZIP_DISPLAY_VERSION));
    app.setDesktopFileName(QString::fromLatin1(NDesktopIdentity::kFileName));
    CFmSettings settings;
    settings.Load(FmSettingsPath());
    app.styleHints()->setColorScheme(settings.ColorScheme);
#ifdef Q_OS_WIN
    const QString guiName = QStringLiteral("pocketzip-gui.exe");
    const QString entryName = QFileInfo(app.applicationFilePath()).fileName();
#else
    const QString guiName = QStringLiteral("pocketzip-gui");
    // macOS resolves applicationFilePath through CFBundleExecutable, including
    // when the copied GUI entry is launched from the same bundle directory.
    const QString entryName = QFileInfo(app.arguments().value(0)).fileName();
#endif
    if (entryName.compare(guiName, Qt::CaseInsensitive) == 0)
        return RunPocketZipGUI(app);
    if (!app.arguments().contains("--smoke-test"))
        return RunPocketZip(app);
    MainWindow window;
    QTimer::singleShot(0, &app, &QCoreApplication::quit);
    return app.exec();
}
