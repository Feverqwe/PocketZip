#pragma once
#include "filemanager/window/qtsavedlocation.h"
#include <QAbstractListModel>
struct QtFavorite {
    QString id;
    QString label;
    QString path;
    QString defaultLabel;
    QString nativeIdentity;
    QtArchiveLocation archive;
    bool diskFolder = false;
};

class QtFavoriteStore final : public QAbstractListModel {
  public:
    enum { PathRole = Qt::UserRole };

    explicit QtFavoriteStore(const QString &settingsPath, QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    bool removeRows(int row, int count, const QModelIndex &parent = {}) override;
    QModelIndex IndexForLocation(const QString &path, const QString &nativeIdentity) const;
    void Add(const QString &path, const QString &label = {}, const QString &nativeIdentity = {},
             const QtArchiveLocation &archive = {}, bool diskFolder = false);
    QtFavorite Favorite(int row) const;
    QModelIndex IndexForId(const QString &id) const;
    void RefreshLabels();

  private:
    void Save();
    QString settingsPath_;
    QList<QtFavorite> favorites_;
};
