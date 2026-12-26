// ExtractGUI.cpp
// Adapted from 7-Zip 0766b733fe3e06dd2a7f9a3cfbf2108ac73abd17.
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.

#include "localization/qttranslationcatalog.h"
#include "7zip/UI/Common/StdAfx.h"

#include "Common/IntToString.h"
#include "Common/StringConvert.h"

#include "Windows/FileFind.h"
#include "Windows/FileName.h"
#include "Windows/Thread.h"
#include "fileops/native/FileDir.h"

#include "7zip/UI/FileManager/OverwriteDialogRes.h"
#include "7zip/UI/FileManager/resourceGui.h"
#include "filemanager/ExtractCallback.h"
#include "filemanager/FormatUtils.h"
#include "filemanager/PropertyName.h"
#include "localization/LangUtils.h"

#include "7zip/UI/Common/PropIDUtils.h"
#include "archive/callbacks/ArchiveExtractCallback.h"

#include "7zip/UI/GUI/ExtractRes.h"

#include "dialogs/extract/ExtractDialog.h"
#include "gui/ExtractGUI.h"
#include "gui/HashGUI.h"
#include <QCoreApplication>
#include <QDir>

#include "archive/callbacks/qtguimessages.h"
#include "settings/ViewSettings.h"
#include "ui/diagnostics/qtdiagnostictext.h"

using namespace NWindows;
using namespace NFile;
using namespace NDir;

static const char *const kIncorrectOutDir =
    QT_TRANSLATE_NOOP("PocketZipDiagnostics", "Incorrect output directory path");

#ifndef Z7_SFX

static void AddValuePair(UString &s, const UString &name, UInt64 value, bool addColon = true) {
    s += name;
    if (addColon)
        s.Add_Colon();
    s.Add_Space();
    s.Add_UInt64(value);
    s.Add_LF();
}

static void AddSizePair(UString &s, const UString &name, UInt64 value) {
    s += name;
    s += ": ";
    AddSizeValue(s, value);
    s.Add_LF();
}

#endif

class CThreadExtracting : public CProgressThreadVirt {
    HRESULT ProcessVirt() Z7_override;

  public:
    /*
    #ifdef Z7_EXTERNAL_CODECS
    const CExternalCodecs *externalCodecs;
    #endif
    */

    CCodecs *codecs;
    const CObjectVector<COpenType> *FormatIndices;
    const CIntVector *ExcludedFormatIndices;

    UStringVector *ArchivePaths;
    UStringVector *ArchivePathsFull;
    const NWildcard::CCensorNode *WildcardCensor;
    const CExtractOptions *Options;

#ifndef Z7_SFX
    CHashBundle *HashBundle;
    virtual void ProcessWasFinished_GuiVirt() Z7_override;
#endif

    CMyComPtr2<IFolderArchiveExtractCallback, CExtractCallbackImp> ExtractCallback;
    UString Title;

    CPropNameValPairs Pairs;
    IQtArchiveOpenService *QtOpenService;
};

#ifndef Z7_SFX
void CThreadExtracting::ProcessWasFinished_GuiVirt() {
    if (HashBundle && !Pairs.IsEmpty())
        ShowHashResults(Pairs, this);
}
#endif

HRESULT CThreadExtracting::ProcessVirt() {
    CDecompressStat Stat;

#ifndef Z7_SFX
/*
if (HashBundle)
  HashBundle->Init();
*/
#endif

    HRESULT res = Extract(
        /*
        #ifdef Z7_EXTERNAL_CODECS
        externalCodecs,
        #endif
        */
        codecs, *FormatIndices, *ExcludedFormatIndices, *ArchivePaths, *ArchivePathsFull,
        *WildcardCensor, *Options, ExtractCallback.ClsPtr(), ExtractCallback.ClsPtr(),
        ExtractCallback,
#ifndef Z7_SFX
        HashBundle,
#endif
        FinalMessage.ErrorMessage.Message, Stat, QtOpenService);

    FinalMessage.HadErrors = ExtractCallback->ThereAreMessageErrors;
#ifndef Z7_SFX
    FinalMessage.Partial =
        ExtractCallback->SomeItemsSkipped ||
        (ExtractCallback->ExtractReport.Status && !ExtractCallback->ExtractReport.Status->Complete);
    if (res == S_OK && ExtractCallback->IsOK()) {
        const auto archiveCountLabel =
            ToUString(QCoreApplication::translate("ExtractionReport", "Archives:"));
        if (HashBundle) {
            AddValuePair(Pairs, archiveCountLabel, Stat.NumArchives);
            AddSizeValuePair(Pairs, GetNameOfProperty(kpidPackSize), Stat.PackSize);
            AddHashBundleRes(Pairs, *HashBundle);
        } else if (Options->TestMode) {
            UString s;

            AddValuePair(s, archiveCountLabel, Stat.NumArchives, false);
            AddSizePair(s, GetNameOfProperty(kpidPackSize), Stat.PackSize);

            if (Stat.NumFolders != 0)
                AddValuePair(s, GetNameOfProperty(kpidNumSubDirs), Stat.NumFolders);
            AddValuePair(s, GetNameOfProperty(kpidNumSubFiles), Stat.NumFiles);
            AddSizePair(s, GetNameOfProperty(kpidSize), Stat.UnpackSize);
            if (Stat.NumAltStreams != 0) {
                s.Add_LF();
                AddValuePair(s, GetNameOfProperty(kpidNumAltStreams), Stat.NumAltStreams);
                AddSizePair(s, GetNameOfProperty(kpidAltStreamsSize), Stat.AltStreams_UnpackSize);
            }
            s.Add_LF();
            s += QtTranslatedUString(
                "PocketZipDiagnostics",
                QT_TRANSLATE_NOOP("PocketZipDiagnostics", "There are no errors"));
            FinalMessage.OkMessage.Title = Title;
            FinalMessage.OkMessage.Message = s;
        }
    }
#endif

    return res;
}

