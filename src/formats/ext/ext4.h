// SPDX-License-Identifier: GPL-2.0
/*
 *  ext4.h
 *
 * Copyright (C) 1992, 1993, 1994, 1995
 * Remy Card (card@masi.ibp.fr)
 * Laboratoire MASI - Institut Blaise Pascal
 * Universite Pierre et Marie Curie (Paris VI)
 *
 *  from
 *
 *  linux/include/linux/minix_fs.h
 *
 *  Copyright (C) 1991, 1992  Linus Torvalds
 */

#ifndef POCKETZIP_EXT4_DISK_H
#define POCKETZIP_EXT4_DISK_H
#include "formats/ext/userspace.h"
#define MAX_LFS_FILESIZE INT64_MAX
loff_t ext4_max_size(int blkbits, int has_huge_files);
int ext4_get_context(struct inode *, void *, size_t);
#define EXT4_N_BLOCKS 15
#define EXT4_LABEL_MAX 16
#define EXT4_NAME_LEN 255
#define EXT4_FT_MAX 8
#define EXT4_OS_HURD 1
#define EXT4_FEATURE_INCOMPAT_FILETYPE 0x0002
#define EXT4_FEATURE_INCOMPAT_RECOVER 0x0004
#define EXT4_FEATURE_INCOMPAT_META_BG 0x0010
#define EXT4_FEATURE_INCOMPAT_EXTENTS 0x0040
#define EXT4_FEATURE_INCOMPAT_64BIT 0x0080
#define EXT4_FEATURE_INCOMPAT_MMP 0x0100
#define EXT4_FEATURE_INCOMPAT_FLEX_BG 0x0200
#define EXT4_FEATURE_INCOMPAT_EA_INODE 0x0400
#define EXT4_FEATURE_INCOMPAT_CSUM_SEED 0x2000
#define EXT4_FEATURE_INCOMPAT_LARGEDIR 0x4000
#define EXT4_FEATURE_INCOMPAT_INLINE_DATA 0x8000
#define EXT4_FEATURE_INCOMPAT_ENCRYPT 0x10000
#define EXT4_FEATURE_INCOMPAT_CASEFOLD 0x20000
#define EXT4_FEATURE_INCOMPAT_SUPP                                                                 \
    (EXT4_FEATURE_INCOMPAT_FILETYPE | EXT4_FEATURE_INCOMPAT_RECOVER |                              \
     EXT4_FEATURE_INCOMPAT_META_BG | EXT4_FEATURE_INCOMPAT_EXTENTS | EXT4_FEATURE_INCOMPAT_64BIT | \
     EXT4_FEATURE_INCOMPAT_FLEX_BG | EXT4_FEATURE_INCOMPAT_EA_INODE | EXT4_FEATURE_INCOMPAT_MMP |  \
     EXT4_FEATURE_INCOMPAT_INLINE_DATA | EXT4_FEATURE_INCOMPAT_ENCRYPT |                           \
     EXT4_FEATURE_INCOMPAT_CASEFOLD | EXT4_FEATURE_INCOMPAT_CSUM_SEED |                            \
     EXT4_FEATURE_INCOMPAT_LARGEDIR)
