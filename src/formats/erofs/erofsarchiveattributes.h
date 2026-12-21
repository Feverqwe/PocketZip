// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_EROFS_ARCHIVE_ATTRIBUTES_H
#define POCKETZIP_EROFS_ARCHIVE_ATTRIBUTES_H
#include "Common/MyString.h"
#include "archive/resources/archiveattributes.h"
#include "formats/erofs/erofsarchivereader.h"
#include <vector>
using ErofsAttribute = ArchiveAttribute;
HRESULT ReadErofsAttributes(ErofsArchiveReader &, erofs_file *, std::vector<ErofsAttribute> &);
#endif
