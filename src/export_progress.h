// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_EXPORT_PROGRESS_H
#define DRIVERPACK_EXPORT_PROGRESS_H
#include <QRegularExpression>
#include <QString>
// DISM /Export-Driver prints "Exporting 12 of 60 - oem5.inf: ..." for each package.
// The words are localized, so only the numbers before the INF name are used.
inline bool exportProgress(const QString &line, quint64 *done, quint64 *total) {
    static const QRegularExpression step(QStringLiteral("^\\D*(\\d+)\\D+(\\d+)\\D+\\d+\\.inf"),
                                         QRegularExpression::CaseInsensitiveOption);
    const auto match = step.match(line);
    *done = match.captured(1).toULongLong();
    *total = match.captured(2).toULongLong();
    return match.hasMatch() && *done > 0 && *done <= *total;
}
#endif
