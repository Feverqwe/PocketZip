// SPDX-License-Identifier: GPL-2.0-only
// 7-Zip archive presentation for the Linux Btrfs C read-side modules.
#include "formats/btrfs/btrfshandler.h"
#include "7zip/Common/RegisterArc.h"
#include "7zip/Common/StreamObjects.h"
#include "Common/ComTry.h"
#include "Common/IntToString.h"
#include "Common/StringConvert.h"
#include "Common/UTFConvert.h"
#include "Windows/PropVariant.h"
#include "Windows/TimeUtils.h"
#include "compat/linux/include/linux/kdev_t.h"
#include "archive/streams/seekposition.h"
#include "formats/common/extractfilestreams.h"
#include "formats/btrfs/btrfsarchivereader.h"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <set>
#include <string>
#include <utility>

namespace NArchive::NBtrfs {
bool IsDir(const btrfs_file_info &item) { return (item.mode & typeMask) == directoryType; }
bool HasData(const btrfs_file_info &item) {
    const UInt32 type = item.mode & typeMask;
    return type == regularType || type == symlinkType;
}
UString Text(const char *bytes, size_t size) {
    AString raw;
    raw.SetFrom(bytes, unsigned(size));
    UString result;
    if (!ConvertUTF8ToUnicode(raw, result))
        MultiByteToUnicodeString2(result, raw);
    return result;
}
namespace {
class FileStream final : public IInStream, public CMyUnknownImp {
    Z7_COM_UNKNOWN_IMP_2(ISequentialInStream, IInStream)
    CMyComPtr<IInArchive> owner_;
    std::shared_ptr<BtrfsArchiveReader> reader_;
    BtrfsFile file_;
    UInt64 position_ = 0, size_;

