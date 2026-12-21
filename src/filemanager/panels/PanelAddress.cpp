// Adapted from 7-Zip CPP/7zip/UI/FileManager/PanelFolderChange.cpp (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Address hierarchy and archive boundaries for the navigation bar.
#include "Windows/FileName.h"
#include "filemanager/panels/Panel.h"
#include "filemanager/panels/qtaddresssegment.h"
#include "fileops/patterns/Wildcard.h"

std::vector<QtAddressSegment> CPanel::AddressAncestors() const {
    std::vector<QtAddressSegment> segments;
    UString sumPath;
    UStringVector pathParts;
    {
        UString path = _currentFolderPrefix;
        UString prefix0;
        if (path.IsPrefixedBy_Ascii_NoCase("\\\\")) {
            const int separ = FindCharPosInString(path.Ptr(2), '\\');
            if (separ > 0 && (separ > 1 || path[2] != '.')) // "\\\\.\\" will be processed later
            {
                const UString s = path.Left(2 + separ);
                prefix0 = s;
                prefix0.Add_PathSepar();
                segments.push_back({s, prefix0, QtAddressSegmentKind::Root});
            }
        }

        unsigned rootPrefixSize = NWindows::NFile::NName::GetRootPrefixSize(path);

        sumPath = path;

        if (rootPrefixSize <= prefix0.Len()) {
            rootPrefixSize = prefix0.Len();
            sumPath.DeleteFrom(rootPrefixSize);
        } else {
            // rootPrefixSize > prefix0.Len()
            sumPath.DeleteFrom(rootPrefixSize);

            UString s = sumPath.Ptr(prefix0.Len());
            if (!s.IsEmpty()) {
                const wchar_t c = s.Back();
                if (IS_PATH_SEPAR(c))
                    s.DeleteBack();
            }
            segments.push_back({s, sumPath, QtAddressSegmentKind::Root});
        }

        path.DeleteFrontal(rootPrefixSize);
        SplitPathToParts(path, pathParts);
    }

    // it's expected that pathParts.Back() is empty, because _currentFolderPrefix has
    // PathSeparator.
    unsigned next_Arc_index = 0;
    for (unsigned i = 0; i + 1 < pathParts.Size(); i++) {
        UString name = pathParts[i];
        const bool virtualRoot = segments.empty() && sumPath.IsEmpty();
        sumPath += name;

        bool isRootDir_inLink = false;
        if (next_Arc_index < _parentFolders.Size()) {
            const CFolderLink &link = _parentFolders[next_Arc_index];
            if (link.VirtualPath == sumPath) {
                isRootDir_inLink = true;
                next_Arc_index++;
            }
        }

        sumPath.Add_PathSepar();

        if (name.IsEmpty())
            name.Add_PathSepar();
        segments.push_back({name, sumPath,
                            isRootDir_inLink ? QtAddressSegmentKind::Archive
                            : virtualRoot    ? QtAddressSegmentKind::Virtual
                                             : QtAddressSegmentKind::Folder});
    }
    return segments;
}
