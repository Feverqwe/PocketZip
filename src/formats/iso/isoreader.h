// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_ISO_READER_H
#define POCKETZIP_ISO_READER_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct timespec64 {
    int64_t tv_sec;
    long tv_nsec;
};
struct super_block;
#define POCKETZIP_ISO_MAX_SECTIONS 101
struct pocketzip_iso_section {
    uint64_t block;
    uint32_t size;
    unsigned char gap;
};
struct timespec64 pocketzip_iso_date(unsigned char *);
struct timespec64 pocketzip_iso_long_date(unsigned char *);
struct pocketzip_iso_inode {
    struct super_block *i_sb;
    unsigned i_blkbits;
    uint32_t i_mode, i_nlink, i_uid, i_gid, i_rdev;
    uint64_t i_size, i_blocks;
    struct timespec64 atime, mtime, ctime;
    unsigned long i_iget5_block, i_iget5_offset;
    uint32_t i_first_extent;
    uint32_t i_section_size;
    unsigned long i_next_section_block, i_next_section_offset;
    unsigned char i_file_format, i_format_parm[3];
};
struct pocketzip_iso_state {
    int rock, rock_offset, nocompress, cruft;
    uint32_t block_size, volume_blocks;
    void *context;
    int (*read)(void *, uint64_t, void *, size_t);
    int (*relocate)(void *, uint32_t, struct pocketzip_iso_inode *);
};
struct pocketzip_iso_record {
    const unsigned char *system_use;
    size_t system_use_size;
    unsigned char date[7];
    unsigned char flags;
    uint64_t size, block;
    unsigned long record_block, record_offset;
};
int pocketzip_iso_rock(struct pocketzip_iso_state *, const struct pocketzip_iso_record *,
                      int relocated, struct pocketzip_iso_inode *, char name[256], char link[4096]);
int pocketzip_iso_relocated(struct pocketzip_iso_state *, uint32_t, struct pocketzip_iso_inode *);
int pocketzip_iso_rock_name(struct pocketzip_iso_state *, const struct pocketzip_iso_record *,
                           char[256]);
int pocketzip_iso_directory(struct pocketzip_iso_state *, uint32_t, struct pocketzip_iso_inode *,
                           struct pocketzip_iso_section *, unsigned *);
int isofs_fill_super(struct pocketzip_iso_state *, int, int, int, uint32_t);
#ifdef __cplusplus
}
#endif
#endif
