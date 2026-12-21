#pragma once
#include "platform/temp/qtownedtempdir.h"
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <expected>
#include <memory>
#include <optional>

// Distinct native images give original SetCodecs globals one immutable owner.
class ArchiveCodecImage final {
    QtOwnedTempDir directory_;
    QHash<QString, QString> origins_;
    QString module_;
    ArchiveCodecImage() = default;
    bool prepare(const QString &module, const std::optional<QStringList> &formats);
    bool copyFile(const QString &source, const QString &relative);
    bool copyFolder(const QString &source, const QString &relative, QSet<QString> ancestors = {});

  public:
    enum class Error { TemporaryStorageUnavailable, RuntimeCopyFailed };
    [[nodiscard]] static std::expected<std::unique_ptr<ArchiveCodecImage>, Error>
    Create(const QString &module, const std::optional<QStringList> &formats = std::nullopt);
    QString baseFolder() const { return directory_.path() + '/'; }
    QString module() const { return module_; }
    QString originalPath(const QString &imagePath) const;
};
