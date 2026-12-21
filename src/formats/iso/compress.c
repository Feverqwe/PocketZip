// SPDX-License-Identifier: GPL-2.0-or-later
/* -*- linux-c -*- ------------------------------------------------------- *
 *
 *   Copyright 2001 H. Peter Anvin - All Rights Reserved
 *
 * ----------------------------------------------------------------------- */

/*
 * linux/fs/isofs/compress.c
 *
 * Transparent decompression of files on an iso9660 filesystem
 */

#include "formats/iso/zisofscompat.h"

/*
 * Read data of @inode from @block_start to @block_end and uncompress
 * to one zisofs block. Store the data in the @pages array with @pcount
 * entries. Start storing at offset @poffset of the first page.
 */
static loff_t zisofs_uncompress_block(struct inode *inode, loff_t block_start,
				      loff_t block_end, int pcount,
				      struct page **pages, unsigned poffset,
				      int *errp, uint64_t unpack_start)
{
	unsigned int zisofs_block_shift = ISOFS_I(inode)->i_format_parm[1];
	unsigned int bufsize = ISOFS_BUFFER_SIZE(inode);
	unsigned int bufshift = ISOFS_BUFFER_BITS(inode);
	unsigned int bufmask = bufsize - 1;
	int i, block_size;
	uint64_t expected = min_t(uint64_t, 1ULL << zisofs_block_shift, inode->i_size - unpack_start);
	struct page guard = { 0, inode->sink, 0 };
	struct page *guarded[33];
	z_streamp stream = &inode->stream;
	int zerr;
	int needblocks;
	int haveblocks;
	blkcnt_t blocknum;
	struct buffer_head **bhs;
	int curbh, curpage;

	if (unpack_start >= inode->i_size || block_start < 0 || block_end < block_start ||
	    (uint64_t)(block_end - block_start) > zisofs_deflate_bound(1UL << zisofs_block_shift)) {
		*errp = -EIO;
		return 0;
	}
	block_size = (int)(block_end - block_start);
	needblocks = (block_size + (block_start & bufmask) + bufmask) >> bufshift;
	/* Empty block: zero this compression block, including sub-page blocks. */
	if (block_size == 0) {
		uint64_t remaining = expected;
		for (i = 0; i < pcount && remaining; i++) {
			unsigned off = i ? 0 : poffset;
			unsigned count = (unsigned)min_t(uint64_t, remaining, PAGE_SIZE - off);
			if (pages[i]) {
				memzero_page(pages[i], off, count);
				if (off + count == PAGE_SIZE)
					SetPageUptodate(pages[i]);
			}
			remaining -= count;
		}
		return expected - remaining;
	}
	if ((uint64_t)block_start < inode->table_end || (uint64_t)block_end > inode->packed_size) {
		*errp = -EIO;
		return 0;
	}
	/* One private guard page lets inflate consume/verify its trailer even when
	 * the requested pages end exactly at the compression-block boundary. */
	for (i = 0; i < pcount; i++) guarded[i] = pages[i];
	guarded[pcount++] = &guard;
	pages = guarded;

	/* Acquire the input before resetting the stream-owned decoder. */
	blocknum = block_start >> bufshift;
	bhs = kzalloc_objs(*bhs, needblocks + 1);
	if (!bhs) {
		*errp = -ENOMEM;
		return 0;
	}
	haveblocks = isofs_get_blocks(inode, blocknum, bhs, needblocks);
	bh_read_batch(haveblocks, bhs);

	curbh = 0;
	curpage = 0;
	/* First block is special since it may be fractional. */

	if (!bhs[0]) {
		*errp = -EIO;
		goto b_eio;
	}

	wait_on_buffer(bhs[0]);
	if (!buffer_uptodate(bhs[0])) {
		*errp = -EIO;
		goto b_eio;
	}

	zerr = inflateReset(stream);
	stream->next_in = NULL;
	stream->avail_in = 0;
	stream->next_out = NULL;
	stream->avail_out = 0;
	if (zerr != Z_OK) {
		if (zerr == Z_MEM_ERROR)
			*errp = -ENOMEM;
		else
			*errp = -EIO;
		printk(KERN_DEBUG "zisofs: zisofs_inflateReset returned %d\n",
			       zerr);
		goto z_eio;
	}

	while (curpage < pcount && curbh < haveblocks &&
	       zerr != Z_STREAM_END) {
		if (!stream->avail_out) {
			if (pages[curpage]) {
				stream->next_out = kmap_local_page(pages[curpage])
						+ poffset;
				stream->avail_out = PAGE_SIZE - poffset;
				poffset = 0;
			} else {
				stream->next_out = (void *)&inode->sink;
				stream->avail_out = PAGE_SIZE;
			}
		}
		if (!stream->avail_in) {
			wait_on_buffer(bhs[curbh]);
			if (!buffer_uptodate(bhs[curbh])) {
				*errp = -EIO;
				break;
			}
			stream->next_in  = bhs[curbh]->b_data +
						(block_start & bufmask);
			stream->avail_in = min_t(unsigned, bufsize -
						(block_start & bufmask),
						block_size);
			block_size -= stream->avail_in;
			block_start = 0;
		}

		while (stream->avail_out && stream->avail_in) {
			zerr = inflate(stream, Z_SYNC_FLUSH);
			if (zerr == Z_BUF_ERROR && stream->avail_in == 0)
				break;
			if (zerr == Z_STREAM_END)
				break;
			if (zerr != Z_OK) {
				/* EOF, error, or trying to read beyond end of input */
				if (zerr == Z_MEM_ERROR)
					*errp = -ENOMEM;
				else {
					printk(KERN_DEBUG
					       "zisofs: zisofs_inflate returned"
					       " %d, inode = %llu,"
					       " page idx = %d, bh idx = %d,"
					       " avail_in = %ld,"
					       " avail_out = %ld\n",
					       zerr, inode->i_ino, curpage,
					       curbh, stream->avail_in,
					       stream->avail_out);
					*errp = -EIO;
				}
				goto inflate_out;
			}
		}

		if (!stream->avail_out) {
			/* This page completed */
			if (pages[curpage]) {
				flush_dcache_page(pages[curpage]);
				SetPageUptodate(pages[curpage]);
			}
			if (stream->next_out != (unsigned char *)inode->sink) {
				kunmap_local(stream->next_out);
				stream->next_out = NULL;
			}
			curpage++;
		}
		if (!stream->avail_in)
			curbh++;
	}
inflate_out:
	/* Archive streams publish only complete, checked compression blocks. */
	if (zerr != Z_STREAM_END || stream->total_out != expected)
		*errp = -EIO;
	if (stream->next_out && stream->next_out != (unsigned char *)inode->sink)
		kunmap_local(stream->next_out);

z_eio:


b_eio:
	for (i = 0; i < haveblocks; i++)
		brelse(bhs[i]);
	kfree(bhs);
	return *errp ? 0 : stream->total_out;
}

