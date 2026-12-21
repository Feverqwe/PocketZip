#pragma once

#include <QStringList>
#include <QWidget>
#include <functional>
#include <optional>

class QLineEdit;

class QtPropertiesChecksums final : public QWidget {
  public:
    using Calculate = std::function<std::optional<QString>(const QString &, QWidget *)>;

    QtPropertiesChecksums(const QStringList &methods, Calculate calculate, QWidget *parent);
    QStringList Information() const;

  private:
    QList<QPair<QString, QLineEdit *>> values_;
};
