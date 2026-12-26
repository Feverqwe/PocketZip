#pragma once
#include "Common/MyTypes.h"
#include "localization/qtlanguageservices.h"
#include <QString>
#include <QStringList>
class QObject;
class QWidget;
void QtBindLocalText(QObject *object, const char *context, const char *sourceText,
                     bool accessibleOnly = false, const QStringList &arguments = {});
void QtBindLocalToolTip(QObject *object, const char *context = "", const char *sourceText = "");
void QtBindMemoryLimitUnitText(QObject *object, bool ramDefined, quint64 ramGB);
void QtReloadLangTexts(QWidget &root);
QString QtWrapControlText(const QWidget &widget, const QString &text);
void QtNotifyLanguageChanged();
