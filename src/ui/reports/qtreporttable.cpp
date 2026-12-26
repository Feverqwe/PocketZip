#include "ui/reports/qtreporttable.h"
#include "localization/qtlangcontrols.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/dialogs/qtdialogscreenservices.h"
#include <QAbstractTextDocumentLayout>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QEvent>
#include <QHeaderView>
#include <QLayout>
#include <QPainter>
#include <QStyledItemDelegate>
#include <QTextDocument>
#include <QTextOption>
#include <QtMath>
#include <algorithm>

namespace {
constexpr int cellHorizontalPadding = 8;

class ReportCell final : public QStyledItemDelegate {
    const QTreeWidget &table_;
    static constexpr int verticalPadding = 4;

    static void layoutText(QTextDocument &document, const QStyleOptionViewItem &cell, int width) {
        QTextOption options;
        options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        options.setTextDirection(cell.direction);
        document.setDefaultTextOption(options);
        document.setDocumentMargin(0);
        document.setDefaultFont(cell.font);
        document.setPlainText(cell.text);
        document.setTextWidth(qMax(1, width - 2 * cellHorizontalPadding));
    }

  public:
    explicit ReportCell(QTreeWidget &table) : QStyledItemDelegate(&table), table_(table) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        auto cell = option;
        initStyleOption(&cell, index);
        const auto *row = table_.topLevelItem(index.row());
        const int width = row && row->isFirstColumnSpanned() ? table_.viewport()->width()
                                                            : table_.columnWidth(index.column());
        QTextDocument document;
        layoutText(document, cell, width);
        return {width, qCeil(document.size().height()) + 2 * verticalPadding};
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        auto cell = option;
        initStyleOption(&cell, index);
        QTextDocument document;
        layoutText(document, cell, cell.rect.width());
        cell.text.clear();
        table_.style()->drawControl(QStyle::CE_ItemViewItem, &cell, painter, &table_);
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette = cell.palette;
        if (cell.state.testFlag(QStyle::State_Selected))
            context.palette.setColor(QPalette::Text, cell.palette.color(QPalette::HighlightedText));
        painter->save();
        painter->setClipRect(cell.rect, Qt::IntersectClip);
        painter->translate(cell.rect.topLeft() + QPoint(cellHorizontalPadding, verticalPadding));
        document.documentLayout()->draw(painter, context);
        painter->restore();
    }
};

QString rowText(const QtReportRow &row) {
    if (row.label.isEmpty())
        return row.value;
    if (row.value.isEmpty())
        return row.label;
    return row.label + QStringLiteral(": ") + row.value;
}
} // namespace

QtReportTable::QtReportTable(QWidget *parent) : QTreeWidget(parent) {
    setColumnCount(2);
    updateHeaders();
    setHeaderHidden(true);
    setRootIsDecorated(false);
    setAlternatingRowColors(true);
    setFrameShape(QFrame::NoFrame);
    setEditTriggers(NoEditTriggers);
    setSelectionMode(ExtendedSelection);
    setVerticalScrollMode(ScrollPerPixel);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    setWordWrap(true);
    setTextElideMode(Qt::ElideNone);
    setMinimumHeight(fontMetrics().lineSpacing() * 3);
    header()->setStretchLastSection(false);
    header()->setSectionResizeMode(0, QHeaderView::Interactive);
    header()->setSectionResizeMode(1, QHeaderView::Stretch);
    header()->setMinimumSectionSize(32);
    setColumnWidth(0, fontMetrics().averageCharWidth() * 22);
    setItemDelegate(new ReportCell(*this));
    connect(header(), &QHeaderView::sectionResized, this, [this] { scheduleDelayedItemsLayout(); });
    QtKeepScrollBarsOutside(*this);
    auto *copy = new QAction(this);
    copy->setObjectName("copyReportRows");
    QtBindLocalText(copy, "QtFileClipboard", "Copy");
    copy->setShortcut(QKeySequence::Copy);
    copy->setShortcutContext(Qt::WidgetShortcut);
    copy->setEnabled(false);
    connect(copy, &QAction::triggered, this, &QtReportTable::copySelection);
    connect(this, &QTreeWidget::itemSelectionChanged, copy,
            [this, copy] { copy->setEnabled(!selectedItems().isEmpty()); });
    addAction(copy);
    setContextMenuPolicy(Qt::ActionsContextMenu);
}

