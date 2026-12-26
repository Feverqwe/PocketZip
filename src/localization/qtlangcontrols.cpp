#include "localization/qtlangcontrols.h"
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QTextLayout>
#include <QVariant>
#include <QWidget>

void QtBindMemoryLimitUnitText(QObject *object, bool ramDefined, quint64 ramGB) {
    if (ramDefined)
        QtBindLocalText(object, "MemoryUnits", QT_TRANSLATE_NOOP("MemoryUnits", "GB / %1 GB (RAM)"),
                        false, {QLocale().toString(ramGB)});
    else
        QtBindLocalText(object, "MemoryUnits", QT_TRANSLATE_NOOP("MemoryUnits", "GB"));
}

QString QtWrapControlText(const QWidget &widget, const QString &text) {
    const int wrapWidth = widget.property("languageWrapWidth").toInt();
    if (wrapWidth <= 0)
        return text;
    QTextLayout layout(text, widget.font());
    QTextOption option;
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(option);
    QStringList lines;
    layout.beginLayout();
    for (;;) {
        QTextLine line = layout.createLine();
        if (!line.isValid())
            break;
        line.setLineWidth(wrapWidth);
        lines.append(text.mid(line.textStart(), line.textLength()).trimmed());
    }
    layout.endLayout();
    return lines.join('\n');
}

namespace {
QString TranslateProperty(QObject *object, const char *property, const char *contextProperty,
                          bool withArguments) {
    const QByteArray context = object->property(contextProperty).toByteArray();
    const QByteArray source = object->property(property).toByteArray();
    QString text = QCoreApplication::translate(context.constData(), source.constData());
    if (withArguments)
        for (const QString &argument : object->property("languageArguments").toStringList())
            text = text.arg(argument);
    return text;
}

void SetText(QObject *object) {
    auto *widget = qobject_cast<QWidget *>(object);
    if (widget && object->property("languageToolTipEnglish").isValid())
        widget->setToolTip(TranslateProperty(object, "languageToolTipEnglish",
                                             "languageToolTipContext", false) +
                           object->property("languageToolTipSuffix").toString());
    const QVariant local = object->property("languageLocalEnglish");
    if (!local.isValid())
        return;
    QString text = TranslateProperty(object, "languageLocalEnglish", "languageContext", true);
    text += object->property("languageSuffix").toString();
    if (widget) {
        text = QtWrapControlText(*widget, text);
        if (object->property("languageToolTip").toBool())
            widget->setToolTip(QString(text).remove('&'));
        if (object->property("languagePlaceholder").toBool())
            if (auto *edit = qobject_cast<QLineEdit *>(widget))
                edit->setPlaceholderText(QString(text).remove('&'));
    }
    if (object->property("languageAccessibleOnly").toBool()) {
        if (widget) {
            QString name = text;
            name.remove('&');
            widget->setAccessibleName(name);
        }
        return;
    }
    if (auto *action = qobject_cast<QAction *>(object))
        action->setText(text);
    else if (auto *label = qobject_cast<QLabel *>(object))
        label->setText(text);
    else if (auto *button = qobject_cast<QAbstractButton *>(object))
        button->setText(text);
    else if (auto *group = qobject_cast<QGroupBox *>(object))
        group->setTitle(text);
    else if (widget)
        widget->setWindowTitle(text);
}
class QtLangTextFilter final : public QObject {
  public:
    explicit QtLangTextFilter(QWidget *window) : QObject(window) {
        setObjectName("qtLangTextFilter");
        window->installEventFilter(this);
    }

  protected:
    bool eventFilter(QObject *object, QEvent *event) override {
        if (event->type() == QEvent::LanguageChange)
            if (auto *window = qobject_cast<QWidget *>(object))
                QtReloadLangTexts(*window);
        return QObject::eventFilter(object, event);
    }
};
void InstallLanguageFilter(QObject *object) {
    if (auto *widget = qobject_cast<QWidget *>(object)) {
        QWidget *window = widget->window();
        if (!window->findChild<QObject *>("qtLangTextFilter", Qt::FindDirectChildrenOnly))
            new QtLangTextFilter(window);
    }
}
} // namespace

void QtBindLocalText(QObject *object, const char *context, const char *sourceText,
                     bool accessibleOnly, const QStringList &arguments) {
    object->setProperty("languageLocalEnglish", QByteArray(sourceText));
    object->setProperty("languageContext", QByteArray(context));
    object->setProperty("languageArguments", arguments);
    object->setProperty("languageAccessibleOnly", accessibleOnly);
    InstallLanguageFilter(object);
    SetText(object);
}

void QtBindLocalToolTip(QObject *object, const char *context, const char *sourceText) {
    object->setProperty("languageToolTipEnglish", QByteArray(sourceText));
    object->setProperty("languageToolTipContext", QByteArray(context));
    InstallLanguageFilter(object);
    SetText(object);
}

void QtReloadLangTexts(QWidget &root) {
    SetText(&root);
    for (QObject *object : root.findChildren<QObject *>())
        SetText(object);
}

void QtNotifyLanguageChanged() {
    // Qt has no Win32 property-sheet/menu reload message. Notify current
    // windows after the source language is applied; pending input is untouched.
    for (QWidget *window : QApplication::topLevelWidgets()) {
        QEvent event(QEvent::LanguageChange);
        QApplication::sendEvent(window, &event);
    }
}
