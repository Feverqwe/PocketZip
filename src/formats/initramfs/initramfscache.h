// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_INITRAMFS_CACHE_H
#define POCKETZIP_INITRAMFS_CACHE_H
#include "7zip/IStream.h"
HRESULT CreateInitramfsCache(IInStream **input, ISequentialOutStream **output);
#endif
