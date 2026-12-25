#pragma once

#include "7zip/IStream.h"
#include <cstdint>

inline HRESULT SeekStreamPosition(Int64 offset, UInt32 origin, UInt64 size, UInt64 &current,
                                  UInt64 *position,
                                  HRESULT overflowResult = HRESULT_WIN32_ERROR_NEGATIVE_SEEK) {
    if (origin > STREAM_SEEK_END)
        return STG_E_INVALIDFUNCTION;
    const UInt64 base = origin == STREAM_SEEK_SET ? 0 : origin == STREAM_SEEK_CUR ? current : size;
    if (offset < 0 && UInt64(-(offset + 1)) + 1 > base)
        return HRESULT_WIN32_ERROR_NEGATIVE_SEEK;
    if (offset >= 0 && UInt64(offset) > UInt64(INT64_MAX) - base)
        return overflowResult;
    current = base + UInt64(offset);
    if (position)
        *position = current;
    return S_OK;
}