/*
 * Uncompress data so that pages[full_page] is fully uptodate and possibly
 * fills in other pages if we have data for them.
 */
static int zisofs_fill_pages(struct inode *inode, int full_page, int pcount,
			     struct page **pages)
{
	loff_t start_off, end_off;
	loff_t block_start, block_end;
	unsigned int header_size = ISOFS_I(inode)->i_format_parm[0];
	unsigned int zisofs_block_shift = ISOFS_I(inode)->i_format_parm[1];
	uint64_t blockptr;
	loff_t poffset = 0;
	blkcnt_t cstart_block, cend_block;
	struct buffer_head *bh;
	unsigned int blkbits = ISOFS_BUFFER_BITS(inode);
	unsigned int blksize = 1 << blkbits;
	int err;
	loff_t ret;

	BUG_ON(!pages[full_page]);

	/*
	 * We want to read at least 'full_page' page. Because we have to
	 * uncompress the whole compression block anyway, fill the surrounding
	 * pages with the data we have anyway...
	 */
	start_off = page_offset(pages[full_page]);
	end_off = min_t(loff_t, start_off + PAGE_SIZE, inode->i_size);

	cstart_block = start_off >> zisofs_block_shift;
	cend_block = (end_off + (1 << zisofs_block_shift) - 1)
			>> zisofs_block_shift;

