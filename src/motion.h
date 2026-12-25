// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_MOTION_H
#define DRIVERPACK_MOTION_H
#include <QString>
class QWidget;
// One policy for every animation in the program; there is nothing to choose. Everything moves,
// except where Windows itself has animations switched off, in a remote session and on Windows XP.
// On battery the short transitions stay and only the small idle details rest.
namespace Motion {
struct Environment { bool oldWindows, battery, remote, disabledInWindows; };
Environment environment();
bool reduced(const Environment &e);
// "always" is for the visual checks, which never depend on the state of this computer.
void apply(bool always);
bool allowed();
bool idleAllowed();
bool onScreen(const QWidget *widget);
}
#endif
