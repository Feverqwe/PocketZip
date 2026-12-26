// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "7zip/IStream.h"

HRESULT OpenLz4IndexedStream(IInStream *input, UInt64 size, ISequentialInStream **stream);
