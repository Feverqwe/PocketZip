#include "filemanager/properties/qtpropertieschecksums.h"
#include "localization/qtlangcontrols.h"
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QToolTip>

QtPropertiesChecksums::QtPropertiesChecksums(const QStringList &methods, Calculate calculate,
                                             QWidget *parent, int captionWidth)
    : QtMetadataRows(parent, captionWidth) {
    for (const auto &method : methods) {
        auto *button = new QPushButton(this);
        auto *value = AddLiteralRow(method, {}, "checksumValue-" + method,
                                    ValueLayout::Inline, button).value;
        value->hide();
        button->setObjectName("calculateChecksum-" + method);
        button->setAccessibleDescription(method);
        button->setAutoDefault(false);
        QtBindLocalText(button, "PropertiesWindow",
                        QT_TRANSLATE_NOOP("PropertiesWindow", "Calculate"));
        connect(button, &QPushButton::clicked, this, [this, button, value, method, calculate] {
            const QPointer<QtPropertiesChecksums> owner(this);
            setEnabled(false);
            const auto result = calculate(method, window());
            if (!owner)
                return;
            setEnabled(true);
            if (!result) {
                button->setFocus();
                return;
            }
            if (result->isEmpty()) {
                QToolTip::showText(
                    button->mapToGlobal(button->rect().bottomLeft()),
                    QCoreApplication::translate("PropertiesWindow", "Calculation failed"), button);
                button->setFocus();
                return;
            }
            value->setText(*result);
            button->hide();
            value->show();
            value->setFocus();
        });
        values_.append({method, value});
    }
}

QStringList QtPropertiesChecksums::Information() const {
    QStringList result;
    for (const auto &[method, value] : values_)
        if (!value->text().isEmpty())
            result.append(method + ": " + value->text());
    return result;
}
