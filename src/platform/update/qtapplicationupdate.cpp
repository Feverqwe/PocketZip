#include "platform/update/qtapplicationupdate.h"
#include "platform/update/updatepaths.h"

#include "filemanager/window/mainwindow.h"
#include "filemanager/window/qtworkspaceapplication.h"
#include "localization/qtlangcontrols.h"
#include "settings/RegistryUtils.h"

#include "settings/qtupdatesettings.h"
#include <QApplication>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QProcess>
#include <QProgressBar>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QScopedValueRollback>
#include <QSettings>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QTimer>
#include <QVersionNumber>
#include <optional>

namespace {
using namespace PocketZipUpdate;
using namespace Qt::Literals::StringLiterals;

constexpr auto Repository = "https://github.com/Feverqwe/PocketZip/releases";
constexpr auto LatestRelease = "https://api.github.com/repos/Feverqwe/PocketZip/releases/latest";
constexpr auto LastCheck = "updates/lastCheck";
constexpr qint64 Day = 24 * 60 * 60;

class ApplicationUpdate {
    Q_DECLARE_TR_FUNCTIONS(ApplicationUpdate)
};

struct Release {
    QString version;
    QString package;
    qint64 size = 0;
    bool hasChecksums = false;
};

struct Download {
    bool ok = false;
    QString error;
};

bool checkInProgress = false;

QSettings UpdateSettings() {
    return QSettings(FmSettingsPath(), QSettings::IniFormat);
}

void ShowError(QWidget *parent, const QString &message, const QString &detail = {}) {
    QMessageBox dialog(QMessageBox::Warning, ApplicationUpdate::tr("Software Update"),
                       message, QMessageBox::Ok, parent);
    dialog.setTextFormat(Qt::PlainText);
    dialog.setInformativeText(detail);
    dialog.exec();
}

Download Fetch(const QUrl &url, QIODevice &output, qint64 limit,
               QProgressDialog *progress = nullptr, QCryptographicHash *hash = nullptr) {
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "PocketZip/" + qApp->applicationVersion().toLatin1());
    if (url.host() == "api.github.com"_L1)
        request.setRawHeader("Accept", "application/vnd.github+json");
    request.setTransferTimeout(30000);
    request.setMaximumRedirectsAllowed(5);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::UserVerifiedRedirectPolicy);
    QNetworkAccessManager network;
    auto *reply = network.get(request);
    reply->setReadBufferSize(256 * 1024);
    QEventLoop loop;
    auto *bar = hash && progress ? progress->findChild<QProgressBar *>() : nullptr;
    qint64 received = 0;
    QString error;
    QObject::connect(reply, &QNetworkReply::redirected, &loop, [&](const QUrl &redirect) {
        const auto host = redirect.host();
        if (redirect.scheme() == "https"_L1 &&
            (host == "github.com"_L1 || host == "release-assets.githubusercontent.com"_L1 ||
             host == "objects.githubusercontent.com"_L1)) {
            reply->redirectAllowed();
        } else {
            error = ApplicationUpdate::tr("GitHub redirected the download to an unexpected address.");
            reply->abort();
        }
    });
    const auto read = [&] {
        if (!error.isEmpty())
            return;
        const auto bytes = reply->readAll();
        received += bytes.size();
        if (received > limit || output.write(bytes) != bytes.size()) {
            error = ApplicationUpdate::tr("Could not save the update download.");
            reply->abort();
        } else if (hash) {
            hash->addData(bytes);
            if (bar)
                bar->setValue(int(received * 100 / limit));
        }
    };
    QObject::connect(reply, &QIODevice::readyRead, &loop, read);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    if (progress)
        QObject::connect(progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
    if (!reply->isFinished())
        loop.exec();
    if (reply->error() == QNetworkReply::NoError)
        read();
    if (!error.isEmpty())
        return {false, error};
    if (reply->error() != QNetworkReply::NoError)
        return {false, reply->errorString()};
    if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200)
        return {false, ApplicationUpdate::tr("GitHub returned an unexpected response.")};
    if (hash && received != limit)
        return {false, ApplicationUpdate::tr("The download size does not match the release.")};
    return {true, {}};
}