  public:
    FileStream(IInArchive *owner, std::shared_ptr<BtrfsArchiveReader> reader, BtrfsFile file,
               UInt64 size)
        : owner_(owner), reader_(std::move(reader)), file_(std::move(file)), size_(size) {}
    Z7_COM7F_IMF(Read(void *data, UInt32 size, UInt32 *processed)) override {
        std::lock_guard lock(reader_->mutex);
        if (processed)
            *processed = 0;
        if (position_ >= size_)
            return S_OK;
        if (size > size_ - position_)
            size = UInt32(size_ - position_);
        reader_->ResetTransport();
        size_t count = 0;
        const int error = btrfs_pread_file(file_.get(), position_, data, size, &count);
        position_ += count;
        if (reader_->extractCallback)
            reader_->completed += count;
        if (processed)
            *processed = UInt32(count);
        return reader_->Result(error);
    }
    Z7_COM7F_IMF(Seek(Int64 offset, UInt32 origin, UInt64 *position)) override {
        return SeekStreamPosition(offset, origin, size_, position_, position) == S_OK
                   ? S_OK
                   : E_INVALIDARG;
    }
};
} // namespace

int CHandler::Emit(void *context, const char *name, size_t size, uint64_t root, uint64_t ino,
                   unsigned int) {
    auto &tree = *static_cast<Tree *>(context);
    try {
        tree.result = tree.handler.AddItem(tree, name, size, {root, ino});
    } catch (const std::bad_alloc &) {
        tree.result = E_OUTOFMEMORY;
    } catch (...) {
        tree.result = E_FAIL;
    }
    return tree.result == S_OK ? 0 : 1;
}

HRESULT CHandler::AddItem(Tree &tree, const char *name, size_t size, BtrfsId nid) {
    if ((size == 1 && name[0] == '.') || (size == 2 && !memcmp(name, "..", 2)))
        return S_FALSE;
    if (!size || size > 255 || items_.size() == UINT32_MAX)
        return S_FALSE;
    for (size_t i = 0; i < size; ++i)
        if (!name[i] || name[i] == '/' || name[i] == '\\')
            return S_FALSE;
    if (!tree.names.emplace(name, size).second)
        return S_FALSE;
    Item item;
    item.parent = tree.directory.parent;
    item.path = tree.directory.prefix;
    if (item.path.Len() > UINT32_MAX - size - 1)
        return S_FALSE;
    item.path += Text(name, size);
    BtrfsFile file;
    RINOK(reader_->OpenFile(nid, file))
    btrfs_get_file_info(file.get(), &item.inode);
    if (IsDir(item.inode)) {
        if (!tree.directories.insert(nid).second)
            return S_FALSE;
        Pending child{item.path, nid, UInt32(items_.size())};
        child.prefix += L'/';
        tree.pending.push_back(std::move(child));
    } else if ((item.inode.mode & typeMask) == symlinkType) {
        if (!item.inode.size || item.inode.size >= 65536)
            return S_FALSE;
        std::vector<char> target(size_t(item.inode.size));
        size_t processed;
        RINOK(reader_->Result(
            btrfs_pread_file(file.get(), 0, target.data(), target.size(), &processed)))
        if (processed != target.size() || memchr(target.data(), 0, target.size()))
            return S_FALSE;
        item.symlink = Text(target.data(), target.size());
    }
    items_.push_back(std::move(item));
    reader_->files = items_.size();
    return S_OK;
}

HRESULT CHandler::ReadTree() {
    std::vector<Pending> pending{{UString(), reader_->rootId}};
    std::set<BtrfsId> directories{reader_->rootId};
    while (!pending.empty()) {
        Pending directory = std::move(pending.back());
        pending.pop_back();
        BtrfsFile file;
        RINOK(reader_->OpenFile(directory.nid, file))
        Tree tree{*this, directory, pending, directories, {}, S_OK};
        const int error = btrfs_read_directory(file.get(), &tree, Emit);
        RINOK(tree.result)
        RINOK(reader_->Result(error))
    }
    return S_OK;
}

HRESULT CHandler::ReadAttributes() {
    return PublishArchiveAttributes<BtrfsFile>(items_, reader_->rootId, *reader_,
                                               BtrfsFileId,
                                               btrfs_read_xattrs, btrfs_get_file_info);
}

Z7_COM7F_IMF(CHandler::Open(IInStream *stream, const UInt64 *, IArchiveOpenCallback *callback)) {
    COM_TRY_BEGIN
    Close();
    struct Reset {
        CHandler &handler;
        bool accepted = false;
        ~Reset() {
            if (handler.reader_)
                handler.reader_->openCallback = nullptr;
            if (!accepted) {
                // Preserve the diagnostic prepared in the guarded body;
                // cleanup must not allocate while unwinding an exception.
                handler.reader_.reset();
                handler.items_.clear();
            }
        }
    } reset{*this};
    reader_ = std::make_shared<BtrfsArchiveReader>();
    const HRESULT opened = reader_->Open(stream, callback);
    openError_ = reader_->openError;
    RINOK(opened)
    reader_->openCallback = callback;
    RINOK(ReadTree())
    RINOK(ReadAttributes())
    reset.accepted = true;
    return S_OK;
    COM_TRY_END
}

Z7_COM7F_IMF(CHandler::Close()) {
    reader_.reset();
    items_.clear();
    openError_.Empty();
    return S_OK;
}
Z7_COM7F_IMF(CHandler::GetNumberOfItems(UInt32 *count)) {
    *count = UInt32(items_.size());
    return S_OK;
}
Z7_COM7F_IMF(CHandler::GetStream(UInt32 index, ISequentialInStream **stream)) {
    COM_TRY_BEGIN
    *stream = nullptr;
    if (!reader_ || index >= items_.size())
        return E_INVALIDARG;
    std::lock_guard lock(reader_->mutex);
    const auto &item = items_[index];
    if (item.attribute) {
        const auto &value = item.attribute->value;
        Create_BufInStream_WithNewBuffer(value.data(), value.size(), stream);
        return S_OK;
    }
    if (IsDir(item.inode))
        return E_FAIL;
    BtrfsFile file;
    reader_->ResetTransport();
    RINOK(reader_->OpenFile(BtrfsFileId(item.inode), file))
    CMyComPtr<IInStream> result =
        new FileStream(this, reader_, std::move(file), HasData(item.inode) ? item.inode.size : 0);
    *stream = result.Detach();
    return S_OK;
    COM_TRY_END
}

Z7_COM7F_IMF(CHandler::Extract(const UInt32 *indices, UInt32 count, Int32 testMode,
                               IArchiveExtractCallback *callback)) {
    COM_TRY_BEGIN
    if (!reader_)
        return E_FAIL;
    std::lock_guard lock(reader_->mutex);
    const auto readError = [&] {
        switch (reader_->LastError()) {
        case -EILSEQ:
            return NExtract::NOperationResult::kCRCError;
        case -EOPNOTSUPP:
            return NExtract::NOperationResult::kUnsupportedMethod;
        default:
            return NExtract::NOperationResult::kDataError;
        }
    };
    return ExtractFileStreams(*this, items_, *reader_, indices, count, testMode, callback, IsDir,
                              HasData, readError);
    COM_TRY_END
}

static const Byte signature[] = {'_', 'B', 'H', 'R', 'f', 'S', '_', 'M'};
API_FUNC_static_IsArc IsArc_Btrfs(const Byte *data, size_t size) {
    const size_t offset = 65536 + 64;
    if (size < offset + sizeof(signature))
        return k_IsArc_Res_NEED_MORE;
    return memcmp(data + offset, signature, sizeof(signature)) ? k_IsArc_Res_NO : k_IsArc_Res_YES;
}
} // extern "C"
// Upstream CArcInfo stores fixed signature offsets in 16 bits. Its IsArc
// callback supports the Btrfs superblock location without changing that ABI.
REGISTER_ARC_I_NO_SIG("Btrfs", "btrfs img", nullptr, 0xF9, 0, 0, IsArc_Btrfs)
} // namespace NArchive::NBtrfs
