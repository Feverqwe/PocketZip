#include "dialogs/filepreview/qtfilepreview.h"
#include "localization/qtlangcontrols.h"
#include "settings/RegistryUtils.h"
#include "ui/controls/qtapplicationkeys.h"
#include "ui/controls/qtformcontrols.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/dialogs/qtdialogsurface.h"
#include "ui/theme/qtcommandicons.h"

#include <QAction>
#include <QApplication>
#include <QButtonGroup>
#include <QClipboard>
#include <QCoreApplication>
#include <QDialog>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QFrame>
#include <QHBoxLayout>
#include <QHexView/qhexview.h>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollBar>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStringDecoder>
#include <QStyle>
#include <QTextCursor>
#include <QThreadPool>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <limits>
#include <utility>

namespace {
constexpr qint64 kPageSize = 32 * 1024;
constexpr qint64 kSearchBlock = 256 * 1024;
constexpr int kByteGroup = 4;
constexpr int kDefaultTextSize = 13;
constexpr int kMinTextSize = 8;
constexpr int kMaxTextSize = 32;
constexpr auto kTextSizeKey = "FilePreview/TextPointSize";

class FilePreview {
    Q_DECLARE_TR_FUNCTIONS(FilePreview)
};

QString Hex(qint64 number, int width) {
    return QStringLiteral("%1").arg(number, width, 16, QLatin1Char('0')).toUpper();
}

QString DecodeUtf8Scalar(QByteArrayView bytes, qsizetype position, int &length) {
    const auto byte = static_cast<unsigned char>(bytes[position]);
    if (byte < 0xC2 || byte > 0xF4)
        return {};
    length = byte < 0xE0 ? 2 : byte < 0xF0 ? 3 : 4;
    if (length > bytes.size() - position)
        return {};
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless |
                                                     QStringConverter::Flag::ConvertInitialBom);
    const QString decoded = decoder(bytes.sliced(position, length));
    return decoder.hasError() ? QString() : decoded;
}

qsizetype AfterSplitCharacter(QByteArrayView bytes, qsizetype edge) {
    if (edge == 0 || edge == bytes.size())
        return edge;
    if (bytes[edge - 1] == '\r' && bytes[edge] == '\n')
        return edge + 1;
    if ((static_cast<unsigned char>(bytes[edge]) & 0xC0) != 0x80)
        return edge;
    auto start = edge - 1;
    while (start > 0 && edge - start < 3 &&
           (static_cast<unsigned char>(bytes[start]) & 0xC0) == 0x80)
        --start;
    int length = 0;
    if (!DecodeUtf8Scalar(bytes, start, length).isEmpty() && start + length > edge)
        return start + length;
    return edge;
}

QString RenderRaw(QByteArrayView bytes, bool atFileStart) {
    QString result;
    qsizetype position = atFileStart && bytes.startsWith("\xEF\xBB\xBF") ? 3 : 0;
    while (position < bytes.size()) {
        const auto byte = static_cast<unsigned char>(bytes[position]);
        if (byte >= 0xC2 && byte <= 0xF4) {
            int length = 0;
            const auto decoded = DecodeUtf8Scalar(bytes, position, length);
            if (!decoded.isEmpty() && decoded.front().category() != QChar::Other_Control &&
                decoded.front().category() != QChar::Other_Format &&
                decoded.front().category() != QChar::Separator_Line &&
                decoded.front().category() != QChar::Separator_Paragraph) {
                result += decoded;
                position += length;
                continue;
            }
        }
        if (byte == '\r' && position + 1 < bytes.size() && bytes[position + 1] == '\n') {
            ++position;
            continue;
        }
        if ((byte >= 32 && byte < 127) || byte == '\n' || byte == '\t')
            result += QChar(byte);
        else
            result += QStringLiteral("\\x") + Hex(byte, 2);
        ++position;
    }
    return result;
}

bool LooksLikeText(QByteArrayView bytes) {
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString decoded = decoder(bytes);
    if (decoder.hasError())
        return false;
    return std::ranges::none_of(decoded, [](QChar character) {
        return character.category() == QChar::Other_Control && character != u'\r' &&
               character != u'\n' && character != u'\t';
    });
}

class FilePreviewDialog : public QDialog {
  public:
    FilePreviewDialog(const QString &name, qint64 size, FilePreviewRead read,
                      const QString &settingsPath, QWidget *parent,
                      FilePreviewReadFragment readFragment = {});
    ~FilePreviewDialog() override { CancelRead(); }

  protected:
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void changeEvent(QEvent *event) override;

