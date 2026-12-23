#include "ui/controls/qtitemnames.h"
#include "localization/qtlangcontrols.h"
#include <QAction>
#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QClipboard>
#include <QEvent>
#include <QKeyEvent>
#include <QPainter>
#include <QScrollArea>
#include <QScrollBar>
#include <QStringListModel>
#include <QStyledItemDelegate>
#include <QTextDocument>
#include <QTextOption>
#include <QtMath>
#include <algorithm>

namespace {
class ItemNamesModel final : public QStringListModel {
  public:
    using QStringListModel::QStringListModel;

    QVariant data(const QModelIndex &index, int role) const override {
        if (role == Qt::ToolTipRole && index.isValid())
            return Qt::convertFromPlainText(
                QStringListModel::data(index, Qt::DisplayRole).toString(), Qt::WhiteSpacePre);
        return QStringListModel::data(index, role);
    }
};

class WrappingEntryDelegate final : public QStyledItemDelegate {
    QListView &view_;
    static constexpr int horizontalPadding = 8;
    static constexpr int verticalPadding = 5;

    static void layoutText(QTextDocument &document, const QStyleOptionViewItem &item, int width) {
        QTextOption options;
        options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        options.setTextDirection(item.direction);
        document.setDefaultTextOption(options);
        document.setDocumentMargin(0);
        document.setDefaultFont(item.font);
        document.setPlainText(item.text);
        document.setTextWidth(qMax(1, width));
    }

  public:
    explicit WrappingEntryDelegate(QListView &view) : QStyledItemDelegate(&view), view_(view) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        auto item = option;
        initStyleOption(&item, index);
        const int width = view_.viewport()->width();
        QTextDocument document;
        layoutText(document, item, width - 2 * horizontalPadding);
        return {width, qCeil(document.size().height()) + 2 * verticalPadding};
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        auto item = option;
        initStyleOption(&item, index);
        const auto bounds = option.rect.adjusted(horizontalPadding, verticalPadding,
                                                 -horizontalPadding, -verticalPadding);
        QTextDocument document;
        layoutText(document, item, bounds.width());
        item.text.clear();
        view_.style()->drawControl(QStyle::CE_ItemViewItem, &item, painter, &view_);
        painter->save();
        painter->setClipRect(bounds);
        painter->translate(bounds.topLeft());
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette = item.palette;
        if (item.state & QStyle::State_Selected)
            context.palette.setColor(QPalette::Text, item.palette.color(QPalette::HighlightedText));
        document.documentLayout()->draw(painter, context);
        painter->restore();
    }
};

} // namespace

QtItemNames::QtItemNames(SelectionMode selection, QWidget *parent)
    : QListView(parent), names_(new ItemNamesModel(this)) {
    setModel(names_);
    setEditTriggers(NoEditTriggers);
    setSelectionMode(selection);
    setUniformItemSizes(true);
    setFrameShape(QFrame::NoFrame);
    setAlternatingRowColors(true);
    setStyleSheet(QStringLiteral("QListView::item { padding: 5px 8px; }"));
    setTextElideMode(Qt::ElideMiddle);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    if (selection != NoSelection) {
        auto *copy = new QAction(this);
        copy->setObjectName("copyItemNames");
        QtBindLocalText(copy, "QtFileClipboard", "Copy");
        copy->setShortcut(QKeySequence::Copy);
        copy->setShortcutContext(Qt::WidgetShortcut);
        connect(copy, &QAction::triggered, this, &QtItemNames::copySelection);
        connect(selectionModel(), &QItemSelectionModel::selectionChanged, copy,
                [this, copy] { copy->setEnabled(selectionModel()->hasSelection()); });
        copy->setEnabled(false);
        addAction(copy);
        setContextMenuPolicy(Qt::ActionsContextMenu);
    }
    updateHeight();
}

void QtItemNames::SetNames(const QStringList &names) {
    if (names_->stringList() == names)
        return;
    names_->setStringList(names);
    updateHeight();
}

void QtItemNames::WrapEntries() {
    setTextElideMode(Qt::ElideNone);
    setWordWrap(true);
    setUniformItemSizes(false);
    setVerticalScrollMode(ScrollPerPixel);
    setResizeMode(Adjust);
    setItemDelegate(new WrappingEntryDelegate(*this));
    updateHeight();
}

void QtItemNames::copySelection() {
    auto selection = selectionModel()->selectedRows();
    if (selection.isEmpty())
        return;
    std::ranges::sort(selection, {}, &QModelIndex::row);
    QStringList names;
    for (const auto &index : selection)
        names.append(index.data().toString());
    QApplication::clipboard()->setText(names.join(u'\n'));
}

void QtItemNames::keyPressEvent(QKeyEvent *event) {
    if ((selectionMode() == NoSelection || event->modifiers() == Qt::NoModifier) &&
        (event->key() == Qt::Key_Home || event->key() == Qt::Key_End)) {
        const int row = event->key() == Qt::Key_Home ? 0 : model()->rowCount() - 1;
        setCurrentIndex(model()->index(row, 0));
        scrollTo(currentIndex());
        revealCurrentRow();
        event->accept();
        return;
    }
    QListView::keyPressEvent(event);
    switch (event->key()) {
    case Qt::Key_Up:
    case Qt::Key_Down:
    case Qt::Key_PageUp:
    case Qt::Key_PageDown:
        revealCurrentRow();
        break;
    default:
        break;
    }
}

void QtItemNames::changeEvent(QEvent *event) {
    QListView::changeEvent(event);
    if (model() &&
        (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange))
        updateHeight();
}

void QtItemNames::revealCurrentRow() {
    if (!hasFocus() || !currentIndex().isValid())
        return;
    for (auto *parent = parentWidget(); parent; parent = parent->parentWidget()) {
        if (auto *scroll = qobject_cast<QScrollArea *>(parent)) {
            const QRect item = visualRect(currentIndex());
            const int top = viewport()->mapTo(scroll->viewport(), item.topLeft()).y();
            const int bottom = top + item.height() - 1;
            auto *bar = scroll->verticalScrollBar();
            if (top < 0)
                bar->setValue(bar->value() + top);
            else if (bottom >= scroll->viewport()->height())
                bar->setValue(bar->value() + bottom - scroll->viewport()->height() + 1);
            break;
        }
    }
}

void QtItemNames::updateHeight() {
    if (wordWrap()) {
        const auto rowHeight = fontMetrics().height() + 10;
        setMinimumHeight(rowHeight * qBound(1, names_->rowCount(), 3));
        setMaximumHeight(QWIDGETSIZE_MAX);
        return;
    }
    constexpr int visibleRows = 8;
    const int rows = model()->rowCount();
    const int height = rows ? sizeHintForRow(0) * qMin(visibleRows, rows) : 0;
    setMinimumHeight(height);
    setMaximumHeight(rows <= visibleRows ? height : QWIDGETSIZE_MAX);
}
