#pragma once

class QMenu;
class QWidget;

void QtBindApplicationUpdateAction(QMenu &menu, QWidget &window);
void QtStartApplicationUpdateChecks();
void QtScheduleAutomaticUpdateCheck();
