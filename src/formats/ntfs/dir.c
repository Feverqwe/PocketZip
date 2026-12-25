// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2019-2021 Paragon Software GmbH, All rights reserved.
 */

#ifdef POCKETZIP_NTFS_DIRECTORY
#include "formats/ntfs/ntfsdirectorycompat.h"

int ntfs_directory_walk(struct ntfs_inode *ni)
{
	int err = 0;
	struct NTFS_DE *e = NULL;
	struct INDEX_ROOT *root;
	struct INDEX_HDR *hdr;
	const struct ATTR_FILE_NAME *fname;
	u32 e_size, off, end;
	size_t bit = 0;
	struct indx_node *node = NULL;
	const size_t max_indx = ni->directory_input->allocation_size >> ni->dir.index_bits;

	root = indx_get_root(&ni->dir, ni, NULL, NULL);
	if (!root)
		return -EINVAL;

	hdr = &root->ihdr;

	for (;;) {
		end = le32_to_cpu(hdr->used);
		off = le32_to_cpu(hdr->de_off);

		for (; off + sizeof(struct NTFS_DE) <= end; off += e_size) {
			e = Add2Ptr(hdr, off);
			e_size = le16_to_cpu(e->size);
			if (e_size < sizeof(struct NTFS_DE) ||
			    off + e_size > end) {
				/* Looks like corruption. */
				break;
			}

			ntfs_directory_check_child(ni, e, node);
			if (de_is_last(e))
				break;

			fname = de_get_fname(e);
			if (fname && fname->type == FILE_NAME_DOS)
				continue;
			if (!fname || sizeof(*e) + fname_full_size(fname) > e_size) {
				ni->directory_unverified = true;
				continue;
			}

			err = ntfs_directory_emit(ni, e, fname);
			if (err)
				goto out;
		}

		if (bit >= max_indx)
			goto out;

		err = ntfs_directory_next_used_block(ni, &bit);
		if (err)
			goto out;

		if (bit == MINUS_ONE_T)
			goto out;

		if (bit >= max_indx) {
			err = -EINVAL;
			goto out;
		}

		err = indx_read(&ni->dir, ni, bit << ni->dir.idx2vbn_bits,
				&node);
		if (err)
			goto out;

		hdr = &node->index->ihdr;
		bit += 1;
	}

out:
	put_indx_node(node);
	return err ? err : ni->directory_unverified ? -EINVAL : 0;
}

#else
#include "formats/ntfs/ntfslinkcompat.h"

int ntfs_link_name_to_utf8(const __le16 *name, u32 len, u8 *buf, int buf_len)
{
	int ret;
	if (buf_len <= 0)
		return -EINVAL;

	ret = utf16s_to_utf8s((fat_wchar_t *)name, len, UTF16_LITTLE_ENDIAN, buf, buf_len - 1);
	buf[ret] = '\0';
	return ret;
}

#endif