	WARN_ON(start_off - (full_page << PAGE_SHIFT) !=
		((cstart_block << zisofs_block_shift) & PAGE_MASK));

	/* Find the pointer to this specific chunk */
	/* Note: we're not using isonum_731() here because the data is known aligned */
	/* Note: header_size is in 32-bit words (4 bytes) */
	blockptr = (header_size + cstart_block) << 2;
	bh = isofs_bread(inode, blockptr >> blkbits);
	if (!bh)
		return -EIO;
	block_start = le32_to_cpu(*(__le32 *)
				(bh->b_data + (blockptr & (blksize - 1))));

	while (cstart_block < cend_block && pcount > 0) {
		/* Load end of the compressed block in the file */
		blockptr += 4;
		/* Traversed to next block? */
		if (!(blockptr & (blksize - 1))) {
			brelse(bh);

			bh = isofs_bread(inode, blockptr >> blkbits);
			if (!bh)
				return -EIO;
		}
		block_end = le32_to_cpu(*(__le32 *)
				(bh->b_data + (blockptr & (blksize - 1))));
		if (block_start > block_end) {
			brelse(bh);
			return -EIO;
		}
		err = 0;
		ret = zisofs_uncompress_block(inode, block_start, block_end,
					      pcount, pages, poffset, &err, (uint64_t)cstart_block << zisofs_block_shift);
		poffset += ret;
		pages += poffset >> PAGE_SHIFT;
		pcount -= poffset >> PAGE_SHIFT;
		full_page -= poffset >> PAGE_SHIFT;
		poffset &= ~PAGE_MASK;

		if (err) {
			brelse(bh);

			return err;
		}

		block_start = block_end;
		cstart_block++;
	}

	if (poffset && *pages) {
		memzero_page(*pages, poffset, PAGE_SIZE - poffset);
		SetPageUptodate(*pages);
	}
	brelse(bh);
	return 0;
}

/*
 * When decompressing, we typically obtain more than one page
 * per reference.  We inject the additional pages into the page
 * cache as a form of readahead.
 */
static int zisofs_read_folio(struct file *file, struct folio *folio)
{
	struct inode *inode = file_inode(file);
	struct address_space storage = { inode };
	struct address_space *mapping = &storage;
	int err;
	int i, pcount, full_page;
	unsigned int zisofs_block_shift = ISOFS_I(inode)->i_format_parm[1];
	unsigned int zisofs_pages_per_cblock =
		PAGE_SHIFT <= zisofs_block_shift ?
		(1 << (zisofs_block_shift - PAGE_SHIFT)) : 0;
	struct page **pages;
	pgoff_t index = folio->index, end_index;

	end_index = (inode->i_size + PAGE_SIZE - 1) >> PAGE_SHIFT;
	/*
	 * If this folio is wholly outside i_size we just return zero;
	 * do_generic_file_read() will handle this for us
	 */
	if (index >= end_index) {
		folio_end_read(folio, true);
		return 0;
	}

	if (PAGE_SHIFT <= zisofs_block_shift) {
		/* We have already been given one page, this is the one
		   we must do. */
		full_page = index & (zisofs_pages_per_cblock - 1);
		pcount = min_t(int, zisofs_pages_per_cblock,
			end_index - (index & ~(pgoff_t)(zisofs_pages_per_cblock - 1)));
		index -= full_page;
	} else {
		full_page = 0;
		pcount = 1;
	}
	pages = kzalloc_objs(*pages,
			     max_t(unsigned int, zisofs_pages_per_cblock, 1));
	if (!pages) {
		folio_unlock(folio);
		return -ENOMEM;
	}
	pages[full_page] = folio->page;

	for (i = 0; i < pcount; i++, index++) {
		if (i != full_page)
			pages[i] = grab_cache_page_nowait(mapping, index);
	}

	err = zisofs_fill_pages(inode, full_page, pcount, pages);

	/* Release any residual pages, do not SetPageUptodate */
	for (i = 0; i < pcount; i++) {
		if (pages[i]) {
			flush_dcache_page(pages[i]);
			unlock_page(pages[i]);
			if (i != full_page)
				put_page(pages[i]);
		}
	}

	/* At this point, err contains 0 or -EIO depending on the "critical" page */
	kfree(pages);
	return err;
}

