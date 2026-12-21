// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_BTRFS_ARCHIVE_ATTRIBUTES_H
#define POCKETZIP_BTRFS_ARCHIVE_ATTRIBUTES_H
#include "Common/MyString.h"
#include "archive/resources/archiveattributes.h"
#include "formats/btrfs/btrfsarchivereader.h"
#include <vector>
using BtrfsAttribute = ArchiveAttribute;
HRESULT ReadBtrfsAttributes(BtrfsArchiveReader &, btrfs_file *, std::vector<BtrfsAttribute> &);
#endif
