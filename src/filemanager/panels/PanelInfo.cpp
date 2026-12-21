// Selection/copy summary extracted from 7-Zip App.cpp (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Native counting and unknown-size handling retain their bodies.
#include "filemanager/panels/PanelInfo.h"
#include "7zip/PropID.h"
#include "7zip/UI/FileManager/OverwriteDialogRes.h"
#include "7zip/UI/FileManager/PropertyNameRes.h"
#include "Windows/PropVariant.h"
#include "Windows/PropVariantConv.h"
#include "filemanager/FormatUtils.h"
#include "filemanager/panels/Panel.h"
#include "localization/LangUtils.h"
#include "settings/ViewSettings.h"

static void AddExactSizeValue(UString &s, UInt64 size) { s += MyFormatNew(IDS_FILE_SIZE, size); }

void AddValuePair2(UString &s, UINT resourceID, UInt64 num, UInt64 size) {
    if (num == 0)
        return;
    AddLangString(s, resourceID);
    s += ": ";
    s += ToUString(ConvertSizeToString(num));
    if (size != (UInt64)(Int64)-1) {
        s += "    ( ";
        AddExactSizeValue(s, size);
        s += " )";
    }
    s.Add_LF();
}

static void AddPropValueToSum(IFolderFolder *folder, UInt32 index, PROPID propID, UInt64 &sum) {
    if (sum == (UInt64)(Int64)-1)
        return;
    NWindows::NCOM::CPropVariant prop;
    folder->GetProperty(index, propID, &prop);
    UInt64 val = 0;
    if (ConvertPropVariantToUInt64(prop, val))
        sum += val;
    else
        sum = (UInt64)(Int64)-1;
}

CPanelItemTotals CPanel::GetItemTotals(const CRecordVector<UInt32> &indices) const {
    CPanelItemTotals totals;
    for (unsigned i = 0; i < indices.Size(); i++) {
        const UInt32 index = indices[i];
        if (IsItem_Folder(index)) {
            AddPropValueToSum(_folder, index, kpidSize, totals.foldersSize);
            totals.numDirs++;
        } else {
            AddPropValueToSum(_folder, index, kpidSize, totals.filesSize);
            totals.numFiles++;
        }
    }
    return totals;
}
