#include "filemanager/properties/qtpropertieschecksums.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtformcontrols.h"
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QToolTip>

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
        auto *value = new QtFormLineEdit(this);
        value->setObjectName("checksumValue-" + method);
        value->setAccessibleName(method);
        value->setReadOnly(true);
        value->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        value->hide();
        auto *button = new QPushButton(this);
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
            value->setCursorPosition(0);
            value->setFocus();
        });
        layout->addWidget(label, row, 0);
        layout->addWidget(value, row, 1);
        layout->addWidget(button, row, 1, Qt::AlignLeft);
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
