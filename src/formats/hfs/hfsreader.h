// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_HFS_READER_H
#define POCKETZIP_HFS_READER_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
int pocketzip_hfsplus_name(const void *big_endian, unsigned length, int xattr, uint16_t *output,
                          unsigned *output_length);
int pocketzip_hfsplus_compare(const void *name_a, const void *name_b, int binary);
int pocketzip_hfsplus_private_name(const void *name, int binary);
int64_t pocketzip_hfsplus_time(uint32_t timestamp);
struct hfsplus_wd {
    uint32_t ablk_size;
    uint16_t ablk_start, embed_start, embed_count;
    int unprotected;
};
int hfsplus_read_mdb(const unsigned char *, struct hfsplus_wd *);
int pocketzip_hfsplus_volume_version(uint16_t);
struct pocketzip_hfsplus_permissions {
    uint32_t owner, group;
    uint16_t mode;
    uint8_t rootflags, userflags;
};
int hfsplus_get_perms(const void *permissions, int directory, uint32_t uid, uint32_t gid,
                      uint16_t umask, struct pocketzip_hfsplus_permissions *result);
struct pocketzip_hfsplus_inode {
    struct pocketzip_hfsplus_permissions permissions;
    uint32_t links, device_major, device_minor;
};
int hfsplus_cat_read_inode(const void *permissions, int directory,
                           struct pocketzip_hfsplus_inode *result);
int hfsplus_brec_read_cat(const void *record, size_t length);
int hfsplus_getxattr_finder_info(const void *record, size_t length, void *value, size_t size);
int pocketzip_hfsplus_inline_xattr(const void *record, size_t length, const uint8_t **value);
struct pocketzip_hfsplus_record {
    uint32_t id, parent, creation, special, file_type, creator;
    int is_directory;
};
typedef int (*pocketzip_hfsplus_lookup_fn)(void *, uint32_t, const char *,
                                          struct pocketzip_hfsplus_record *, unsigned *);
int hfsplus_lookup(struct pocketzip_hfsplus_record entry, unsigned source, uint32_t hidden_id,
                   uint32_t hidden_creation, uint32_t root_creation,
                   pocketzip_hfsplus_lookup_fn lookup, void *context, unsigned *resolved);
#ifdef __cplusplus
}
#endif
#endif
