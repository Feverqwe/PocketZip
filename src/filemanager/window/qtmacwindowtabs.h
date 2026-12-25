#pragma once

class QAction;
class QString;
class QWidget;

void QtConfigureMacWindowTabs(QWidget &widget, QAction &newTab);
void QtSetMacWindowTabTitle(QWidget &widget, const QString &title);
void QtAddMacWindowTab(QWidget &source, QWidget &tab);
void QtKeepMacWindowSeparateOnShow(QWidget &widget);
