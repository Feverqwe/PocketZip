// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2007,2008 Oracle.  All rights reserved.
 * Read-only adaptation; locking/COW and folio services are replaced by
 * immutable stream-backed buffers. See docs/upstream-port-audit/btrfs-linux.md.
 */
#include "formats/btrfs/ctree.h"

void btrfs_release_path(struct btrfs_path *p) {
    for (int i = 0; i < BTRFS_MAX_LEVEL; i++) {
        p->slots[i] = 0;
        if (!p->nodes[i])
            continue;
        free_extent_buffer(p->nodes[i]);
        p->nodes[i] = NULL;
    }
}

int btrfs_comp_cpu_keys(const struct btrfs_key *k1, const struct btrfs_key *k2) {
    if (k1->objectid > k2->objectid)
        return 1;
    if (k1->objectid < k2->objectid)
        return -1;
    if (k1->type > k2->type)
        return 1;
    if (k1->type < k2->type)
        return -1;
    if (k1->offset > k2->offset)
        return 1;
    if (k1->offset < k2->offset)
        return -1;
    return 0;
}

static int btrfs_bin_search(const struct extent_buffer *eb, const struct btrfs_key *key,
                            int *slot) {
    unsigned long p;
    int item_size;
    /*
     * Use unsigned types for the low and high slots, so that we get a more
     * efficient division in the search loop below.
     */
    u32 low = 0;
    u32 high = btrfs_header_nritems(eb);
    int ret;
    const int key_size = sizeof(struct btrfs_disk_key);

    if (btrfs_header_level(eb) == 0) {
        p = offsetof(struct btrfs_leaf, items);
        item_size = sizeof(struct btrfs_item);
    } else {
        p = offsetof(struct btrfs_node, ptrs);
        item_size = sizeof(struct btrfs_key_ptr);
    }

    while (low < high) {
        struct btrfs_disk_key unaligned;
        struct btrfs_disk_key *tmp = &unaligned;
        u32 mid = (low + high) / 2;

        read_extent_buffer(eb, tmp, p + mid * item_size, key_size);

        ret = btrfs_comp_keys(tmp, key);

        if (ret < 0)
            low = mid + 1;
        else if (ret > 0)
            high = mid;
        else {
            *slot = mid;
            return 0;
        }
    }
    *slot = low;
    return 1;
}

static struct extent_buffer *btrfs_read_node_slot(struct extent_buffer *parent, int slot) {
    int level = btrfs_header_level(parent);
    struct btrfs_tree_parent_check check = {0};

    if (slot < 0 || slot >= btrfs_header_nritems(parent))
        return ERR_PTR(-ENOENT);

    if (level <= 0 || level >= BTRFS_MAX_LEVEL)
        return ERR_PTR(-EUCLEAN);

    check.level = level - 1;
    check.transid = btrfs_node_ptr_generation(parent, slot);
    check.owner_root = btrfs_header_owner(parent);
    check.has_first_key = true;
    btrfs_node_key_to_cpu(parent, &check.first_key, slot);

    return read_tree_block(parent->fs_info, btrfs_node_blockptr(parent, slot), &check);
}

static inline int search_for_key_slot(const struct extent_buffer *eb, const struct btrfs_key *key,
                                      int prev_cmp, int *slot) {
    /*
     * If a previous call to btrfs_bin_search() on a parent node returned an
     * exact match (prev_cmp == 0), we can safely assume the target key will
     * always be at slot 0 on lower levels, since each key pointer
     * (struct btrfs_key_ptr) refers to the lowest key accessible from the
     * subtree it points to. Thus we can skip searching lower levels.
     */
    if (prev_cmp == 0) {
        *slot = 0;
        return 0;
    }

    return btrfs_bin_search(eb, key, slot);
}

/* Linux btrfs_search_slot plain-search branch. Immutable input removes COW,
 * transaction setup, locks, readahead and retries for concurrent tree changes. */
int btrfs_search_slot(struct btrfs_root *root, const struct btrfs_key *key, struct btrfs_path *p) {
    struct extent_buffer *b;
    struct btrfs_tree_parent_check check = {0};
    int prev_cmp = -1;
    int ret;

    if (!root || !p || !key)
        return -EINVAL;
    btrfs_release_path(p);
    check.level = root->level;
    check.transid = root->generation;
    check.owner_root = root->objectid;
    b = read_tree_block(root->fs_info, root->bytenr, &check);
    if (IS_ERR(b))
        return PTR_ERR(b);

    while (b) {
        int slot;
        const int level = btrfs_header_level(b);
        if (level >= BTRFS_MAX_LEVEL) {
            free_extent_buffer(b);
            ret = -EUCLEAN;
            goto done;
        }
        p->nodes[level] = b;
        if (level == 0) {
            ret = search_for_key_slot(b, key, prev_cmp, &p->slots[0]);
            goto done;
        }
        if (!btrfs_header_nritems(b)) {
            ret = -EUCLEAN;
            goto done;
        }
        ret = search_for_key_slot(b, key, prev_cmp, &slot);
        prev_cmp = ret;
        if (ret && slot > 0)
            slot--;
        p->slots[level] = slot;
        b = btrfs_read_node_slot(b, slot);
        if (IS_ERR(b)) {
            ret = PTR_ERR(b);
            goto done;
        }
    }
    ret = 1;
done:
    if (ret < 0)
        btrfs_release_path(p);
    return ret;
}

/* Linux btrfs_next_old_leaf with time_seq == 0. The snapshot is immutable,
 * so the saved ancestor path remains valid without re-searching the last key. */
int btrfs_next_leaf(struct btrfs_path *path) {
    struct extent_buffer *c, *next;
    int slot = 0, level = 1;
    int ret;
    if (!path->nodes[0] || !btrfs_header_nritems(path->nodes[0]))
        return 1;
    while (level < BTRFS_MAX_LEVEL) {
        c = path->nodes[level];
        if (!c)
            return 1;
        slot = path->slots[level] + 1;
        if (slot >= (int)btrfs_header_nritems(c)) {
            level++;
            continue;
        }
        break;
    }
    if (level == BTRFS_MAX_LEVEL)
        return 1;
    c = path->nodes[level];
    for (int i = 0; i < level; i++) {
        free_extent_buffer(path->nodes[i]);
        path->nodes[i] = NULL;
    }
    next = btrfs_read_node_slot(c, slot);
    if (IS_ERR(next)) {
        ret = PTR_ERR(next);
        goto fail;
    }
    path->slots[level] = slot;
    while (1) {
        level--;
        path->nodes[level] = next;
        path->slots[level] = 0;
        if (!level)
            break;
        next = btrfs_read_node_slot(next, 0);
        if (IS_ERR(next)) {
            ret = PTR_ERR(next);
            goto fail;
        }
    }
    return 0;
fail:
    btrfs_release_path(path);
    return ret;
}

int btrfs_search_slot_for_read(struct btrfs_root *root, const struct btrfs_key *key,
                               struct btrfs_path *path) {
    const int ret = btrfs_search_slot(root, key, path);
    if (ret <= 0)
        return ret;
    /* An insertion slot past the leaf has no item. Advance to the next leaf. */
    if (path->slots[0] >= btrfs_header_nritems(path->nodes[0]))
        return btrfs_next_leaf(path);
    return 0;
}
