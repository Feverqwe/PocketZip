#include "filemanager/properties/qtpropertieschecksums.h"
#include "localization/qtlangcontrols.h"
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>

QtPropertiesChecksums::QtPropertiesChecksums(const QStringList &methods, Calculate calculate,
                                             QWidget *parent)
    : QWidget(parent) {
    auto *layout = new QGridLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setColumnStretch(1, 1);
    for (const auto &method : methods) {
        const auto row = values_.size();
        auto *label = new QLabel(method, this);
        label->setTextFormat(Qt::PlainText);
        auto *value = new QLineEdit(this);
        value->setObjectName("checksumValue-" + method);
        value->setAccessibleName(method);
        value->setReadOnly(true);
        value->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        auto *button = new QPushButton(this);
        button->setObjectName("calculateChecksum-" + method);
        button->setAccessibleDescription(method);
        button->setAutoDefault(false);
        QtBindLocalText(button, "PropertiesWindow",
                        QT_TRANSLATE_NOOP("PropertiesWindow", "Calculate"));
        connect(button, &QPushButton::clicked, this, [this, value, method, calculate] {
            const QPointer<QtPropertiesChecksums> owner(this);
            setEnabled(false);
            const auto result = calculate(method, window());
            if (!owner)
                return;
            setEnabled(true);
            if (result) {
                value->setText(*result);
                value->setPlaceholderText(
                    result->isEmpty()
                        ? QCoreApplication::translate("PropertiesWindow", "Calculation failed")
                        : QString());
            }
        });
        layout->addWidget(label, row, 0);
        layout->addWidget(value, row, 1);
        layout->addWidget(button, row, 2);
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
