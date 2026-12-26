// Adapted from 7-Zip CPP/7zip/UI/GUI/ExtractDialog.cpp (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
#include "dialogs/extract/ExtractDialog.h"
#include "7zip/UI/GUI/ExtractDialogRes.h"
#include "7zip/UI/GUI/ExtractRes.h"
#include "Windows/FileDir.h"
#include "Windows/FileName.h"
#include "archive/callbacks/qtguimessages.h"
#include "archive/resources/archiveinputpath.h"
#include "dialogs/browse/BrowseDialog.h"
#include "filemanager/FormatUtils.h"
#include "fileops/native/correctfspath.h"
#include "fileops/patterns/Wildcard.h"
#include "localization/qtlangcontrols.h"
#include "localization/qttranslationcatalog.h"
#include "settings/ViewSettings.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/lifecycle/qttaskpresentation.h"
#include <QDir>
#include <QEvent>
#include <QFileInfo>
#include <QLabel>
#include <QScrollArea>
#include <QScrollBar>
#include <QShowEvent>
#include <QStandardPaths>
#include <QTimer>
#include <span>
#include <utility>

namespace {
struct CExtractModeItem {
    int Value;
    const char *Caption;
};
static constexpr CExtractModeItem kPathModes[] = {
    {NExtract::NPathMode::kFullPaths, QT_TRANSLATE_NOOP("ExtractionDialog", "Full pathnames")},
    {NExtract::NPathMode::kNoPaths, QT_TRANSLATE_NOOP("ExtractionDialog", "No pathnames")}};
static constexpr CExtractModeItem kOverwriteModes[] = {
    {NExtract::NOverwriteMode::kAsk, QT_TRANSLATE_NOOP("ExtractionDialog", "Ask before overwrite")},
    {NExtract::NOverwriteMode::kOverwrite,
     QT_TRANSLATE_NOOP("ExtractionDialog", "Overwrite without prompt")},
    {NExtract::NOverwriteMode::kSkip, QT_TRANSLATE_NOOP("ExtractionDialog", "Skip existing files")},
    {NExtract::NOverwriteMode::kRename, QT_TRANSLATE_NOOP("ExtractionDialog", "Auto rename")}};
static constexpr int kModeCaptionRole = Qt::UserRole + 1;

QString InvalidOutputDirectory() {
    return QCoreApplication::translate("PocketZipDiagnostics", "Incorrect output directory path");
}

QString DestinationDraft(const QString &draft, const QString &prefix = {}) {
    if (draft.contains(QChar::Null))
        return draft;
    UString source = ToUString(draft);
    source.Trim();
    const QString trimmed = ToQString(source);
    if (draft == trimmed)
        return draft;
    const QFileInfo literal(prefix + draft);
    return literal.exists() || literal.isSymLink() ? draft : trimmed;
}

bool ResolveOutputDirectory(const QString &candidate, FString &resolved) {
    if (candidate.isEmpty() || candidate.contains(QChar::Null))
        return false;
    const UString path = ToUString(QDir::toNativeSeparators(candidate));
    return FindInvalidWindowsPathCharacter(path) < 0 &&
           NWindows::NFile::NDir::MyGetFullPathName(us2fs(path), resolved) &&
           !HasEmptyWindowsPathComponent(path, fs2us(resolved));
}

QString OutputDirectoryStructureError(QString path) {
    for (;;) {
        const QFileInfo entry(path);
        if (entry.exists() || entry.isSymLink())
            return entry.isDir() ? QString()
                                 : QCoreApplication::translate(
                                       "archivebackend_validation",
                                       "Destination path is occupied by a file or link: %1")
                                       .arg(path);
        const QString parent = entry.absolutePath();
        if (parent == path)
            return QCoreApplication::translate("CopyRedesign", "Cannot access folder: %1")
                .arg(QDir::toNativeSeparators(path));
        path = parent;
    }
}

void SplitExtractionDestination(const QString &destination, QString &parent, QString &name) {
    UString prefix = ToUString(QDir::toNativeSeparators(destination));
    NWindows::NFile::NName::NormalizeDirPathPrefix(prefix);
    if (NWindows::NFile::NName::GetRootPrefixSize(prefix) == prefix.Len()) {
        parent = destination;
        name.clear();
        return;
    }
    SplitPathToParts_Smart(destination, parent, name);
    if (parent.isEmpty()) {
        parent = destination;
        name.clear();
    }
}

static void AddComboItems(QComboBox &combo, std::span<const CExtractModeItem> modes, int curVal) {
    for (const auto &mode : modes) {
        QString s = QCoreApplication::translate("ExtractionDialog", mode.Caption);
        s.remove('&');
        const int index = combo.count();
        combo.addItem(s, mode.Value);
        combo.setItemData(index, QByteArray(mode.Caption), kModeCaptionRole);
    }
    combo.setCurrentIndex(qMax(0, combo.findData(curVal)));
}
} // namespace

