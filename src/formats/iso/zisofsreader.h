// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_ZISOFS_READER_H
#define POCKETZIP_ZISOFS_READER_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
struct pocketzip_zisofs;
typedef int (*pocketzip_zisofs_read_fn)(void *, uint64_t, void *, size_t);
int pocketzip_zisofs_open(uint64_t, uint64_t, unsigned, unsigned, unsigned, pocketzip_zisofs_read_fn,
                         void *, struct pocketzip_zisofs **);
int pocketzip_zisofs_read(struct pocketzip_zisofs *, uint64_t, void *, size_t, size_t *);
void pocketzip_zisofs_close(struct pocketzip_zisofs *);
#ifdef __cplusplus
}
#endif
#endif
