// Adapted from 7-Zip CPP/7zip/UI/FileManager/ExtractCallback.cpp (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Native result/flag report composition with existing Qt diagnostic translation.
#include "archive/diagnostics/archiveerrormessages.h"
#include "7zip/PropID.h"
#include "7zip/UI/FileManager/resourceGui.h"
#include "7zip/UI/GUI/ExtractRes.h"
#include "Common/IntToString.h"
#include "archive/opening/OpenArchive.h"
#include "filemanager/FormatUtils.h"
#include "filemanager/PropertyName.h"
#include "localization/qttranslationcatalog.h"
#include <QTranslator>
#include "ui/diagnostics/qtdiagnostictext.h"
#include "ui/progress/ProgressDialog2.h"

void SetExtractErrorMessage(Int32 opRes, Int32 encrypted, const wchar_t *fileName, UString &s) {
    s.Empty();

    if (opRes == NArchive::NExtract::NOperationResult::kOK)
        return;

    const char *reason = nullptr;
    const char *fileDiagnostic = nullptr;
    switch (opRes) {
    case NArchive::NExtract::NOperationResult::kUnsupportedMethod:
        fileDiagnostic =
            QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Unsupported compression method for '%1'.");
        reason = QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Unsupported compression method");
        break;
    case NArchive::NExtract::NOperationResult::kDataError:
        fileDiagnostic =
            encrypted
                ? QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                    "Data error in encrypted file '%1'. Wrong password?")
                : QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Data error in '%1'. File is broken");
        reason = QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Data error");
        break;
    case NArchive::NExtract::NOperationResult::kCRCError:
        fileDiagnostic =
            encrypted
                ? QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                    "CRC failed in encrypted file '%1'. Wrong password?")
                : QT_TRANSLATE_NOOP("PocketZipDiagnostics", "CRC failed in '%1'. File is broken.");
        reason = QT_TRANSLATE_NOOP("PocketZipDiagnostics", "CRC failed");
        break;
    case NArchive::NExtract::NOperationResult::kUnavailable:
        reason = QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Unavailable data");
        break;
    case NArchive::NExtract::NOperationResult::kUnexpectedEnd:
        reason = QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Unexpected end of data");
        break;
    case NArchive::NExtract::NOperationResult::kDataAfterEnd:
        reason = QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                   "There are some data after the end of the payload data");
        break;
    case NArchive::NExtract::NOperationResult::kIsNotArc:
        reason = QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Is not archive");
        break;
    case NArchive::NExtract::NOperationResult::kHeadersError:
        reason = QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Headers Error");
        break;
    case NArchive::NExtract::NOperationResult::kWrongPassword:
        reason = QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Wrong password");
        break;
    }

    auto *translator = QtApplicationTranslator();
    if (fileDiagnostic &&
        (!reason || translator->translate("PocketZipDiagnostics", reason).isEmpty())) {
        const auto translated = translator->translate("PocketZipDiagnostics", fileDiagnostic);
        if (!translated.isEmpty()) {
            s = UString(translated.arg(QString::fromWCharArray(fileName)).toStdWString().c_str());
            return;
        }
    }

    if (reason)
        s = QtDiagnosticText(reason);
    else
        s = QtDiagnosticText(QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Error #%1"), (UInt32)opRes);
    if (encrypted && opRes != NArchive::NExtract::NOperationResult::kWrongPassword) {
        s += " : ";
        s += QtDiagnosticText(QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Wrong password?"));
    }
    s += " : ";
    s += fileName;
}

static const char *const errorFlagCaptions[] = {
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Is not archive"),
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Headers Error"),
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Headers Error"),
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Unavailable start of archive"),
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Unconfirmed start of archive"),
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Unexpected end of data"),
    QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                      "There are some data after the end of the payload data"),
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Unsupported compression method"),
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Unsupported feature"),
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Data error"),
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "CRC failed")};

static void AddNewLineString(UString &s, const UString &m) {
    s += m;
    s.Add_LF();
}

