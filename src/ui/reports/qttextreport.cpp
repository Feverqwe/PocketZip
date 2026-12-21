#include "ui/reports/qttextreport.h"
#include <QApplication>
#include <QClipboard>
#include <QDialog>
#include <QFontDatabase>
#include <QLayout>
#include <QPlainTextEdit>
#include <QTextDocument>
#include <QtMath>

void QtConfigureTextReport(QPlainTextEdit &edit, const QFont &baseFont) {
    QFont reportFont = baseFont;
    reportFont.setFamilies(QFontDatabase::systemFont(QFontDatabase::FixedFont).families());
    reportFont.setStyleHint(QFont::Monospace);
    edit.setFont(reportFont);
    edit.setReadOnly(true);
    edit.setLineWrapMode(QPlainTextEdit::NoWrap);
    edit.setTabChangesFocus(true);
}

void QtSizeTextReportDialog(QDialog &dialog, const QPlainTextEdit &edit, const QSize &preferred) {
    dialog.ensurePolished();
    dialog.resize(preferred.expandedTo(dialog.minimumSizeHint()));
    // Measure short reports without laying out a second copy of a large log.
    if (edit.document()->characterCount() > 4096)
        return;
    dialog.layout()->activate();
    QTextDocument text(edit.toPlainText());
    text.setDefaultFont(edit.font());
    text.setDefaultTextOption(edit.document()->defaultTextOption());
    text.setDocumentMargin(edit.document()->documentMargin());
    if (edit.lineWrapMode() != QPlainTextEdit::NoWrap)
        text.setTextWidth(qMax(1, edit.width() - 2 * edit.frameWidth()));
    const int textHeight = qMax(qCeil(text.size().height()), 3 * edit.fontMetrics().lineSpacing()) +
                           2 * edit.frameWidth();
    const int fitted = dialog.height() - edit.height() + qMax(edit.minimumHeight(), textHeight);
    dialog.resize(dialog.width(),
                  qBound(dialog.minimumSizeHint().height(), fitted, dialog.height()));
}

void QtCopyTextReport(QPlainTextEdit &edit) {
    if (edit.textCursor().hasSelection())
        edit.copy();
    else
        QtCopyFullTextReport(edit);
}

void QtCopyFullTextReport(const QPlainTextEdit &edit) { QtCopyFullTextReport(edit.toPlainText()); }

void QtCopyFullTextReport(const QString &text) { QApplication::clipboard()->setText(text); }
