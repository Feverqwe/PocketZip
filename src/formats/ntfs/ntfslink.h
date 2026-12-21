// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_NTFS_LINK_H
#define POCKETZIP_NTFS_LINK_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
enum pocketzip_ntfs_reparse_type {
    POCKETZIP_NTFS_REPARSE_NONE,
    POCKETZIP_NTFS_REPARSE_COMPRESSED,
    POCKETZIP_NTFS_REPARSE_DEDUPLICATED,
    POCKETZIP_NTFS_REPARSE_LINK
};
int pocketzip_ntfs_classify_reparse(const void *, size_t, unsigned *);
int pocketzip_ntfs_readlink(const void *, size_t, const char *, char *, size_t, uint64_t);
uint32_t pocketzip_ntfs_data_attributes(uint32_t, uint16_t);
#ifdef __cplusplus
}
#endif
#endif
