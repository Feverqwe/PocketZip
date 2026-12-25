#include "filemanager/properties/qtpropertyreport.h"
#include "Common/StringConvert.h"
#include "settings/ViewSettings.h"

QtPropertyReport::NativeValue::NativeValue(UInt32 property,
                                           const NWindows::NCOM::CPropVariant &source,
                                           Availability state)
    : id(property), availability(state) {
    // The properties window reformats byte counts and timestamps. Other
    // property values already have their display text in the report.
    switch (source.vt) {
    case VT_FILETIME:
    case VT_UI1:
    case VT_UI2:
    case VT_UI4:
    case VT_UI8:
        value = source;
        break;
    default:
        break;
    }
}

void QtPropertyReport::BeginGroup(Scope scope, UInt32 level) { groups.append({scope, level, {}}); }
void QtPropertyReport::AddValue(const UString &name, const UString &value) {
    if (!groups.isEmpty())
        groups.last().rows.append(Strings.Size());
    Strings.Add(name);
    Values.Add(value);
}
QString QtPropertyReport::Property(const Group &group, UInt32 id) const {
    for (const auto row : group.rows)
        if (PropertyID(row) == id && row < Values.Size())
            return ToQString(Values[row]);
    return {};
}
