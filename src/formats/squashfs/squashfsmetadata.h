// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef POCKETZIP_SQUASHFS_METADATA_H
#define POCKETZIP_SQUASHFS_METADATA_H
#include "formats/squashfs/squashfsdecoder.h"
#ifdef __cplusplus
extern "C" {
#endif
struct pocketzip_squashfs_metadata;
struct pocketzip_squashfs_file;
uint32_t pocketzip_squashfs_decode_device(uint32_t device);
enum {
    POCKETZIP_SQUASHFS_XATTR_UNAVAILABLE = 1,
    POCKETZIP_SQUASHFS_IDS_UNAVAILABLE = 2,
    POCKETZIP_SQUASHFS_EXPORT_UNAVAILABLE = 4,
    POCKETZIP_SQUASHFS_FRAGMENTS_UNAVAILABLE = 8
};
// The caller supplies a validated v4 superblock size and retains callback state
// until destroy. Metadata callbacks are serialized through this reader.
// Decode one metadata block: size is capacity on input and actual size on output;
// next is the absolute next block position. Return zero or a negative error.
typedef int (*pocketzip_squashfs_read_meta)(void *, uint64_t, void *, unsigned *, uint64_t *);
// Independent bounded blocklist reader. No ancillary tables are loaded.
int pocketzip_squashfs_file_create(uint64_t bytes_used, uint64_t inode_table,
                                  uint64_t directory_table, unsigned block_size, uint64_t reference,
                                  unsigned header_size, uint64_t file_size, uint64_t block_count,
                                  uint64_t data_start, unsigned inode_number,
                                  pocketzip_squashfs_read_meta, void *,
                                  struct pocketzip_squashfs_file **);
void pocketzip_squashfs_file_destroy(struct pocketzip_squashfs_file *);
int pocketzip_squashfs_file_block(struct pocketzip_squashfs_file *, uint64_t index, uint64_t *start,
                                 unsigned *size);
int pocketzip_squashfs_metadata_create(uint64_t bytes_used, pocketzip_squashfs_read,
                                      pocketzip_squashfs_read_meta, void *,
                                      struct pocketzip_squashfs_metadata **,
                                      uint64_t *directory_end);
void pocketzip_squashfs_metadata_destroy(struct pocketzip_squashfs_metadata *);
// Read exactly size bytes through the native metadata cursor, within directory
// table bounds. Partial field output on failure must be discarded by the caller.
int pocketzip_squashfs_directory_read(struct pocketzip_squashfs_metadata *, uint64_t *block,
                                     unsigned *offset, void *, unsigned size);
int pocketzip_squashfs_inode_read(struct pocketzip_squashfs_metadata *, uint64_t *block,
                                 unsigned *offset, void *, unsigned size);
// Copy a complete single-block inode table only if it is already cached.
unsigned pocketzip_squashfs_cached_inodes(struct pocketzip_squashfs_metadata *, void *, unsigned);
unsigned pocketzip_squashfs_unavailable_tables(const struct pocketzip_squashfs_metadata *);
int pocketzip_squashfs_id(struct pocketzip_squashfs_metadata *, unsigned, unsigned *);
int pocketzip_squashfs_fragment(struct pocketzip_squashfs_metadata *, unsigned, uint64_t *,
                               unsigned *);
int pocketzip_squashfs_inode(struct pocketzip_squashfs_metadata *, unsigned, uint64_t *);
int pocketzip_squashfs_validate_xattrs(struct pocketzip_squashfs_metadata *, unsigned);
typedef int (*pocketzip_squashfs_xattr_emit)(void *, const char *, const void *, size_t);
// Names/values are borrowed during emit; nonzero stops and is returned unchanged.
// Unreadable values are omitted, with a negative final result for the incomplete
// set. Allocation failure and cancellation stop immediately.
int pocketzip_squashfs_visit_xattrs(struct pocketzip_squashfs_metadata *, unsigned,
                                   pocketzip_squashfs_xattr_emit, void *);
int pocketzip_squashfs_xattrs(struct pocketzip_squashfs_metadata *, unsigned, char *, size_t);
int pocketzip_squashfs_xattr(struct pocketzip_squashfs_metadata *, unsigned, const char *, void *,
                            size_t);
#ifdef __cplusplus
}
#endif
#endif
