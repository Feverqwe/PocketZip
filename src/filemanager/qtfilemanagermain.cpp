#include "Common/Common.h"
#include "filemanager/qtfilemanagerinitservices.h"
#include "filemanager/qtfilemanagerstartup.h"
#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtworkspaceapplication.h"
#include "fileops/links/qtlinkservices.h"
#include "localization/LangUtils.h"
#include "platform/associations/qtassociationfileopen.h"
#include "platform/memory/qtmemorylockservices.h"
#include "platform/temp/qtownedtempregistry.h"
#include "platform/update/qtapplicationupdate.h"
#ifdef Q_OS_MACOS
#include "app/qtapplicationstartup.h"
#endif
#ifdef _WIN32
#include "C/Alloc.h"
#endif
#include <QEventLoop>
#include <QFileInfo>
#include <QPointer>
#include <QScopeGuard>
#include <QThreadPool>
#include <QTimer>
#include <memory>

MainWindow *OpenAssociatedArchive(const QString &path) {
    auto backend = std::make_unique<ArchiveBackend>();
    QtFileManagerStartup startup;
    const QString directory = QFileInfo(path).absolutePath();
    startup.FullPath = ToUString(directory);
    startup.InitialPanelLoad = QtFileManagerStartup::PanelLoad::DeferFocused;
    auto receiver = std::make_unique<MainWindow>(backend.get(), std::function<bool(const QUrl &)>{},
                                                 nullptr, &startup);
    receiver->setAttribute(Qt::WA_DeleteOnClose);
    auto *window = receiver.get();
    auto *service = backend.get();
    service->setParent(window);
    backend.release();
    // The original independent FM launch loads its codec owner before opening
    // the requested archive. A macOS file-open event must honor that same
    // prerequisite without sharing another window's operation state.
    const auto showDocument = [window, path, directory](bool success, const QString &message) {
        const QPointer<MainWindow> alive(window);
        if (success) {
            if (!QFileInfo::exists(path)) {
                window->openPath(directory);
                if (!alive)
                    return;
                window->show();
                QMessageBox warning(
                    QMessageBox::Warning, QStringLiteral("PocketZip"),
                    QCoreApplication::translate("mainwindow_archiveopening", "File not found"),
                    QMessageBox::Ok, window);
                warning.setTextFormat(Qt::PlainText);
                warning.setInformativeText(path);
                warning.exec();
                return;
            }
            window->openPath(path);
            if (alive)
                window->show();
        } else {
            window->openPath(directory);
            if (!alive)
                return;
            window->show();
            QMessageBox::critical(window, QStringLiteral("PocketZip"), message);
        }
    };
    // Discovery can hold dyld's process-wide loader lock even on its worker.
    // Expose the requested document after binding, without a directory flash.
    if (service->bundledArchiveProbe(path, {})) {
        service->deferCodecDiscovery();
        QTimer::singleShot(0, window, [showDocument] { showDocument(true, {}); });
    } else {
        QObject::connect(service, &ArchiveBackend::codecCatalogReady, window, showDocument,
                         Qt::SingleShotConnection);
        service->discoverCodecCatalog();
    }
    return receiver.release();
}

int RunPocketZip(QApplication &application) {
    QThreadPool::globalInstance()->start(
        [] { QtOwnedTempRegistry().CleanUnusedSystemTemporaryObjects(); });
    QtWorkspaceApplication workspace(application);
    QtAssociationFileOpen associatedFiles(application);
    QObject::connect(&associatedFiles, &QtAssociationFileOpen::OpenRequested, &application,
                     [](const QString &path) { OpenAssociatedArchive(path); });
#ifdef Q_OS_MACOS
    // Cocoa delivers initial documents before didFinishLaunching. Await that
    // native transaction; a single processEvents flush can return too early.
    if (!QtWaitForMacApplicationLaunch())
        return 0;
    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    const bool associatedStartup = associatedFiles.Activate();
#else
    associatedFiles.Activate();
    const bool associatedStartup = false;
#endif
    return RunPocketZipFileManager(application, associatedStartup);
}

int RunPocketZipFileManager(QApplication &application, bool associatedStartup) {
    return NQtFileManager::WinMain([&] {
        NQtFileManager::GetRamInfo();
#if defined(_WIN32) && defined(Z7_LARGE_PAGES)
        z7_LargePage_Set(0, 0, 0);
#endif
        LoadLangOneTime();
        QtStartApplicationUpdateChecks();
        QtFileManagerStartup startup;
        if (!associatedStartup) {
#ifdef Q_OS_WIN
            startup = WinMain2(UString(GetCommandLineW()));
            // Qt's main() has no nCmdShow parameter. Recover the original WinMain
            // launch value before a progress dialog can consume the first ShowWindow.
            STARTUPINFOW nativeStartup{};
            nativeStartup.cb = sizeof(nativeStartup);
            GetStartupInfoW(&nativeStartup);
            startup.ShowCommand = nativeStartup.dwFlags & STARTF_USESHOWWINDOW
                                      ? nativeStartup.wShowWindow
                                      : NQtFileManager::NShowCommand::Default;
#else
            const QStringList arguments = application.arguments();
            startup = WinMain2(UString(arguments.value(1).toStdWString().c_str()),
                               UString(arguments.mid(2).join(' ').toStdWString().c_str()));
#endif
        }
        const QtMemoryLockServices memoryLock;
        NQtFileManager::SetMemoryLock(FmSettingsPath(), memoryLock);
        QtInitializeLinkPlatform();
        if (associatedStartup)
            return application.exec();
        ArchiveBackend backend;
        if ((!startup.NeedOpenArc && startup.ShowCommand != NQtFileManager::NShowCommand::Hide) ||
            (startup.NeedOpenArc && backend.bundledArchiveProbe(ToQString(startup.FullPath),
                                                                ToQString(startup.ArcFormat))))
            backend.deferCodecDiscovery();
        QString codecError;
        if (!backend.codecDiscoveryDeferred() && !backend.waitForCodecCatalog(codecError) &&
            startup.NeedOpenArc)
            throw UString(codecError.toStdWString().c_str());
        try {
            const bool quitOnClose = application.quitOnLastWindowClosed();
            const auto restore =
                qScopeGuard([&] { application.setQuitOnLastWindowClosed(quitOnClose); });
            application.setQuitOnLastWindowClosed(false);
            auto *workspace = startup.FullPath.IsEmpty() ? QtWorkspaceApplication::Find() : nullptr;
            if (workspace)
                workspace->PrepareStartup(startup);
            MainWindow window(&backend, {}, nullptr, &startup);
            const bool showWindow = startup.ShowCommand != NQtFileManager::NShowCommand::Hide;
            if (workspace && backend.codecDiscoveryDeferred())
                workspace->RestoreInitialGeometry(window);
            const bool restoring = workspace && workspace->StartWithoutPath(window, showWindow);
            if (!codecError.isEmpty())
                window.statusBar()->showMessage(codecError);
            if (showWindow && !restoring)
                window.show();
            application.setQuitOnLastWindowClosed(quitOnClose);
            return application.exec();
        } catch (const QtFileManagerStartupFailure &failure) {
            // WM_CREATE refusal makes InitInstance fail and WinMain2 returns
            // FALSE. E_ABORT skips the error message in the original body.
            if (!failure.Message.IsEmpty())
                QMessageBox::critical(nullptr, QStringLiteral("PocketZip"),
                                      QString::fromWCharArray(failure.Message));
            return 0;
        }
    });
}