  private:
    void ShowPage(qint64 offset, qint64 match = -1);
    void DisplayPage(qint64 offset, qint64 match, const QByteArray &bytes, qint64 before,
                     qint64 length, bool extend = false);
    void LoadProgressivePage(qint64 offset, qint64 match);
    void SearchProgressively();
    void CancelRead();
    template <class Work> void StartRead(Work work);
    void GoToOffset();
    void FindNext();
    void SearchBlock();
    bool Read(qint64 offset, qint64 length, QByteArray &bytes);
    void UpdateWrap();
    QMenuBar *SetUpMenuBar(QToolButton &findButton, QToolButton &offsetButton);
    void SetUpTextZoom(QMenu &view);
    void SetTextSize(int size);
    void ApplyTextSize();
    void ShowTools(QLineEdit *field);
    void HideTools();
    void SetStatus(const QString &message = {});
    void ReflowHexPage();
    void ApplyHexColors();
    void UpdateHexPosition();
    QString HexAddress(qint64 address) const;
    bool IsRaw() const { return mode_->checkedId() == 0; }

    FilePreviewRead read_;
    FilePreviewReadFragment readFragment_;
    std::shared_ptr<std::atomic_bool> readCancelled_;
    qint64 size_;
    bool chooseMode_ = false;
    bool progressiveSearch_ = false;
    qint64 offset_ = 0;
    qint64 match_ = -1;
    qint64 searchOffset_ = 0;
    QByteArray needle_;
    QTimer search_;
    QButtonGroup *mode_;
    QToolButton *wrap_;
    QAction *wrapAction_ = nullptr;
    QToolButton *zoom_;
    QStackedWidget *tools_;
    QLineEdit *query_;
    QLineEdit *offsetInput_;
    QStackedWidget *viewers_;
    QPlainTextEdit *content_;
    QHexView *hexView_;
    QString range_;
    QLabel *status_;
    QLabel *hexPosition_;
    QAction *copyAddress_ = nullptr;
    QAction *copySelection_ = nullptr;
    QToolButton *previous_;
    QToolButton *next_;
    const QString settingsPath_;
    int textSize_ = kDefaultTextSize;
};