int pocketzip_zisofs_open(uint64_t packed, uint64_t unpacked, unsigned header,
                         unsigned shift, unsigned logical_block,
                         pocketzip_zisofs_read_fn read, void *context,
                         struct pocketzip_zisofs **output)
{
    struct inode *node;
    uint64_t table_end;
    *output = NULL;
    if (shift > 17 || header > 255 || unpacked > UINT32_MAX ||
        (logical_block != 512 && logical_block != 1024 && logical_block != 2048))
        return -EIO;
    table_end = ((uint64_t)header + ((unpacked + (1ULL << shift) - 1) >> shift) + 1) * 4;
    if (unpacked && table_end > packed)
        return -EIO;
    node = (struct inode *)calloc(1, sizeof(*node));
    if (!node) return -ENOMEM;
    node->packed_size = packed;
    node->i_size = unpacked;
    node->table_end = table_end;
    node->i_format_parm[0] = (unsigned char)header;
    node->i_format_parm[1] = (unsigned char)shift;
    while ((1U << node->i_blkbits) < logical_block) node->i_blkbits++;
    node->read = read;
    node->context = context;
    if (unpacked) {
        unsigned slots = shift > PAGE_SHIFT ? 1U << (shift - PAGE_SHIFT) : 1;
        node->cache_data = (unsigned char *)malloc((size_t)slots * PAGE_SIZE);
        if (!node->cache_data) {
            pocketzip_zisofs_close(node);
            return -ENOMEM;
        }
    }
    if (unpacked) {
        int zerr = inflateInit(&node->stream);
        if (zerr != Z_OK) {
            pocketzip_zisofs_close(node);
            return zerr == Z_MEM_ERROR ? -ENOMEM : -EIO;
        }
    }
    *output = node;
    return 0;
}

void pocketzip_zisofs_close(struct pocketzip_zisofs *node)
{
    if (!node) return;
    free(node->cache_data);
    if (node->stream.state) inflateEnd(&node->stream);
    free(node);
}

int pocketzip_zisofs_read(struct pocketzip_zisofs *node, uint64_t offset,
                         void *data, size_t size, size_t *processed)
{
    *processed = 0;
    while (size && offset < node->i_size) {
        uint64_t index = offset >> PAGE_SHIFT;
        unsigned per_block = node->i_format_parm[1] > PAGE_SHIFT ?
                             1U << (node->i_format_parm[1] - PAGE_SHIFT) : 1;
        uint64_t first = index & ~(uint64_t)(per_block - 1);
        unsigned slot = (unsigned)(index - first);
        size_t count;
        int error;
        if (!node->cache_count || first != node->cache_start) {
            unsigned i;
            uint64_t total_pages = (node->i_size + PAGE_SIZE - 1) >> PAGE_SHIFT;
            node->cache_start = first;
            node->cache_count = (unsigned)min_t(uint64_t, per_block, total_pages - first);
            for (i = 0; i < node->cache_count; i++) {
                node->cache[i].index = first + i;
                node->cache[i].data = node->cache_data + (size_t)i * PAGE_SIZE;
                node->cache[i].uptodate = 0;
            }
        }
        if (!node->cache[slot].uptodate) {
            struct file file = { node };
            struct folio folio = { index, &node->cache[slot] };
            error = zisofs_read_folio(&file, &folio);
            if (error || !node->cache[slot].uptodate) {
                node->cache_count = 0;
                return error ? error : -EIO;
            }
        }
        count = (size_t)min_t(uint64_t, size, node->i_size - offset);
        count = min_t(size_t, count, PAGE_SIZE - (offset & (PAGE_SIZE - 1)));
        memcpy(data, node->cache[slot].data + (offset & (PAGE_SIZE - 1)), count);
        data = (unsigned char *)data + count;
        offset += count;
        size -= count;
        *processed += count;
    }
    return 0;
}
