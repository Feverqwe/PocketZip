// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_ISO_ZISOFS_STREAM_H
#define POCKETZIP_ISO_ZISOFS_STREAM_H
#include "7zip/IStream.h"
#include "formats/iso/isoreader.h"
namespace NArchive {
namespace NIso {
HRESULT CreateZisofsStream(IInStream *, UInt64, unsigned, const pocketzip_iso_inode &,
                           ISequentialInStream **);
}
} // namespace NArchive
#endif
