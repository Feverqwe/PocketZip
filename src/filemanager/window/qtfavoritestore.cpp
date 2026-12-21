#include "filemanager/window/qtfavoritestore.h"
#include "settings/ViewSettings.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QUuid>

namespace {
QString FavoriteKey(QString path) {
    path = QDir::fromNativeSeparators(path);
    while (path.endsWith('/') && path.size() > 1 && path != "//" &&
           !(path.size() == 3 && path[1] == ':'))
        path.chop(1);
    return path;
}
} // namespace

QtFavoriteStore::QtFavoriteStore(const QString &settingsPath, QObject *parent)
    : QAbstractListModel(parent), settingsPath_(settingsPath) {
    QSettings settings(settingsPath_, QSettings::IniFormat);
    const auto entries =
        QJsonDocument::fromJson(settings.value("workspace/favorites").toByteArray()).array();
    for (const auto &value : entries) {
        const auto entry = value.toObject();
        const QString id = entry.value("id").toString();
        const QString path = entry.value("path").toString();
        const QString nativeIdentity = entry.value("nativePlace").toString();
        if (!id.isEmpty() && (!path.isEmpty() || !nativeIdentity.isEmpty()))
            favorites_.append({id, entry.value("label").toString(), path,
                               entry.value("defaultLabel").toString(), nativeIdentity,
                               QtArchiveLocation::Restore(entry.value("archive").toObject()),
                               entry.value("diskFolder").toBool()});
    }
    if (settings.value("workspace/favoritesMigrated").toBool())
        return;

    // Both kinds of favorites could be in use before the lists were combined.
    UStringVector legacy;
    ReadFastFolders(legacy, settingsPath_);
    const auto nativePlaces = settings.value("workspace/nativeBookmarks").toMap();
    FOR_VECTOR(i, legacy) {
        const QString rawPath = ToQString(legacy[i]);
        const auto place = nativePlaces.value(QString::number(i)).toMap();
        const QString identity =
            place.value("path").toString() == rawPath ? place.value("id").toString() : QString();
        const QString path = QtSavedSourcePath(rawPath);
        Add(path, {}, identity, {}, identity.isEmpty() && QFileInfo(path).isDir());
    }
    Save();
    settings.setValue("workspace/favoritesMigrated", true);
}

int QtFavoriteStore::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : favorites_.size();
}

QtFavorite QtFavoriteStore::Favorite(int row) const {
    auto entry = row >= 0 && row < favorites_.size() ? favorites_[row] : QtFavorite{};
    if (!entry.defaultLabel.isEmpty())
        entry.label = QCoreApplication::translate("QtWindowWorkspace",
                                                  entry.defaultLabel.toUtf8().constData());
    return entry;
}

QModelIndex QtFavoriteStore::IndexForId(const QString &id) const {
    for (int row = 0; row < favorites_.size(); ++row)
        if (favorites_[row].id == id)
            return index(row);
    return {};
}

void QtFavoriteStore::RefreshLabels() {
    if (!favorites_.isEmpty())
        emit dataChanged(index(0), index(favorites_.size() - 1),
                         {Qt::DisplayRole, Qt::ToolTipRole});
}

QVariant QtFavoriteStore::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.model() != this || index.row() >= favorites_.size())
        return {};
    const auto &entry = favorites_[index.row()];
    switch (role) {
    case Qt::DisplayRole:
        return Favorite(index.row()).label;
    case Qt::ToolTipRole:
        return Favorite(index.row()).label + '\n' + entry.path;
    case PathRole:
        return entry.path;
    default:
        return {};
    }
}

QModelIndex QtFavoriteStore::IndexForLocation(const QString &path,
                                              const QString &nativeIdentity) const {
    const QString key = FavoriteKey(path);
    for (int row = 0; row < favorites_.size(); ++row) {
        const auto &entry = favorites_[row];
        if (entry.nativeIdentity == nativeIdentity &&
            (!nativeIdentity.isEmpty() || FavoriteKey(entry.path) == key))
            return index(row);
    }
    return {};
}

void QtFavoriteStore::Add(const QString &path, const QString &label, const QString &nativeIdentity,
                          const QtArchiveLocation &archive, bool diskFolder) {
    if ((path.isEmpty() && nativeIdentity.isEmpty()) ||
        IndexForLocation(path, nativeIdentity).isValid())
        return;
    const QString defaultLabel =
        label.isEmpty() && nativeIdentity == "locations"
            ? QStringLiteral(QT_TRANSLATE_NOOP("QtWindowWorkspace", "Locations"))
            : QString();
    QString name = label.isEmpty() ? QFileInfo(FavoriteKey(path)).fileName() : label;
    if (name.isEmpty())
        name = path.isEmpty() ? nativeIdentity : path;
    beginInsertRows({}, favorites_.size(), favorites_.size());
    favorites_.append({QUuid::createUuid().toString(QUuid::WithoutBraces), name, path, defaultLabel,
                       nativeIdentity, archive, diskFolder});
    endInsertRows();
    Save();
}

bool QtFavoriteStore::removeRows(int row, int count, const QModelIndex &parent) {
    if (parent.isValid() || count < 1 || row < 0 || count > favorites_.size() - row)
        return false;
    beginRemoveRows({}, row, row + count - 1);
    favorites_.remove(row, count);
    endRemoveRows();
    Save();
    return true;
}

void QtFavoriteStore::Save() {
    QJsonArray entries;
    for (const auto &entry : favorites_)
        entries.append(QJsonObject{{"id", entry.id},
                                   {"label", entry.label},
                                   {"path", entry.path},
                                   {"defaultLabel", entry.defaultLabel},
                                   {"nativePlace", entry.nativeIdentity},
                                   {"archive", entry.archive.Save()},
                                   {"diskFolder", entry.diskFolder}});
    QSettings settings(settingsPath_, QSettings::IniFormat);
    settings.setValue("workspace/favorites", QJsonDocument(entries).toJson(QJsonDocument::Compact));
}
