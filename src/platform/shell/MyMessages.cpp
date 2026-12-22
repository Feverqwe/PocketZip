// Adapted from 7-Zip 0766b733fe3e06dd2a7f9a3cfbf2108ac73abd17.
// Igor Pavlov, LGPL-2.1-or-later; see third_party/7zip/License.txt.
// MyMessages.cpp

#include "archive/callbacks/qtguimessages.h"
#include "localization/LangUtils.h"
#include "localization/qtlangbuttonbox.h"
#include "ui/dialogs/qtdialoglayout.h"
#include "ui/reports/qttextreport.h"
#include <QApplication>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QScreen>
#include <QVBoxLayout>

bool g_DisableUserQuestions = false;

void ShowErrorMessageQt(QWidget *parent, const wchar_t *message) {
    if (g_DisableUserQuestions)
        return;

    const QString text = QString::fromWCharArray(message);
    const auto *screen = parent ? parent->screen() : QApplication::primaryScreen();
    const QSize available = screen->availableGeometry().size();
    const QFontMetrics metrics(parent ? parent->font() : QApplication::font());
    const int width = qMin(600, available.width() * 2 / 3);
    const QRect textBounds = metrics.boundingRect(QRect(0, 0, width, available.height()),
                                                   Qt::TextWordWrap, text);
    if (textBounds.height() <= available.height() / 2 && textBounds.width() <= width) {
        QMessageBox box(QMessageBox::Critical, QStringLiteral("PocketZip"), text,
                        QMessageBox::Ok, parent);
        box.setTextFormat(Qt::PlainText);
        box.exec();
        return;
    }

    QDialog report(parent);
    report.setWindowTitle(QStringLiteral("PocketZip"));
    auto *buttons = new QtLangButtonBox(QDialogButtonBox::Ok, &report);
    auto *body = QtCreateDialogLayout(report, *buttons);
    auto *details = new QPlainTextEdit(&report);
    QtConfigureTextReport(*details, report.font());
    details->setLineWrapMode(QPlainTextEdit::WidgetWidth);
    details->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    details->setPlainText(text);
    body->addWidget(details);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &report, &QDialog::accept);
    QtSizeTextReportDialog(report, *details, QSize(width, available.height() * 2 / 3));
    report.exec();
}

void ShowErrorMessageHwndResQt(QWidget *parent, UInt32 resID) {
    UString s = LangString(resID);
    if (s.IsEmpty())
        s.Add_UInt32(resID);
    ShowErrorMessageQt(parent, s);
}

#ifdef _WIN32
#include "Common/MyWindows.h"

#include "7zip/UI/Explorer/MyMessages.h"

#include "Windows/ErrorMsg.h"
#include "localization/ResourceString.h"

using namespace NWindows;

void ShowErrorMessage(HWND window, LPCWSTR message) {
    if (!g_DisableUserQuestions)
        ::MessageBoxW(window, message, L"PocketZip", MB_OK | MB_ICONSTOP);
}

void ShowErrorMessageHwndRes(HWND window, UInt32 resID) {
    UString s = LangString(resID);
    if (s.IsEmpty())
        s.Add_UInt32(resID);
    ShowErrorMessage(window, s);
}

void ShowErrorMessageRes(UInt32 resID) { ShowErrorMessageHwndRes(NULL, resID); }

static void ShowErrorMessageDWORD(HWND window, DWORD errorCode) {
    ShowErrorMessage(window, NError::MyFormatMessage(errorCode));
}

void ShowLastErrorMessage(HWND window) { ShowErrorMessageDWORD(window, ::GetLastError()); }
#endif
