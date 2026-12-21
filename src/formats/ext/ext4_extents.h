// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2003-2006, Cluster File Systems, Inc, info@clusterfs.com
 * Written by Alex Tomas <alex@clusterfs.com>
 */

#ifndef POCKETZIP_EXT4_EXTENTS_H
#define POCKETZIP_EXT4_EXTENTS_H
struct ext4_extent_tail {
    __le32 et_checksum; /* crc32c(uuid+inum+extent_block) */
};

struct ext4_extent {
    __le32 ee_block;    /* first logical block extent covers */
    __le16 ee_len;      /* number of blocks covered by extent */
    __le16 ee_start_hi; /* high 16 bits of physical block */
    __le32 ee_start_lo; /* low 32 bits of physical block */
};

struct ext4_extent_idx {
    __le32 ei_block;   /* index covers logical blocks from 'block' */
    __le32 ei_leaf_lo; /* pointer to the physical block of the next *
                        * level. leaf or next index could be there */
    __le16 ei_leaf_hi; /* high 16 bits of physical block */
    __u16 ei_unused;
};

struct ext4_extent_header {
    __le16 eh_magic;      /* probably will support different formats */
    __le16 eh_entries;    /* number of valid entries */
    __le16 eh_max;        /* capacity of store in entries */
    __le16 eh_depth;      /* has tree real underlying blocks? */
    __le32 eh_generation; /* generation of the tree */
};

#define EXT4_EXTENT_TAIL_OFFSET(hdr)                                                               \
    (sizeof(struct ext4_extent_header) + sizeof(struct ext4_extent) * le16_to_cpu((hdr)->eh_max))
static inline struct ext4_extent_tail *find_ext4_extent_tail(struct ext4_extent_header *eh) {
    return (struct ext4_extent_tail *)((char *)eh + EXT4_EXTENT_TAIL_OFFSET(eh));
}
struct ext4_ext_path {
    ext4_fsblk_t p_block;
    __u16 p_depth;
    __u16 p_maxdepth;
    struct ext4_extent *p_ext;
    struct ext4_extent_idx *p_idx;
    struct ext4_extent_header *p_hdr;
    struct buffer_head *p_bh;
};

#define EXT_INIT_MAX_LEN (1U << 15)
#define EXT4_MAX_EXTENT_DEPTH 5
#define EXT_LAST_INDEX(hdr) (EXT_FIRST_INDEX(hdr) + le16_to_cpu((hdr)->eh_entries) - 1)
static inline struct ext4_extent_header *ext_block_hdr(struct buffer_head *bh) {
    return (struct ext4_extent_header *)bh->b_data;
}
static inline int ext4_ext_is_unwritten(struct ext4_extent *ext) {
    /* Extent with ee_len of 0x8000 is treated as an initialized extent */
    return (le16_to_cpu(ext->ee_len) > EXT_INIT_MAX_LEN);
}
static inline int ext4_ext_get_actual_len(struct ext4_extent *ext) {
    return (le16_to_cpu(ext->ee_len) <= EXT_INIT_MAX_LEN
                ? le16_to_cpu(ext->ee_len)
                : (le16_to_cpu(ext->ee_len) - EXT_INIT_MAX_LEN));
}

#define EXT4_EXT_MAGIC cpu_to_le16(0xf30a)
#define EXT_FIRST_EXTENT(eh)                                                                       \
    ((struct ext4_extent *)((char *)(eh) + sizeof(struct ext4_extent_header)))
#define EXT_FIRST_INDEX(eh)                                                                        \
    ((struct ext4_extent_idx *)((char *)(eh) + sizeof(struct ext4_extent_header)))
static inline struct ext4_extent_header *ext_inode_hdr(struct inode *inode) {
    return (struct ext4_extent_header *)EXT4_I(inode)->i_data;
}

static inline unsigned short ext_depth(struct inode *inode) {
    return le16_to_cpu(ext_inode_hdr(inode)->eh_depth);
}

static inline ext4_fsblk_t ext4_ext_pblock(struct ext4_extent *ex) {
    ext4_fsblk_t block;

    block = le32_to_cpu(ex->ee_start_lo);
    block |= ((ext4_fsblk_t)le16_to_cpu(ex->ee_start_hi) << 31) << 1;
    return block;
}

static inline ext4_fsblk_t ext4_idx_pblock(struct ext4_extent_idx *ix) {
    ext4_fsblk_t block;

    block = le32_to_cpu(ix->ei_leaf_lo);
    block |= ((ext4_fsblk_t)le16_to_cpu(ix->ei_leaf_hi) << 31) << 1;
    return block;
}

#endif
