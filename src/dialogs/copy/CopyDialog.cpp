// Adapted from 7-Zip CPP/7zip/UI/FileManager/CopyDialog.cpp (0766b73).
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// Qt layouts replace Win32 OnSize/control attachment. Folder browsing uses
// the native Qt dialog; the upstream normalization and selection reset remain.
#include "dialogs/copy/CopyDialog.h"
#include "7zip/UI/FileManager/CopyDialogRes.h"
#include "7zip/UI/FileManager/resource.h"
#include "Windows/ErrorMsg.h"
#include "Windows/FileName.h"
#include "dialogs/browse/BrowseDialog.h"
#include "localization/qtlangcontrols.h"
#include "platform/locale/qtregionalsettings.h"
#include "settings/ViewSettings.h"
#include "ui/controls/qtdisclosure.h"
#include "ui/controls/qtsourcesummary.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/dialogs/qtdialogscreenservices.h"
#include "ui/formatting/qtregionalformat.h"
#include "ui/theme/qtcommandicons.h"

#include "localization/qtlangbuttonbox.h"
#include <QEvent>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

CCopyDialog::CCopyDialog(bool move, const QString &initialPath, const QStringList &sources,
                         QWidget *parent)
    : QDialog(parent), Value(ToUString(initialPath)), _sources(sources), _move(move) {
    QtUseContextDialogModality(*this);
    setWindowFlag(Qt::WindowMinMaxButtonsHint);
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setObjectName("copyDialog");
    const UInt32 titleID = move ? IDS_MOVE : IDS_COPY;
    QtBindLangText(this, titleID, QtLangText(titleID));
    auto *buttons = new QtLangButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->setObjectName("copyButtons");
    auto *layout = QtCreateDialogLayout(*this, *buttons, QtDialogContent::Scrollable);
    const QString name =
        _sources.size() == 1 ? QFileInfo(_sources.first()).fileName() : QString();
    _sourceLocation = _sources.isEmpty() ? QString() : QFileInfo(_sources.first()).path();
    _sourceSummary =
        new QtSourceSummary(QtCommandSymbol(QtCommandIcon::Copy), name, _sourceLocation, this);
    _sourceSummary->setObjectName("copySourceSummary");
    RefreshSourceSummary();
    QtRegionalSettings::Observe(*this, [this] { RefreshSourceSummary(); });
    layout->addWidget(_sourceSummary);
    if (_sources.size() > 1) {
        auto *names = new QListWidget(this);
        names->setObjectName("copySelectedNames");
        names->setSelectionMode(QAbstractItemView::NoSelection);
        names->setEditTriggers(QAbstractItemView::NoEditTriggers);
        names->setFocusPolicy(Qt::NoFocus);
        names->setTextElideMode(Qt::ElideMiddle);
        names->setResizeMode(QListView::Adjust);
        names->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        for (const auto &path : _sources) {
            auto itemName = QFileInfo(path).fileName();
            if (itemName.isEmpty())
                itemName = path;
            auto *item = new QListWidgetItem(itemName, names);
            item->setToolTip(Qt::convertFromPlainText(path, Qt::WhiteSpacePre));
            item->setData(Qt::AccessibleTextRole, itemName + '\n' + path);
        }
        names->setMinimumHeight(fontMetrics().lineSpacing() * 3);
        names->setMaximumHeight(fontMetrics().lineSpacing() * 6);
        auto *selection = new QtDisclosure(names, this);
        selection->setObjectName("copySelectionDisclosure");
        connect(selection->button(), &QAbstractButton::toggled, this, &CCopyDialog::FitDefaultSize);
        QtBindLocalText(selection->button(), "CopyRedesign",
                        QT_TRANSLATE_NOOP("CopyRedesign", "Show selected items"));
        layout->addWidget(selection);
    }
    auto *label = new QtWrappingLabel(this);
    label->setWordWrap(true);
    label->setObjectName("copyDestinationLabel");
    QtBindLocalText(label, "CopyRedesign", QT_TRANSLATE_NOOP("CopyRedesign", "Destination folder"));
    auto *pathRow = new QHBoxLayout;
    _pathEdit = new QLineEdit(ToQString(Value), this);
    _pathEdit->setObjectName("copyDestination");
    _pathEdit->setMinimumWidth(0);
    QtBindLocalText(_pathEdit, "CopyRedesign", QT_TRANSLATE_NOOP("CopyRedesign", "Destination folder"),
                    true);
    label->setBuddy(_pathEdit);
    pathRow->addWidget(_pathEdit, 1);
    auto *browse = new QPushButton(this);
    browse->setObjectName("copyBrowseButton");
    browse->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    QtBindLocalText(browse, "CopyRedesign", QT_TRANSLATE_NOOP("CopyRedesign", "Choose…"));
    pathRow->addWidget(browse);
    auto *form = QtCreateDialogForm();
    form->addRow(label, pathRow);
    layout->addLayout(form);
    BuildDestinationOptions(*layout);
    connect(buttons, &QDialogButtonBox::accepted, this, &CCopyDialog::OnOK);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(browse, &QPushButton::clicked, this, &CCopyDialog::OnButtonSetPath);
    connect(_pathEdit, &QLineEdit::textChanged, this, [this] { UpdateDestination(); });
    UpdateDestination();
    resize(560, minimumSizeHint().height() + fontMetrics().lineSpacing() * 2);
    _defaultSize = size();
    QtNormalizeDialogSize(*this, true);
    _pathEdit->setFocus();
    _pathEdit->selectAll();
}

