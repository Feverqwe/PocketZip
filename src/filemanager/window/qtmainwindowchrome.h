#pragma once

class QToolBar;
class QToolButton;
class QPushButton;

enum class QtChromeButtonSurface { Panel, AddressBar };

// Main-window spacing; native control painting and command ownership stay intact.
void QtConfigureMainToolbar(QToolBar &toolbar);
void QtConfigureMainToolbarButton(QToolButton &button);
void QtConfigurePanelActionMenuButton(QToolButton &button);
void QtConfigurePanelParentButton(QPushButton &button);
void QtConfigureChromeToolButton(QToolButton &button,
                                 QtChromeButtonSurface surface = QtChromeButtonSurface::Panel);
