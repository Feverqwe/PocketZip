// SPDX-License-Identifier: GPL-2.0-or-later
#ifndef POCKETZIP_SQUASHFS_DECODER_H
#define POCKETZIP_SQUASHFS_DECODER_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct pocketzip_squashfs_decoder;
typedef int (*pocketzip_squashfs_read)(void *, uint64_t, void *, size_t);
int pocketzip_squashfs_decoder_create(unsigned method, unsigned block_size, unsigned flags,
                                     uint64_t bytes_used, pocketzip_squashfs_read read, void *opaque,
                                     struct pocketzip_squashfs_decoder **result);
void pocketzip_squashfs_decoder_destroy(struct pocketzip_squashfs_decoder *);
int pocketzip_squashfs_decode(struct pocketzip_squashfs_decoder *, const void *source,
                             unsigned source_size, void *destination, unsigned destination_size);
#ifdef __cplusplus
}
#endif
#endif