struct ext4_group_desc {
    __le32 bg_block_bitmap_lo;      /* Blocks bitmap block */
    __le32 bg_inode_bitmap_lo;      /* Inodes bitmap block */
    __le32 bg_inode_table_lo;       /* Inodes table block */
    __le16 bg_free_blocks_count_lo; /* Free blocks count */
    __le16 bg_free_inodes_count_lo; /* Free inodes count */
    __le16 bg_used_dirs_count_lo;   /* Directories count */
    __le16 bg_flags;                /* EXT4_BG_flags (INODE_UNINIT, etc) */
    __le32 bg_exclude_bitmap_lo;    /* Exclude bitmap for snapshots */
    __le16 bg_block_bitmap_csum_lo; /* crc32c(s_uuid+grp_num+bbitmap) LE */
    __le16 bg_inode_bitmap_csum_lo; /* crc32c(s_uuid+grp_num+ibitmap) LE */
    __le16 bg_itable_unused_lo;     /* Unused inodes count */
    __le16 bg_checksum;             /* crc16(sb_uuid+group+desc) */
    __le32 bg_block_bitmap_hi;      /* Blocks bitmap block MSB */
    __le32 bg_inode_bitmap_hi;      /* Inodes bitmap block MSB */
    __le32 bg_inode_table_hi;       /* Inodes table block MSB */
    __le16 bg_free_blocks_count_hi; /* Free blocks count MSB */
    __le16 bg_free_inodes_count_hi; /* Free inodes count MSB */
    __le16 bg_used_dirs_count_hi;   /* Directories count MSB */
    __le16 bg_itable_unused_hi;     /* Unused inodes count MSB */
    __le32 bg_exclude_bitmap_hi;    /* Exclude bitmap block MSB */
    __le16 bg_block_bitmap_csum_hi; /* crc32c(s_uuid+grp_num+bbitmap) BE */
    __le16 bg_inode_bitmap_csum_hi; /* crc32c(s_uuid+grp_num+ibitmap) BE */
    __u32 bg_reserved;
};

struct ext4_inode {
    __le16 i_mode;        /* File mode */
    __le16 i_uid;         /* Low 16 bits of Owner Uid */
    __le32 i_size_lo;     /* Size in bytes */
    __le32 i_atime;       /* Access time */
    __le32 i_ctime;       /* Inode Change time */
    __le32 i_mtime;       /* Modification time */
    __le32 i_dtime;       /* Deletion Time */
    __le16 i_gid;         /* Low 16 bits of Group Id */
    __le16 i_links_count; /* Links count */
    __le32 i_blocks_lo;   /* Blocks count */
    __le32 i_flags;       /* File flags */
    union {
        struct {
            __le32 l_i_version;
        } linux1;
        struct {
            __u32 h_i_translator;
        } hurd1;
        struct {
            __u32 m_i_reserved1;
        } masix1;
    } osd1;                        /* OS dependent 1 */
    __le32 i_block[EXT4_N_BLOCKS]; /* Pointers to blocks */
    __le32 i_generation;           /* File version (for NFS) */
    __le32 i_file_acl_lo;          /* File ACL */
    __le32 i_size_high;
    __le32 i_obso_faddr; /* Obsoleted fragment address */
    union {
        struct {
            __le16 l_i_blocks_high; /* were l_i_reserved1 */
            __le16 l_i_file_acl_high;
            __le16 l_i_uid_high;    /* these 2 fields */
            __le16 l_i_gid_high;    /* were reserved2[0] */
            __le16 l_i_checksum_lo; /* crc32c(uuid+inum+inode) LE */
            __le16 l_i_reserved;
        } linux2;
        struct {
            __le16 h_i_reserved1; /* Obsoleted fragment number/size which are removed in ext4 */
            __u16 h_i_mode_high;
            __u16 h_i_uid_high;
            __u16 h_i_gid_high;
            __u32 h_i_author;
        } hurd2;
        struct {
            __le16 h_i_reserved1; /* Obsoleted fragment number/size which are removed in ext4 */
            __le16 m_i_file_acl_high;
            __u32 m_i_reserved2[2];
        } masix2;
    } osd2; /* OS dependent 2 */
    __le16 i_extra_isize;
    __le16 i_checksum_hi;  /* crc32c(uuid+inum+inode) BE */
    __le32 i_ctime_extra;  /* extra Change time      (nsec << 2 | epoch) */
    __le32 i_mtime_extra;  /* extra Modification time(nsec << 2 | epoch) */
    __le32 i_atime_extra;  /* extra Access time      (nsec << 2 | epoch) */
    __le32 i_crtime;       /* File Creation time */
    __le32 i_crtime_extra; /* extra FileCreationtime (nsec << 2 | epoch) */
    __le32 i_version_hi;   /* high 32 bits for 64-bit version */
    __le32 i_projid;       /* Project ID */
};

