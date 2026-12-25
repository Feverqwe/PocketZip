// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include "7zip/Archive/IArchive.h"

namespace NArchive {

template <class Open>
HRESULT OpenArchiveWithCleanup(IInArchive &archive, Open open) {
    archive.Close();
    HRESULT result;
    try {
        result = open();
    } catch (...) {
        archive.Close();
        throw;
    }
    if (result != S_OK)
        archive.Close();
    return result;
}

} // namespace NArchive
