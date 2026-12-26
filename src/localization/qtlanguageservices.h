#pragma once
#include "Common/MyString.h"
#include <QCoreApplication>
#include <QList>
#include <QString>
struct QtLanguageInfo {
    QString code;
    QString name;
    QString file;
};
QList<QtLanguageInfo> QtAvailableLanguages(const QString &directory = {});
QString QtTranslatedQuantity(const char *context, const char *source, const char *largeSource,
                             quint64 count);
// Returns the selected catalog code, or "-" for the English source fallback.
QString QtLoadTranslation(const QString &language, const QString &directory = {});
QString QtSelectedItemsText(int count);
QString QtSelectionStatusText(int selected, int total);
