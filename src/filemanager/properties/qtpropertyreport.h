#pragma once
#include "Windows/PropVariant.h"
#include "dialogs/listview/qtreportdata.h"
#include <QList>
#include <QSet>
#include <QString>

// Snapshot of the native collector with group membership recorded at enumeration.
class QtPropertyReport final : public QtReportData {
  public:
    enum class Scope { Selection, Folder, Archive, ArchiveLink, UnopenedArchive, Checksums };
    enum class Availability { Known, Partial, Unknown };
    struct NativeValue {
        UInt32 id;
        NWindows::NCOM::CPropVariant value;
        Availability availability = Availability::Known;
        NativeValue(UInt32 id, const NWindows::NCOM::CPropVariant &source,
                    Availability availability);
    };
    struct Group {
        Scope scope;
        UInt32 level;
        QList<unsigned> rows;
    };
    struct Item {
        QString name;
        std::optional<bool> directory;
        QString prefix;
    };
    QList<Group> groups;
    QList<Item> items;
    QHash<unsigned, NativeValue> nativeValues;
    QSet<UInt32> overflowedTotals;
    QString location;
    void BeginGroup(Scope scope, UInt32 level = 0);
    void AddValue(const UString &name, const UString &value);
    QString Property(const Group &group, UInt32 id) const;
};
