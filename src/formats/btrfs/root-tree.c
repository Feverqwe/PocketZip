// SPDX-License-Identifier: GPL-2.0
/* Copyright (C) 2007 Oracle. All rights reserved. */
#include "formats/btrfs/fs.h"
#define btrfs_warn(...) ((void)0)

static void btrfs_read_root_item(struct extent_buffer *eb, int slot, struct btrfs_root_item *item) {
    u32 len;
    bool need_reset = false;

    len = btrfs_item_size(eb, slot);
    read_extent_buffer(eb, item, btrfs_item_ptr_offset(eb, slot), min_t(u32, len, sizeof(*item)));
    if (len < sizeof(*item))
        need_reset = true;
    if (!need_reset && btrfs_root_generation(item) != btrfs_root_generation_v2(item)) {
        if (btrfs_root_generation_v2(item) != 0) {
            btrfs_warn(eb->fs_info,
                       "mismatching generation and generation_v2 found in root item. This root was "
                       "probably mounted with an older kernel. Resetting all new fields.");
        }
        need_reset = true;
    }
    if (need_reset) {
        /* Clear all members from generation_v2 onwards. */
        memset((u8 *)item + offsetof(struct btrfs_root_item, generation_v2), 0,
               sizeof(*item) - offsetof(struct btrfs_root_item, generation_v2));
        /* No invented on-disk UUID for a legacy read-only root. */
    }
}

int btrfs_find_root(struct btrfs_root *root, u64 id, struct btrfs_root_item *item) {
    const struct btrfs_key key = {id, BTRFS_ROOT_ITEM_KEY, UINT64_MAX};
    struct btrfs_path path = {0};
    int ret = btrfs_search_slot(root, &key, &path);
    if (!ret) {
        /* A root cannot have the reserved maximum key offset. */
        ret = -EUCLEAN;
    } else if (ret > 0 && path.slots[0] > 0) {
        struct extent_buffer *leaf = path.nodes[0];
        const int slot = path.slots[0] - 1;
        struct btrfs_key found_key;
        btrfs_item_key_to_cpu(leaf, &found_key, slot);
        if (found_key.objectid == id && found_key.type == BTRFS_ROOT_ITEM_KEY) {
            const u32 size = btrfs_item_size(leaf, slot);
            if (size == sizeof(*item) || size == btrfs_legacy_root_item_size()) {
                memset(item, 0, sizeof(*item));
                btrfs_read_root_item(leaf, slot, item);
                ret = 0;
            } else {
                ret = -EUCLEAN;
            }
        }
    }
    btrfs_release_path(&path);
    return ret;
}
