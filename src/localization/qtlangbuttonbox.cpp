#include "localization/qtlangbuttonbox.h"
#include <QCoreApplication>
#include <QEvent>
#include <QLayout>
#include <QPushButton>
#include <QStyle>
#include <utility>

QtLangButtonBox::QtLangButtonBox(StandardButtons buttons, QWidget *parent)
    : QDialogButtonBox(buttons, parent) {
    ReloadText();
}

void QtLangButtonBox::SetAcceptText(const char *context, const char *source) {
    acceptContext_ = context;
    acceptSource_ = source;
    ReloadText();
}

void QtLangButtonBox::ReloadText() {
    for (const auto &[standard, source] :
         {std::pair{Ok, QT_TRANSLATE_NOOP("DialogButtons", "OK")},
          std::pair{Cancel, QT_TRANSLATE_NOOP("DialogButtons", "Cancel")},
          std::pair{Yes, QT_TRANSLATE_NOOP("DialogButtons", "&Yes")},
          std::pair{No, QT_TRANSLATE_NOOP("DialogButtons", "&No")},
          std::pair{Close, QT_TRANSLATE_NOOP("DialogButtons", "&Close")},
          std::pair{Help, QT_TRANSLATE_NOOP("DialogButtons", "Help")}})
        if (auto *control = button(standard))
            control->setText(QCoreApplication::translate("DialogButtons", source));
    if (auto *control = button(Ok); control && !acceptSource_.isEmpty())
        control->setText(
            QCoreApplication::translate(acceptContext_.constData(), acceptSource_.constData()));
    UpdateButtonWidths();
}

void QtLangButtonBox::UpdateButtonWidths() {
    for (auto *control : buttons()) {
        const int margin = control->style()->pixelMetric(QStyle::PM_ButtonMargin, nullptr, control);
        const int textWidth =
            control->fontMetrics().size(Qt::TextShowMnemonic, control->text()).width();
        const int iconWidth = control->icon().isNull() ? 0 : control->iconSize().width() + margin;
        control->setMinimumWidth(
            qMax(control->sizeHint().width(), textWidth + iconWidth + 2 * margin));
    }
    if (auto *buttonLayout = layout()) {
        buttonLayout->invalidate();
        buttonLayout->activate();
    }
}

void QtLangButtonBox::changeEvent(QEvent *event) {
    QDialogButtonBox::changeEvent(event);
    // Qt resets standard captions in its base handler, after the window filter.
    if (event->type() == QEvent::LanguageChange)
        ReloadText();
    else if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
        UpdateButtonWidths();
}
