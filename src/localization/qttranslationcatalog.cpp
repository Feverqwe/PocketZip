#include "localization/qttranslationcatalog.h"
#include <QCoreApplication>
#include <QGlobalStatic>
#include <QTranslator>

namespace {
// The translation catalogs are module-wide, including inside Explorer.
// The shell DLL can unload before its host QCoreApplication. Module ownership
// destroys catalogs before that DLL's embedded resources disappear, and also
// supports Explorer hosts that have no QCoreApplication at all.
Q_GLOBAL_STATIC(QTranslator, applicationTranslator)
Q_GLOBAL_STATIC(QTranslator, sourcePluralTranslator)
} // namespace

QTranslator *QtSourcePluralTranslator() { return sourcePluralTranslator(); }

QTranslator *QtApplicationTranslator() { return applicationTranslator(); }

QString QtTranslatedApplicationText(const char *context, const char *source) {
    if (QCoreApplication::instance())
        return QCoreApplication::translate(context, source);
    const QString translated = QtApplicationTranslator()->translate(context, source);
    return translated.isNull() ? QString::fromUtf8(source) : translated;
}

UString QtTranslatedUString(const char *context, const char *source) {
    return UString(QtTranslatedApplicationText(context, source).toStdWString().c_str());
}

UString QtTranslatedUString(const char *context, const char *source, const UString &argument) {
    const auto text =
        QtTranslatedApplicationText(context, source).arg(QString::fromWCharArray(argument));
    return UString(text.toStdWString().c_str());
}