CExtractDialog::CExtractDialog(const QString &initialPath,
                               QWidget *parent,
                               std::function<QString(const QString &)> destinationErrorForPath)
    : QDialog(parent), _destinationErrorForPath(std::move(destinationErrorForPath)),
      DirPath(initialPath) {
    QtUseContextDialogModality(*this);
    QtTaskPresentation::Watch(*this, QtOperationPhase::Draft);
    ElimDup.Val = true;
    BuildPresentation();
    OnInit();
    UpdateAdvancedSummary();
    resize(QSize(520, sizeHint().height()).expandedTo(minimumSizeHint()));
    _path->setFocus();
}

// Source bool-pair precedence and changed-value persistence; Qt substitutes
// only the Win32 CheckButton/IsButtonCheckedBool control services.
static bool GetBoolsVal(const CBoolPair &b1, const CBoolPair &b2) {
    if (b1.Def)
        return b1.Val;
    if (b2.Def)
        return b2.Val;
    return b1.Val;
}

void CExtractDialog::CheckButton_TwoBools(QCheckBox *button, const CBoolPair &b1,
                                          const CBoolPair &b2) {
    button->setChecked(GetBoolsVal(b1, b2));
}

void CExtractDialog::GetButton_Bools(QCheckBox *button, CBoolPair &b1, CBoolPair &b2) {
    const bool val = button->isChecked();
    const bool oldVal = GetBoolsVal(b1, b2);
    if (val != oldVal)
        b1.Def = b2.Def = true;
    b1.Val = b2.Val = val;
}

void CExtractDialog::SetMetadataOptions(const CBoolPair &elimDup, const CBoolPair &ntSecurity) {
    ElimDup = elimDup;
    NtSecurity = ntSecurity;
    CheckButton_TwoBools(_elimDup, ElimDup, _info.ElimDup);
    CheckButton_TwoBools(_ntSecurity, NtSecurity, _info.NtSecurity);
}

void CExtractDialog::SetInitialOptions(NExtract::NPathMode::EEnum pathMode,
                                       NExtract::NOverwriteMode::EEnum overwriteMode,
                                       const QString &password) {
    if (!PathMode_Force && _info.PathMode_Force)
        pathMode = _info.PathMode;
    if (!OverwriteMode_Force && _info.OverwriteMode_Force)
        overwriteMode = _info.OverwriteMode;
    PathMode = pathMode;
    OverwriteMode = overwriteMode;
    const int pathIndex = _pathMode->findData(int(
        pathMode == NExtract::NPathMode::kCurPaths ? NExtract::NPathMode::kFullPaths : pathMode));
    _pathMode->setCurrentIndex(qMax(0, pathIndex));
    const int overwriteIndex = _overwriteMode->findData(int(overwriteMode));
    _overwriteMode->setCurrentIndex(qMax(0, overwriteIndex));
    _passwordControl->setText(password);
}

QString CExtractDialog::settingsPath() {
    const QString overridden = qEnvironmentVariable("POCKETZIP_SETTINGS_PATH");
    if (!overridden.isEmpty())
        return overridden;
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    QDir().mkpath(directory);
    return QDir(directory).filePath("toolbar.ini");
}

