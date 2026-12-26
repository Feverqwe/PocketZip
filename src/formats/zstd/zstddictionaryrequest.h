// SPDX-License-Identifier: LGPL-2.1-or-later
#pragma once

#include "7zip/IDecl.h"

inline constexpr GUID IID_IZstdDictionaryRequest = {
    0x7d423c3a, 0x82e0, 0x479c, {0xb2, 0x3e, 0x04, 0xd4, 0x59, 0xe7, 0xf3, 0xd1}};

struct Z7_DECLSPEC_NOVTABLE IZstdDictionaryRequest : public IUnknown {
    Z7_COM7F_PURE(GetZstdDictionary(UInt32 id, BSTR *path))
};

struct IZstdDictionaryUI {
    virtual bool CanChooseZstdDictionary() const = 0;
    virtual HRESULT ChooseZstdDictionary(UInt32 id, BSTR *path) = 0;
    virtual ~IZstdDictionaryUI() = default;
};
