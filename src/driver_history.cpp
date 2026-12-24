// SPDX-License-Identifier: GPL-3.0-or-later
#include "driver_history.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
namespace DriverHistory {
static const char *const fields[] = {"device",       "name",       "previousInf", "previousVersion",
                                     "previousId",   "previousProvider", "newVersion",  "state"};
static QString Entry::*const members[] = {&Entry::deviceId,         &Entry::name,
                                          &Entry::previousInf,      &Entry::previousVersion,
                                          &Entry::previousHardwareId, &Entry::previousProvider,
                                          &Entry::newVersion,       &Entry::state};
QString defaultFile() {
    const QString isolated = QString::fromUtf8(qgetenv("DRIVERPACK_MODERN_TEST_SETTINGS"));
    if (!isolated.isEmpty())
        return isolated + QStringLiteral(".driver-history.json");
    return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation))
        .filePath(QStringLiteral("TarekSadek/DriverPackModern/driver-history.json"));
}
QVector<Entry> load(const QString &file) {
    QVector<Entry> result;
    QFile in(file);
    if (in.size() > 4 * 1024 * 1024 || !in.open(QIODevice::ReadOnly))
        return result;
    for (const auto &value : QJsonDocument::fromJson(in.readAll()).array()) {
        const QJsonObject row = value.toObject();
        Entry e;
        for (int i = 0; i < 8; ++i)
            e.*members[i] = row.value(QLatin1String(fields[i])).toString();
        e.time = QDateTime::fromString(row.value(QStringLiteral("time")).toString(), Qt::ISODate);
        if (!e.deviceId.isEmpty())
            result << e;
    }
    return result;
}
bool save(const QString &file, const QVector<Entry> &entries) {
    QJsonArray rows;
    for (const auto &e : entries) {
        QJsonObject row;
        for (int i = 0; i < 8; ++i)
            row.insert(QLatin1String(fields[i]), e.*members[i]);
        row.insert(QStringLiteral("time"), e.time.toUTC().toString(Qt::ISODate));
        rows.append(row);
    }
    if (!QDir().mkpath(QFileInfo(file).absolutePath()))
        return false;
    QSaveFile out(file);
    const QByteArray data = QJsonDocument(rows).toJson();
    return out.open(QIODevice::WriteOnly) && out.write(data) == data.size() && out.commit();
}
bool begin(const QString &file, const QVector<Entry> &entries) {
    auto all = load(file);
    for (auto e : entries) {
        e.state = QStringLiteral("started");
        e.time = QDateTime::currentDateTimeUtc();
        all << e;
    }
    if (all.size() > 200)
        all.remove(0, all.size() - 200);
    return save(file, all);
}
bool finish(const QString &file, const QMap<QString, QString> &states) {
    auto all = load(file);
    QSet<QString> done;
    for (int i = all.size() - 1; i >= 0; --i) {
        const QString id = all[i].deviceId;
        if (done.contains(id) || !states.contains(id) || all[i].state != QStringLiteral("started"))
            continue;
        done.insert(id);
        all[i].state = states.value(id);
    }
    return done.isEmpty() || save(file, all);
}
bool safeInfName(const QString &name) {
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9_][A-Za-z0-9_. -]{0,120}\\.inf$"),
                                            QRegularExpression::CaseInsensitiveOption);
    return pattern.match(name).hasMatch() && !name.contains(QStringLiteral(".."));
}
QVector<Entry> restorable(const QVector<Entry> &entries, const QString &infFolder,
                          const QMap<QString, QString> &current) {
    QVector<Entry> result;
    QSet<QString> seen;
    for (int i = entries.size() - 1; i >= 0; --i) {
        const Entry &e = entries[i];
        const QString version = current.value(e.deviceId);
        if (e.state == QStringLiteral("skipped") || seen.contains(e.deviceId) || version.isEmpty() ||
            e.previousVersion.isEmpty() || e.previousVersion == version)
            continue; // Not a change from today's driver: an older entry may still apply.
        seen.insert(e.deviceId);
        if (safeInfName(e.previousInf) && QFileInfo(QDir(infFolder).filePath(e.previousInf)).isFile())
            result << e;
    }
    return result;
}
}
