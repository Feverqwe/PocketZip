#pragma once
#include "fileops/native/FileDir.h"
#include <QStringList>
#include <optional>

// One joined update callback owns this state. A provider that does not report
// publication leaves it unknown; an HRESULT alone cannot prove rollback safe.
class QtArchiveUpdatePublication {
  public:
    virtual ~QtArchiveUpdatePublication() = default;
    std::optional<bool> Published;
};

struct QtArchiveUpdateResult {
    HRESULT Result;
    std::optional<bool> Published;
    QStringList Diagnostics = {};
};

template <class Callback>
class ArchivePublicationProgress final : public NWindows::NFile::NDir::ICopyFileProgress {
  public:
    explicit ArchivePublicationProgress(Callback &callback) : callback_(callback) {}

    DWORD CopyFileProgress(UInt64 total, UInt64 current) override {
        result_ = callback_.MoveArc_Progress(total, current);
        return result_ == S_OK ? PROGRESS_CONTINUE : PROGRESS_CANCEL;
    }

    HRESULT Result() const { return result_; }

  private:
    Callback &callback_;
    HRESULT result_ = S_OK;
};