FilePreviewDialog::FilePreviewDialog(const QString &name, qint64 size, FilePreviewRead read,
                                     const QString &settingsPath, QWidget *parent,
                                     FilePreviewReadFragment readFragment)
    : QDialog(parent, Qt::Window), read_(std::move(read)), readFragment_(std::move(readFragment)),
      size_(size), chooseMode_(bool(readFragment_)),
      mode_(new QButtonGroup(this)), wrap_(new QToolButton(this)), zoom_(new QToolButton(this)),
      tools_(new QStackedWidget(this)), query_(new QtFormLineEdit(this)),
      offsetInput_(new QtFormLineEdit(this)), viewers_(new QStackedWidget(this)),
      content_(new QPlainTextEdit(viewers_)), hexView_(new QHexView(viewers_)),
      status_(new QtWrappingLabel(this)), hexPosition_(new QtWrappingLabel(this)),
      previous_(new QToolButton(this)),
      next_(new QToolButton(this)),
      settingsPath_(settingsPath.isEmpty() ? FmSettingsPath() : settingsPath) {
    setObjectName(QStringLiteral("filePreviewDialog"));
    setWindowTitle(name);
    QtApplyDialogSurface(*this);
    resize(680, 430);
    mode_->setObjectName(QStringLiteral("previewMode"));
    auto *raw = new QToolButton(this);
    raw->setText(FilePreview::tr("Raw"));
    auto *hex = new QToolButton(this);
    hex->setText(FilePreview::tr("Hex"));
    raw->setCheckable(true);
    hex->setCheckable(true);
    mode_->addButton(raw, 0);
    mode_->addButton(hex, 1);
    wrap_->setObjectName(QStringLiteral("previewWrapLines"));
    wrap_->setAccessibleName(FilePreview::tr("Wrap lines"));
    wrap_->setToolTip(wrap_->accessibleName());
    wrap_->setCheckable(true);
    wrap_->setChecked(true);
    wrap_->setIcon(QtCommandSymbol(QtCommandIcon::WrapLines, wrap_));
    wrap_->setIconSize(QSize(16, 16));
    auto wrapSizePolicy = wrap_->sizePolicy();
    wrapSizePolicy.setRetainSizeWhenHidden(true);
    wrap_->setSizePolicy(wrapSizePolicy);
    query_->setAccessibleName(FilePreview::tr("Search"));
    query_->setMaxLength(1024);
    offsetInput_->setAccessibleName(FilePreview::tr("Byte offset"));
    offsetInput_->setPlaceholderText(FilePreview::tr("Byte offset (decimal or 0x…)"));
    content_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    content_->setReadOnly(true);
    content_->setFrameShape(QFrame::NoFrame);
    content_->document()->setDocumentMargin(9);
    content_->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    content_->setAccessibleName(FilePreview::tr("File contents"));
    hexView_->setObjectName(QStringLiteral("previewHex"));
    hexView_->setAccessibleName(FilePreview::tr("File contents"));
    hexView_->setReadOnly(true);
    hexView_->setFrameShape(QFrame::NoFrame);
    const auto addressDigits = QString::number(std::max<qint64>(0, size - 1), 16).size();
    hexView_->setAddressWidth(size < 0 ? 16 : qMax(8, int(addressDigits)));
    hexView_->setGroupLength(kByteGroup);
    hexView_->setCursorMode(QHexCursor::Mode::Overwrite);
    ApplyHexColors();
    auto *copyHex = new QShortcut(QKeySequence::Copy, hexView_);
    copyHex->setContext(Qt::WidgetShortcut);
    connect(copyHex, &QShortcut::activated, hexView_, [this] { hexView_->copy(true); });
    viewers_->addWidget(content_);
    viewers_->addWidget(hexView_);
    status_->setTextFormat(Qt::PlainText);
    status_->setWordWrap(true);
    status_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto statusFont = status_->font();
    if (statusFont.pointSizeF() > 10)
        statusFont.setPointSizeF(statusFont.pointSizeF() - 1);
    status_->setFont(statusFont);
    hexPosition_->setObjectName(QStringLiteral("previewHexPosition"));
    hexPosition_->setTextFormat(Qt::PlainText);
    hexPosition_->setAlignment(Qt::AlignCenter);
    hexPosition_->setFont(statusFont);
    hexPosition_->setWordWrap(true);
    hexPosition_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    auto *find = new QPushButton(FilePreview::tr("Find next"), this);
    auto *go = new QPushButton(FilePreview::tr("Go to offset"), this);
    find->setObjectName(QStringLiteral("previewFindNext"));
    go->setObjectName(QStringLiteral("previewGoToOffset"));
    query_->setObjectName(QStringLiteral("previewSearch"));
    offsetInput_->setObjectName(QStringLiteral("previewOffset"));
    status_->setObjectName(QStringLiteral("previewStatus"));
    auto *showFind = new QToolButton(this);
    showFind->setText(FilePreview::tr("Find…"));
    showFind->setObjectName(QStringLiteral("previewShowFind"));
    auto *showOffset = new QToolButton(this);
    showOffset->setText(FilePreview::tr("Offset…"));
    showOffset->setObjectName(QStringLiteral("previewShowOffset"));
    for (auto *button : {raw, hex, wrap_, zoom_, showFind, showOffset, previous_, next_}) {
        button->setAutoRaise(true);
        button->setStyleSheet(QStringLiteral(
            "QToolButton { border: 1px solid transparent; border-radius: 4px; padding: 2px 6px; }"
            "QToolButton:hover { background: palette(alternate-base); }"
            "QToolButton:checked { background: palette(highlight); color: "
            "palette(highlighted-text); }"
            "QToolButton:focus { border-color: palette(highlight); }"));
    }
    previous_->setText(QStringLiteral("‹"));
    previous_->setAccessibleName(FilePreview::tr("Previous page"));
    previous_->setToolTip(previous_->accessibleName());
    next_->setText(QStringLiteral("›"));
    next_->setAccessibleName(FilePreview::tr("Next page"));
    next_->setToolTip(next_->accessibleName());
    previous_->setVisible(size_ < 0 || size_ > kPageSize);
    next_->setVisible(size_ < 0 || size_ > kPageSize);
    previous_->setEnabled(false);
    next_->setEnabled(false);
    const auto addTool = [this, showFind](QLineEdit *field, QPushButton *submit) {
        auto *bar = new QWidget(tools_);
        auto *row = new QHBoxLayout(bar);
        row->setContentsMargins(8, 0, 8, 4);
        row->addWidget(field, 1);
        row->addWidget(submit);
        submit->setAutoDefault(false);
        auto *hide = new QToolButton(bar);
        hide->setAutoRaise(true);
        hide->setStyleSheet(showFind->styleSheet());
        hide->setText(QStringLiteral("×"));
        hide->setAccessibleName(FilePreview::tr("Hide controls"));
        hide->setToolTip(hide->accessibleName());
        row->addWidget(hide);
        connect(hide, &QToolButton::clicked, this, &FilePreviewDialog::HideTools);
        tools_->addWidget(bar);
    };
    addTool(query_, find);
    addTool(offsetInput_, go);
    tools_->hide();
    auto *footer = new QHBoxLayout;
    footer->setContentsMargins(8, 3, 8, 3);
    footer->setSpacing(4);
    footer->addWidget(raw);
    footer->addWidget(hex);
    footer->addWidget(wrap_);
    footer->addWidget(zoom_);
    footer->addWidget(status_, 1);
    status_->setAlignment(Qt::AlignCenter);
    footer->addWidget(previous_);
    footer->addWidget(next_);
    footer->addWidget(showFind);
    footer->addWidget(showOffset);
    auto *separator = new QFrame(this);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Plain);
    separator->setForegroundRole(QPalette::Mid);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->setMenuBar(SetUpMenuBar(*showFind, *showOffset));
    layout->addWidget(viewers_, 1);
    layout->addWidget(separator);
    layout->addWidget(tools_);
    layout->addWidget(hexPosition_);
    layout->addLayout(footer);
    connect(hexView_, &QHexView::positionChanged, this, &FilePreviewDialog::UpdateHexPosition);

    QByteArray sample;
    const bool text = readFragment_ || (Read(0, qMin(size_, kPageSize), sample) && LooksLikeText(sample));
    mode_->button(text ? 0 : 1)->setChecked(true);
    UpdateWrap();
    query_->setPlaceholderText(IsRaw() ? FilePreview::tr("Find text")
                                       : FilePreview::tr("Find bytes, e.g. 4D 5A"));
    ShowPage(0);
    connect(mode_, &QButtonGroup::idToggled, this, [this](int, bool checked) {
        if (!checked)
            return;
        chooseMode_ = false;
        UpdateWrap();
        query_->clear();
        query_->setPlaceholderText(IsRaw() ? FilePreview::tr("Find text")
                                           : FilePreview::tr("Find bytes, e.g. 4D 5A"));
        ShowPage(offset_);
    });
    connect(query_, &QLineEdit::textChanged, this, [this] {
        search_.stop();
        if (progressiveSearch_) {
            CancelRead();
            progressiveSearch_ = false;
        }
        SetStatus();
        match_ = -1;
    });
    connect(wrap_, &QToolButton::toggled, this, &FilePreviewDialog::UpdateWrap);
    connect(previous_, &QToolButton::clicked, this,
            [this] { ShowPage(std::max<qint64>(0, offset_ - kPageSize)); });
    connect(next_, &QToolButton::clicked, this, [this] { ShowPage(offset_ + kPageSize); });
    connect(go, &QPushButton::clicked, this, &FilePreviewDialog::GoToOffset);
    connect(offsetInput_, &QLineEdit::returnPressed, this, &FilePreviewDialog::GoToOffset);
    connect(find, &QPushButton::clicked, this, &FilePreviewDialog::FindNext);
    connect(query_, &QLineEdit::returnPressed, this, &FilePreviewDialog::FindNext);
    connect(&search_, &QTimer::timeout, this, &FilePreviewDialog::SearchBlock);
    viewers_->currentWidget()->setFocus();
}

