// Qt presentation for the native ProgressDialog2; see ProgressDialog2.cpp provenance.
#include "7zip/UI/FileManager/ProgressDialog2Res.h"
#include "filemanager/views/qtlistview.h"
#include "localization/qtlangcontrols.h"
#include "ui/controls/qtdisclosure.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/progress/qtprogresscontrols.h"
#include <QAbstractTextDocumentLayout>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QStyledItemDelegate>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtMath>

namespace {
class MessageDelegate final : public QStyledItemDelegate {
    const QTreeWidget &view_;
    static constexpr int HorizontalPadding = 4;
    static constexpr int VerticalPadding = 2;

    static void layoutText(QTextDocument &document, const QStyleOptionViewItem &item) {
        QTextOption options;
        options.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        options.setTextDirection(item.direction);
        document.setDefaultTextOption(options);
        document.setDocumentMargin(0);
        document.setDefaultFont(item.font);
        document.setPlainText(item.text);
        document.setTextWidth(qMax(1, item.rect.width() - 2 * HorizontalPadding));
    }

  public:
    explicit MessageDelegate(QTreeWidget &view) : QStyledItemDelegate(&view), view_(view) {}

    QSize sizeHint(const QStyleOptionViewItem &option, const QModelIndex &index) const override {
        auto item = option;
        initStyleOption(&item, index);
        item.rect.setWidth(view_.columnWidth(index.column()));
        QTextDocument document;
        layoutText(document, item);
        return {item.rect.width(), qCeil(document.size().height()) + 2 * VerticalPadding};
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override {
        auto item = option;
        initStyleOption(&item, index);
        QTextDocument document;
        layoutText(document, item);
        item.text.clear();
        view_.style()->drawControl(QStyle::CE_ItemViewItem, &item, painter, &view_);
        const auto colorGroup = !item.state.testFlag(QStyle::State_Enabled) ? QPalette::Disabled
                                : item.state.testFlag(QStyle::State_Active) ? QPalette::Active
                                                                            : QPalette::Inactive;
        const auto colorRole = item.state.testFlag(QStyle::State_Selected)
                                   ? QPalette::HighlightedText
                                   : QPalette::Text;
        auto colors = item.palette;
        colors.setColor(QPalette::Text, colors.color(colorGroup, colorRole));
        QAbstractTextDocumentLayout::PaintContext context;
        context.palette = colors;
        painter->save();
        painter->setClipRect(item.rect, Qt::IntersectClip);
        painter->translate(item.rect.topLeft() + QPoint(HorizontalPadding, VerticalPadding));
        document.documentLayout()->draw(painter, context);
        painter->restore();
    }
};

class ProgressMessages final : public CListView {
  public:
    explicit ProgressMessages(QWidget *parent) : CListView(parent) {
        setColumnCount(2);
        setColumnHidden(0, true);
        header()->setStretchLastSection(false);
        header()->setSectionResizeMode(1, QHeaderView::Stretch);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setWordWrap(true);
        setItemDelegateForColumn(1, new MessageDelegate(*this));
        connect(header(), &QHeaderView::sectionResized, this,
                [this] { scheduleDelayedItemsLayout(); });
    }