void CExtractDialog::OnInit() {
    _info.Load(settingsPath());
    if (_info.PathMode == NExtract::NPathMode::kCurPaths)
        _info.PathMode = NExtract::NPathMode::kFullPaths;
    if (!PathMode_Force && _info.PathMode_Force)
        PathMode = _info.PathMode;
    if (!OverwriteMode_Force && _info.OverwriteMode_Force)
        OverwriteMode = _info.OverwriteMode;
    _showPassword->setChecked(_info.ShowPassword.Val);
    CheckButton_TwoBools(_elimDup, ElimDup, _info.ElimDup);
    CheckButton_TwoBools(_ntSecurity, NtSecurity, _info.NtSecurity);
    QString pathPrefix = DirPath;
    if (_info.SplitDest.Val) {
        _nameEnable->setChecked(true);
        QString pathName;
        SplitExtractionDestination(DirPath, pathPrefix, pathName);
        _pathName->setText(pathName);
    } else
        _pathName->setEnabled(false);
    _path->setText(pathPrefix);
    AddComboItems(*_pathMode, kPathModes, PathMode);
    AddComboItems(*_overwriteMode, kOverwriteModes, OverwriteMode);
}

void CExtractDialog::showEvent(QShowEvent *event) {
    // Original OnInit appends ArcPath after its caller configures the dialog.
    setProperty("languageSuffix",
                ArcPath.IsEmpty() ? QString() : " : " + QString::fromWCharArray(ArcPath.Ptr()));
    QtReloadLangTexts(*this);
    QDialog::showEvent(event);
    UpdateAdvancedSummary();
}

void CExtractDialog::changeEvent(QEvent *event) {
    if (event->type() == QEvent::LanguageChange && _pathMode && _overwriteMode) {
        for (auto *combo : {_pathMode, _overwriteMode})
            for (int index = 0; index < combo->count(); ++index)
                combo->setItemText(
                    index, QCoreApplication::translate(
                               "ExtractionDialog",
                               combo->itemData(index, kModeCaptionRole).toByteArray().constData())
                               .remove('&'));
    }
    QDialog::changeEvent(event);
    if (event->type() == QEvent::LanguageChange) {
        UpdateAdvancedSummary();
        RefreshSourceSummary();
        RefreshDestinationPreview();
    }
}

void CExtractDialog::OnButtonSetPath() {
    const QString draft = DestinationDraft(_path->text());
    FString initial;
    if (!ResolveOutputDirectory(draft, initial) ||
        !OutputDirectoryStructureError(QDir::cleanPath(ToQString(fs2us(initial)))).isEmpty()) {
        QString originalBase = DirPath;
        if (_info.SplitDest.Val) {
            QString originalName;
            SplitExtractionDestination(DirPath, originalBase, originalName);
        }
        if (!ResolveOutputDirectory(originalBase, initial))
            initial.Empty();
    }
    UString path;
    if (MyBrowseForFolder(this,
                          ToUString(QCoreApplication::translate(
                              "ExtractionDialog", "Specify a location for extracted files.")),
                          fs2us(initial), path)) {
        _path->setText(ToQString(path));
        FString resolved;
        if (!ValidateDestination(resolved))
            return;
    }
    _path->setFocus();
}

bool CExtractDialog::ValidateDestination(FString &resolvedDestination) {
    const QString base = DestinationDraft(_path->text());
    const QString requested = ToQString(DraftDestination());
    const auto directoryError = [this](const QString &candidate, FString *resolvedPath = nullptr,
                                       bool checkOutputPolicy = true) -> QString {
        FString resolved;
        if (!ResolveOutputDirectory(candidate, resolved))
            return InvalidOutputDirectory();
        if (resolvedPath)
            *resolvedPath = resolved;
        const QString path = QDir::cleanPath(ToQString(fs2us(resolved)));
        if (checkOutputPolicy && _destinationErrorForPath)
            return _destinationErrorForPath(path);
        return OutputDirectoryStructureError(path);
    };
    QString baseError;
    if (base.isEmpty())
        baseError = QCoreApplication::translate("CopyRedesign", "Choose a destination.");
    else if (_nameEnable->isChecked())
        baseError = directoryError(base, nullptr, false);
    const QString error =
        baseError.isEmpty() ? directoryError(requested, &resolvedDestination) : baseError;
    if (!error.isEmpty()) {
        _destinationPreview->hide();
        _destinationError->setText(error);
        _destinationError->show();
        auto *editor =
            _nameEnable->isChecked() && baseError.isEmpty() && directoryError(base) != error
                ? _pathName
                : _path;
        editor->setFocus();
        editor->selectAll();
        QTimer::singleShot(0, this, [this, editor] {
            auto *scroll = findChild<QScrollArea *>("dialogContentScroll");
            if (!scroll || !_destinationError->isVisible())
                return;
            const auto bounds = [scroll](QWidget *widget) {
                return QRect(widget->mapTo(scroll->widget(), QPoint()), widget->size());
            };
            const QRect field = bounds(editor);
            const QRect combined = field.united(bounds(_destinationError));
            const int height = scroll->viewport()->height();
            const QRect target = combined.height() <= height ? combined : field;
            auto *bar = scroll->verticalScrollBar();
            const int first = qMin(target.bottom() + 1 - height, target.top());
            bar->setValue(qBound(first, bar->value(), target.top()));
        });
        return false;
    }
    _destinationError->hide();
    return true;
}