void FilePreviewDialog::UpdateWrap() {
    wrap_->setVisible(IsRaw());
    wrapAction_->setEnabled(IsRaw());
    viewers_->setCurrentWidget(IsRaw() ? static_cast<QWidget *>(content_) : hexView_);
    UpdateHexPosition();
    content_->setLineWrapMode(IsRaw() && wrap_->isChecked() ? QPlainTextEdit::WidgetWidth
                                                            : QPlainTextEdit::NoWrap);
}

QMenuBar *FilePreviewDialog::SetUpMenuBar(QToolButton &findButton, QToolButton &offsetButton) {
    auto *bar = new QMenuBar(this);
    auto *file = bar->addMenu(FilePreview::tr("&File"));
    auto *edit = bar->addMenu(FilePreview::tr("&Edit"));
    auto *view = bar->addMenu(FilePreview::tr("&View"));

    auto *close = file->addAction(FilePreview::tr("Close Preview"), this, &QDialog::reject);
    close->setMenuRole(QAction::NoRole);
    close->setShortcuts(QKeySequence::Close);
    addAction(close);

    const auto addTool = [this, edit](QToolButton &button, QLineEdit *field, const char *label,
                                      const QKeySequence &shortcut) {
        auto *action =
            edit->addAction(FilePreview::tr(label), this, [this, field] { ShowTools(field); });
        action->setShortcut(shortcut);
        addAction(action);
        connect(&button, &QToolButton::clicked, action, &QAction::trigger);
        const auto key = shortcut.toString(QKeySequence::NativeText);
        if (!key.isEmpty())
            button.setProperty("languageToolTipSuffix", QStringLiteral(" (%1)").arg(key));
        QtBindLocalToolTip(&button, "FilePreview", label);
    };
    addTool(findButton, query_, QT_TRANSLATE_NOOP("FilePreview", "Find…"), QKeySequence::Find);
    addTool(offsetButton, offsetInput_, QT_TRANSLATE_NOOP("FilePreview", "Offset…"),
            QKeySequence(QtApplicationKeys::PreviewOffset));
    edit->addSeparator();
    copyAddress_ = edit->addAction(FilePreview::tr("Copy address"), this, [this] {
        QApplication::clipboard()->setText(HexAddress(hexView_->hexCursor()->address()));
    });
    copyAddress_->setObjectName(QStringLiteral("previewCopyAddress"));
    copySelection_ = edit->addAction(FilePreview::tr("Copy selection as HEX"), this,
                                     [this] { hexView_->copy(true); });
    copySelection_->setObjectName(QStringLiteral("previewCopyHexSelection"));

    wrapAction_ = view->addAction(FilePreview::tr("Wrap lines"));
    wrapAction_->setObjectName(QStringLiteral("previewWrapAction"));
    wrapAction_->setCheckable(true);
    wrapAction_->setChecked(wrap_->isChecked());
    connect(wrapAction_, &QAction::toggled, wrap_, &QToolButton::setChecked);
    connect(wrap_, &QToolButton::toggled, wrapAction_, &QAction::setChecked);
    view->addSeparator();
    SetUpTextZoom(*view);
    return bar;
}

