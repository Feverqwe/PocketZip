// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * LZO decompressor for the Linux kernel. Code borrowed from the lzo
 * implementation by Markus Franz Xaver Johannes Oberhumer.
 *
 * Linux kernel adaptation:
 * Copyright (C) 2009
 * Albin Tonnerre, Free Electrons <albin.tonnerre@free-electrons.com>
 *
 * Original code:
 * Copyright (C) 1996-2005 Markus Franz Xaver Johannes Oberhumer
 * All Rights Reserved.
 *
 * Markus F.X.J. Oberhumer
 * <markus@oberhumer.com>
 * http://www.oberhumer.com/opensource/lzop/
 */

/* PocketZip userspace I/O adaptation; original wrapper flow retained. */
#include "compat/linux/core/framecompat.h"
#include "compat/linux/include/linux/lzo.h"

static const unsigned char lzop_magic[] = {
	0x89, 0x4c, 0x5a, 0x4f, 0x00, 0x0d, 0x0a, 0x1a, 0x0a };

#define LZO_BLOCK_SIZE        (256*1024l)
#define HEADER_HAS_FILTER      0x00000800L
#define HEADER_SIZE_MIN       (9 + 5     + 4 + 8     + 1       + 4)
#define HEADER_SIZE_MAX       (9 + 7 + 1 + 8 + 8 + 4 + 1 + 255 + 4)

static int parse_header(const u8 *input, long *skip, long in_len, u32 *flags_out)
{
	int l;
	const u8 *parse = input;
	u16 version;
	u32 flags;

	/*
	 * Check that there's enough input to possibly have a valid header.
	 * Then it is possible to parse several fields until the minimum
	 * size may have been used.
	 */
	if (in_len < HEADER_SIZE_MIN)
		return 0;
	const u8 *end = input + in_len;

	/* read magic: 9 first bits */
	for (l = 0; l < 9; l++) {
		if (*parse++ != lzop_magic[l])
			return 0;
	}
	/* get version (2bytes), skip library version (2),
	 * 'need to be extracted' version (2) and
	 * method (1) */
	version = get_unaligned_be16(parse);
	const unsigned method_pos = version >= 0x0940 ? 6 : 4;
	if (parse[method_pos] < 1 || parse[method_pos] > 3)
		return 0;
	parse += version >= 0x0940 ? 7 : 5;
	if (version >= 0x0940)
		parse++;
	flags = get_unaligned_be32(parse);
	/* Extra fields and nonidentity filters have no usable
	 * read implementation in the kernel wrapper. Never return shifted data. */
	if ((flags & 0x40) || ((flags & 2) && !(flags & 1)) ||
	    ((flags & 0x200) && !(flags & 0x100)))
		return 0;
	if ((flags & HEADER_HAS_FILTER) && get_unaligned_be32(parse + 4))
		return 0;
	if (flags & HEADER_HAS_FILTER)
		parse += 8; /* flags + filter info */
	else
		parse += 4; /* flags */

	/*
	 * At least mode, mtime_low, filename length, and checksum must
	 * be left to be parsed. If also mtime_high is present, it's OK
	 * because the next input buffer check is after reading the
	 * filename length.
	 */
	if (end - parse < 8 + 1 + 4)
		return 0;

	/* skip mode and mtime_low */
	parse += 8;
	if (version >= 0x0940)
		parse += 4;	/* skip mtime_high */

	l = *parse++;
	/* don't care about the file name, and skip checksum */
	if (end - parse < l + 4)
		return 0;
	if (pocketzip_frame_checksum(flags & 0x1000, input + 9,
				   (size_t)(parse + l - input - 9)) != get_unaligned_be32(parse + l))
		return 0;
	parse += l + 4;

	*skip = parse - input;
	*flags_out = flags;
	return 1;
}

int pocketzip_lzop_probe(const unsigned char *input, size_t size)
{
	long skip;
	u32 flags;
	return size <= LONG_MAX && parse_header(input, &skip, (long)size, &flags);
}

