/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef POCKETZIP_SDK_HASH_BLOCKS_H
#define POCKETZIP_SDK_HASH_BLOCKS_H
#include <stddef.h>
#include <stdint.h>

/* Full-block compression only. Linux retains buffering, length and padding. */
void pocketzip_gpl_sha512_blocks(uint64_t state[8], const uint8_t *data, size_t blocks);
void pocketzip_gpl_keccakf(uint64_t state[25]);
#endif
