#pragma once

class QFont;
class QDialog;
class QPlainTextEdit;
class QSize;
class QString;

void QtConfigureTextReport(QPlainTextEdit &edit, const QFont &baseFont);
void QtSizeTextReportDialog(QDialog &dialog, const QPlainTextEdit &edit, const QSize &preferred);
void QtCopyTextReport(QPlainTextEdit &edit);
void QtCopyFullTextReport(const QPlainTextEdit &edit);
void QtCopyFullTextReport(const QString &text);
