#pragma once

#include <QByteArray>
#include <QtTypes>
#include <atomic>
#include <functional>
#include <memory>

class QString;
class QWidget;

using FilePreviewRead = std::function<QByteArray(qint64 offset, qint64 length)>;

struct FilePreviewFragment {
    QByteArray bytes; // Null on failure.
    qint64 size = -1;  // Logical file size, once known.
};
using FilePreviewReadFragment =
    std::function<FilePreviewFragment(qint64 offset, qint64 length, const std::atomic_bool &)>;

void ShowFilePreview(const QString &path, const QString &name, const QString &settingsPath,
                     QWidget *parent, std::shared_ptr<void> owner = {});
void ShowFilePreview(const QString &name, qint64 size, FilePreviewRead read,
                     const QString &settingsPath, QWidget *parent);
void ShowProgressiveFilePreview(const QString &name, qint64 size, FilePreviewReadFragment read,
                                const QString &settingsPath, QWidget *parent);
