// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_NTFS_DIRECTORY_H
#define POCKETZIP_NTFS_DIRECTORY_H
#include "formats/ntfs/ntfssecurity.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef int (*pocketzip_ntfs_directory_emit_fn)(void *, uint64_t, const void *, size_t);
struct pocketzip_ntfs_directory_input {
    const void *root;
    size_t root_size;
    uint64_t bitmap_size, bitmap_valid, allocation_size, parent_ref;
    unsigned cluster_bits;
    pocketzip_ntfs_security_read_fn read;
    pocketzip_ntfs_directory_emit_fn emit;
    void *opaque;
};
int pocketzip_ntfs_directory_read(const struct pocketzip_ntfs_directory_input *);
#ifdef __cplusplus
}
#endif
#endif
