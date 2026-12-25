#include "archive/codecs/archivecodecimage.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QScopeGuard>
#ifdef _WIN32
#include "Common/StringConvert.h"
#include "Windows/FileIO.h"
#endif

namespace {
QString DirectoryIdentity(const QString &source) {
#ifdef _WIN32
    class CDirectoryFile final : public NWindows::NFile::NIO::CFileBase {
      public:
        bool Open(CFSTR path) {
            // Follow directory junctions to identify their immutable snapshot target.
            return Create(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                          OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS);
        }
    };
    CDirectoryFile handle;
    BY_HANDLE_FILE_INFORMATION info{};
    const auto path = QDir::toNativeSeparators(source).toStdWString();
    if (!handle.Open(us2fs(path.c_str())) || !handle.GetFileInformation(&info))
        return {};
    return QString("%1:%2:%3")
        .arg(info.dwVolumeSerialNumber)
        .arg(info.nFileIndexHigh)
        .arg(info.nFileIndexLow);
#else
    return QFileInfo(source).canonicalFilePath();
#endif
}
} // namespace

bool ArchiveCodecImage::copyFile(const QString &source, const QString &relative) {
    const QString destination = directory_.filePath(relative);
    const QFileInfo info(source);
    if (info.isSymLink() && !info.exists()) {
        // Keep the original loader's nonfatal broken-link diagnostic.
        if (!QFile::link(info.symLinkTarget(), destination))
            return false;
    } else if (!QFile::copy(source, destination))
        return false;
    origins_.insert(QDir::cleanPath(destination), info.absoluteFilePath());
    return true;
}

bool ArchiveCodecImage::copyFolder(const QString &source, const QString &relative,
                                   QSet<QString> &ancestors) {
    const QString canonical = DirectoryIdentity(source);
    if (canonical.isEmpty() || ancestors.contains(canonical) || ancestors.size() >= 128)
        return false; // Refuse cycles rather than retain mutable external directory links.
    ancestors.insert(canonical);
    const auto leave = qScopeGuard([&] { ancestors.remove(canonical); });
    if (!QDir(directory_.path()).mkpath(relative))
        return false;
    for (const QFileInfo &entry : QDir(source).entryInfoList(
             QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System)) {
        const QString destination = relative + '/' + entry.fileName();
        if (entry.isDir()) {
            if (!copyFolder(entry.absoluteFilePath(), destination, ancestors))
                return false;
        } else if (!copyFile(entry.absoluteFilePath(), destination))
            return false;
    }
    return true;
}

std::unique_ptr<ArchiveCodecImage>
ArchiveCodecImage::Create(const QString &module, const std::optional<QStringList> &formats) {
    auto image = std::unique_ptr<ArchiveCodecImage>(new ArchiveCodecImage);
    if (!image->directory_.isValid() || !image->prepare(module, formats))
        return {};
    return image;
}

bool ArchiveCodecImage::prepare(const QString &module, const std::optional<QStringList> &formats) {
    const QFileInfo main(module);
    module_ = directory_.filePath(main.fileName());
    if (main.exists() || main.isSymLink()) {
        if (!copyFile(module, main.fileName()))
            return false;
    } else {
        origins_.insert(QDir::cleanPath(module_), main.absoluteFilePath());
    }
    const QDir source(main.absolutePath());
    if (formats) {
        if (!formats->isEmpty() && !QDir(directory_.path()).mkdir("Formats"))
            return false;
        for (const QString &format : *formats) {
            if (QFileInfo(format).fileName() != format)
                return false;
            const QString relative = "Formats/" + format;
            if (!copyFile(source.filePath(relative), relative))
                return false;
        }
        return true;
    }
    QSet<QString> ancestors;
    for (const QString &folder : {QStringLiteral("Codecs"), QStringLiteral("Formats")}) {
        const QDir plugins(source.filePath(folder));
        if (!plugins.exists())
            continue;
        // Source enumeration still skips directories; loaded plugins can read
        // their own nested assets, which must belong to the same immutable image.
        if (!copyFolder(plugins.absolutePath(), folder, ancestors))
            return false;
    }
    return true;
}

QString ArchiveCodecImage::originalPath(const QString &imagePath) const {
    return origins_.value(QDir::cleanPath(imagePath), imagePath);
}
