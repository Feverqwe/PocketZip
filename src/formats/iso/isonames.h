// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_ISO_NAMES_H
#define POCKETZIP_ISO_NAMES_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
int pocketzip_iso_charset(const char *);
int pocketzip_iso_visible(unsigned char, int, int);
int pocketzip_iso_name(const unsigned char *, size_t, const unsigned char *, size_t, unsigned char,
                      int, char, int, char[1024]);
#ifdef __cplusplus
}
#endif
#endif
