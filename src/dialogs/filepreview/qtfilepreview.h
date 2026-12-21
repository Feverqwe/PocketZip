#pragma once

#include <QtTypes>
#include <functional>
#include <memory>

class QByteArray;
class QString;
class QWidget;

using FilePreviewRead = std::function<QByteArray(qint64 offset, qint64 length)>;

void ShowFilePreview(const QString &path, const QString &name, const QString &settingsPath,
                     QWidget *parent, std::shared_ptr<void> owner = {});
void ShowFilePreview(const QString &name, qint64 size, FilePreviewRead read,
                     const QString &settingsPath, QWidget *parent);
