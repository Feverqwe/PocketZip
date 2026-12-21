#pragma once

#include <QStringList>
#include <QStringView>
#include <optional>

bool HasBundledArchiveExtension(QStringView suffix);

// An empty selection means the main library is sufficient for the first
// attempt. A missing selection requires ordinary discovery.
std::optional<QStringList> SelectBundledArchiveModules(const QString &engineModule,
                                                       const QString &path,
                                                       QStringView requestedType,
                                                       bool streamInput = false);
