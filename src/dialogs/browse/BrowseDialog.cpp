// Adapted from 7-Zip CPP/7zip/UI/FileManager/BrowseDialog.cpp (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
#include "dialogs/browse/BrowseDialog.h"
#include "fileops/native/FileDir.h"
#include "settings/ViewSettings.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/lifecycle/qttaskpresentation.h"
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>

namespace {
QString ExistingPickerDirectory(const QString &requested) {
    if (requested.isEmpty())
        return {};
    QString path = QDir::cleanPath(QFileInfo(requested).absoluteFilePath());
    for (;;) {
        const QFileInfo entry(path);
        if (entry.isDir())
            return path;
        const QString parent = entry.absolutePath();
        if (parent == path)
            return {};
        path = parent;
    }
}
} // namespace

bool MyBrowseForFolder(QWidget *owner, const UString &title, const UString &path,
                      UString &resultPath) {
    const QtTaskPresentation::QuestionScope question;
    resultPath.Empty();
    QFileDialog dialog(owner, ToQString(title), ExistingPickerDirectory(ToQString(path)));
    dialog.setFileMode(QFileDialog::Directory);
    dialog.setOption(QFileDialog::ShowDirsOnly);
    QtUseContextDialogModality(dialog);
    if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty())
        return false;
    const QString selected = dialog.selectedFiles().front();
    resultPath = ToUString(QDir::cleanPath(selected));
    return true;
}

QString BrowseForExistingFile(QWidget *owner, const QString &title, const QString &directory,
                              const QString &nameFilters) {
    const QtTaskPresentation::QuestionScope question;
    return QFileDialog::getOpenFileName(owner, title, directory, nameFilters);
}

bool CBrowseInfo::BrowseForFile(const CObjectVector<CBrowseFilterInfo> &filters) {
    const QtTaskPresentation::QuestionScope question;
    UStringVector filters2;
    FOR_VECTOR(i, filters) {
        const CBrowseFilterInfo &fi = filters[i];
        filters2.Add(fi.Description);
        UString s;
        FOR_VECTOR(k, fi.Masks) {
            if (k != 0)
                s += ";";
            s += fi.Masks[k];
        }
        filters2.Add(s);
    }
    NWindows::CCommonDialogInfo request = *this;
    UString dirPrefix;
    FString prefix, name;
    if (NWindows::NFile::NDir::GetFullPathAndSplit(us2fs(FilePath), prefix, name)) {
        dirPrefix = fs2us(prefix);
        request.FilePath = fs2us(name);
    }
    if (!request.CommonDlg_BrowseForFile(!dirPrefix.IsEmpty() ? dirPrefix.Ptr() : nullptr,
                                         filters2))
        return false;
    FilePath = request.FilePath;
    FilterIndex = request.FilterIndex;
    return true;
}