void FilePreviewDialog::SetUpTextZoom(QMenu &view) {
    const QSettings settings(settingsPath_, QSettings::IniFormat);
    bool ok = false;
    const int stored = settings.value(kTextSizeKey).toInt(&ok);
    if (ok)
        textSize_ = std::clamp(stored, kMinTextSize, kMaxTextSize);
    ApplyTextSize();
    zoom_->setObjectName(QStringLiteral("previewTextSize"));
    zoom_->setText(QStringLiteral("Aa"));
    zoom_->setAccessibleName(FilePreview::tr("Text size"));
    zoom_->setToolTip(zoom_->accessibleName());
    zoom_->setPopupMode(QToolButton::InstantPopup);
    zoom_->setStyleSheet(
        zoom_->styleSheet() +
        QStringLiteral("QToolButton::menu-indicator { image: none; width: 0px; }"));
    auto *menu = new QMenu(zoom_);
    zoom_->setMenu(menu);
    const auto add = [this, menu, &view](const QString &label, const QList<QKeySequence> &shortcuts,
                                         const auto &change) {
        auto *action = view.addAction(label);
        menu->addAction(action);
        action->setShortcuts(shortcuts);
        addAction(action);
        connect(action, &QAction::triggered, this,
                [this, change] { SetTextSize(change(textSize_)); });
    };
    auto increase = QKeySequence::keyBindings(QKeySequence::ZoomIn);
    const QKeySequence equals(Qt::CTRL | Qt::Key_Equal);
    if (!increase.contains(equals))
        increase.append(equals);
    add(FilePreview::tr("Increase text size"), increase, [](int size) { return size + 1; });
    add(FilePreview::tr("Decrease text size"), QKeySequence::keyBindings(QKeySequence::ZoomOut),
        [](int size) { return size - 1; });
    add(FilePreview::tr("Reset text size"), {QKeySequence(Qt::CTRL | Qt::Key_0)},
        [](int) { return kDefaultTextSize; });
}

void FilePreviewDialog::SetTextSize(int size) {
    textSize_ = std::clamp(size, kMinTextSize, kMaxTextSize);
    ApplyTextSize();
    ReflowHexPage();
    QSettings(settingsPath_, QSettings::IniFormat).setValue(kTextSizeKey, textSize_);
}

void FilePreviewDialog::ApplyTextSize() {
    auto font = content_->font();
    font.setPointSize(textSize_);
    content_->setFont(font);
    hexView_->setFont(font);
}

void FilePreviewDialog::resizeEvent(QResizeEvent *event) {
    QDialog::resizeEvent(event);
    ReflowHexPage();
}

void FilePreviewDialog::changeEvent(QEvent *event) {
    QDialog::changeEvent(event);
    if (event->type() == QEvent::PaletteChange)
        ApplyHexColors();
}

void FilePreviewDialog::ApplyHexColors() {
    auto options = hexView_->options();
    const auto colors = palette();
    options.header_format.background = colors.brush(QPalette::Button);
    options.header_format.foreground = colors.color(QPalette::ButtonText);
    options.address_format.background = colors.brush(QPalette::AlternateBase);
    options.address_format.foreground = colors.color(QPalette::Text);
    hexView_->setOptions(options);
}

QString FilePreviewDialog::HexAddress(qint64 address) const {
    return QStringLiteral("0x") + Hex(address, hexView_->addressWidth());
}

void FilePreviewDialog::UpdateHexPosition() {
    const auto *cursor = hexView_->hexCursor();
    const auto length = hexView_->hexDocument()->length();
    const auto base = qint64(hexView_->baseAddress());
    const bool hasAddress = !IsRaw() && cursor->offset() >= 0 && cursor->offset() < length;
    const auto first = cursor->selectionStartOffset();
    const auto end = qMin(cursor->selectionEndOffset(), length - 1);
    const bool hasSelection = !IsRaw() && first >= 0 && first <= end && cursor->hasSelection();
    copyAddress_->setEnabled(hasAddress);
    copySelection_->setEnabled(hasSelection);
    hexPosition_->setVisible(hasAddress || hasSelection);
    if (hasSelection) {
        hexPosition_->setText(FilePreview::tr("Selection %1–%2 (%n byte(s))", nullptr,
                                              int(end - first + 1))
                                  .arg(HexAddress(base + first), HexAddress(base + end)));
    } else if (hasAddress) {
        hexPosition_->setText(FilePreview::tr("Address %1").arg(HexAddress(cursor->address())));
    }
}

void FilePreviewDialog::ReflowHexPage() {
    if (IsRaw())
        return;

    const qreal available = width() - style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    const int columns = int(available / QFontMetricsF(hexView_->font()).horizontalAdvance(u' '));
    const int addressAndPadding = hexView_->addressWidth() + 5;
    const int groupWidth = 3 * kByteGroup + 1;
    const auto rowBytes = unsigned(qMax(1, (columns - addressAndPadding) / groupWidth) * kByteGroup);
    if (rowBytes == hexView_->lineLength())
        return;

    auto *cursor = hexView_->hexCursor();
    const auto caret = cursor->offset();
    const auto first = cursor->selectionStartOffset();
    const auto anchor = caret == first ? cursor->selectionEndOffset() : first;
    auto *scroll = hexView_->verticalScrollBar();
    const qint64 top = qint64(scroll->value()) * hexView_->lineLength();

    hexView_->setLineLength(rowBytes);
    cursor->move(anchor);
    cursor->select(caret);
    scroll->setValue(int(top / rowBytes));
}

