#include "filemanager/panels/qtpaneladdressedit.h"
#include "filemanager/panels/Panel.h"
#include <QApplication>
#include <QKeyEvent>
#include <QTimer>
#include <utility>

QtPanelAddressEdit::QtPanelAddressEdit(CPanel &panel,
                                       std::function<HRESULT(const QString &)> navigate,
                                       QWidget *parent, std::function<void()> focusList)
    : QLineEdit(parent), panel_(&panel), navigate_(std::move(navigate)),
      focusList_(std::move(focusList)) {
#ifdef Q_OS_MACOS
    setAttribute(Qt::WA_LayoutUsesWidgetRect);
#endif
    setFrame(false);
    setTextMargins(4, 0, 4, 0);
    connect(this, &QLineEdit::returnPressed, &callbacks_, [this] { Submit(); });
    connect(this, &QLineEdit::textEdited, &callbacks_, [this] {
        ++userEditRevision_;
        lastUserDraft_.emplace(*this);
    });
    const auto updateSelection = [this] {
        if (lastUserDraft_ && lastUserDraft_->text == text())
            lastUserDraft_.emplace(*this);
    };
    connect(this, &QLineEdit::selectionChanged, &callbacks_, updateSelection);
    connect(this, &QLineEdit::cursorPositionChanged, &callbacks_, updateSelection);
}

QSize QtPanelAddressEdit::sizeHint() const {
    QSize size = QLineEdit::sizeHint();
    size.setHeight(qMax(size.height(), qMax(34, fontMetrics().height() + 16)));
    return size;
}

QSize QtPanelAddressEdit::minimumSizeHint() const {
    QSize size = QLineEdit::minimumSizeHint();
    size.setHeight(qMax(size.height(), qMax(34, fontMetrics().height() + 16)));
    return size;
}

bool QtPanelAddressEdit::Submit() {
    CancelPendingListFocus();
    if (!panel_)
        return false;
    const QtAddressDraft draft(*this);
    if (navigate_(ToQString(CPanel::PrepareBindPath(ToUString(draft.text)))) == S_OK) {
        SetFocusToList();
        return true;
    }
    if (window()->isActiveWindow())
        setFocus();
    draft.Restore(*this);
    return false;
}

void QtPanelAddressEdit::Cancel() {
    if (!panel_)
        return;
    const auto &path = panel_->GetCurrentFolderPrefix();
    ++userEditRevision_;
    lastUserDraft_.reset();
    setText(displayedPath_ && displayedFolderPrefix_ == path ? *displayedPath_ : ToQString(path));
    SetFocusToList();
}

void QtPanelAddressEdit::ShowCurrentPath(const QString &displayPath) {
    if (!panel_)
        return;
    panel_->LoadFullPath();
    setText(displayPath);
    displayedFolderPrefix_ = panel_->GetCurrentFolderPrefix();
    displayedPath_ = displayPath;
    panel_->RefreshTitle();
}

void QtPanelAddressEdit::ReloadCurrentPath() {
    if (!panel_)
        return;
    const bool editing = text() != ToQString(panel_->GetCurrentFolderPrefix());
    panel_->LoadFullPath();
    if (!editing) {
        displayedFolderPrefix_ = panel_->GetCurrentFolderPrefix();
        displayedPath_ = ToQString(displayedFolderPrefix_);
        setText(*displayedPath_);
    }
    panel_->RefreshTitle();
}

const std::vector<QtAddressSegment> &QtPanelAddressEdit::LocationSegments() {
    if (panel_) {
        panel_->LoadFullPath();
        const UString &path = panel_->GetCurrentFolderPrefix();
        if (segmentsPath_ != path || segmentsRevision_ != panel_->FolderBindingRevision()) {
            segmentsPath_ = path;
            segmentsRevision_ = panel_->FolderBindingRevision();
            segments_ = panel_->AddressAncestors();
        }
    }
    return segments_;
}

QtAddressDraft::QtAddressDraft(const QLineEdit &edit)
    : text(edit.text()), cursor_(edit.cursorPosition()), anchor_(cursor_),
      modified_(edit.isModified()) {
    if (edit.hasSelectedText())
        anchor_ = edit.selectionStart() == cursor_ ? edit.selectionEnd() : edit.selectionStart();
}

void QtAddressDraft::Restore(QLineEdit &edit) const {
    if (edit.text() != text)
        edit.setText(text);
    edit.setModified(modified_);
    if (anchor_ == cursor_)
        edit.setCursorPosition(cursor_);
    else
        edit.setSelection(anchor_, cursor_ - anchor_);
}

void QtPanelAddressEdit::SetFocusToList() {
    if (!panel_)
        return;
    listFocusPending_ = true;
    QTimer::singleShot(0, &callbacks_, [this] {
        if (!panel_ || !std::exchange(listFocusPending_, false))
            return;
        // A newer interaction may already have moved focus elsewhere.
        const QWidget *focus = QApplication::focusWidget();
        if (!focus)
            focus = window()->focusWidget();
        if (focus == this) {
            if (focusList_)
                focusList_();
            else
                panel_->SetFocusToList();
        }
    });
}

void QtPanelAddressEdit::keyPressEvent(QKeyEvent *event) {
    CancelPendingListFocus();
    if (event->key() == Qt::Key_Escape && panel_) {
        Cancel();
        return;
    }
    QLineEdit::keyPressEvent(event);
}

void QtPanelAddressEdit::mousePressEvent(QMouseEvent *event) {
    CancelPendingListFocus();
    QLineEdit::mousePressEvent(event);
}
