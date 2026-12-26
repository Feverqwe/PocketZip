#include "localization/qttranslationcatalog.h"
#include "7zip/UI/GUI/CompressDialogRes.h"
#include "archive/backend/archivebackend.h"
#include "archive/operations/Update.h"
#include "dialogs/compress/CompressDialog.h"
#include "gui/UpdateGUI.h"
#include "localization/LangUtils.h"
#include "localization/qtlanguageservices.h"

namespace {
bool ValidateCompressionFeatures(const CompressionOptions &options, QString *error) {
    if (QString::fromWCharArray(options.Options.Ptr(), options.Options.Len())
            .contains(QChar::Null)) {
        *error =
            QCoreApplication::translate("archivebackend_compression",
                                        "Invalid compression parameters for the selected format.");
        return false;
    }
    const auto *actionSet = NCompressDialog::FindUpdateActionSet(options.UpdateMode);
    if (options.DeleteAfterCompressing &&
        (!actionSet || CheckDeleteAfterCompressingActionSet(*actionSet) != S_OK)) {
        *error = QCoreApplication::translate(
            "archivebackend_compression",
            "Delete after compression is available only in Add and replace mode.");
        return false;
    }
#ifndef Q_OS_WIN
    if (options.NtSecurity.Val || options.AltStreams.Val) {
        *error =
            QCoreApplication::translate("archivebackend_compression",
                                        "NTFS security and streams are available only on Windows.");
        return false;
    }
    if (options.PreserveATime.Def && options.PreserveATime.Val) {
        *error = QCoreApplication::translate(
            "archivebackend_compression",
            "The engine supports preserving access time only on Windows.");
        return false;
    }
#endif
    return true;
}

std::expected<int, QString> ValidateCompressionEncoding(const QString &suffix,
                                                        const CompressionOptions &options) {
    const auto &formatInfo = NCompressDialog::GetFormatInfo(suffix);
    const QStringList methods = NCompressDialog::GetMethodNames(suffix);
    const QString requestedMethod = QString::fromWCharArray(options.Method.Ptr());
    if (options.Level > 9 || !(formatInfo.LevelsMask & (UInt32(1) << options.Level)) ||
        (!requestedMethod.isEmpty() && !methods.contains(requestedMethod))) {
        return std::unexpected(
            QCoreApplication::translate("archivebackend_compression",
                                        "Invalid compression parameters for the selected format."));
    }
    const QString method = requestedMethod.isEmpty() ? (suffix == "7z" ? QStringLiteral("LZMA2")
                                                        : methods.isEmpty() ? QString()
                                                                            : methods.front())
                                                     : requestedMethod;
    const int selectedMethodID = NCompressDialog::GetMethodID(method, suffix);
    const int methodID = options.Level == 0 && suffix != "tar" ? -1 : selectedMethodID;
    const auto dictionary = NCompressDialog::SetDictionary2(methodID, UInt32(options.Level));
    const UInt64 dict = options.Dict64 != UInt64(-1)        ? options.Dict64
                        : dictionary.AutoDict == UInt32(-1) ? UInt64(-1)
                                                            : UInt64(dictionary.AutoDict);
    const auto system = NCompressDialog::GetSystemInfo();
    UInt32 blockSizeLog = UInt32(-1);
    if (options.SolidIsSpecified) {
        if (options.SolidBlockSize == UInt64(-1))
            blockSizeLog = 64;
        else if (options.SolidBlockSize == 0)
            blockSizeLog = 0;
        else
            for (UInt32 i = 20; i <= 36; i++)
                if (options.SolidBlockSize == (UInt64(1) << i)) {
                    blockSizeLog = i;
                    break;
                }
    }
    const auto threadOptions = NCompressDialog::SetNumThreads2(
        suffix, methodID, UInt32(options.Level), dict, blockSizeLog, system, options.MemUsage);
    if (options.NumThreads != UInt32(-1) && !threadOptions.Values.contains(options.NumThreads)) {
        return std::unexpected(QCoreApplication::translate(
            "archivebackend_compression",
            "The thread count is invalid for the selected compression method."));
    }
    const bool validSolid =
        !options.SolidIsSpecified ||
        NCompressDialog::SetSolidBlockSize2(suffix, options.Level, selectedMethodID, UInt64(-1))
            .Values.contains(blockSizeLog);
    const bool validDictionary = options.Dict64 == UInt64(-1) ||
                                 (options.Level != 0 && dictionary.Values.contains(options.Dict64));
    const bool validOrder = options.Order == UInt32(-1) ||
                            (options.Level != 0 &&
                             NCompressDialog::SetOrder2(methodID, options.Level)
                                 .Values.contains(options.Order));
    if (!validDictionary || !validOrder || !validSolid) {
        return std::unexpected(QCoreApplication::translate(
            "archivebackend_compression", "The dictionary, word or solid block size is invalid "
                                          "for the selected compression method."));
    }
    UInt64 decompressMemory;
    const UInt64 memUsage = NCompressDialog::GetMemoryUsage_Threads_Dict_DecompMem(
        suffix, methodID, UInt32(options.Level),
        options.NumThreads != UInt32(-1) ? options.NumThreads : threadOptions.AutoNumThreads, dict,
        blockSizeLog, decompressMemory);
    UString memoryError;
    if (!CCompressDialog::OnOK(memUsage, system, options.MemUsage, memoryError)) {
        return std::unexpected(QString::fromWCharArray(memoryError.Ptr()));
    }
    return methodID;
}

bool ValidateCompressionEncryption(const QString &suffix, const QString &password,
                                   bool encryptHeaders, const CompressionOptions &options,
                                   QString *error) {
    if ((!options.EncryptionMethod.isEmpty() &&
         options.EncryptionMethod.compare("AES256", Qt::CaseInsensitive) != 0) ||
        (suffix == "7z" && !options.EncryptionMethod.isEmpty()) ||
        (suffix == "zip" && encryptHeaders)) {
        *error = QCoreApplication::translate("archivebackend_compression",
                                             "Invalid encryption method for the selected format.");
        return false;
    }
    const auto passwordError =
        CCompressDialog::CheckPassword(password, password, true, suffix, options.EncryptionMethod);
    if (passwordError != CCompressDialog::kPasswordOK) {
        *error = QString::fromWCharArray(
            QtTranslatedUString(
                "PocketZipDiagnostics",
                passwordError == CCompressDialog::kPasswordTooLong
                    ? QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Password is too long")
                    : QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                        "Use only English letters, numbers and special characters "
                                        "(!, #, $, ...) for password"))
                .Ptr());
        return false;
    }
    return true;
}
} // namespace

bool ArchiveBackend::compressionProperties(const QString &suffix, const QString &password,
                                           bool encryptHeaders, const CompressionOptions &options,
                                           CObjectVector<CProperty> *properties, QString *error) {
    if (!ValidateCompressionFeatures(options, error))
        return false;
    const auto method = ValidateCompressionEncoding(suffix, options);
    if (!method) {
        *error = method.error();
        return false;
    }
    if (!ValidateCompressionEncryption(suffix, password, encryptHeaders, options, error))
        return false;
    // The request already carries the original GUI property DTO. Source
    // SetOutProperties/parser owns method selection, overrides and time props.
    NCompressDialog::CInfo info = options;
    if (options.Level == 0 && suffix != "tar")
        info.Method.Empty();
    info.OrderMode = NCompressDialog::GetOrderMode(*method);
    info.EncryptHeadersIsAllowed = !password.isEmpty() && suffix == "7z";
    info.EncryptHeaders = encryptHeaders;
    if (password.isEmpty())
        info.EncryptionMethod.clear();
    *properties = NCompressDialog::GetCompressionProperties(info, suffix == "7z");
    return true;
}
