#include "fileops/volumes/qtvolumemounts.h"
#include <QSet>
#include <QStorageInfo>

QList<QtVolumeMount> QtSystemVolumeMounts() {
    QList<QtVolumeMount> result;
    QSet<QString> paths;
    QList<QStorageInfo> volumes = QStorageInfo::mountedVolumes();
    volumes.prepend(QStorageInfo::root());
    for (const QStorageInfo &volume : volumes) {
        if (!volume.isValid() || !volume.isReady())
            continue;
        const QString path = volume.rootPath();
        if (path.isEmpty() || paths.contains(path))
            continue;
        paths.insert(path);
        QtVolumeMount mount;
        mount.path = path;
        const QString name = volume.displayName();
        mount.name = name.isEmpty() ? path : name;
        mount.fileSystem = QString::fromUtf8(volume.fileSystemType());
        const QString type = mount.fileSystem.toLower();
        mount.network = type == "smbfs" || type == "cifs" || type == "nfs" || type == "nfs4" ||
                        type == "afpfs" || type == "sshfs" || type == "davfs" ||
                        type == "fuse.sshfs" || type == "fuse.smb";
        mount.totalBytes = volume.bytesTotal();
        mount.availableBytes = volume.bytesAvailable();
        result.append(mount);
    }
    if (!paths.contains(QStringLiteral("/")))
        result.prepend({QStringLiteral("/"), QStringLiteral("/"), {}});
    return result;
}
