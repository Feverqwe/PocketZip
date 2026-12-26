// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include "7zip/Archive/IArchive.h"
#include "7zip/ICoder.h"
#include <memory>
#include <optional>
#include <span>

namespace NArchive::NZstd {
struct SeekTable;

inline constexpr UInt32 kSeekTableMagic = 0x184d2a5e;
inline constexpr size_t kSeekTableFooterSize = 9;

struct SeekTableProbe {
    bool footerSignature = false;
    std::optional<UInt64> claimedOffset;
};

HRESULT ReadSeekTable(IInStream *input, UInt64 size, IArchiveOpenCallback *progress,
                      std::shared_ptr<SeekTable> &table, SeekTableProbe &probe);
UInt64 SeekTableSize(const SeekTable &table);
HRESULT OpenIndexedStream(std::shared_ptr<SeekTable> table, ISequentialInStream **stream);
HRESULT ExtractIndexedStream(const SeekTable &table, ISequentialOutStream *output,
                             ICompressProgressInfo *progress, Int32 &result,
                             std::span<const Byte> dictionary, bool ignoreFrameChecksum);
} // namespace NArchive::NZstd