void QtReportTable::SetRows(const QList<QtReportRow> &rows) {
    if (rows_ == rows)
        return;
    rows_ = rows;
    clear();
    const bool labeled = std::ranges::any_of(rows_, [](const auto &row) { return !row.label.isEmpty(); });
    setColumnHidden(0, !labeled);
    setHeaderHidden(!labeled);
    for (const auto &row : rows_) {
        if (labeled && row.label.isEmpty()) {
            auto *item = new QTreeWidgetItem(this, {row.value});
            item->setFirstColumnSpanned(true);
            item->setToolTip(0, Qt::convertFromPlainText(row.value, Qt::WhiteSpacePre));
            continue;
        }
        auto *item = new QTreeWidgetItem(this, {row.label, row.value});
        item->setToolTip(0, Qt::convertFromPlainText(row.label, Qt::WhiteSpacePre));
        item->setToolTip(1, Qt::convertFromPlainText(row.value, Qt::WhiteSpacePre));
    }
}

void QtReportTable::changeEvent(QEvent *event) {
    QTreeWidget::changeEvent(event);
    if (event->type() == QEvent::LanguageChange)
        updateHeaders();
}

void QtReportTable::updateHeaders() { setHeaderLabels({tr("Field"), tr("Value")}); }

void QtReportTable::FitDialog(QDialog &dialog, const QSize &preferred) {
    dialog.ensurePolished();
    dialog.resize(preferred.expandedTo(dialog.minimumSizeHint()));
    QtNormalizeDialogSize(dialog);
    dialog.layout()->activate();
    if (!isColumnHidden(0)) {
        int labelWidth = fontMetrics().horizontalAdvance(headerItem()->text(0));
        for (const auto &row : rows_)
            labelWidth = qMax(labelWidth, fontMetrics().horizontalAdvance(row.label));
        setColumnWidth(0, qMin(labelWidth + 2 * cellHorizontalPadding, viewport()->width() / 3));
    }
    if (topLevelItemCount() > 12)
        return;
    doItemsLayout();
    int tableHeight = 2 * frameWidth() +
                      (isHeaderHidden() ? 0 : header()->sizeHint().height());
    for (int row = 0; row < topLevelItemCount(); ++row)
        tableHeight += sizeHintForRow(row);
    const int height = dialog.height() - this->height() + qMax(minimumHeight(), tableHeight);
    dialog.resize(dialog.width(), qBound(dialog.minimumSizeHint().height(), height, dialog.height()));
}

QString QtReportTable::ReportText() const {
    QStringList text;
    for (const auto &row : rows_)
        text.append(rowText(row));
    return text.join(u'\n');
}

void QtReportTable::copySelection() const {
    auto selection = selectedItems();
    if (selection.size() == rows_.size()) {
        QApplication::clipboard()->setText(ReportText());
        return;
    }
    const auto position = [this](QTreeWidgetItem *item) { return indexOfTopLevelItem(item); };
    std::ranges::sort(selection, {}, position);
    QStringList text;
    for (auto *item : selection)
        text.append(rowText(rows_[position(item)]));
    QApplication::clipboard()->setText(text.join(u'\n'));
}

QList<QtReportRow> QtReportTable::MessageRows(const QString &text) {
    QList<QtReportRow> rows;
    if (!text.isEmpty())
        for (const auto &line : text.split(u'\n'))
            rows.append({{}, line});
    return rows;
}
