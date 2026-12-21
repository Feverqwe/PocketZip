// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_LZ4_FRAME_IO_H
#define POCKETZIP_LZ4_FRAME_IO_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct pocketzip_lz4_frame_io {
    void *opaque;
    int (*read)(void *, void *, size_t *);
    int (*write)(void *, const void *, size_t);
    int (*seek)(void *, uint64_t);
    int (*progress)(void *, uint64_t, uint64_t);
};
enum pocketzip_lz4_result {
    POCKETZIP_LZ4_OK,
    POCKETZIP_LZ4_DATA_ERROR,
    POCKETZIP_LZ4_UNEXPECTED_END,
    POCKETZIP_LZ4_MEMORY_ERROR,
    POCKETZIP_LZ4_IO_ERROR
};
int LZ4IO_decompressLZ4F(struct pocketzip_lz4_frame_io *io, uint64_t offset, uint64_t source_size,
                         uint64_t *consumed, uint64_t *produced);
#ifdef __cplusplus
}
#endif
#endif