void CExtractDialog::OnOK() {
    FString resolvedDestination;
    if (!ValidateDestination(resolvedDestination))
        return;
    if (_validateSourcePaths) {
        for (const auto &source : _archiveSources) {
            const QFileInfo file(source);
            if (!IsArchiveFileOrPackage(file)) {
                const QtTaskPresentation::QuestionScope validation;
                const QString path = QDir::toNativeSeparators(source);
                const auto message =
                    file.exists()
                        ? ToQString(QtTranslatedUString(
                              "PocketZipDiagnostics",
                              QT_TRANSLATE_NOOP("PocketZipDiagnostics",
                                                "Cannot open file '%1' as archive"),
                              ToUString(path)))
                        : QCoreApplication::translate("mainwindow_filelist", "Path not found: ") +
                              path;
                ShowErrorMessageQt(this, message.toStdWString().c_str());
                return;
            }
        }
    }
    const int pathMode2 = _pathMode->currentData().toInt();
    if (PathMode != NExtract::NPathMode::kCurPaths || pathMode2 != NExtract::NPathMode::kFullPaths)
        PathMode = (NExtract::NPathMode::EEnum)pathMode2;
    OverwriteMode = (NExtract::NOverwriteMode::EEnum)_overwriteMode->currentData().toInt();
    Password = password();
    GetButton_Bools(_elimDup, ElimDup, _info.ElimDup);
    GetButton_Bools(_ntSecurity, NtSecurity, _info.NtSecurity);
    const bool showPassword = IsShowPasswordChecked();
    if (showPassword != _info.ShowPassword.Val) {
        _info.ShowPassword.Def = true;
        _info.ShowPassword.Val = showPassword;
    }
    if (_info.PathMode != pathMode2) {
        _info.PathMode_Force = true;
        _info.PathMode = (NExtract::NPathMode::EEnum)pathMode2;
    }
    if (!OverwriteMode_Force && _info.OverwriteMode != OverwriteMode)
        _info.OverwriteMode_Force = true;
    _info.OverwriteMode = OverwriteMode;
    const bool splitDest = _nameEnable->isChecked();
    if (splitDest != _info.SplitDest.Val) {
        _info.SplitDest.Def = true;
        _info.SplitDest.Val = splitDest;
    }
    UString acceptedPath = fs2us(resolvedDestination);
    NWindows::NFile::NName::NormalizeDirPathPrefix(acceptedPath);
    DirPath = ToQString(acceptedPath);
    _info.Save(settingsPath());
    QDialog::accept();
}

QString CExtractDialog::destination() const {
    if (result() == QDialog::Accepted)
        return DirPath;
    const UString path = DraftDestination();
    return QString::fromWCharArray(path.Ptr());
}

UString CExtractDialog::DraftDestination() const {
    const QString base = _path->text();
    const QString name = _nameEnable->isChecked() ? _pathName->text() : QString();
    if (base.contains(QChar::Null) || name.contains(QChar::Null))
        return {};
    UString s = ToUString(DestinationDraft(base));
    if (_nameEnable->isChecked()) {
        NWindows::NFile::NName::NormalizeDirPathPrefix(s);
        s += ToUString(DestinationDraft(name, ToQString(s)));
    }
    return s;
}

void CExtractDialog::RefreshDestinationPreview() {
    FString resolved;
    const bool show = _nameEnable->isChecked() &&
                      !DestinationDraft(_path->text()).isEmpty() &&
                      ResolveOutputDirectory(ToQString(DraftDestination()), resolved);
    if (show) {
        const QString path = QDir::toNativeSeparators(QDir::cleanPath(ToQString(fs2us(resolved))));
        _destinationPreview->setText(
            QCoreApplication::translate("ExtractDialog", "Final folder: %1").arg(path));
    }
    _destinationPreview->setVisible(show);
}
