// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_MOTION_H
#define DRIVERPACK_MOTION_H
#include <QString>
class QWidget;
// One policy for every animation in the program.
//   calm (default): short transitions, nothing moves while idle, and no motion at
//                   all where it would cost something: Windows XP, battery power,
//                   a remote session, or animations switched off in Windows.
//   full:           always animated, including the small idle details.
//   none:           never animated.
namespace Motion {
struct Environment { bool oldWindows, battery, remote, disabledInWindows; };
Environment environment();
bool reduced(const QString &mode, const Environment &e);
void apply(const QString &mode);
bool allowed();
bool idleAllowed();
bool onScreen(const QWidget *widget);
}
#endif