HRESULT ExtractGUI(
    // DECL_EXTERNAL_CODECS_LOC_VARS
    CCodecs *codecs, const CObjectVector<COpenType> &formatIndices,
    const CIntVector &excludedFormatIndices, UStringVector &archivePaths,
    UStringVector &archivePathsFull, const NWildcard::CCensorNode &wildcardCensor,
    CExtractOptions &options,
#ifndef Z7_SFX
    CHashBundle *hb,
#endif
    bool showDialog, bool &messageWasDisplayed, CExtractCallbackImp *extractCallback,
    IQtArchiveOpenService *qtOpenService, IQtProgressServices *progressServices,
    QWidget *hwndParent, const std::function<void()> &outputReady,
    const std::function<QString(const QString &)> &destinationError) {
    messageWasDisplayed = false;

    CThreadExtracting extracter;
    extracter.CancellationMayLeaveChanges = !options.TestMode;
    /*
    #ifdef Z7_EXTERNAL_CODECS
    extracter.externalCodecs = _externalCodecs;
    #endif
    */
    extracter.codecs = codecs;
    extracter.QtOpenService = qtOpenService;
    std::unique_ptr<IQtProgressTransport> transport =
        progressServices ? progressServices->CreateProgressTransport(extracter) : nullptr;
    extracter.FormatIndices = &formatIndices;
    extracter.ExcludedFormatIndices = &excludedFormatIndices;
    QStringList sourceLocations;
    FOR_VECTOR(i, archivePathsFull)
    sourceLocations.append(ToQString(archivePathsFull[i]));

    if (!options.TestMode) {
        FString outputDir = options.OutputDir;
#ifndef UNDER_CE
        if (outputDir.IsEmpty())
            GetCurrentDir(outputDir);
#endif
        if (showDialog) {
            FString outputDirFull;
            if (!MyGetFullPathName(outputDir, outputDirFull)) {
                ShowErrorMessageQt(hwndParent, QtDiagnosticText(kIncorrectOutDir));
                messageWasDisplayed = true;
                return E_FAIL;
            }
            NName::NormalizeDirPathPrefix(outputDirFull);
            CExtractDialog dialog(ToQString(fs2us(outputDirFull)), hwndParent,
                                  destinationError);
            if (archivePathsFull.Size() == 1)
                dialog.ArcPath = archivePathsFull[0];
            dialog.SetArchiveSources(sourceLocations,
                                     wildcardCensor.AreAllAllowed() && !options.ExcludeDirItems &&
                                         !options.ExcludeFileItems,
                                     !options.StdInMode);

            dialog.OverwriteMode_Force = options.OverwriteMode_Force;
            dialog.PathMode_Force = options.PathMode_Force;
            dialog.SetInitialOptions(options.PathMode, options.OverwriteMode,
                                     extractCallback->PasswordIsDefined
                                         ? ToQString(extractCallback->Password)
                                         : QString());

#ifndef Z7_SFX
            dialog.SetMetadataOptions(options.ElimDup, options.NtOptions.NtSecurity);
#endif

            if (dialog.exec() != QDialog::Accepted)
                return E_ABORT;

            outputDir = us2fs(ToUString(QDir::toNativeSeparators(dialog.DirPath)));

            options.OverwriteMode = dialog.OverwriteMode;
            options.PathMode = dialog.PathMode;
            options.ElimDup = dialog.ElimDup;

#ifndef Z7_SFX
            extractCallback->Password = dialog.Password;
            extractCallback->PasswordIsDefined = !dialog.Password.isEmpty();
            options.NtOptions.NtSecurity = dialog.NtSecurity;
#endif
        }
        if (!MyGetFullPathName(outputDir, options.OutputDir)) {
            ShowErrorMessageQt(hwndParent, QtDiagnosticText(kIncorrectOutDir));
            messageWasDisplayed = true;
            return E_FAIL;
        }
        NName::NormalizeDirPathPrefix(options.OutputDir);
    }

    UString title = QtTranslatedUString("OperationProgress",
                                        options.TestMode
                                            ? QT_TRANSLATE_NOOP("OperationProgress", "Testing")
                                            : QT_TRANSLATE_NOOP("OperationProgress", "Extracting"));

    extracter.Title = title;
    extractCallback->ProgressDialog = &extracter;
    extracter.ExtractCallback.SetFromCls(extractCallback);
    extracter.ExtractCallback->Init();
    extracter.DeferResultReview =
        extractCallback->ExtractReport.Purpose != QtArchiveExtractPurpose::Copy;


    extracter.ArchivePaths = &archivePaths;
    extracter.ArchivePathsFull = &archivePathsFull;
    extracter.SetLocations(sourceLocations.join('\n'),
                           options.TestMode ? QString()
                                            : QString::fromWCharArray(fs2us(options.OutputDir)));
    extracter.WildcardCensor = &wildcardCensor;
    extracter.Options = &options;
#ifndef Z7_SFX
    extracter.HashBundle = hb;
#endif

    extracter.IconID = IDI_ICON;

    if (!options.TestMode && outputReady)
        outputReady();
    RINOK(extracter.Create(title, hwndParent))
    extractCallback->ExtractReport.HadErrors = !extractCallback->IsOK();
    if (extractCallback->ExtractReport.Status && extractCallback->SomeItemsSkipped)
        extractCallback->ExtractReport.Status->Complete = false;
    messageWasDisplayed = extracter.ThreadFinishedOK && extracter.MessagesDisplayed;
    return extracter.Result;
}