struct ext4_super_block {
    /*00*/ __le32 s_inodes_count;      /* Inodes count */
    __le32 s_blocks_count_lo;          /* Blocks count */
    __le32 s_r_blocks_count_lo;        /* Reserved blocks count */
    __le32 s_free_blocks_count_lo;     /* Free blocks count */
    /*10*/ __le32 s_free_inodes_count; /* Free inodes count */
    __le32 s_first_data_block;         /* First Data Block */
    __le32 s_log_block_size;           /* Block size */
    __le32 s_log_cluster_size;         /* Allocation cluster size */
    /*20*/ __le32 s_blocks_per_group;  /* # Blocks per group */
    __le32 s_clusters_per_group;       /* # Clusters per group */
    __le32 s_inodes_per_group;         /* # Inodes per group */
    __le32 s_mtime;                    /* Mount time */
    /*30*/ __le32 s_wtime;             /* Write time */
    __le16 s_mnt_count;                /* Mount count */
    __le16 s_max_mnt_count;            /* Maximal mount count */
    __le16 s_magic;                    /* Magic signature */
    __le16 s_state;                    /* File system state */
    __le16 s_errors;                   /* Behaviour when detecting errors */
    __le16 s_minor_rev_level;          /* minor revision level */
    /*40*/ __le32 s_lastcheck;         /* time of last check */
    __le32 s_checkinterval;            /* max. time between checks */
    __le32 s_creator_os;               /* OS */
    __le32 s_rev_level;                /* Revision level */
    /*50*/ __le16 s_def_resuid;        /* Default uid for reserved blocks */
    __le16 s_def_resgid;               /* Default gid for reserved blocks */
    /*
     * These fields are for EXT4_DYNAMIC_REV superblocks only.
     *
     * Note: the difference between the compatible feature set and
     * the incompatible feature set is that if there is a bit set
     * in the incompatible feature set that the kernel doesn't
     * know about, it should refuse to mount the filesystem.
     *
     * e2fsck's requirements are more strict; if it doesn't know
     * about a feature in either the compatible or incompatible
     * feature set, it must abort and not try to meddle with
     * things it doesn't understand...
     */
    __le32 s_first_ino;                                    /* First non-reserved inode */
    __le16 s_inode_size;                                   /* size of inode structure */
    __le16 s_block_group_nr;                               /* block group # of this superblock */
    __le32 s_feature_compat;                               /* compatible feature set */
    /*60*/ __le32 s_feature_incompat;                      /* incompatible feature set */
    __le32 s_feature_ro_compat;                            /* readonly-compatible feature set */
    /*68*/ __u8 s_uuid[16];                                /* 128-bit uuid for volume */
    /*78*/ char s_volume_name[EXT4_LABEL_MAX] __nonstring; /* volume name */
    /*88*/ char s_last_mounted[64] __nonstring;            /* directory where last mounted */
    /*C8*/ __le32 s_algorithm_usage_bitmap;                /* For compression */
    /*
     * Performance hints.  Directory preallocation should only
     * happen if the EXT4_FEATURE_COMPAT_DIR_PREALLOC flag is on.
     */
    __u8 s_prealloc_blocks;         /* Nr of blocks to try to preallocate*/
    __u8 s_prealloc_dir_blocks;     /* Nr to preallocate for dirs */
    __le16 s_reserved_gdt_blocks;   /* Per group desc for online growth */
                                    /*
                                     * Journaling support valid if EXT4_FEATURE_COMPAT_HAS_JOURNAL set.
                                     */
    /*D0*/ __u8 s_journal_uuid[16]; /* uuid of journal superblock */
    /*E0*/ __le32 s_journal_inum;   /* inode number of journal file */
    __le32 s_journal_dev;           /* device number of journal file */
    __le32 s_last_orphan;           /* start of list of inodes to delete */
    __le32 s_hash_seed[4];          /* HTREE hash seed */
    __u8 s_def_hash_version;        /* Default hash version to use */
    __u8 s_jnl_backup_type;
    __le16 s_desc_size; /* size of group descriptor */
    /*100*/ __le32 s_default_mount_opts;
    __le32 s_first_meta_bg;           /* First metablock block group */
    __le32 s_mkfs_time;               /* When the filesystem was created */
    __le32 s_jnl_blocks[17];          /* Backup of the journal inode */
                                      /* 64bit support valid if EXT4_FEATURE_INCOMPAT_64BIT */
    /*150*/ __le32 s_blocks_count_hi; /* Blocks count */
    __le32 s_r_blocks_count_hi;       /* Reserved blocks count */
    __le32 s_free_blocks_count_hi;    /* Free blocks count */
    __le16 s_min_extra_isize;         /* All inodes have at least # bytes */
    __le16 s_want_extra_isize;        /* New inodes should reserve # bytes */
    __le32 s_flags;                   /* Miscellaneous flags */
    __le16 s_raid_stride;             /* RAID stride */
    __le16 s_mmp_update_interval;     /* # seconds to wait in MMP checking */
    __le64 s_mmp_block;               /* Block for multi-mount protection */
    __le32 s_raid_stripe_width;       /* blocks on all data disks (N*stride)*/
    __u8 s_log_groups_per_flex;       /* FLEX_BG group size */
    __u8 s_checksum_type;             /* metadata checksum algorithm used */
    __u8 s_encryption_level;          /* versioning level for encryption */
    __u8 s_reserved_pad;              /* Padding to next 32bits */
    __le64 s_kbytes_written;          /* nr of lifetime kilobytes written */
    __le32 s_snapshot_inum;           /* Inode number of active snapshot */
    __le32 s_snapshot_id;             /* sequential ID of active snapshot */
    __le64 s_snapshot_r_blocks_count; /* reserved blocks for active
                                         snapshot's future use */
    __le32 s_snapshot_list;           /* inode number of the head of the
                                         on-disk snapshot list */
#define EXT4_S_ERR_START offsetof(struct ext4_super_block, s_error_count)
    __le32 s_error_count;                    /* number of fs errors */
    __le32 s_first_error_time;               /* first time an error happened */
    __le32 s_first_error_ino;                /* inode involved in first error */
    __le64 s_first_error_block;              /* block involved of first error */
    __u8 s_first_error_func[32] __nonstring; /* function where the error happened */
    __le32 s_first_error_line;               /* line number where error happened */
    __le32 s_last_error_time;                /* most recent time of an error */
    __le32 s_last_error_ino;                 /* inode involved in last error */
    __le32 s_last_error_line;                /* line number where error happened */
    __le64 s_last_error_block;               /* block involved of last error */
    __u8 s_last_error_func[32] __nonstring;  /* function where the error happened */
#define EXT4_S_ERR_END offsetof(struct ext4_super_block, s_mount_opts)
    __u8 s_mount_opts[64];
    __le32 s_usr_quota_inum;    /* inode for tracking user quota */
    __le32 s_grp_quota_inum;    /* inode for tracking group quota */
    __le32 s_overhead_clusters; /* overhead blocks/clusters in fs */
    __le32 s_backup_bgs[2];     /* groups with sparse_super2 SBs */
    __u8 s_encrypt_algos[4];    /* Encryption algorithms in use  */
    __u8 s_encrypt_pw_salt[16]; /* Salt used for string2key algorithm */
    __le32 s_lpf_ino;           /* Location of the lost+found inode */
    __le32 s_prj_quota_inum;    /* inode for tracking project quota */
    __le32 s_checksum_seed;     /* crc32c(uuid) if csum_seed set */
    __u8 s_wtime_hi;
    __u8 s_mtime_hi;
    __u8 s_mkfs_time_hi;
    __u8 s_lastcheck_hi;
    __u8 s_first_error_time_hi;
    __u8 s_last_error_time_hi;
    __u8 s_first_error_errcode;
    __u8 s_last_error_errcode;
    __le16 s_encoding;         /* Filename charset encoding */
    __le16 s_encoding_flags;   /* Filename charset encoding flags */
    __le32 s_orphan_file_inum; /* Inode for tracking orphan inodes */
    __le16 s_def_resuid_hi;
    __le16 s_def_resgid_hi;
    __le32 s_reserved[93]; /* Padding to the end of the block */
    __le32 s_checksum;     /* crc32c(superblock) */
};

