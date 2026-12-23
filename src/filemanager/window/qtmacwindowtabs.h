#pragma once

class QAction;
class QWidget;

void QtConfigureMacWindowTabs(QWidget &widget, QAction &newTab);
void QtAddMacWindowTab(QWidget &source, QWidget &tab);
void QtKeepMacWindowSeparateOnShow(QWidget &widget);
