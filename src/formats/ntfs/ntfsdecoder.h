// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_NTFS_DECODER_H
#define POCKETZIP_NTFS_DECODER_H
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#ifndef EOPNOTSUPP
#define EOPNOTSUPP 95
#endif
#ifdef __cplusplus
extern "C" {
#endif
int pocketzip_ntfs_lznt(const void *, size_t, void *, size_t);
int pocketzip_ntfs_mft_fixup(void *, size_t);
typedef int (*pocketzip_ntfs_read_fn)(void *, uint64_t, void *, size_t);
struct pocketzip_ntfs_wof;
struct pocketzip_ntfs_wof *pocketzip_ntfs_wof_create(uint64_t file_size, uint64_t ads_size,
                                                   unsigned frame_bits, pocketzip_ntfs_read_fn,
                                                   void *);
void pocketzip_ntfs_wof_destroy(struct pocketzip_ntfs_wof *);
int pocketzip_ntfs_wof_read_frame(struct pocketzip_ntfs_wof *, uint64_t frame, void *output);
struct pocketzip_ntfs_list_entry {
    uint64_t ref, vcn;
    uint32_t type;
    uint16_t id;
    uint8_t name_len;
    const void *name;
};
int pocketzip_ntfs_list_next(const void *, size_t, size_t *cursor,
                            struct pocketzip_ntfs_list_entry *);
int pocketzip_ntfs_list_find_unnamed(const void *, size_t, uint32_t,
                                    struct pocketzip_ntfs_list_entry *);
#ifdef __cplusplus
}
#endif
#endif
