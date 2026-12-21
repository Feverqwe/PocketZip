#include "archive/codecs/archivecodelocation.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>

QString FindArchiveModule(const QString &location) {
#ifdef Q_OS_WIN
    const QString name = QStringLiteral("pocketzip-codecs.dll");
#else
    const QString name = QStringLiteral("pocketzip-codecs.so");
#endif
    if (!location.isEmpty()) {
        const QFileInfo selected(location);
        if (selected.isDir())
            return QDir(selected.absoluteFilePath()).filePath(name);
        if (selected.fileName() == name)
            return selected.absoluteFilePath();
        return selected.dir().absoluteFilePath(name);
    }
    const auto configured = qEnvironmentVariable("POCKETZIP_CODEC_MODULE_PATH");
    if (!configured.isEmpty())
        return configured;
    const QDir app(QCoreApplication::applicationDirPath());
    QStringList candidates{app.filePath(name), app.filePath("../Resources/runtime/" + name),
                           app.filePath("../lib/pocketzip/" + name)};
#ifdef POCKETZIP_BUILD_CODEC_RUNTIME
    candidates.append(QDir(QString::fromUtf8(POCKETZIP_BUILD_CODEC_RUNTIME)).filePath(name));
#endif
    for (const auto &candidate : candidates)
        if (QFileInfo(candidate).isFile())
            return QDir::cleanPath(candidate);
    return candidates.first();
}
