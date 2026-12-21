// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef POCKETZIP_SQUASHFS_IO_H
#define POCKETZIP_SQUASHFS_IO_H
#include "formats/squashfs/squashfsdecoder.h"
struct pocketzip_squashfs_io {
    pocketzip_squashfs_read read;
    void *opaque;
};
#endif
