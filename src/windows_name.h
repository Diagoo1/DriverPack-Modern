// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_WINDOWS_NAME_H
#define DRIVERPACK_WINDOWS_NAME_H
#include <QSettings>
#include <QString>
#include <QSysInfo>
// Qt 5.6 predates Windows 11, which still calls itself "Windows 10" internally.
inline QString windowsNameFor(const QString &reported, int build) {
    QString name = reported;
    if (build >= 22000)
        name.replace(QStringLiteral("Windows 10"), QStringLiteral("Windows 11"));
    return name;
}
inline QString windowsName() {
#ifdef Q_OS_WIN
    const QSettings version(
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"),
        QSettings::NativeFormat);
    return windowsNameFor(QSysInfo::prettyProductName(),
                          version.value(QStringLiteral("CurrentBuildNumber")).toInt());
#else
    return QSysInfo::prettyProductName();
#endif
}
#endif
