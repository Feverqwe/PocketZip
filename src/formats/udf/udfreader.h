// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_UDF_READER_H
#define POCKETZIP_UDF_READER_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef int (*pocketzip_udf_read)(void *, uint16_t, uint32_t, void *, size_t);
typedef int (*pocketzip_udf_extent)(void *, unsigned, uint32_t, uint32_t, uint16_t);
struct pocketzip_udf_sparing;
struct pocketzip_udf_virtual;
struct pocketzip_udf_metadata;
struct pocketzip_udf_cached_inode;
typedef struct pocketzip_udf_cached_inode *(*pocketzip_udf_iget)(void *, uint32_t);
typedef uint32_t (*pocketzip_udf_inode_block)(void *, uint16_t, uint32_t);
struct pocketzip_udf_cached_inode *pocketzip_udf_inode_create(void);
void pocketzip_udf_inode_free(struct pocketzip_udf_cached_inode *);
#define UDF_TYPE1_MAP15 0x1511U
#define UDF_VIRTUAL_MAP15 0x1512U
#define UDF_VIRTUAL_MAP20 0x2012U
#define UDF_SPARABLE_MAP15 0x1522U
#define UDF_METADATA_MAP25 0x2511U
struct pocketzip_udf_map {
    uint32_t kind, metadata_file;
    uint16_t volume_sequence, partition_number;
    /* bytes is the available raw prefix, independent of the on-disk map length. */
    uint8_t type, bytes;
    uint8_t data[64];
};
int pocketzip_udf_maps(const void *, uint32_t, struct pocketzip_udf_map **, uint32_t *, uint32_t *);
void pocketzip_udf_maps_free(struct pocketzip_udf_map *);
void pocketzip_udf_map_indices(const struct pocketzip_udf_map *, uint32_t, uint16_t, uint32_t *,
                              uint32_t *);
struct pocketzip_udf_inode {
    uint32_t mode, uid, gid, links, device_major, device_minor, hidden;
};
struct pocketzip_udf_time {
    int64_t seconds;
    uint32_t nanoseconds;
};
void pocketzip_udf_stamp(const void *, struct pocketzip_udf_time *);
struct pocketzip_udf_file {
    uint64_t size;
    uint16_t partition;
    unsigned inline_data;
    const void *data;
    void *handle;
    uint32_t block, allocation_size;
    unsigned allocation_type, extended, unallocated;
    const void *allocation_data;
};
struct pocketzip_udf_directory;
struct pocketzip_udf_entry {
    uint8_t flags, name_size;
    const void *icb, *name;
};
int pocketzip_udf_directory_open(void *, pocketzip_udf_read, uint32_t, uint32_t,
                                const struct pocketzip_udf_file *, struct pocketzip_udf_directory **);
/* Entry pointers remain valid until the next call or directory_free. */
int pocketzip_udf_directory_next(struct pocketzip_udf_directory *, struct pocketzip_udf_entry *);
void pocketzip_udf_directory_free(struct pocketzip_udf_directory *);
typedef int (*pocketzip_udf_open_file)(void *, uint16_t, uint32_t, struct pocketzip_udf_file *);
typedef int (*pocketzip_udf_read_file)(void *, uint32_t, void *, size_t);
typedef void (*pocketzip_udf_close_file)(void *);
typedef int (*pocketzip_udf_status)(void *);
typedef int (*pocketzip_udf_descriptor)(void *, uint16_t, uint32_t, const void *, size_t, uint32_t *,
                                       uint32_t);
typedef void (*pocketzip_udf_reset)(void *);
struct pocketzip_udf_discovery {
    uint32_t block_size, last_block, anchor_block, flags;
    unsigned seen_anchor;
};
int pocketzip_udf_discover(void *, pocketzip_udf_read, pocketzip_udf_descriptor, pocketzip_udf_reset,
                          pocketzip_udf_status, uint64_t, struct pocketzip_udf_discovery *);
int pocketzip_udf_probe(const void *, size_t);
int pocketzip_udf_fileset(void *, pocketzip_udf_read, uint32_t, uint16_t, uint32_t, void *);
int pocketzip_udf_filename(const void *, int, void *, int);
int pocketzip_udf_dstring(const void *, int, void *, int);
int pocketzip_udf_symlink(void *, int, void *, int);
int pocketzip_udf_metadata_create(void *, pocketzip_udf_open_file, pocketzip_udf_read,
                                 pocketzip_udf_close_file, pocketzip_udf_status, uint32_t, uint32_t,
                                 uint16_t, uint16_t, const void *, struct pocketzip_udf_metadata **);
void pocketzip_udf_metadata_free(struct pocketzip_udf_metadata *);
int pocketzip_udf_metadata_map(struct pocketzip_udf_metadata *, uint32_t, uint32_t, uint16_t *,
                              uint32_t *);
int pocketzip_udf_virtual_create(void *, pocketzip_udf_open_file, pocketzip_udf_read_file,
                                pocketzip_udf_close_file, uint32_t, uint32_t, uint64_t, uint32_t,
                                uint32_t, uint16_t, uint16_t, int, struct pocketzip_udf_virtual **);
void pocketzip_udf_virtual_free(struct pocketzip_udf_virtual *);
int pocketzip_udf_virtual_map(struct pocketzip_udf_virtual *, uint32_t, uint32_t, uint16_t *,
                             uint32_t *);
int pocketzip_udf_sparing_create(void *, pocketzip_udf_read, uint32_t, uint32_t, const void *,
                                struct pocketzip_udf_sparing **);
void pocketzip_udf_sparing_free(struct pocketzip_udf_sparing *);
void pocketzip_udf_sparing_root(struct pocketzip_udf_sparing *, uint32_t);
int pocketzip_udf_partition(void *, pocketzip_udf_open_file, pocketzip_udf_close_file, uint32_t,
                           uint32_t, uint32_t, uint32_t, const void *, uint32_t *);
int pocketzip_udf_sparing_span(const struct pocketzip_udf_sparing *, uint32_t, uint32_t *,
                              uint32_t *);
int pocketzip_udf_icb(void *, pocketzip_udf_read, pocketzip_udf_iget, pocketzip_udf_inode_block,
                     uint32_t, const uint32_t *, uint32_t, uint16_t *, uint32_t *, void *, int,
                     struct pocketzip_udf_inode *);
int pocketzip_udf_extents(void *, pocketzip_udf_read, pocketzip_udf_extent, uint32_t, uint32_t,
                         uint16_t, unsigned, int, const void *, uint32_t, uint64_t, uint32_t);
#ifdef __cplusplus
}
#endif
#endif
