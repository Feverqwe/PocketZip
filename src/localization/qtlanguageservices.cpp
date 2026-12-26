#include "localization/qtlanguageservices.h"
#include "localization/qttranslationcatalog.h"
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QSet>
#include <QTranslator>
#include <algorithm>
#include <limits>

static void InitTranslationResources() { Q_INIT_RESOURCE(pocketzip_filesystem_translations); }

QString QtSelectedItemsText(int count) {
    return QCoreApplication::translate("PanelSelection", "Selected objects: %Ln", nullptr, count);
}

QString QtSelectionStatusText(int selected, int total) {
    return QCoreApplication::translate("PanelSelection", "Selected: %1 / %2")
        .arg(QLocale().toString(selected), QLocale().toString(total));
}

namespace {
QString NormalizedCode(QString code) { return code.replace('_', '-').toLower(); }
} // namespace

QList<QtLanguageInfo> QtAvailableLanguages(const QString &directory) {
    InitTranslationResources();
    QList<QtLanguageInfo> languages{{"-", "English : English", {}}};
    QSet<QString> acceptedCodes{QStringLiteral("-")};
    QStringList paths{QString(":/translations")};
    if (!directory.isEmpty())
        paths.prepend(directory);
    else if (QCoreApplication::instance())
        paths.prepend(QCoreApplication::applicationDirPath() + "/translations");
    for (const QString &path : paths) {
        const QDir dir(path);
        const QStringList catalogs =
            dir.entryList({"pocketzip_*.qm"}, QDir::Files, QDir::Name);
        for (const QString &file : catalogs) {
            const QString code = QFileInfo(file).completeBaseName().section('_', 1);
            const QString normalized = NormalizedCode(code);
            // English contains only the source language's grammatical forms.
            // The existing English choice already selects it as fallback.
            if (normalized == "en" || acceptedCodes.contains(normalized))
                continue;
            const QString catalogPath = dir.filePath(file);
            QTranslator catalog;
            if (!catalog.load(catalogPath))
                continue;
            const QLocale locale(catalog.language().isEmpty() ? code : catalog.language());
            QString native = locale.nativeLanguageName();
            if (!native.isEmpty())
                native[0] = native[0].toUpper();
            QString name = QLocale::languageToString(locale.language()) + " : " + native;
            if (normalized.contains('-'))
                name += " (" + locale.nativeTerritoryName() + ')';
            acceptedCodes.insert(normalized);
            languages.append({code, name, catalogPath});
        }
    }
    std::sort(languages.begin() + 1, languages.end(), [](const auto &a, const auto &b) {
        return QString::compare(a.name, b.name, Qt::CaseInsensitive) < 0;
    });
    return languages;
}

QString QtTranslatedQuantity(const char *context, const char *source, const char *largeSource,
                             quint64 count) {
    // Qt's numerus selector takes an int. For larger counts use the exact
    // localized number in a caption that does not require inflection.
    if (count > quint64(std::numeric_limits<int>::max()))
        return QtTranslatedApplicationText("LargeQuantity", largeSource)
            .arg(QLocale().toString(count));

    QString text = QtApplicationTranslator()->translate(context, source, nullptr, int(count));
    if (text.isNull())
        text = QtSourcePluralTranslator()->translate(context, source, nullptr, int(count));
    if (text.isNull())
        text = QString::fromUtf8(source);
    return text.replace("%Ln", QLocale().toString(count)).replace("%n", QString::number(count));
}

QString QtLoadTranslation(const QString &language, const QString &directory) {
    const auto languages = QtAvailableLanguages(directory);
    auto *sourcePlurals = QtSourcePluralTranslator();
    if (QCoreApplication::instance())
        QCoreApplication::removeTranslator(sourcePlurals);
    if (sourcePlurals->load(":/translations/pocketzip_en.qm") && QCoreApplication::instance())
        QCoreApplication::installTranslator(sourcePlurals);
    QStringList candidates;
    if (language.isEmpty())
        candidates = QLocale::system().uiLanguages();
    else
        candidates.append(language);
    const QtLanguageInfo *selected = &languages.first();
    for (const QString &candidate : candidates) {
        QString code = NormalizedCode(candidate);
        while (!code.isEmpty()) {
            const auto found =
                std::find_if(languages.cbegin() + 1, languages.cend(),
                             [&](const auto &item) { return NormalizedCode(item.code) == code; });
            if (found != languages.cend()) {
                selected = &*found;
                break;
            }
            const int separator = code.lastIndexOf('-');
            code = separator < 0 ? QString() : code.left(separator);
        }
        if (selected != &languages.first())
            break;
    }
    if (auto *translator = QtApplicationTranslator()) {
        if (QCoreApplication::instance())
            QCoreApplication::removeTranslator(translator);
        // A resource-only miss clears the previous catalog without searching the cwd.
        const QString file = selected->file.isEmpty()
                                 ? QString(":/translations/.source-fallback.qm")
                                 : selected->file;
        if (translator->load(file) && QCoreApplication::instance())
            QCoreApplication::installTranslator(translator);
    }
    return selected->code;
}
