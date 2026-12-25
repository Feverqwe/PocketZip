// SPDX-License-Identifier: GPL-2.0-only
#ifndef POCKETZIP_ARCHIVE_ATTRIBUTES_H
#define POCKETZIP_ARCHIVE_ATTRIBUTES_H
#include "7zip/Archive/IArchive.h"
#include "Common/MyString.h"
#include <cerrno>
#include <cstdint>
#include <map>
#include <memory>
#include <utility>
#include <vector>
struct ArchiveAttribute {
    AString rawName;
    UString name;
    std::vector<Byte> value;
};
HRESULT AppendArchiveAttribute(std::vector<ArchiveAttribute> &, const char *, const void *,
                               size_t) noexcept;

template <class File, class Item, class Id, class Reader, class FileId, class ReadAttrs,
          class GetInfo>
HRESULT PublishArchiveAttributes(std::vector<Item> &items, Id root, Reader &reader, FileId fileId,
                                 ReadAttrs readAttrs, GetInfo getInfo) {
    using Values = std::vector<ArchiveAttribute>;
    using OwnedValues = std::shared_ptr<const Values>;
    std::map<Id, OwnedValues> cache;
    const auto load = [&](Id id, OwnedValues &values) -> HRESULT {
        const auto found = cache.find(id);
        if (found != cache.end()) {
            values = found->second;
            return S_OK;
        }

        File file;
        RINOK(reader.OpenFile(id, file))
        struct Context {
            Values attributes;
            HRESULT result = S_OK;
        } context;
        const int error = readAttrs(
            file.get(), &context, [](void *opaque, const char *name, const void *value,
                                    size_t size) noexcept {
                auto &state = *static_cast<Context *>(opaque);
                state.result = AppendArchiveAttribute(state.attributes, name, value, size);
                return state.result == S_OK ? 0 : -EIO;
            });
        RINOK(context.result)
        RINOK(reader.Result(error))
        values = context.attributes.empty()
                     ? OwnedValues()
                     : std::make_shared<Values>(std::move(context.attributes));
        cache.emplace(id, values);
        return S_OK;
    };

    const auto append = [&](UInt32 parent, const OwnedValues &values) -> HRESULT {
        if (!values)
            return S_OK;
        for (const auto &attribute : *values) {
            if (items.size() == UINT32_MAX)
                return S_FALSE;
            Item item;
            item.parent = parent;
            item.attribute = std::shared_ptr<const ArchiveAttribute>(values, &attribute);
            item.path = items[parent].path;
            item.path += L':';
            item.path += attribute.name;
            item.inode = items[parent].inode;
            item.inode.mode = 0100444;
            item.inode.size = item.inode.packed_size = attribute.value.size();
            item.inode.nlink = 1;
            items.push_back(std::move(item));
        }
        return S_OK;
    };

    const UInt32 count = UInt32(items.size());
    for (UInt32 i = 0; i < count; ++i) {
        OwnedValues values;
        RINOK(load(fileId(items[i].inode), values))
        RINOK(append(i, values))
    }

    OwnedValues values;
    RINOK(load(root, values))
    if (!values)
        return S_OK;
    if (items.size() == UINT32_MAX)
        return S_FALSE;
    Item item;
    item.path = L"[ROOT]";
    for (UInt32 i = 0; i < count;) {
        if (items[i].path.IsEqualTo_NoCase(item.path)) {
            item.path += L'_';
            i = 0;
        } else {
            ++i;
        }
    }
    File file;
    RINOK(reader.OpenFile(root, file))
    getInfo(file.get(), &item.inode);
    const UInt32 parent = UInt32(items.size());
    items.push_back(std::move(item));
    return append(parent, values);
}
#endif
