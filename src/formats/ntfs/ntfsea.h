// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_NTFS_EA_H
#define POCKETZIP_NTFS_EA_H
#include "formats/ntfs/ntfsdecoder.h"
#ifdef __cplusplus
extern "C" {
#endif
struct pocketzip_ntfs_ea_input {
    const void *info;
    size_t info_size;
    const void *resident;
    uint64_t data_size;
    uint32_t max_size;
    int nonresident;
    pocketzip_ntfs_read_fn read;
    void *opaque;
};
struct pocketzip_ntfs_wsl_perm {
    uint32_t uid, gid, mode, device;
    int present;
};
int pocketzip_ntfs_attribute_limits(const void *, size_t, uint32_t *, uint64_t *);
int pocketzip_ntfs_wsl_read(const struct pocketzip_ntfs_ea_input *, struct pocketzip_ntfs_wsl_perm *);
typedef int (*pocketzip_ntfs_ea_visit_fn)(void *, const char *, size_t, const void *, size_t);
int pocketzip_ntfs_ea_visit(const struct pocketzip_ntfs_ea_input *, pocketzip_ntfs_ea_visit_fn,
                           void *);
#ifdef __cplusplus
}
#endif
#endif
