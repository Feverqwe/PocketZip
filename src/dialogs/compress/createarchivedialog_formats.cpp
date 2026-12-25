#include "7zip/UI/Common/ArchiveName.h"
#include "archive/codecs/archivecodeccatalog.h"
#include "dialogs/compress/createarchivedialog.h"
#include "gui/UpdateGUI.h"
#include <QSet>

void CreateArchiveDialog::prepareInitialSources(const QStringList &sources) {
    UStringVector paths;
    QSet<QString> seen;
    for (const QString &path : sources) {
        const QString absolute = QFileInfo(path).absoluteFilePath();
        if (fixedSources_) {
            selected_.append(absolute);
            continue;
        }
        if (!seen.contains(absolute) && QFileInfo::exists(absolute)) {
            seen.insert(absolute);
            selected_.append(absolute);
            paths.Add(UString(absolute.toStdWString().c_str()));
        }
    }
    if (codecs_) {
        UString baseName;
        const UString name = CreateArchiveName(paths, false, nullptr, baseName);
        suggestedArchiveName_ = QString::fromWCharArray(name.Ptr());
    }
}

void CreateArchiveDialog::populateArchiveFormats(const QString &defaultFormat) {
    if (codecs_) {
        if (!fixedSources_) {
            CObjectVector<NWildcard::CCensorPath> censor;
            for (const QString &path : selected_)
                censor.AddNew().Path = path.toStdWString().c_str();
            NCompressDialog::PrepareFormatSelection(archiveNameState_, codecs_->nativeCodecs(),
                                                    censor);
        } else
            archiveNameState_.ArcFormats = &codecs_->nativeCodecs().Formats;
        archiveNameState_.OnInit(*format_, defaultFormat);
    } else {
        format_->addItems({"7z", "zip"});
        const int index = format_->findText(defaultFormat, Qt::MatchFixedString);
        format_->setCurrentIndex(index >= 0 ? index : 0);
    }
}

void CreateArchiveDialog::configureArchiveName(const QString &format) {
    archiveNameState_.Format = format;
    if (codecs_ && codecs_->result() == S_OK) {
        archiveNameState_.ArcFormats = &codecs_->nativeCodecs().Formats;
        archiveNameState_.Info.FormatIndex = codecs_->formatIndex(format);
    } else
        archiveNameState_.ArcInfo.Name = format.toStdWString().c_str();
}
