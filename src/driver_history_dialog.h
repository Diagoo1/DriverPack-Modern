// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_DRIVER_HISTORY_DIALOG_H
#define DRIVERPACK_DRIVER_HISTORY_DIALOG_H
#include "driver_history.h"
class QWidget;
namespace DriverHistory {
// Changes that can be undone now, judged by the versions Windows reports at this moment.
QVector<Entry> restorableNow();
// Shows the given changes. True when one was chosen.
bool choose(QWidget *parent, const QVector<Entry> &entries, Entry *chosen,
            const QString &captureFile = QString());
}
#endif
