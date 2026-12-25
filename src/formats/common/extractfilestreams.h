// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "7zip/Archive/IArchive.h"
#include "7zip/Common/StreamUtils.h"
#include "Common/MyCom.h"
#include <array>
#include <cstdint>
#include <vector>

namespace NArchive {

template <class Item, class Reader, class IsDir, class HasData, class ReadError>
HRESULT ExtractFileStreams(IInArchiveGetStream &archive, const std::vector<Item> &items,
                           Reader &reader, const UInt32 *indices, UInt32 count, Int32 testMode,
                           IArchiveExtractCallback *callback, IsDir isDir, HasData hasData,
                           ReadError readError) {
    const bool all = count == UInt32(-1);
    if (all)
        count = UInt32(items.size());
    const auto itemIndex = [&](UInt32 i) { return all ? i : indices[i]; };
    const auto dataSize = [&](const Item &item) -> UInt64 {
        return hasData(item.inode) ? item.inode.size : 0;
    };

    UInt64 total = 0;
    for (UInt32 i = 0; i < count; ++i) {
        const UInt32 index = itemIndex(i);
        if (index >= items.size())
            return E_INVALIDARG;
        const UInt64 size = dataSize(items[index]);
        if (size > UINT64_MAX - total)
            return E_INVALIDARG;
        total += size;
    }
    RINOK(callback->SetTotal(total))
    reader.completed = 0;
    reader.ResetTransport();
    reader.extractCallback = callback;
    struct Reset {
        Reader &reader;
        ~Reset() { reader.extractCallback = nullptr; }
    } reset{reader};

    const Int32 askMode = testMode ? NExtract::NAskMode::kTest : NExtract::NAskMode::kExtract;
    for (UInt32 i = 0; i < count; ++i) {
        RINOK(callback->SetCompleted(&reader.completed))
        const UInt32 index = itemIndex(i);
        const Item &item = items[index];
        CMyComPtr<ISequentialOutStream> output;
        RINOK(callback->GetStream(index, &output, askMode))
        const UInt64 size = dataSize(item);
        const bool directory = isDir(item.inode);
        if (!testMode && !output && !directory) {
            reader.completed += size;
            continue;
        }
        RINOK(callback->PrepareOperation(askMode))

        Int32 operation = NExtract::NOperationResult::kOK;
        if (!directory && size) {
            CMyComPtr<ISequentialInStream> input;
            const HRESULT opened = archive.GetStream(index, &input);
            if (FAILED(opened))
                return opened;
            if (opened != S_OK)
                operation = NExtract::NOperationResult::kDataError;
            std::array<Byte, 65536> buffer;
            UInt64 processed = 0;
            while (operation == NExtract::NOperationResult::kOK && processed < size) {
                UInt32 done = 0;
                const HRESULT result = input->Read(buffer.data(), UInt32(buffer.size()), &done);
                if (FAILED(result))
                    return result;
                if (result != S_OK || !done || done > size - processed) {
                    operation = readError();
                    break;
                }
                if (output)
                    RINOK(WriteStream(output, buffer.data(), done))
                processed += done;
                if (item.attribute)
                    reader.completed += done;
            }
        }
        output.Release();
        RINOK(callback->SetOperationResult(operation))
    }
    return callback->SetCompleted(&reader.completed);
}

} // namespace NArchive
