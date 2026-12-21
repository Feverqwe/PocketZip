// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_NTFS_WOF_STREAM_H
#define POCKETZIP_NTFS_WOF_STREAM_H
#include "7zip/IStream.h"
HRESULT PocketZipNtfsWofStream(IInStream *ads, UInt64 size, UInt64 validSize, UInt64 adsSize,
                              unsigned bits, IInStream **stream);
#endif
