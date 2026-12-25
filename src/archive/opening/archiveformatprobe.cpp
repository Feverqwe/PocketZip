#include "archive/opening/archiveformatprobe.h"

#include "formats/ext/ExtHeader.h"
#include "formats/fat/FatHeader.h"
#include <QByteArrayView>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace {
struct FormatFamily {
    QByteArrayView names;
    QByteArrayView modules;
};

// Prefer handlers registered for this name. The actual opening still uses
// the native probe order and may reject the selection.
constexpr FormatFamily families[] = {
    {"7z 001 zip z01 zipx jar war ear xpi odt ods odp docx xlsx pptx tar ova lzma lzma86 "
     "tgz tpz tbz tbz2 txz tzst",
     ""},
    {"rar rar5 r00", "rar"},
    {"cab arj ar a deb udeb lib lzh lha wim swm esd ppkg msi msp msm doc xls ppt aaf "
     "qcow qcow2 qcow2c vdi vhd vhdx avhdx vmdk apm apfs b64 ihex elf te obj exe dll sys "
     "scap cap capsule uefif chm chi chq chw hxs hxi hxr hxq hxw lit lpimg ppmd rpm swf simg "
     "xar pkg xip z taz flv macho mslz mub nsis",
     "extra"},
    {"gzip gz apk bzip2 bz2 xz zstd zstd2 zst cpio initramfs initrd "
     "lz4legacy lzop lzo",
     "linux-frames"},
    {"lz4", "lz4-frame linux-frames"},
    {"lz lzip", "lzip"},
    {"br brotli", "brotli"},
    {"iso udf", "iso udf"},
    {"dmg", "extra encrypted-dmg"},
    {"encrypteddmg sparseimage sparsebundle plist", "encrypted-dmg"},
    {"mbr gpt", "extra mbr"},
    {"btrfs", "btrfs"},
    {"erofs", "erofs"},
    {"exfat", "exfat"},
    {"ext ext2 ext3 ext4", "ext"},
    {"f2fs", "f2fs"},
    {"fat", "fat"},
    {"hfs hfsx", "hfs"},
    {"ntfs", "ntfs"},
    {"squashfs", "squashfs"},
    {"xfs", "xfs"},
};

const FormatFamily *FindBundledFamily(const QByteArray &name) {
    const QLatin1StringView extension(name);
    for (const auto &family : families)
        for (const auto candidate : QLatin1StringView(family.names).tokenize(QLatin1Char(' ')))
            if (candidate == extension)
                return &family;
    return nullptr;
}

std::optional<QStringList> FormatCandidates(const QString &path, QStringView suffix,
                                            QStringView requestedType, bool streamInput) {
    const QByteArray name = (requestedType.isEmpty() ? suffix : requestedType).toLatin1().toLower();
    if (const auto *family = FindBundledFamily(name))
        return QString(QLatin1StringView(family->modules)).split(QLatin1Char(' '), Qt::SkipEmptyParts);
    if (!streamInput && requestedType.isEmpty() && (name.isEmpty() || name == "img")) {
        QFile input(path);
        if (!input.open(QIODevice::ReadOnly))
            return std::nullopt;
        const QByteArray bytes = input.read(NArchive::NExt::kHeaderSize);
        const auto *data = reinterpret_cast<const Byte *>(bytes.constData());
        const auto size = static_cast<size_t>(bytes.size());
        const bool ext = NArchive::NExt::IsArc_Ext(data, size) == k_IsArc_Res_YES;
        const bool fat = NArchive::NFat::IsArc_Fat(data, size) == k_IsArc_Res_YES;
        if (ext != fat)
            return QStringList{ext ? QStringLiteral("ext") : QStringLiteral("fat")};
    }
    return std::nullopt;
}
} // namespace

bool HasBundledArchiveExtension(QStringView suffix) {
    return FindBundledFamily(suffix.toLatin1().toLower()) != nullptr;
}

std::optional<QStringList> SelectBundledArchiveModules(const QString &engineModule,
                                                       const QString &path,
                                                       QStringView requestedType,
                                                       bool streamInput) {
    if (qEnvironmentVariableIsSet("POCKETZIP_CODEC_MODULE_PATH"))
        return std::nullopt;
    const QFileInfo archive(path);
    const QString suffix = archive.suffix();
    const bool sparseBundle =
        suffix.compare(QLatin1String("sparsebundle"), Qt::CaseInsensitive) == 0 && archive.isDir();
    if (!streamInput && !archive.isFile() && !sparseBundle)
        return std::nullopt;
    const auto candidates = FormatCandidates(path, suffix, requestedType, streamInput);
    if (!candidates)
        return std::nullopt;

    const QDir application(QCoreApplication::applicationDirPath());
#ifdef Q_OS_MACOS
    const QDir deployment(application.filePath("../Resources/runtime"));
#else
    const QDir &deployment = application;
#endif
#ifdef Q_OS_WIN
    constexpr QStringView moduleSuffix = u".dll";
#else
    constexpr QStringView moduleSuffix = u".so";
#endif
    const QFileInfo module(engineModule);
    if (!module.isFile() || module.isSymLink() ||
        module.absolutePath() != deployment.absolutePath())
        return std::nullopt;

    constexpr auto entries = QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot;
    if (!QDir(deployment.filePath("Codecs")).entryList(entries).isEmpty())
        return std::nullopt;
    const QDir formats(deployment.filePath("Formats"));
    for (const QFileInfo &format : formats.entryInfoList(entries))
        if (!format.isFile() || format.isSymLink() || !format.fileName().endsWith(moduleSuffix) ||
            !format.fileName().startsWith("pocketzip-format-"))
            return std::nullopt;

    QStringList selected;
    for (const QString &candidate : *candidates) {
        const QString single = QStringLiteral("pocketzip-format-") + candidate + moduleSuffix;
        if (candidate == "rar" || candidate == "extra") {
            if (formats.exists(single))
                selected.append(single);
            continue; // An unsplit development engine contains both families.
        }
        const QString pack = (candidate == "xfs" || candidate == "f2fs") ? "gpl3" : "gpl2";
        const QString packFile = QStringLiteral("pocketzip-format-") + pack + moduleSuffix;
        const QString fileName = formats.exists(packFile) ? packFile : single;
        if (!formats.exists(fileName))
            return std::nullopt;
        if (!selected.contains(fileName))
            selected.append(fileName);
    }
    return selected;
}