    int resultHeight() {
        doItemsLayout();
        int height = frameWidth() * 2;
        for (int row = 0; row < topLevelItemCount() && height < maximumHeight(); ++row)
            height += sizeHintForRow(row);
        return qMin(height, maximumHeight());
    }
};
} // namespace

void CQtProgressDialog::BuildPresentation() {
    auto *pause = new QPushButton(QStringLiteral("&Pause"), this);
    AddControl(IDB_PAUSE, "IDB_PAUSE", pause);
    auto *stop = new QPushButton(this);
    QtBindLocalText(stop, "ProgressRedesign", QT_TRANSLATE_NOOP("ProgressRedesign", "Stop…"));
    AddControl(2, "IDCANCEL", stop);
    auto *buttons = new QDialogButtonBox(this);
    buttons->setObjectName("progressButtons");
    buttons->addButton(pause, QDialogButtonBox::ActionRole);
    buttons->addButton(stop, QDialogButtonBox::RejectRole);
    auto *outer = QtCreateDialogLayout(*this, *buttons, QtDialogContent::Scrollable);
    auto *status = new QtWrappingLabel(this);
    status->setWordWrap(true);
    status->setTextFormat(Qt::PlainText);
    status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    AddControl(IDT_PROGRESS_STATUS, "IDT_PROGRESS_STATUS", status);
    outer->addWidget(status);
    auto *row = new QHBoxLayout;
    auto *file = new QtWrappingLabel(this);
    file->setWordWrap(true);
    file->setTextFormat(Qt::PlainText);
    file->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    AddControl(IDT_PROGRESS_FILE_NAME, "IDT_PROGRESS_FILE_NAME", file);
    file->hide();
    row->addWidget(file, 1);
    _percent = new QLabel(this);
    _percent->setObjectName("progressPercent");
    row->addWidget(_percent, 0, Qt::AlignTop);
    outer->addLayout(row);
    auto *bar = new QProgressBar(this);
    bar->setTextVisible(false);
    bar->setRange(0, 0);
    AddControl(IDC_PROGRESS1, "IDC_PROGRESS1", bar);
    outer->addWidget(bar);

    auto *places = new QWidget(this);
    auto *placeLayout = new QVBoxLayout(places);
    placeLayout->setContentsMargins(16, 0, 0, 0);
    _source = new QtWrappingLabel(places);
    _destination = new QtWrappingLabel(places);
    for (auto *label : {_source, _destination}) {
        label->setWordWrap(true);
        label->setTextFormat(Qt::PlainText);
        label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    }
    _source->setObjectName("progressSource");
    _destination->setObjectName("progressDestination");
    _sourcePaths = new QPlainTextEdit(places);
    _sourcePaths->setObjectName("progressSourcePaths");
    _sourcePaths->setReadOnly(true);
    _sourcePaths->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
    _sourcePaths->setTabChangesFocus(true);
    _sourcePaths->setMaximumHeight(fontMetrics().lineSpacing() * 5);
    _sourcePaths->hide();
    placeLayout->addWidget(_source);
    placeLayout->addWidget(_sourcePaths);
    placeLayout->addWidget(_destination);
    auto *locations = new QtDisclosure(places, this, nullptr, Qt::ElideMiddle);
    locations->setObjectName("progressLocations");
    QtBindLocalText(locations->button(), "ProgressRedesign",
                    QT_TRANSLATE_NOOP("ProgressRedesign", "Locations"));
    _locations = locations;
    outer->addWidget(locations);
    locations->hide();
    QtRefitDialogOnToggle(*this, *locations->button());
    auto *scroll = findChild<QScrollArea *>("dialogContentScroll");
    connect(locations->button(), &QToolButton::toggled, this,
            [this, locations, places, scroll](bool expanded) {
                if (expanded && scroll)
                    QTimer::singleShot(0, this, [locations, places, scroll] {
                        if (locations->isExpanded() && places->isVisible())
                            scroll->ensureWidgetVisible(places);
                    });
            });

    auto *messages = new ProgressMessages(this);
    messages->setHeaderHidden(true);
    messages->setTextElideMode(Qt::ElideNone);
    messages->setMinimumHeight(fontMetrics().height() * 4);
    messages->setMaximumHeight(fontMetrics().height() * 12);
    AddControl(IDL_PROGRESS_MESSAGES, "IDL_PROGRESS_MESSAGES", messages);
    outer->addWidget(messages);
    messages->hide();
    setTabOrder(pause, stop);
    resize(560, minimumSizeHint().height());
}

void CQtProgressDialog::FitResultContents() {
    auto *messages = static_cast<ProgressMessages *>(GetItem(IDL_PROGRESS_MESSAGES));
    const int minimum = messages->minimumHeight();
    if (messages->isVisible())
        messages->setMinimumHeight(messages->resultHeight());
    layout()->activate();
    auto *scroll = findChild<QScrollArea *>("dialogContentScroll");
    const int bodyHeight = scroll->widget()->heightForWidth(scroll->viewport()->width());
    if (bodyHeight > scroll->viewport()->height())
        QtFitScrollableDialog(*this);
    messages->setMinimumHeight(qMin(minimum, messages->minimumHeight()));
}

void CQtProgressDialog::ShowProgressPercent(const QString &percent) {
    _percent->setText(percent);
    _percent->setVisible(!percent.isEmpty());
}

void CQtProgressDialog::ShowMessages(bool visible) {
    ShowItem_Bool(IDL_PROGRESS_MESSAGES, visible);
}

void CQtProgressDialog::SetLocations(const QString &source, const QString &destination) {
    auto *locations = static_cast<QtDisclosure *>(_locations);
    QtBindLocalText(locations->button(), "ProgressRedesign",
                    destination.isEmpty()
                        ? QT_TRANSLATE_NOOP("ProgressRedesign", "Source locations")
                        : QT_TRANSLATE_NOOP("ProgressRedesign", "Destination"));
    locations->setSummary(destination);
    const bool multipleLines = source.contains(u'\n');
    const QString sourceLabel = multipleLines ? QString() : source;
    QtBindLocalText(_source, "ProgressRedesign",
                    QT_TRANSLATE_NOOP("ProgressRedesign", "Source: %1"), false, {sourceLabel});
    _source->setAccessibleDescription(sourceLabel);
    _source->setVisible(!source.isEmpty());
    QtBindLocalText(_sourcePaths, "ProgressRedesign",
                    QT_TRANSLATE_NOOP("ProgressRedesign", "Source: %1"), true, {QString()});
    _sourcePaths->setPlainText(multipleLines ? source : QString());
    _sourcePaths->setVisible(multipleLines);
    QtBindLocalText(_destination, "ProgressRedesign",
                    QT_TRANSLATE_NOOP("ProgressRedesign", "Destination: %1"), false, {destination});
    _destination->setAccessibleDescription(destination);
    _destination->setVisible(!destination.isEmpty());
    _locations->setVisible(!source.isEmpty() || !destination.isEmpty());
}
