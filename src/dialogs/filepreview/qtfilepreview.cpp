#include "dialogs/filepreview/qtfilepreview.h"
#include "localization/qtlangcontrols.h"
#include "settings/RegistryUtils.h"
#include "ui/controls/qtapplicationkeys.h"
#include "ui/controls/qtformcontrols.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/theme/qtcommandicons.h"

#include <QAction>
#include <QButtonGroup>
#include <QCoreApplication>
#include <QDialog>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollBar>
#include <QSettings>
#include <QStackedWidget>
#include <QStringDecoder>
#include <QStyle>
#include <QSyntaxHighlighter>
#include <QTextCursor>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
constexpr qint64 kPageSize = 32 * 1024;
constexpr qint64 kSearchBlock = 256 * 1024;
constexpr int kByteGroup = 4;
constexpr int kDefaultTextSize = 13;
constexpr int kMinTextSize = 8;
constexpr int kMaxTextSize = 32;
constexpr auto kTextSizeKey = "FilePreview/TextPointSize";

QString Tr(const char *text) { return QCoreApplication::translate("FilePreview", text); }

QString Hex(qint64 number, int width) {
    return QStringLiteral("%1").arg(number, width, 16, QLatin1Char('0')).toUpper();
}

struct HexLayout {
    int addressWidth;
    int rowBytes;

    int byteColumn(int column) const { return addressWidth + 2 + 2 * column + column / kByteGroup; }
    int asciiColumn() const { return byteColumn(rowBytes - 1) + 5; }
    int bytePosition(qint64 index) const {
        const int rowLength = asciiColumn() + rowBytes + 1;
        return static_cast<int>(index / rowBytes) * rowLength +
               byteColumn(static_cast<int>(index % rowBytes));
    }
};

QString RenderHex(QByteArrayView bytes, qint64 offset, HexLayout layout) {
    QString result;
    for (qsizetype row = 0; row < bytes.size(); row += layout.rowBytes) {
        result += Hex(offset + row, layout.addressWidth) + QStringLiteral("  ");
        const auto count = std::min<qsizetype>(layout.rowBytes, bytes.size() - row);
        for (qsizetype column = 0; column < layout.rowBytes; ++column) {
            if (column && column % kByteGroup == 0)
                result += u' ';
            if (column < count)
                result += Hex(static_cast<unsigned char>(bytes[row + column]), 2);
            else
                result += QStringLiteral("  ");
        }
        result += QStringLiteral(" │ ");
        for (qsizetype column = 0; column < count; ++column) {
            const auto byte = static_cast<unsigned char>(bytes[row + column]);
            result += byte >= 32 && byte < 127 ? QChar(byte) : QChar(u'.');
        }
        result += u'\n';
    }
    return result;
}

class HexRowColors : public QSyntaxHighlighter {
  public:
    HexRowColors(QPlainTextEdit &editor, int addressWidth)
        : QSyntaxHighlighter(editor.document()), editor_(editor), addressWidth_(addressWidth) {}
    bool active = false;

  protected:
    void highlightBlock(const QString &text) override {
        if (!active || text.isEmpty())
            return;
        QTextCharFormat row;
        if (currentBlock().blockNumber() % 2) {
            const auto background = editor_.palette().color(QPalette::Base);
            const auto foreground = editor_.palette().color(QPalette::Text);
            constexpr float tint = 0.06f;
            row.setBackground(
                QColor::fromRgbF(std::lerp(background.redF(), foreground.redF(), tint),
                                 std::lerp(background.greenF(), foreground.greenF(), tint),
                                 std::lerp(background.blueF(), foreground.blueF(), tint)));
        }
        setFormat(0, text.size(), row);
        row.setForeground(editor_.palette().color(QPalette::PlaceholderText));
        setFormat(0, addressWidth_, row);
    }

  private:
    QPlainTextEdit &editor_;
    const int addressWidth_;
};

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
                      const QString &settingsPath, QWidget *parent);

  protected:
    void keyPressEvent(QKeyEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

  private:
    void ShowPage(qint64 offset, qint64 match = -1);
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
    void RenderHexPage();
    void ReflowHexPage();
    void SelectHexBytes(qint64 relative, qsizetype count);
    bool IsRaw() const { return mode_->checkedId() == 0; }

    FilePreviewRead read_;
    const qint64 size_;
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
    QPlainTextEdit *content_;
    HexLayout hexLayout_;
    HexRowColors *hexColors_;
    QByteArray hexPage_;
    QString range_;
    QLabel *status_;
    QToolButton *previous_;
    QToolButton *next_;
    const QString settingsPath_;
    int textSize_ = kDefaultTextSize;
};

