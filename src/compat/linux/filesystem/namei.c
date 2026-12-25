// SPDX-License-Identifier: GPL-2.0
/* Copyright (C) 1991, 1992 Linus Torvalds.
 * Page link termination adapted from Linux fs/namei.c.
 * The archive reader supplies the page after a successful read. */
#include "settings/pagelink.h"
#include <string.h>
#define min(a, b) ((a) < (b) ? (a) : (b))
#include "compat/linux/include/linux/namei.h"

size_t pocketzip_page_link(void *page, uint64_t file_size)
{
    nd_terminate_link(page, (size_t)file_size, POCKETZIP_PAGE_LINK_SIZE - 1);
    return strlen(page);
}
