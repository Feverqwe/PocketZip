#pragma once

#include "ui/controls/qtmetadatarows.h"
#include <QStringList>
#include <functional>
#include <optional>

class QtPropertiesChecksums final : public QtMetadataRows {
  public:
    using Calculate = std::function<std::optional<QString>(const QString &, QWidget *)>;

    QtPropertiesChecksums(const QStringList &methods, Calculate calculate, QWidget *parent,
                         int captionWidth);
    QStringList Information() const;

  private:
    QList<QPair<QString, QLabel *>> values_;
};
