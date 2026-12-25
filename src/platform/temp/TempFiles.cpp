// TempFiles.cpp
// Adapted from 7-Zip 0766b733fe3e06dd2a7f9a3cfbf2108ac73abd17.
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.

#include "fileops/native/FileDir.h"

#include "platform/temp/TempFiles.h"

using namespace NWindows;
using namespace NFile;

CTempFiles::~CTempFiles() {
    if (NeedDeleteFiles)
        for (unsigned remaining = Paths.Size(); remaining != 0; --remaining)
            NDir::DeleteFileAlways(Paths[remaining - 1]);
}
