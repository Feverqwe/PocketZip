// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_LZIP_IO_H
#define POCKETZIP_LZIP_IO_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct pocketzip_lzip_io {
    void *opaque;
    int (*read)(void *, void *, size_t *);
    int (*write)(void *, const void *, size_t);
    int (*progress)(void *, uint64_t, uint64_t);
};
enum pocketzip_lzip_result {
    POCKETZIP_LZIP_OK,
    POCKETZIP_LZIP_DATA_ERROR,
    POCKETZIP_LZIP_UNEXPECTED_END,
    POCKETZIP_LZIP_MEMORY_ERROR,
    POCKETZIP_LZIP_TRAILING_DATA,
    POCKETZIP_LZIP_IO_ERROR
};
int PocketZipLzipDecompress(struct pocketzip_lzip_io *io, uint64_t offset, uint64_t source_size,
                           uint64_t *consumed, uint64_t *produced);
#ifdef __cplusplus
}
#endif
#endif