FilePreviewDialog::FilePreviewDialog(const QString &name, qint64 size, FilePreviewRead read,
                                     const QString &settingsPath, QWidget *parent)
    : QDialog(parent, Qt::Window), read_(std::move(read)), size_(size),
      mode_(new QButtonGroup(this)), wrap_(new QToolButton(this)), zoom_(new QToolButton(this)),
      tools_(new QStackedWidget(this)), query_(new QtFormLineEdit(this)),
      offsetInput_(new QtFormLineEdit(this)), content_(new QPlainTextEdit(this)),
      hexLayout_{qMax(8, int(QString::number(std::max<qint64>(0, size - 1), 16).size())), 16},
      hexColors_(new HexRowColors(*content_, hexLayout_.addressWidth)),
      status_(new QtWrappingLabel(this)), previous_(new QToolButton(this)),
      next_(new QToolButton(this)),
      settingsPath_(settingsPath.isEmpty() ? FmSettingsPath() : settingsPath) {
    setObjectName(QStringLiteral("filePreviewDialog"));
    setWindowTitle(name);
    resize(680, 430);
    mode_->setObjectName(QStringLiteral("previewMode"));
    auto *raw = new QToolButton(this);
    raw->setText(Tr("Raw"));
    auto *hex = new QToolButton(this);
    hex->setText(Tr("Hex"));
    raw->setCheckable(true);
    hex->setCheckable(true);
    mode_->addButton(raw, 0);
    mode_->addButton(hex, 1);
    wrap_->setObjectName(QStringLiteral("previewWrapLines"));
    wrap_->setAccessibleName(Tr("Wrap lines"));
    wrap_->setToolTip(wrap_->accessibleName());
    wrap_->setCheckable(true);
    wrap_->setChecked(true);
    wrap_->setIcon(QtCommandSymbol(QtCommandIcon::WrapLines, wrap_));
    wrap_->setIconSize(QSize(16, 16));
    query_->setAccessibleName(Tr("Search"));
    query_->setMaxLength(1024);
    offsetInput_->setAccessibleName(Tr("Byte offset"));
    offsetInput_->setPlaceholderText(Tr("Byte offset (decimal or 0x…)"));
    content_->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    content_->setReadOnly(true);
    content_->setFrameShape(QFrame::NoFrame);
    content_->document()->setDocumentMargin(9);
    content_->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    content_->setAccessibleName(Tr("File contents"));
    status_->setTextFormat(Qt::PlainText);
    status_->setWordWrap(true);
    status_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    auto statusFont = status_->font();
    if (statusFont.pointSizeF() > 10)
        statusFont.setPointSizeF(statusFont.pointSizeF() - 1);
    status_->setFont(statusFont);

    auto *find = new QPushButton(Tr("Find next"), this);
    auto *go = new QPushButton(Tr("Go to offset"), this);
    find->setObjectName(QStringLiteral("previewFindNext"));
    go->setObjectName(QStringLiteral("previewGoToOffset"));
    query_->setObjectName(QStringLiteral("previewSearch"));
    offsetInput_->setObjectName(QStringLiteral("previewOffset"));
    status_->setObjectName(QStringLiteral("previewStatus"));
    auto *showFind = new QToolButton(this);
    showFind->setText(Tr("Find…"));
    showFind->setObjectName(QStringLiteral("previewShowFind"));
    auto *showOffset = new QToolButton(this);
    showOffset->setText(Tr("Offset…"));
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
    previous_->setAccessibleName(Tr("Previous page"));
    previous_->setToolTip(previous_->accessibleName());
    next_->setText(QStringLiteral("›"));
    next_->setAccessibleName(Tr("Next page"));
    next_->setToolTip(next_->accessibleName());
    previous_->setVisible(size_ > kPageSize);
    next_->setVisible(size_ > kPageSize);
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
        hide->setAccessibleName(Tr("Hide controls"));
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
    const auto separator = [this] {
        auto *line = new QFrame(this);
        line->setFixedHeight(1);
        line->setStyleSheet(QStringLiteral("background: palette(midlight);"));
        return line;
    };
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->setMenuBar(SetUpMenuBar(*showFind, *showOffset));
    layout->addWidget(content_, 1);
    layout->addWidget(separator());
    layout->addWidget(tools_);
    layout->addLayout(footer);

    QByteArray sample;
    mode_->button(Read(0, qMin(size_, kPageSize), sample) && LooksLikeText(sample) ? 0 : 1)
        ->setChecked(true);
    UpdateWrap();
    query_->setPlaceholderText(IsRaw() ? Tr("Find text") : Tr("Find bytes, e.g. 4D 5A"));
    ShowPage(0);
    connect(mode_, &QButtonGroup::idToggled, this, [this](int, bool checked) {
        if (!checked)
            return;
        UpdateWrap();
        query_->clear();
        query_->setPlaceholderText(IsRaw() ? Tr("Find text") : Tr("Find bytes, e.g. 4D 5A"));
        ShowPage(offset_);
    });
    connect(query_, &QLineEdit::textChanged, this, [this] {
        search_.stop();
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
    content_->setFocus();
}

void FilePreviewDialog::UpdateWrap() {
    wrap_->setVisible(IsRaw());
    wrapAction_->setEnabled(IsRaw());
    hexColors_->active = !IsRaw();
    content_->setLineWrapMode(IsRaw() && wrap_->isChecked() ? QPlainTextEdit::WidgetWidth
                                                            : QPlainTextEdit::NoWrap);
}

QMenuBar *FilePreviewDialog::SetUpMenuBar(QToolButton &findButton, QToolButton &offsetButton) {
    auto *bar = new QMenuBar(this);
    auto *file = bar->addMenu(Tr("&File"));
    auto *edit = bar->addMenu(Tr("&Edit"));
    auto *view = bar->addMenu(Tr("&View"));

    auto *close = file->addAction(Tr("Close Preview"), this, &QDialog::reject);
    close->setMenuRole(QAction::NoRole);
    close->setShortcuts(QKeySequence::Close);
    addAction(close);

    const auto addTool = [this, edit](QToolButton &button, QLineEdit *field, const char *label,
                                      const QKeySequence &shortcut) {
        auto *action = edit->addAction(Tr(label), this, [this, field] { ShowTools(field); });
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

    wrapAction_ = view->addAction(Tr("Wrap lines"));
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
    zoom_->setAccessibleName(Tr("Text size"));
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
    add(Tr("Increase text size"), increase, [](int size) { return size + 1; });
    add(Tr("Decrease text size"), QKeySequence::keyBindings(QKeySequence::ZoomOut),
        [](int size) { return size - 1; });
    add(Tr("Reset text size"), {QKeySequence(Qt::CTRL | Qt::Key_0)},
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
}

void FilePreviewDialog::RenderHexPage() {
    const qreal available = width() - 2 * content_->document()->documentMargin() -
                            style()->pixelMetric(QStyle::PM_ScrollBarExtent);
    const int characters = int(available / content_->fontMetrics().horizontalAdvance(u'0'));
    hexLayout_.rowBytes = qMax(1, (characters - hexLayout_.addressWidth - 4) / 13) * kByteGroup;
    content_->setPlainText(RenderHex(hexPage_, offset_, hexLayout_));
}

void FilePreviewDialog::SelectHexBytes(qint64 relative, qsizetype count) {
    const auto lastByte = std::min<qint64>(hexPage_.size() - 1, relative + count - 1);
    QTextCursor cursor(content_->document());
    cursor.setPosition(hexLayout_.bytePosition(relative));
    cursor.setPosition(hexLayout_.bytePosition(lastByte) + 2, QTextCursor::KeepAnchor);
    content_->setTextCursor(cursor);
    content_->ensureCursorVisible();
}

void FilePreviewDialog::resizeEvent(QResizeEvent *event) {
    QDialog::resizeEvent(event);
    ReflowHexPage();
}

void FilePreviewDialog::ReflowHexPage() {
    if (IsRaw() || hexPage_.isEmpty())
        return;
    const auto row = content_->cursorForPosition(QPoint(0, 0)).blockNumber();
    const auto byte = qint64(row) * hexLayout_.rowBytes;
    RenderHexPage();
    if (match_ >= offset_ && match_ - offset_ < hexPage_.size())
        SelectHexBytes(match_ - offset_, std::max<qsizetype>(1, needle_.size()));
    else
        content_->verticalScrollBar()->setValue(static_cast<int>(byte / hexLayout_.rowBytes));
}

void FilePreviewDialog::ShowTools(QLineEdit *field) {
    tools_->setCurrentWidget(field->parentWidget());
    tools_->show();
    field->setFocus();
    field->selectAll();
}

void FilePreviewDialog::HideTools() {
    tools_->hide();
    content_->setFocus();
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
    SetStatus(Tr("Could not read the file at offset %1.").arg(offset));
    return false;
}

void FilePreviewDialog::ShowPage(qint64 offset, qint64 match) {
    search_.stop();
    const auto length = qMin(kPageSize, size_ - offset);
    // Keep UTF-8 scalars and CRLF intact at Raw page boundaries.
    const auto before = IsRaw() ? std::min<qint64>(3, offset) : 0;
    const auto after = IsRaw() ? std::min<qint64>(3, size_ - offset - length) : 0;
    QByteArray bytes;
    if (!Read(offset - before, length + before + after, bytes))
        return;
    const auto first = IsRaw() ? AfterSplitCharacter(bytes, before) : 0;
    const auto last = IsRaw() ? AfterSplitCharacter(bytes, before + length) : length;
    const auto page = QByteArrayView(bytes).sliced(first, last - first);
    const auto pageSize = page.size();
    const auto start = offset - before + first;
    match_ = needle_.isEmpty() ? -1 : match;
    offset_ = offset;
    if (IsRaw()) {
        hexPage_.clear();
        content_->setPlainText(RenderRaw(page, start == 0));
    } else {
        hexPage_ = std::move(bytes);
        RenderHexPage();
    }
    previous_->setEnabled(offset > 0);
    next_->setEnabled(start + pageSize < size_);
    range_ = size_ == 0 ? Tr("Empty file")
                        : Tr("Bytes %1–%2 of %3").arg(start).arg(start + pageSize - 1).arg(size_);
    SetStatus();
    if (match < 0)
        return;
    const auto relative = match - start;
    if (relative < 0 || relative >= pageSize)
        return;
    QTextCursor cursor(content_->document());
    if (IsRaw()) {
        const auto position = RenderRaw(page.first(relative), start == 0).size();
        const auto selected = RenderRaw(
            page.sliced(relative, std::min<qint64>(needle_.size(), page.size() - relative)), false);
        const auto end = std::min<qsizetype>(position + selected.size(),
                                             content_->document()->characterCount() - 1);
        cursor.setPosition(static_cast<int>(position));
        cursor.setPosition(static_cast<int>(end), QTextCursor::KeepAnchor);
    } else {
        SelectHexBytes(relative, std::max<qsizetype>(1, needle_.size()));
        if (!needle_.isEmpty())
            SetStatus(Tr("Match at offset %1").arg(match));
        return;
    }
    content_->setTextCursor(cursor);
    content_->ensureCursorVisible();
    if (!needle_.isEmpty())
        SetStatus(Tr("Match at offset %1").arg(match));
}

void FilePreviewDialog::GoToOffset() {
    const auto input = offsetInput_->text().trimmed();
    const bool hex = input.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive);
    bool ok = false;
    const qint64 address = (hex ? input.mid(2) : input).toLongLong(&ok, hex ? 16 : 10);
    if (!ok || address < 0 || address >= size_) {
        SetStatus(Tr("Enter a byte offset within the file."));
        return;
    }
    needle_.clear();
    ShowPage(address - address % kByteGroup, address);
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
            SetStatus(Tr("Enter complete hexadecimal bytes."));
            return;
        }
        needle_ = QByteArray::fromHex(input.toLatin1());
    }
    if (needle_.isEmpty())
        return;
    searchOffset_ = match_ >= 0 ? match_ + 1 : offset_;
    SetStatus(Tr("Searching…"));
    search_.start(0);
}

void FilePreviewDialog::SearchBlock() {
    const auto remaining = size_ - searchOffset_;
    if (remaining < needle_.size()) {
        search_.stop();
        match_ = -1;
        SetStatus(Tr("No further matches."));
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
        QMessageBox warning(QMessageBox::Warning, Tr("Preview"), QString(), QMessageBox::Ok,
                            parent);
        warning.setTextFormat(Qt::PlainText);
        warning.setText(Tr("Could not open %1 for reading.").arg(name));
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

void ShowFilePreview(const QString &name, qint64 size, FilePreviewRead read,
                     const QString &settingsPath, QWidget *parent) {
    auto *dialog = new FilePreviewDialog(name, size, std::move(read), settingsPath, parent);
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
