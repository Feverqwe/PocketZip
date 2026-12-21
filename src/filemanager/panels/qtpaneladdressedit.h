#pragma once

#include "Common/MyWindows.h"
#include "filemanager/panels/qtaddresssegment.h"
#include <QLineEdit>
#include <QPointer>
#include <functional>
#include <optional>
#include <vector>

class CPanel;

struct QtAddressDraft {
    explicit QtAddressDraft(const QLineEdit &edit);
    void Restore(QLineEdit &edit) const;

    QString text;

  private:
    int cursor_;
    int anchor_;
    bool modified_;
};

class QtPanelAddressEdit final : public QLineEdit {
  public:
    QtPanelAddressEdit(CPanel &panel, std::function<HRESULT(const QString &)> navigate,
                       QWidget *parent, std::function<void()> focusList = {});
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;
    bool Submit();
    void Cancel();
    void ShowCurrentPath(const QString &displayPath);
    void ReloadCurrentPath();
    const std::vector<QtAddressSegment> &LocationSegments();
    void SetFocusToList();
    void CancelPendingListFocus() { listFocusPending_ = false; }
    quint64 UserEditRevision() const { return userEditRevision_; }
    const std::optional<QtAddressDraft> &LastUserDraft() const { return lastUserDraft_; }

  protected:
    void keyPressEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;

  private:
    QPointer<CPanel> panel_;
    std::function<HRESULT(const QString &)> navigate_;
    std::function<void()> focusList_;
    bool listFocusPending_ = false;
    quint64 userEditRevision_ = 0;
    std::optional<QtAddressDraft> lastUserDraft_;
    UString displayedFolderPrefix_;
    std::optional<QString> displayedPath_;
    UString segmentsPath_;
    UInt64 segmentsRevision_ = UInt64(-1);
    std::vector<QtAddressSegment> segments_;
    QObject callbacks_;
};
