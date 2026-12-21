// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_NTFS_VOLUME_H
#define POCKETZIP_NTFS_VOLUME_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct pocketzip_ntfs_volume_info {
    uint8_t major, minor;
    int dirty;
};
int pocketzip_ntfs_read_volume_info(const void *, size_t, int, uint16_t,
                                   struct pocketzip_ntfs_volume_info *);
#ifdef __cplusplus
}
#endif
#endif