struct ext4_dir_entry {
    __le32 inode;             /* Inode number */
    __le16 rec_len;           /* Directory entry length */
    __le16 name_len;          /* Name length */
    char name[EXT4_NAME_LEN]; /* File name */
};

struct ext4_dir_entry_hash {
    __le32 hash;
    __le32 minor_hash;
};

struct ext4_dir_entry_2 {
    __le32 inode;             /* Inode number */
    __le16 rec_len;           /* Directory entry length */
    __u8 name_len;            /* Name length */
    __u8 file_type;           /* See file type macros EXT4_FT_* below */
    char name[EXT4_NAME_LEN]; /* File name */
};

struct ext4_dir_entry_tail {
    __le32 det_reserved_zero1; /* Pretend to be unused */
    __le16 det_rec_len;        /* 12 */
    __u8 det_reserved_zero2;   /* Zero name length */
    __u8 det_reserved_ft;      /* 0xDE, fake file type */
    __le32 det_checksum;       /* crc32c(uuid+inum+dirblock) */
};

#define EXT4_BG_INODE_BITMAP_CSUM_HI_END                                                           \
    (offsetof(struct ext4_group_desc, bg_inode_bitmap_csum_hi) + sizeof(__le16))
#define EXT4_BG_BLOCK_BITMAP_CSUM_HI_END                                                           \
    (offsetof(struct ext4_group_desc, bg_block_bitmap_csum_hi) + sizeof(__le16))