void CCopyDialog::showEvent(QShowEvent *event) {
    QDialog::showEvent(event);
    if (_firstShow) {
        FitDefaultSize();
        QTimer::singleShot(0, this, [this] {
            auto *scroll = findChild<QScrollArea *>("dialogContentScroll");
            if (scroll && isVisible() && focusWidget() == _pathEdit) {
                const QPoint center = _pathEdit->mapTo(scroll->widget(), _pathEdit->rect().center());
                scroll->ensureVisible(center.x(), center.y(), 0, _pathEdit->height() / 2 + 2);
            }
        });
    }
    _firstShow = false;
}

void CCopyDialog::FitDefaultSize() { QtRefitScrollableDialog(*this, _defaultSize); }

void CCopyDialog::SetSourceDetails(const QString &location, std::optional<quint64> knownSize) {
    _sourceLocation = location;
    _knownSize = knownSize;
    RefreshSourceSummary();
}

void CCopyDialog::RefreshSourceSummary() {
    if (!_sourceSummary)
        return;
    const QString name =
        _sources.size() == 1
            ? QFileInfo(_sources.first()).fileName()
            : QCoreApplication::translate("CopyRedesign", "Selected: %1").arg(_sources.size());
    QStringList paths = _sources;
    if (!_sourceLocation.isEmpty() && !paths.contains(_sourceLocation))
        paths.prepend(_sourceLocation);
    _sourceSummary->SetSource(name, paths.join('\n'));
    _sourceSummary->SetDetail(_knownSize ? QtRegionalFormat::bytes(*_knownSize) : QString(),
                              _knownSize ? QtRegionalFormat::exactBytes(*_knownSize) : QString());
}

void CCopyDialog::changeEvent(QEvent *event) {
    QDialog::changeEvent(event);
    if (event->type() == QEvent::LanguageChange) {
        RefreshSourceSummary();
        UpdateDestination();
    } else if (event->type() == QEvent::ActivationChange && isActiveWindow()) {
        UpdateDestination();
    }
}

void CCopyDialog::keyPressEvent(QKeyEvent *event) {
    const QWidget *focused = focusWidget();
    if (!_canSubmit && focused && (focused == _pathEdit || focused == _name) &&
        (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
        event->accept();
        OnOK();
        return;
    }
    QDialog::keyPressEvent(event);
}

void CCopyDialog::OnButtonSetPath() {
    const UString initialDirectory = ToUString(BrowseStartDirectory());
    UString selectedPath;
    const bool chosen = MyBrowseForFolder(this, ToUString(QtLangText(IDS_SET_FOLDER)),
                                          initialDirectory, selectedPath);
    if (!chosen) {
        _pathEdit->setFocus();
        return;
    }
    NWindows::NFile::NName::NormalizeDirPathPrefix(selectedPath);
    _pathEdit->setText(ToQString(selectedPath));
    QLineEdit *field = _pathEdit;
    if (UpdateDestination(false, &field))
        field->setFocus();
    else
        FocusDestinationError(field);
}

void CCopyDialog::FocusDestinationError(QLineEdit *field) {
    field->setFocus();
    field->selectAll();
    QTimer::singleShot(0, this, [this, field] {
        auto *scroll = findChild<QScrollArea *>("dialogContentScroll");
        if (!scroll || !_destinationMessage->isVisible())
            return;
        const int top = field->mapTo(scroll->widget(), QPoint()).y();
        const QWidget *last = _destinationDisclosure->isVisible()
                                  ? static_cast<QWidget *>(_destinationDisclosure->button())
                                  : _destinationMessage;
        const int bottom = last->mapTo(scroll->widget(), QPoint()).y() + last->height();
        const int missingHeight = bottom - top - scroll->viewport()->height();
        if (missingHeight > 0 && size() == _defaultSize && !isMaximized()) {
            resize(width(), height() + missingHeight);
            QtNormalizeDialogSize(*this, false);
            _defaultSize = size();
        }
        auto *bar = scroll->verticalScrollBar();
        const int first = qMin(top, bottom - scroll->viewport()->height());
        bar->setValue(qBound(first, bar->value(), top));
    });
}

bool CCopyDialog::ReadPath(UString &path) {
    const QString text = _pathEdit->text();
    if (text.contains(QChar::Null)) {
        QMessageBox::critical(this, windowTitle(),
                              ToQString(NWindows::NError::MyFormatMessage(E_INVALIDARG)));
        _pathEdit->setFocus();
        return false;
    }
    path = ToUString(text);
    return true;
}

void CCopyDialog::OnOK() {
    QLineEdit *correctionField = _pathEdit;
    if (!UpdateDestination(true, &correctionField)) {
        FocusDestinationError(correctionField);
        return;
    }
    UString path;
    if (!ReadPath(path))
        return;
    Value = ToUString(DraftDestination());
    _acceptedNamedDestination = _useName;
    QDialog::accept();
}

void CCopyDialog::accept() { OnOK(); }

QString CCopyDialog::destination() const {
    return result() == QDialog::Accepted ? ToQString(Value) : DraftDestination();
}
