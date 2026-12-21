#pragma once
#include <QColor>
#include <QFont>
#include <QPalette>

class QWidget;

namespace QtUiTheme {
inline constexpr int dialogInset = 16;
inline constexpr int sectionSpacing = 16;
inline constexpr int relatedSpacing = 8;

struct Colors {
    QColor surface, window, secondary, text, subtle, stroke, accent, selection, hover;
};
Colors colors();
QPalette palette();
QFont emphasizedText(QFont font);
void surface(QWidget &widget, const QColor &background);
} // namespace QtUiTheme
