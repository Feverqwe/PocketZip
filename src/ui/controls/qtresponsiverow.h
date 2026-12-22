#pragma once
#include <QList>
#include <QWidget>

// Equal columns when their preferred widths fit. Stack below that breakpoint.
class QtResponsiveRow final : public QWidget {
  public:
    explicit QtResponsiveRow(const QList<QWidget *> &items, QWidget *parent = nullptr);
};