/* Keep bytes already read with the header before asking the stream for more. */
static int ensure_input(struct pocketzip_linux_frame_io *io, u8 *input,
			long *available, long required)
{
	if (*available < required) {
		const long size = io->fill(io->opaque, input + *available, required - *available);
		if (size > 0)
			*available += size;
	}
	if (*available >= required)
		return 1;
	io->error(io->opaque, "file corrupted");
	return 0;
}

static int read_word(struct pocketzip_linux_frame_io *io, u8 **input,
		     long *available, u32 *value)
{
	if (!ensure_input(io, *input, available, 4))
		return 0;
	*value = get_unaligned_be32(*input);
	*input += 4;
	*available -= 4;
	return 1;
}

int unlzo(struct pocketzip_linux_frame_io *io, uint64_t *posp)
{
	if (!pocketzip_frame_begin(io, posp))
		return -1;

	int result = -1;
	u8 *output = pocketzip_frame_alloc(io, LZO_BLOCK_SIZE);
	if (!output) {
		io->error(io->opaque, "Could not allocate output buffer");
		return -1;
	}
	u8 *buffer = pocketzip_frame_alloc(io, lzo1x_worst_compress(LZO_BLOCK_SIZE));
	if (!buffer) {
		io->error(io->opaque, "Could not allocate input buffer");
		goto free_output;
	}

	*posp = 0;
	long available = io->fill(io->opaque, buffer, HEADER_SIZE_MAX);
	long header_size;
	u32 flags;
	if (!parse_header(buffer, &header_size, available, &flags)) {
		io->error(io->opaque, "invalid header");
		goto free_input;
	}
	available -= header_size;
	memmove(buffer, buffer + header_size, available);
	*posp = header_size;

	for (;;) {
		u8 *input = buffer;
		u32 dst_len, src_len;
		if (!read_word(io, &input, &available, &dst_len))
			goto free_input;
		if (dst_len == 0) {
			*posp += 4;
			break;
		}
		if (dst_len > LZO_BLOCK_SIZE) {
			io->error(io->opaque, "dest len longer than block size");
			goto free_input;
		}
		if (!read_word(io, &input, &available, &src_len))
			goto free_input;
		if (src_len == 0 || src_len > dst_len) {
			io->error(io->opaque, "file corrupted");
			goto free_input;
		}

		/* Checksums are ordered as output Adler-32, output CRC-32,
		 * then compressed Adler-32 and CRC-32 for compressed blocks. */
		const int compressed = src_len != dst_len;
		const u32 masks[] = {1, 0x100, 2, 0x200};
		u32 sums[4];
		for (unsigned i = 0; i < (compressed ? 4u : 2u); ++i) {
			if ((flags & masks[i]) && !read_word(io, &input, &available, &sums[i]))
				goto free_input;
		}
		if (!ensure_input(io, input, &available, src_len))
			goto free_input;

		if (compressed) {
			if (((flags & 2) && sums[2] != pocketzip_frame_checksum(0, input, src_len)) ||
			    ((flags & 0x200) && sums[3] != pocketzip_frame_checksum(1, input, src_len))) {
				io->error(io->opaque, "Compressed checksum violation");
				goto free_input;
			}
			size_t decoded = dst_len;
			if (lzo1x_decompress_safe(input, src_len, output, &decoded) != LZO_E_OK ||
			    decoded != dst_len) {
				io->error(io->opaque, "Compressed data violation");
				goto free_input;
			}
		} else {
			memcpy(output, input, src_len);
		}

		if (((flags & 1) && sums[0] != pocketzip_frame_checksum(0, output, dst_len)) ||
		    ((flags & 0x100) && sums[1] != pocketzip_frame_checksum(1, output, dst_len))) {
			io->error(io->opaque, "Output checksum violation");
			goto free_input;
		}
		if (io->flush(io->opaque, output, dst_len) != (long)dst_len)
			goto free_input;
		input += src_len;
		available -= src_len;
		*posp += input - buffer;
		if (available)
			memmove(buffer, input, available);
	}
	result = 0;

free_input:
	free(buffer);
free_output:
	free(output);
	return result;
}
