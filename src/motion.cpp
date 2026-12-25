// SPDX-License-Identifier: GPL-3.0-or-later
#include "motion.h"
#include <QApplication>
#include <QSysInfo>
#include <QVariant>
#include <QWidget>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
namespace Motion {
Environment environment() {
    Environment e = {false, false, false, false};
#ifdef Q_OS_WIN
    e.oldWindows = QSysInfo::windowsVersion() < QSysInfo::WV_VISTA;
    e.remote = GetSystemMetrics(SM_REMOTESESSION) != 0;
    SYSTEM_POWER_STATUS power = {};
    e.battery = GetSystemPowerStatus(&power) && power.ACLineStatus == 0;
    BOOL enabled = TRUE;
    const UINT clientAreaAnimation = 0x1042; // SPI_GETCLIENTAREAANIMATION, Vista and later.
    if (!e.oldWindows && SystemParametersInfoW(clientAreaAnimation, 0, &enabled, 0))
        e.disabledInWindows = !enabled;
#endif
    return e;
}
bool reduced(const Environment &e) { return e.oldWindows || e.remote || e.disabledInWindows; }
void apply(bool always) {
    const Environment e = environment();
    qApp->setProperty("reduceMotion", !always && reduced(e));
    qApp->setProperty("idleMotion", always || !(reduced(e) || e.battery));
}
bool allowed() { return !qApp->property("reduceMotion").toBool(); }
bool idleAllowed() { return allowed() && qApp->property("idleMotion").toBool(); }
bool onScreen(const QWidget *widget) { return widget->isVisible() && !widget->window()->isMinimized(); }
}