void FilePreviewDialog::ShowTools(QLineEdit *field) {
    tools_->setCurrentWidget(field->parentWidget());
    tools_->show();
    field->setFocus();
    field->selectAll();
}

void FilePreviewDialog::HideTools() {
    tools_->hide();
    viewers_->currentWidget()->setFocus();
}

void FilePreviewDialog::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape && tools_->isVisible()) {
        HideTools();
        event->accept();
        return;
    }
    QDialog::keyPressEvent(event);
}

void FilePreviewDialog::SetStatus(const QString &message) {
    const auto &text = message.isEmpty() ? range_ : message;
    status_->setText(text);
    status_->setToolTip(text);
}

bool FilePreviewDialog::Read(qint64 offset, qint64 length, QByteArray &bytes) {
    bytes = length == 0 ? QByteArray() : read_(offset, length);
    if (bytes.size() == length)
        return true;
    SetStatus(FilePreview::tr("Could not read the file at offset %1.").arg(offset));
    return false;
}

void FilePreviewDialog::ShowPage(qint64 offset, qint64 match) {
    search_.stop();
    progressiveSearch_ = false;
    if (readFragment_) {
        LoadProgressivePage(offset, match);
        return;
    }
    const auto length = qMin(kPageSize, size_ - offset);
    // Keep UTF-8 scalars and CRLF intact at Raw page boundaries.
    const auto before = IsRaw() ? std::min<qint64>(3, offset) : 0;
    const auto after = IsRaw() ? std::min<qint64>(3, size_ - offset - length) : 0;
    QByteArray bytes;
    if (!Read(offset - before, length + before + after, bytes))
        return;
    DisplayPage(offset, match, bytes, before, length);
}

void FilePreviewDialog::DisplayPage(qint64 offset, qint64 match, const QByteArray &bytes,
                                    qint64 before, qint64 length, bool extend) {
    if (!IsRaw()) {
        length = qMin<qint64>(length, bytes.size() - before);
    }
    const auto first = IsRaw() ? AfterSplitCharacter(bytes, before) : 0;
    const auto pageBegin = IsRaw() ? first : before;
    const auto last = IsRaw() ? AfterSplitCharacter(bytes, before + length) : before + length;
    const auto page = QByteArrayView(bytes).sliced(pageBegin, qMax<qint64>(0, last - pageBegin));
    const auto pageSize = page.size();
    const auto start = offset - before + pageBegin;
    match_ = needle_.isEmpty() ? -1 : match;
    offset_ = offset;
    if (IsRaw()) {
        const auto cursor = content_->textCursor();
        const int anchor = cursor.anchor(), caret = cursor.position();
        content_->setPlainText(RenderRaw(page, start == 0));
        if (extend) {
            QTextCursor restored(content_->document());
            const int limit = content_->document()->characterCount() - 1;
            restored.setPosition((std::min)(anchor, limit));
            restored.setPosition((std::min)(caret, limit), QTextCursor::KeepAnchor);
            content_->setTextCursor(restored);
        }
    } else {
        auto *cursor = hexView_->hexCursor();
        const auto caret = cursor->offset();
        const auto firstSelected = cursor->selectionStartOffset();
        const auto anchor = caret == firstSelected ? cursor->selectionEndOffset() : firstSelected;
        const int scroll = hexView_->verticalScrollBar()->value();
        hexView_->setBaseAddress(start);
        hexView_->setData(page.toByteArray());
        ReflowHexPage();
        if (extend) {
            cursor->move(anchor);
            cursor->select(caret);
            hexView_->verticalScrollBar()->setValue(scroll);
        }
        UpdateHexPosition();
    }
    previous_->setEnabled(offset > 0);
    next_->setEnabled(size_ < 0 || start + pageSize < size_);
    if (size_ == 0)
        range_ = FilePreview::tr("Empty file");
    else if (size_ < 0)
        range_ = FilePreview::tr("Bytes %1–%2").arg(start).arg(start + pageSize - 1);
    else
        range_ = FilePreview::tr("Bytes %1–%2 of %3").arg(start).arg(start + pageSize - 1).arg(size_);
    SetStatus();
    if (match < 0)
        return;
    const auto relative = match - start;
    if (relative < 0 || relative >= pageSize)
        return;
    if (IsRaw()) {
        QTextCursor cursor(content_->document());
        const auto position = RenderRaw(page.first(relative), start == 0).size();
        const auto selected = RenderRaw(
            page.sliced(relative, std::min<qint64>(needle_.size(), page.size() - relative)), false);
        const auto end = std::min<qsizetype>(position + selected.size(),
                                             content_->document()->characterCount() - 1);
        cursor.setPosition(static_cast<int>(position));
        cursor.setPosition(static_cast<int>(end), QTextCursor::KeepAnchor);
        content_->setTextCursor(cursor);
        content_->ensureCursorVisible();
    } else {
        auto *cursor = hexView_->hexCursor();
        const auto count = qMin<qint64>(qMax<qsizetype>(1, needle_.size()), pageSize - relative);
        const auto lastByte = relative + count - 1;
        cursor->move(lastByte);
        cursor->select(relative);
    }
    if (!needle_.isEmpty())
        SetStatus(FilePreview::tr("Match at offset %1").arg(match));
}

