#include "ui/diagnostics/qtdiagnostictext.h"
#include "Common/StringConvert.h"
#include "localization/qttranslationcatalog.h"
#include <QRegularExpression>
#include <QStringList>

UString QtDiagnosticText(const char *source) {
    const QByteArray key = QString::fromWCharArray(GetUnicodeString(source)).toUtf8();
    const std::wstring text =
        QtTranslatedApplicationText("PocketZipDiagnostics", key.constData()).toStdWString();
    return UString(text.c_str());
}

UString QtDiagnosticText(const char *source, unsigned code) {
    const std::wstring text =
        QtTranslatedApplicationText("PocketZipDiagnostics", source).arg(code).toStdWString();
    return UString(text.c_str());
}

UString QtDiagnosticLines(const AString &source) {
    UString result;
    const auto lines = QString::fromLatin1(source.Ptr()).split('\n');
    for (qsizetype i = 0; i < lines.size(); ++i) {
        if (i)
            result.Add_LF();
        result += QtDiagnosticText(lines[i].toLatin1().constData());
    }
    return result;
}

UString QtArchiveDiagnosticText(const UString &source) {
    const QString text = QString::fromWCharArray(source);
    if (text.contains('\n')) {
        UString result;
        const auto lines = text.split('\n');
        for (qsizetype i = 0; i < lines.size(); ++i) {
            if (i)
                result.Add_LF();
            result += QtArchiveDiagnosticText(UString(lines[i].toStdWString().c_str()));
        }
        return result;
    }
    static const QString extFeaturesPrefix = QStringLiteral("Unverified ext read-only features: ");
    if (text.startsWith(extFeaturesPrefix) && text.endsWith('.')) {
        const QString message = QtTranslatedApplicationText(
            "PocketZipDiagnostics",
            QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Unverified ext read-only features: %1."));
        return UString(
            message
                .arg(text.mid(extFeaturesPrefix.size(), text.size() - extFeaturesPrefix.size() - 1))
                .toStdWString()
                .c_str());
    }
    static const QRegularExpression dictionaryMismatch(QStringLiteral(
        "\\AZstandard frame requires dictionary ID ([0-9]+); selected dictionary ID is ([0-9]+)\\z"));
    const auto dictionary = dictionaryMismatch.match(text);
    if (dictionary.hasMatch()) {
        const auto message = QtTranslatedApplicationText(
            "ZstdDictionary",
            QT_TRANSLATE_NOOP("ZstdDictionary",
                              "Zstandard requires dictionary ID %1. Selected dictionary ID is %2."));
        return UString(message.arg(dictionary.captured(1), dictionary.captured(2))
                           .toStdWString().c_str());
    }
    static const QString missingPrefix = QStringLiteral("Missing volume : ");
    if (text.startsWith(missingPrefix)) {
        const QString message = QtTranslatedApplicationText(
            "PocketZipDiagnostics", QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Missing volume: %1"));
        return UString(message.arg(text.mid(missingPrefix.size())).toStdWString().c_str());
    }
    const char *const overflowWarnings[] = {
        QT_TRANSLATE_NOOP("PocketZipDiagnostics", "32-bit overflow in headers"),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics", "16-bit overflow for number of files in headers")};
    const char *const warnings[] = {
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "Some parts of the sparsebundle are damaged or unreadable. Readable "
            "files can still be copied; files using damaged ranges may be incomplete."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Missing bands are treated as sparse holes. Deleted bands cannot be "
                          "distinguished from unused space."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Decryption does not verify data integrity."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some FAT files share clusters with directories. File contents may "
                          "include directory entries or unrelated data. Copying remains available "
                          "but reports an error."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The FAT file shares clusters with a directory. Its contents are "
                          "unverified."),
        overflowWarnings[0],
        overflowWarnings[1],
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Volume was not properly unmounted. Some data may be corrupt."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Medium has reported failures. Some data may be lost."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "The HFS wrapper lacks protection flags. Embedded volume data may be inconsistent."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The free-space count exceeds the volume size. Free space is unknown."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The volume state is unavailable. Files may be inconsistent."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The NTFS volume is marked dirty. Some data may be corrupt."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some NTFS reparse metadata is unavailable. Unclassified entries expose "
                          "underlying DATA streams where readable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some NTFS extended attributes are unavailable. WSL ownership and file "
                          "types may be unknown. Readable DATA streams remain accessible."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some NTFS DATA mappings are incomplete or unverified. Files or streams "
                          "may be outdated, incomplete or unreadable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics", "NTFS DATA mapping is incomplete or unverified."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some NTFS file metadata is unavailable or unverified. Names, times and "
                          "permissions may be missing or outdated."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "NTFS file metadata is unavailable or unverified."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The ext filesystem requires journal recovery. The journal will not be "
                          "replayed; files may be missing, outdated or unreadable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The ext filesystem requires orphan cleanup. Orphaned files will not be "
                          "repaired; files may be missing or incomplete."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The ext filesystem was not cleanly unmounted or reports errors. Files "
                          "may be inconsistent."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "Some NTFS MFT records are unavailable or unverified. Files or metadata may "
            "be missing, incomplete or unreadable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The NTFS MFT record is unavailable or unverified."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "NTFS is being read using a backup MFT record. The primary bootstrap "
                          "record is unavailable or incomplete."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The declared NTFS MFT mirror is outside the volume. The primary table "
                          "remains readable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The NTFS boot sectors do not provide usable volume geometry."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The NTFS MFT bootstrap or mapping could not be read or validated."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "No readable NTFS MFT records were found in the selected mode."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "Some NTFS security descriptors are unavailable or unverified. Permissions "
            "may be missing. Readable file data remains accessible."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The NTFS security descriptor is unavailable or unverified."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The NTFS source is shorter than the declared volume. Some files may be "
                          "incomplete or unreadable."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "NTFS is being read using a backup boot sector. The primary sector is invalid."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "The backup NTFS boot sector is unavailable or differs from the primary sector."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "Deleted NTFS records are shown for recovery. Names, metadata and file data "
            "may be missing, outdated or reused."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "NTFS reparse metadata is unavailable. The main file stream cannot be decoded."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The FAT volume was not properly unmounted. Some data may be corrupt."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The FAT source is shorter than the declared volume. Some files may be "
                          "incomplete or unreadable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some FAT table entries could not be read. Free space is unknown; some "
                          "files or directories may be incomplete or unreadable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some FAT directories could not be read completely. Files or names may "
                          "be missing. Readable files remain accessible."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some FAT file chains are incomplete. Only readable prefixes of affected "
                          "files are available; copying them reports an error."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "The FAT file chain is incomplete. Only the readable prefix is available."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics", "The FAT directory could not be read completely."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "The FAT root directory could not be read. No readable entries were found."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The exFAT directory could not be read completely."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The exFAT source is shorter than the declared volume. Some files may be "
                          "incomplete or unreadable."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "The exFAT boot region could not be verified. Files or metadata may be unreliable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics", "The exFAT allocation bitmap is unavailable. Free "
                                                 "space and cluster allocation are unverified."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics", "The exFAT root directory is marked unallocated. "
                                                 "Allocation metadata may be inconsistent."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The exFAT volume label could not be read and has been omitted."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "The exFAT root directory could not be read. No readable entries were found."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some exFAT directories could not be read completely. Files or names may "
                          "be missing. Readable files remain accessible."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics", "The ext directory could not be read completely."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The ext source is shorter than the declared volume. Some files may be "
                          "incomplete or unreadable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some ext group descriptors or allocation metadata are unavailable or "
                          "unverified. Files "
                          "may be missing, outdated or reused; free space is unknown."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The ext journal metadata could not be read. Files may be outdated or "
                          "inconsistent; no journal replay was performed."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The ext root directory is incomplete or unavailable. Some original "
                          "names and paths are missing."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "The ext root directory could not be read. No readable entries were found."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some ext file data is outside the reader's logical address range."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "Some ext file data is outside the reader's logical address range. Only "
            "addressable data is available; copying affected files reports an error."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some ext inodes could not be read. Files or metadata may be missing; "
                          "readable files remain accessible."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some extended attributes of this ext item could not be read."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The ext symbolic-link target could not be read when opening."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "Some ext symbolic-link targets could not be read. Copying affected links "
            "may fail; readable files remain accessible."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some ext extended attributes could not be read. Unreadable attributes "
                          "have been omitted; readable files remain accessible."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some ext directories could not be read completely. The file list may be "
                          "incomplete or outdated."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some SquashFS extended attributes are unavailable. Readable file data "
                          "and attributes remain accessible."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some SquashFS extended attributes are unavailable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some SquashFS ownership metadata is unavailable. User or group IDs may "
                          "be unknown. Readable file data remains accessible."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics", "SquashFS user or group IDs are unavailable."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some SquashFS file fragments are unavailable. Only readable prefixes of "
                          "affected files are available; copying them reports an error."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "The SquashFS file fragment is unavailable. Only the readable prefix is available."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some SquashFS directories could not be read completely. Files or names "
                          "may be missing. Readable files remain accessible."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The SquashFS directory could not be read completely."),
        QT_TRANSLATE_NOOP(
            "PocketZipDiagnostics",
            "The SquashFS inode is unavailable. File data and metadata could not be read."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some SquashFS directory references are unavailable. Files recovered by "
                          "inode number may be misidentified or outdated."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "The SquashFS inode-number mapping is unverified."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some SquashFS inode records are unavailable. Files or metadata may be "
                          "missing. Inode identities are unverified."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some SquashFS metadata indexes are unavailable. File data, ownership or "
                          "extended attributes may be incomplete."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some SquashFS file block lists are unavailable. Only readable portions "
                          "of affected files can be copied; incomplete copies report an error."),
        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                          "Some SquashFS file block-list metadata is unavailable.")};
    for (const char *warning : warnings)
        if (text == QString::fromLatin1(warning))
            return QtDiagnosticText(warning);
    if (text ==
        QString::fromLatin1(overflowWarnings[0]) + ' ' + QString::fromLatin1(overflowWarnings[1])) {
        UString result = QtDiagnosticText(overflowWarnings[0]);
        result.Add_Space();
        result += QtDiagnosticText(overflowWarnings[1]);
        return result;
    }
    return source;
}