UString GetOpenArcErrorMessage(UInt32 errorFlags) {
    UString s;

    for (unsigned i = 0; i < Z7_ARRAY_SIZE(errorFlagCaptions); i++) {
        const UInt32 f = (UInt32)1 << i;
        if ((errorFlags & f) == 0)
            continue;
        UString m = QtDiagnosticText(errorFlagCaptions[i]);
        if (m.IsEmpty())
            continue;
        if (f == kpv_ErrorFlags_EncryptedHeadersError) {
            m += " : ";
            m += QtDiagnosticText(QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Wrong password?"));
        }
        if (!s.IsEmpty())
            s.Add_LF();
        s += m;
        errorFlags &= ~f;
    }

    if (errorFlags != 0) {
        char sz[16];
        sz[0] = '0';
        sz[1] = 'x';
        ConvertUInt32ToHex(errorFlags, sz + 2);
        if (!s.IsEmpty())
            s.Add_LF();
        s += sz;
    }

    return s;
}

static void ErrorInfo_Print(UString &s, const CArcErrorInfo &er) {
    const UInt32 errorFlags = er.GetErrorFlags();
    const UInt32 warningFlags = er.GetWarningFlags();

    if (errorFlags != 0)
        AddNewLineString(s, GetOpenArcErrorMessage(errorFlags));

    if (!er.ErrorMessage.IsEmpty())
        AddNewLineString(s, QtArchiveDiagnosticText(er.ErrorMessage));

    if (warningFlags != 0) {
        s += GetNameOfProperty(kpidWarningFlags, L"Warnings");
        s.Add_Colon();
        s.Add_LF();
        AddNewLineString(s, GetOpenArcErrorMessage(warningFlags));
    }

    if (!er.WarningMessage.IsEmpty()) {
        s += GetNameOfProperty(kpidWarning, L"Warning");
        s += ": ";
        s += QtArchiveDiagnosticText(er.WarningMessage);
        s.Add_LF();
    }
}

static UString GetBracedType(const wchar_t *type) {
    UString s('[');
    s += type;
    s.Add_Char(']');
    return s;
}

void OpenResult_GUI(UString &s, const CCodecs *codecs, const CArchiveLink &arcLink,
                    const wchar_t *name, HRESULT result) {
    FOR_VECTOR(level, arcLink.Arcs) {
        const CArc &arc = arcLink.Arcs[level];
        const CArcErrorInfo &er = arc.ErrorInfo;

        if (!er.IsThereErrorOrWarning() && er.ErrorFormatIndex < 0)
            continue;

        if (s.IsEmpty()) {
            s += name;
            s.Add_LF();
        }

        if (level != 0) {
            AddNewLineString(s, arc.Path);
        }

        ErrorInfo_Print(s, er);

        if (er.ErrorFormatIndex >= 0) {
            AddNewLineString(s, GetNameOfProperty(kpidWarning, L"Warning"));
            if (arc.FormatIndex == er.ErrorFormatIndex) {
                AddNewLineString(
                    s, QtDiagnosticText(QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                                          "The archive is open with offset")));
            } else {
                AddNewLineString(s,
                                 QtTranslatedUString(
                                     "PocketZipDiagnostics",
                                     QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                                       "Cannot open the file as %1 archive"),
                                     GetBracedType(codecs->GetFormatNamePtr(er.ErrorFormatIndex))));
                AddNewLineString(s, QtTranslatedUString(
                                        "PocketZipDiagnostics",
                                        QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                                          "The file is open as %1 archive"),
                                        GetBracedType(codecs->GetFormatNamePtr(arc.FormatIndex))));
            }
        }
    }

    if (arcLink.NonOpen_ErrorInfo.ErrorFormatIndex >= 0 || result != S_OK) {
        s += name;
        s.Add_LF();
        if (!arcLink.Arcs.IsEmpty())
            AddNewLineString(s, arcLink.NonOpen_ArcPath);

        if (arcLink.NonOpen_ErrorInfo.ErrorFormatIndex >= 0 || result == S_FALSE) {
            const char *source =
                QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Cannot open file '%1' as archive");
            UString param;
            if (arcLink.PasswordWasAsked)
                source = QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                           "Cannot open encrypted archive '%1'. Wrong password?");
            else if (arcLink.NonOpen_ErrorInfo.ErrorFormatIndex >= 0) {
                source =
                    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Cannot open the file as %1 archive");
                param = GetBracedType(
                    codecs->GetFormatNamePtr(arcLink.NonOpen_ErrorInfo.ErrorFormatIndex));
            }
            UString s2 = QtTranslatedUString("PocketZipDiagnostics", source, param);
            s2.Replace(L" ''", L"");
            s2.Replace(L"''", L"");
            s += s2;
        } else
            s += HResultToMessage(result);

        s.Add_LF();
        ErrorInfo_Print(s, arcLink.NonOpen_ErrorInfo);
    }

    if (!s.IsEmpty() && s.Back() == '\n')
        s.DeleteBack();
}