void FilePreviewDialog::CancelRead() {
    if (readCancelled_)
        readCancelled_->store(true);
}

template <class Work> void FilePreviewDialog::StartRead(Work work) {
    CancelRead();
    readCancelled_ = std::make_shared<std::atomic_bool>(false);
    auto publish = [dialog = QPointer(this), cancelled = readCancelled_](auto update) {
        QMetaObject::invokeMethod(
            QCoreApplication::instance(),
            [dialog, cancelled, update = std::move(update)] {
                if (dialog && !cancelled->load())
                    update(*dialog);
            },
            Qt::QueuedConnection);
    };
    QThreadPool::globalInstance()->start(
        [read = readFragment_, cancelled = readCancelled_, publish = std::move(publish),
         work = std::move(work)] { work(read, *cancelled, publish); });
}

void FilePreviewDialog::LoadProgressivePage(qint64 offset, qint64 match) {
    const auto before = qMin<qint64>(3, offset);
    const auto start = offset - before;
    const auto limit = size_ < 0 ? (std::numeric_limits<qint64>::max)() : size_;
    const auto count = qMin(kPageSize + before + 3, limit - start);
    SetStatus(FilePreview::tr("Reading…"));
    StartRead([=](const auto &read, const auto &cancelled, const auto &publish) {
        QByteArray bytes;
        bool shown = false;
        qint64 total = -1;
        const auto show = [&](bool extend) {
            publish([=](FilePreviewDialog &dialog) {
                if (total >= 0)
                    dialog.size_ = total;
                if (dialog.size_ >= 0 && offset >= dialog.size_ && (offset || match >= 0)) {
                    dialog.next_->setEnabled(dialog.offset_ + kPageSize < dialog.size_);
                    dialog.SetStatus(FilePreview::tr("Enter a byte offset within the file."));
                    return;
                }
                if (dialog.chooseMode_) {
                    dialog.chooseMode_ = false;
                    const QSignalBlocker guard(dialog.mode_);
                    dialog.mode_->button(LooksLikeText(bytes) ? 0 : 1)->setChecked(true);
                    dialog.UpdateWrap();
                    dialog.query_->setPlaceholderText(
                        dialog.IsRaw() ? FilePreview::tr("Find text")
                                       : FilePreview::tr("Find bytes, e.g. 4D 5A"));
                    dialog.viewers_->currentWidget()->setFocus();
                }
                const auto length = qBound<qint64>(0, bytes.size() - before, kPageSize);
                dialog.DisplayPage(offset, match, bytes, qMin<qint64>(before, bytes.size()),
                                   length, extend);
            });
        };
        while (!cancelled.load() && bytes.size() < count) {
            const auto part = read(start + bytes.size(), count - bytes.size(), cancelled);
            if (part.bytes.isNull()) {
                const auto failed = start + bytes.size();
                publish([=](FilePreviewDialog &dialog) {
                    dialog.SetStatus(FilePreview::tr("Could not read the file at offset %1.")
                                         .arg(failed));
                });
                return;
            }
            if (part.size >= 0)
                total = part.size;
            if (part.bytes.isEmpty())
                break;
            bytes += part.bytes;
            if (!shown && bytes.size() > before && bytes.size() < count &&
                (match < 0 || match - start < bytes.size())) {
                show(false);
                shown = true;
            }
        }
        if (!cancelled.load())
            show(shown);
    });
}

void FilePreviewDialog::SearchProgressively() {
    progressiveSearch_ = true;
    StartRead([offset = searchOffset_, needle = needle_](const auto &read, const auto &cancelled,
                                                        const auto &publish) {
        qint64 cursor = offset;
        QByteArray suffix;
        while (!cancelled.load()) {
            auto part = read(cursor, kSearchBlock, cancelled);
            if (part.bytes.isEmpty()) {
                publish([failed = part.bytes.isNull(), cursor, total = part.size](
                            FilePreviewDialog &dialog) {
                    dialog.progressiveSearch_ = false;
                    dialog.match_ = -1;
                    if (total >= 0)
                        dialog.size_ = total;
                    dialog.SetStatus(failed
                                         ? FilePreview::tr("Could not read the file at offset %1.")
                                               .arg(cursor)
                                         : FilePreview::tr("No further matches."));
                });
                return;
            }
            QByteArray bytes = suffix + part.bytes;
            const auto found = bytes.indexOf(needle);
            if (found >= 0) {
                const auto address = cursor - suffix.size() + found;
                publish([address](FilePreviewDialog &dialog) {
                    dialog.ShowPage(address - address % kByteGroup, address);
                });
                return;
            }
            suffix = bytes.right(needle.size() - 1);
            cursor += part.bytes.size();
        }
    });
}

