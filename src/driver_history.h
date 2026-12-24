// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_DRIVER_HISTORY_H
#define DRIVERPACK_DRIVER_HISTORY_H
#include <QDateTime>
#include <QMap>
#include <QString>
#include <QVector>
// Remembers which driver each device used before this program changed it.
// Written before the first change, so it survives a crash caused by a new driver.
// The driver files themselves stay in the Windows driver store; nothing is copied.
namespace DriverHistory {
struct Entry {
    QString deviceId, name;
    QString previousInf, previousVersion, previousHardwareId, previousProvider;
    QString newVersion;
    QString state; // started, installed, failed or skipped
    QDateTime time;
};
QString defaultFile();
QVector<Entry> load(const QString &file);
bool save(const QString &file, const QVector<Entry> &entries);
// Adds the entries as "started" and keeps the most recent 200.
bool begin(const QString &file, const QVector<Entry> &entries);
// Sets the final state of the newest unfinished entry of each device.
bool finish(const QString &file, const QMap<QString, QString> &states);
// "oem12.inf" or an inbox INF name; never a path.
bool safeInfName(const QString &name);
// Per device, the newest change whose previous driver differs from the one in use
// (deviceId -> version) and is still known to Windows. Newest first.
QVector<Entry> restorable(const QVector<Entry> &entries, const QString &infFolder,
                          const QMap<QString, QString> &current);
}
#endif