#define EXT4_EPOCH_BITS 2
#define EXT4_EPOCH_MASK ((1 << EXT4_EPOCH_BITS) - 1)
#define EXT4_NSEC_MASK (~0UL << EXT4_EPOCH_BITS)
static inline struct timespec64 ext4_decode_extra_time(__le32 base, __le32 extra) {
    struct timespec64 ts = {.tv_sec = (signed)le32_to_cpu(base)};

    if (unlikely(extra & cpu_to_le32(EXT4_EPOCH_MASK)))
        ts.tv_sec += (u64)(le32_to_cpu(extra) & EXT4_EPOCH_MASK) << 32;
    ts.tv_nsec = (le32_to_cpu(extra) & EXT4_NSEC_MASK) >> EXT4_EPOCH_BITS;
    return ts;
}

/*
 * Inode dynamic state flags
 */
enum {
    EXT4_STATE_NEW,                /* inode is newly created */
    EXT4_STATE_XATTR,              /* has in-inode xattrs */
    EXT4_STATE_NO_EXPAND,          /* No space for expansion */
    EXT4_STATE_DA_ALLOC_CLOSE,     /* Alloc DA blks on close */
    EXT4_STATE_EXT_MIGRATE,        /* Inode is migrating */
    EXT4_STATE_NEWENTRY,           /* File just added to dir */
    EXT4_STATE_MAY_INLINE_DATA,    /* may have in-inode data */
    EXT4_STATE_EXT_PRECACHED,      /* extents have been precached */
    EXT4_STATE_LUSTRE_EA_INODE,    /* Lustre-style ea_inode */
    EXT4_STATE_VERITY_IN_PROGRESS, /* building fs-verity Merkle tree */
    EXT4_STATE_FC_COMMITTING,      /* Fast commit ongoing */
    EXT4_STATE_FC_FLUSHING_DATA,   /* Fast commit flushing data */
    EXT4_STATE_ORPHAN_FILE,        /* Inode orphaned in orphan file */
    EXT4_STATE_FC_REQUEUE,         /* Inode modified during fast commit */
};

#include "formats/ext/services.h"

static inline int ext4_valid_inum(struct super_block *sb, unsigned long ino) {
    return ino == EXT4_ROOT_INO ||
           (ino >= EXT4_FIRST_INO(sb) && ino <= le32_to_cpu(EXT4_SB(sb)->s_es->s_inodes_count));
}

static inline ext4_fsblk_t ext4_group_first_block_no(struct super_block *sb,
                                                     ext4_group_t group_no) {
    return group_no * (ext4_fsblk_t)EXT4_BLOCKS_PER_GROUP(sb) +
           le32_to_cpu(EXT4_SB(sb)->s_es->s_first_data_block);
}