void FilePreviewDialog::GoToOffset() {
    const auto input = offsetInput_->text().trimmed();
    const bool hex = input.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive);
    bool ok = false;
    const qint64 address = (hex ? input.mid(2) : input).toLongLong(&ok, hex ? 16 : 10);
    if (!ok || address < 0 || (size_ >= 0 && address >= size_)) {
        SetStatus(FilePreview::tr("Enter a byte offset within the file."));
        return;
    }
    needle_.clear();
    const auto relative = address - qint64(hexView_->baseAddress());
    if (!IsRaw() && relative >= 0 && relative < hexView_->hexDocument()->length()) {
        search_.stop();
        if (progressiveSearch_) {
            CancelRead();
            progressiveSearch_ = false;
        }
        match_ = -1;
        hexView_->hexCursor()->move(relative);
        SetStatus();
    } else {
        const auto alignment = IsRaw() ? kByteGroup : kPageSize;
        ShowPage(address - address % alignment, address);
    }
    HideTools();
}

void FilePreviewDialog::FindNext() {
    search_.stop();
    auto input = query_->text();
    if (IsRaw()) {
        needle_ = input.toUtf8();
    } else {
        input.remove(QRegularExpression(QStringLiteral("\\s")));
        static const QRegularExpression hex(QStringLiteral("\\A(?:[0-9a-fA-F]{2})+\\z"));
        if (!hex.match(input).hasMatch()) {
            SetStatus(FilePreview::tr("Enter complete hexadecimal bytes."));
            return;
        }
        needle_ = QByteArray::fromHex(input.toLatin1());
    }
    if (needle_.isEmpty())
        return;
    searchOffset_ = match_ >= 0 ? match_ + 1 : offset_;
    if (match_ < 0 && !IsRaw() && copyAddress_->isEnabled())
        searchOffset_ = hexView_->hexCursor()->address();
    SetStatus(FilePreview::tr("Searching…"));
    if (readFragment_)
        SearchProgressively();
    else
        search_.start(0);
}

void FilePreviewDialog::SearchBlock() {
    const auto remaining = size_ - searchOffset_;
    if (remaining < needle_.size()) {
        search_.stop();
        match_ = -1;
        SetStatus(FilePreview::tr("No further matches."));
        return;
    }
    QByteArray bytes;
    const auto length = qMin(remaining, kSearchBlock + needle_.size() - 1);
    if (!Read(searchOffset_, length, bytes)) {
        search_.stop();
        return;
    }
    const qsizetype found = bytes.indexOf(needle_);
    if (found >= 0) {
        const auto address = searchOffset_ + found;
        ShowPage(address - address % kByteGroup, address);
    } else {
        searchOffset_ += qMin(kSearchBlock, remaining);
    }
}
} // namespace

void ShowFilePreview(const QString &path, const QString &name, const QString &settingsPath,
                     QWidget *parent, std::shared_ptr<void> owner) {
    struct FileSource {
        std::shared_ptr<void> owner;
        QFile file;
    };
    auto source = std::make_shared<FileSource>();
    source->owner = std::move(owner);
    source->file.setFileName(path);
    if (!QFileInfo(path).isFile() || !source->file.open(QIODevice::ReadOnly)) {
        QMessageBox warning(QMessageBox::Warning, FilePreview::tr("Preview"),
                            FilePreview::tr("Could not open for reading"), QMessageBox::Ok, parent);
        warning.setTextFormat(Qt::PlainText);
        warning.setInformativeText(name);
        warning.exec();
        return;
    }
    ShowFilePreview(
        name, source->file.size(),
        [source](qint64 offset, qint64 length) {
            auto &file = source->file;
            return file.seek(offset) ? file.read(length) : QByteArray();
        },
        settingsPath, parent);
}

namespace {
void OpenPreviewDialog(FilePreviewDialog *dialog, QWidget *parent) {
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    if (parent) {
        const auto siblings =
            parent->findChildren<QDialog *>(dialog->objectName(), Qt::FindDirectChildrenOnly);
        for (auto it = siblings.crbegin(); it != siblings.crend(); ++it) {
            if (!(*it)->isVisible())
                continue;
            const auto area = (*it)->screen()->availableGeometry();
            QPoint position = (*it)->frameGeometry().topLeft() + QPoint(24, 24);
            if (position.x() + dialog->width() > area.right() ||
                position.y() + dialog->height() > area.bottom())
                position = area.topLeft() + QPoint(24, 24);
            dialog->move(position);
            break;
        }
    }
    dialog->show();
}
} // namespace

void ShowFilePreview(const QString &name, qint64 size, FilePreviewRead read,
                     const QString &settingsPath, QWidget *parent) {
    OpenPreviewDialog(new FilePreviewDialog(name, size, std::move(read), settingsPath, parent),
                      parent);
}

void ShowProgressiveFilePreview(const QString &name, qint64 size, FilePreviewReadFragment read,
                                const QString &settingsPath, QWidget *parent) {
    OpenPreviewDialog(new FilePreviewDialog(name, size, {}, settingsPath, parent, std::move(read)),
                      parent);
}