QString PackageName(const QString &version) {
    const auto arch = QSysInfo::buildCpuArchitecture();
#ifdef Q_OS_MACOS
    if (arch == "arm64"_L1)
        return "pocketzip-%1-darwin-arm64.zip"_L1.arg(version);
#elif defined(Q_OS_WIN)
    if (arch == "x86_64"_L1)
        return "pocketzip-%1-windows-x86_64.zip"_L1.arg(version);
#elif defined(Q_OS_LINUX)
    if (arch == "x86_64"_L1)
        return "pocketzip-%1-linux-x86_64.tar.gz"_L1.arg(version);
#endif
    return {};
}

std::optional<Release> ParseRelease(const QByteArray &json) {
    const auto object = QJsonDocument::fromJson(json).object();
    const auto tag = object.value("tag_name"_L1).toString();
    static const QRegularExpression stableTag(uR"(^v(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)$)"_s);
    if (!stableTag.match(tag).hasMatch() || object.value("draft"_L1).toBool(true) ||
        object.value("prerelease"_L1).toBool(true) ||
        !object.value("assets"_L1).isArray())
        return std::nullopt;

    const auto version = tag.mid(1);
    qsizetype suffix = 0;
    if (QVersionNumber::fromString(version, &suffix).segmentCount() != 3 ||
        suffix != version.size())
        return std::nullopt;
    Release release{version, PackageName(version)};
    for (const auto &entry : object.value("assets"_L1).toArray()) {
        const auto asset = entry.toObject();
        if (asset.value("state"_L1).toString() != "uploaded"_L1)
            continue;
        const auto name = asset.value("name"_L1).toString();
        if (name == "SHA256SUMS.txt"_L1)
            release.hasChecksums = true;
        if (!release.package.isEmpty() && name == release.package)
            release.size = asset.value("size"_L1).toInteger();
    }
    return release;
}

QByteArray PackageChecksum(const QByteArray &checksums, const QString &name) {
    const QByteArray filename = name.toLatin1();
    for (const auto &line : checksums.split('\n')) {
        const auto entry = line.trimmed();
        if (entry.size() < 66 || (entry[64] != ' ' && entry[64] != '\t'))
            continue;
        auto listedName = entry.mid(65).trimmed();
        if (listedName.startsWith('*'))
            listedName.remove(0, 1);
        if (listedName.startsWith("./"))
            listedName.remove(0, 2);
        if (listedName == filename)
            return entry.left(64).toLower();
    }
    return {};
}

bool IsReleasePackage(const QDir &root, const QString &version) {
    QFile marker(root.filePath(VersionFile));
    const QFileInfo program(root.filePath(Executable));
    const QFileInfo helper(root.filePath(Helper));
    return marker.open(QIODevice::ReadOnly) && marker.size() <= 64 &&
           marker.readAll().trimmed() == version.toLatin1() && program.isFile() &&
           !program.isSymLink() && program.isExecutable() && helper.isFile() &&
           !helper.isSymLink() && helper.isExecutable();
}

QDir InstalledPackage() {
    const auto bin = QCoreApplication::applicationDirPath();
#ifdef Q_OS_MACOS
    return QDir(QDir(bin + "/../.."_L1).canonicalPath());
#elif defined(Q_OS_WIN)
    return QDir(QDir(bin).canonicalPath());
#else
    return QDir(QDir(bin + "/.."_L1).canonicalPath());
#endif
}