static inline int ext4_dir_htree_level(struct super_block *sb) {
    return ext4_has_feature_largedir(sb) ? EXT4_HTREE_LEVEL : EXT4_HTREE_LEVEL_COMPAT;
}

static inline bool is_special_ino(struct super_block *sb, unsigned long ino) {
    struct ext4_super_block *es = EXT4_SB(sb)->s_es;

    return (ino < EXT4_FIRST_INO(sb) && ino != EXT4_ROOT_INO) ||
           ino == le32_to_cpu(es->s_usr_quota_inum) || ino == le32_to_cpu(es->s_grp_quota_inum) ||
           ino == le32_to_cpu(es->s_prj_quota_inum) || ino == le32_to_cpu(es->s_orphan_file_inum);
}

static inline int ext4_has_group_desc_csum(struct super_block *sb) {
    return ext4_has_feature_gdt_csum(sb) || ext4_has_feature_metadata_csum(sb);
}

#define ext4_read_incompat_64bit_val(es, name)                                                     \
    (((es)->s_feature_incompat & cpu_to_le32(EXT4_FEATURE_INCOMPAT_64BIT)                          \
          ? (ext4_fsblk_t)le32_to_cpu(es->name##_hi) << 32                                         \
          : 0) |                                                                                   \
     le32_to_cpu(es->name##_lo))

static inline ext4_fsblk_t ext4_blocks_count(struct ext4_super_block *es) {
    return ext4_read_incompat_64bit_val(es, s_blocks_count);
}

static inline loff_t ext4_isize(struct super_block *sb, struct ext4_inode *raw_inode) {
    if (ext4_has_feature_largedir(sb) || S_ISREG(le16_to_cpu(raw_inode->i_mode)))
        return (loff_t)(((u64)le32_to_cpu(raw_inode->i_size_high) << 32) |
                        le32_to_cpu(raw_inode->i_size_lo));

    return (loff_t)le32_to_cpu(raw_inode->i_size_lo);
}

static inline loff_t ext4_get_maxbytes(struct inode *inode) {
    if (ext4_test_inode_flag(inode, EXT4_INODE_EXTENTS))
        return inode->i_sb->s_maxbytes;
    return EXT4_SB(inode->i_sb)->s_bitmap_maxbytes;
}

static inline int ext4_has_inline_data(struct inode *inode) {
    return ext4_test_inode_flag(inode, EXT4_INODE_INLINE_DATA) && EXT4_I(inode)->i_inline_off;
}

static inline bool ext4_hash_in_dirent(const struct inode *inode) {
    return IS_CASEFOLDED(inode) && IS_ENCRYPTED(inode);
}

/*
 * The rec_len is dependent on the type of directory. Directories that are
 * casefolded and encrypted need to store the hash as well, so we add room for
 * ext4_extended_dir_entry_2. For all entries related to '.' or '..' you should
 * pass NULL for dir, as those entries do not use the extra fields.
 */
static inline unsigned int ext4_dir_rec_len(__u8 name_len, const struct inode *dir) {
    int rec_len = (name_len + 8 + EXT4_DIR_ROUND);

    if (dir && ext4_hash_in_dirent(dir))
        rec_len += sizeof(struct ext4_dir_entry_hash);
    return (rec_len & ~EXT4_DIR_ROUND);
}

static inline unsigned int ext4_rec_len_from_disk(__le16 dlen, unsigned blocksize) {
    unsigned len = le16_to_cpu(dlen);

    if (len == EXT4_MAX_REC_LEN || len == 0)
        return blocksize;
    return (len & 65532) | ((len & 3) << 16);
}
static const unsigned char ext4_filetype_table[] = {DT_UNKNOWN, DT_REG,  DT_DIR,  DT_CHR,
                                                    DT_BLK,     DT_FIFO, DT_SOCK, DT_LNK};

static inline unsigned char get_dtype(struct super_block *sb, int filetype) {
    if (!ext4_has_feature_filetype(sb) || filetype >= EXT4_FT_MAX)
        return DT_UNKNOWN;

    return ext4_filetype_table[filetype];
}
#endif
