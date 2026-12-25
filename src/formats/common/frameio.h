// SPDX-License-Identifier: GPL-2.0-only
#pragma once

#include "7zip/Archive/IArchive.h"
#include "7zip/ICoder.h"
#include "7zip/Common/StreamUtils.h"
#include <cstdint>
#include <new>
#include <span>

namespace NArchive::NFramed {
struct FrameIo {
    IInStream *source;
    ISequentialOutStream *output;
    ICompressProgressInfo *progress;
    HRESULT result = S_OK;

    template <typename Action> int invoke(Action action) noexcept {
        try {
            result = action();
        } catch (const std::bad_alloc &) {
            result = E_OUTOFMEMORY;
        } catch (...) {
            result = E_FAIL;
        }
        return result != S_OK;
    }
    int read(std::span<std::byte> data, size_t &size) noexcept {
        return invoke([&] { return ReadStream(source, data.data(), &size); });
    }
    int write(std::span<const std::byte> data) noexcept {
        return invoke([&] { return WriteStream(output, data.data(), data.size()); });
    }
    int seek(std::uint64_t position) noexcept {
        return invoke([&] { return InStream_SeekSet(source, position); });
    }
    int checkpoint(std::uint64_t consumed, std::uint64_t produced) noexcept {
        const UInt64 inputSize = consumed, outputSize = produced;
        return invoke(
            [&] { return progress ? progress->SetRatioInfo(&inputSize, &outputSize) : S_OK; });
    }
    template <class Result>
    HRESULT finish(const Result &decoded, UInt64 &consumed, UInt64 &produced, Int32 &operation) const {
        using Status = decltype(decoded.status);
        using namespace NExtract::NOperationResult;

        consumed = decoded.consumed;
        produced = decoded.produced;
        if (result != S_OK)
            return result;
        if (decoded.status == Status::memory_error)
            return E_OUTOFMEMORY;
        if (decoded.status == Status::io_error)
            return E_FAIL;
        if (decoded.status == Status::ok)
            operation = kOK;
        else if (decoded.status == Status::unexpected_end)
            operation = kUnexpectedEnd;
        return S_OK;
    }
};

} // namespace NArchive::NFramed