QString PreparePackage(const QString &archive, const QString &directory,
                       QProgressDialog &progress) {
    QProcess process;
#ifdef Q_OS_MACOS
    process.setProgram("/usr/bin/ditto"_L1);
    process.setArguments({"-xk"_L1, archive, directory});
#else
#ifdef Q_OS_WIN
    process.setProgram(QDir(qEnvironmentVariable("SystemRoot")).filePath("System32/tar.exe"_L1));
#else
    process.setProgram("/usr/bin/tar"_L1);
#endif
    process.setArguments({"-xf"_L1, archive, "-C"_L1, directory});
#endif
    QEventLoop loop;
    QObject::connect(&process, &QProcess::finished, &loop, &QEventLoop::quit);
    QObject::connect(&process, &QProcess::errorOccurred, &loop, [&](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            loop.quit();
    });
    QObject::connect(&progress, &QProgressDialog::canceled, &process, &QProcess::kill);
    process.start();
    if (process.state() != QProcess::NotRunning)
        loop.exec();
    if (process.error() == QProcess::FailedToStart)
        return process.errorString();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const auto detail = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
        return detail.isEmpty() ? ApplicationUpdate::tr("Could not extract the update package.") : detail;
    }
    return {};
}

void ConfigureProgress(QProgressDialog &progress) {
    progress.setWindowTitle(ApplicationUpdate::tr("Software Update"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoReset(false);
    progress.setAutoClose(false);
    progress.show();
}

bool PrepareUpdate(QWidget &parent, const Release &release, const QString &stage,
                   const QDir &installed) {
    const auto downloadBase = QString::fromLatin1(Repository) + "/download/v"_L1 +
                              release.version + '/';
    QProgressDialog progress(ApplicationUpdate::tr("Downloading version %1…").arg(release.version),
                             ApplicationUpdate::tr("Cancel"), 0, 0, &parent);
    ConfigureProgress(progress);
    const auto fail = [&](const QString &detail) {
        const bool canceled = progress.wasCanceled();
        progress.hide();
        if (!canceled)
            ShowError(&parent, ApplicationUpdate::tr("Could not prepare the update."), detail);
        return false;
    };

    QBuffer checksums;
    checksums.open(QIODevice::WriteOnly);
    const auto manifest = Fetch(QUrl(downloadBase + "SHA256SUMS.txt"_L1), checksums,
                                64 * 1024, &progress);
    if (!manifest.ok || progress.wasCanceled())
        return fail(manifest.error);
    const auto expected = PackageChecksum(checksums.data(), release.package);
    if (expected.size() != 64 || QByteArray::fromHex(expected).toHex() != expected)
        return fail(ApplicationUpdate::tr("The release does not provide a valid checksum for this package."));

    const QDir staging(stage);
    QFile archive(staging.filePath(release.package));
    if (!archive.open(QIODevice::WriteOnly))
        return fail(archive.errorString());
    progress.setRange(0, 100);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    const auto download = Fetch(QUrl(downloadBase + release.package), archive, release.size,
                                &progress, &hash);
    if (!download.ok || progress.wasCanceled())
        return fail(download.error);
    if (!archive.flush())
        return fail(archive.errorString());
    archive.close();
    if (hash.result().toHex() != expected)
        return fail(ApplicationUpdate::tr("The downloaded package failed checksum verification."));

    progress.setRange(0, 0);
    progress.setLabelText(ApplicationUpdate::tr("Preparing the update…"));
    const QString unpacked = staging.filePath("unpacked"_L1);
    if (!QDir().mkdir(unpacked))
        return fail(ApplicationUpdate::tr("Could not create the update directory."));
    const auto extractionError = PreparePackage(archive.fileName(), unpacked, progress);
    if (!extractionError.isEmpty() || progress.wasCanceled())
        return fail(extractionError);
    archive.remove();

#ifdef Q_OS_MACOS
    const auto package = "PocketZip.app"_L1;
#elif defined(Q_OS_WIN)
    const auto package = release.package.chopped(4);
#else
    const auto package = release.package.chopped(7);
#endif
    const QDir candidate(QDir(unpacked).filePath(package));
    if (QFileInfo(candidate.path()).isSymLink() || !IsReleasePackage(candidate, release.version) ||
        !QDir().rename(candidate.path(), staging.filePath("replacement"_L1)))
        return fail(ApplicationUpdate::tr("The downloaded package is invalid or incomplete."));

    if (!QFile::copy(installed.filePath(Helper),
                     staging.filePath(QFileInfo(QString::fromLatin1(Helper)).fileName())))
        return fail(ApplicationUpdate::tr("Could not prepare the update installer."));
    return true;
}

void OfferUpdate(QWidget &parent, const Release &release) {
    const auto current = qApp->applicationVersion();
    const auto installed = InstalledPackage();
    auto *workspace = QtWorkspaceApplication::Find();
    const bool canInstall = workspace && IsReleasePackage(installed, current) &&
                            release.hasChecksums && release.size > 0 &&
                            release.size <= 2LL * 1024 * 1024 * 1024;

    QMessageBox dialog(QMessageBox::Information, ApplicationUpdate::tr("Software Update"),
                       ApplicationUpdate::tr("Version %1 is available").arg(release.version),
                       QMessageBox::Cancel, &parent);
    dialog.setTextFormat(Qt::PlainText);
    dialog.setInformativeText(canInstall
        ? ApplicationUpdate::tr("You have version %1. The app will restart after installation.").arg(current)
        : ApplicationUpdate::tr("You have version %1. Download the new release from GitHub to install it manually.")
              .arg(current));
    auto *install = canInstall ? dialog.addButton(ApplicationUpdate::tr("Update"), QMessageBox::AcceptRole) : nullptr;
    auto *releasePage = dialog.addButton(ApplicationUpdate::tr("View on GitHub"), QMessageBox::ActionRole);
    dialog.setDefaultButton(install ? install : releasePage);
    dialog.exec();
    if (dialog.clickedButton() == releasePage) {
        QDesktopServices::openUrl(QUrl(QString::fromLatin1(Repository) + "/tag/v"_L1 +
                                       release.version));
        return;
    }
    if (!install || dialog.clickedButton() != install)
        return;

    QTemporaryDir stage(QFileInfo(installed.path()).dir().filePath(".pocketzip-update-XXXXXX"_L1));
    if (!stage.isValid()) {
        ShowError(&parent, ApplicationUpdate::tr("Could not prepare the update."),
                  ApplicationUpdate::tr("Write access to the folder containing the app is required."));
        return;
    }
    if (!PrepareUpdate(parent, release, stage.path(), installed))
        return;

    // The confirmation dialog is hidden before asking the workspace to close.
    // The helper waits for the entire process to exit before touching the files.
    dialog.setParent(nullptr);
    const QPointer<QWidget> parentWindow(&parent);
    if (!workspace->Quit()) {
        ShowError(parentWindow, ApplicationUpdate::tr("Close active operations and try updating again."));
        return;
    }
    QProcess installer;
    installer.setProgram(QDir(stage.path())
                             .filePath(QFileInfo(QString::fromLatin1(Helper)).fileName()));
    installer.setArguments({QString::number(qApp->applicationPid()), stage.path(),
                            installed.path(), current});
    installer.setWorkingDirectory(QDir::homePath());
    // The launcher may wait for its output pipes to close before reaping PocketZip.
    installer.setStandardInputFile(QProcess::nullDevice());
    installer.setStandardOutputFile(QProcess::nullDevice());
    installer.setStandardErrorFile(QProcess::nullDevice());
    if (!installer.startDetached()) {
        ShowError(nullptr, ApplicationUpdate::tr("Could not start the update installer."));
        return;
    }
    stage.setAutoRemove(false);
    QCoreApplication::quit();
}

void CheckForUpdate(QWidget &parent, bool automatic) {
    if (checkInProgress)
        return;
    const QScopedValueRollback busy(checkInProgress, true);
    const QPointer<QWidget> window(&parent);
    std::optional<QProgressDialog> progress;
    if (!automatic) {
        progress.emplace(ApplicationUpdate::tr("Checking GitHub for updates…"), ApplicationUpdate::tr("Cancel"), 0, 0, &parent);
        ConfigureProgress(*progress);
    }
    QBuffer response;
    response.open(QIODevice::WriteOnly);
    const auto result = Fetch(QUrl(QString::fromLatin1(LatestRelease)), response, 1024 * 1024,
                              progress ? &*progress : nullptr);
    if (progress) {
        const bool canceled = progress->wasCanceled();
        progress.reset();
        if (canceled)
            return;
    }
    if (!window)
        return;

    const auto release = result.ok ? ParseRelease(response.data()) : std::nullopt;
    if (!release) {
        if (!automatic)
            ShowError(window, ApplicationUpdate::tr("Could not check for updates."),
                      result.ok ? ApplicationUpdate::tr("GitHub returned an invalid release.") : result.error);
        return;
    }
    const bool newer = QVersionNumber::fromString(release->version) >
                       QVersionNumber::fromString(qApp->applicationVersion());
    if (automatic && (!PocketZipUpdateSettings::ReadAutomaticUpdateChecks(FmSettingsPath()) ||
                      (newer && QApplication::activeModalWidget())))
        return;
    UpdateSettings().setValue(LastCheck, QDateTime::currentSecsSinceEpoch());
    if (newer) {
        OfferUpdate(*window, *release);
    } else if (!automatic) {
        QMessageBox::information(window, ApplicationUpdate::tr("Software Update"),
                                 ApplicationUpdate::tr("Version %1 is up to date.").arg(qApp->applicationVersion()));
    }
}

void CheckAutomatically() {
    if (checkInProgress || QApplication::activeModalWidget())
        return;
    if (!PocketZipUpdateSettings::ReadAutomaticUpdateChecks(FmSettingsPath()))
        return;
    const auto settings = UpdateSettings();
    const auto elapsed = QDateTime::currentSecsSinceEpoch() - settings.value(LastCheck).toLongLong();
    if (elapsed >= 0 && elapsed < Day)
        return;
    // Background errors are silent. Wait before retrying after a network failure.
    static qint64 lastAttempt = 0;
    const auto now = QDateTime::currentSecsSinceEpoch();
    if (now >= lastAttempt && now - lastAttempt < 60 * 60)
        return;
    auto *window = dynamic_cast<MainWindow *>(QApplication::activeWindow());
    if (window && window->isVisible()) {
        lastAttempt = now;
        CheckForUpdate(*window, true);
    }
}
}

void QtBindApplicationUpdateAction(QMenu &menu, QWidget &window) {
    auto *check = menu.addAction(QString());
    check->setMenuRole(QAction::NoRole);
    check->setObjectName("checkForUpdatesAction");
    QtBindLocalText(check, "ApplicationUpdate",
                    QT_TRANSLATE_NOOP("ApplicationUpdate", "Check for Updates…"));
    QObject::connect(check, &QAction::triggered, &window, [&window] {
        CheckForUpdate(window, false);
    });
}

void QtScheduleAutomaticUpdateCheck() {
    QTimer::singleShot(0, qApp, CheckAutomatically);
}

void QtStartApplicationUpdateChecks() {
    auto *timer = new QTimer(qApp);
    QObject::connect(timer, &QTimer::timeout, qApp, CheckAutomatically);
    timer->start(60 * 1000);
    QTimer::singleShot(10000, qApp, CheckAutomatically);

    const auto error = qgetenv(ErrorEnvironment);
    qunsetenv(ErrorEnvironment);
    if (!error.isEmpty()) {
        QTimer::singleShot(0, qApp, [error] {
            const auto detail = error == "restore"
                ? ApplicationUpdate::tr("The previous installation is in the update backup folder.")
                : ApplicationUpdate::tr("The installation may be in use or the folder may be protected.");
            ShowError(QApplication::activeWindow(), ApplicationUpdate::tr("Could not install the update."), detail);
        });
    }
}
