// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_MODERN_LIBRARY_FINDER_H
#define DRIVERPACK_MODERN_LIBRARY_FINDER_H
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QStandardPaths>
#include <QThread>
#include <atomic>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
namespace DriverPackLibrary
{
// A folder the program can open directly: the packages beside their index.
inline bool isRoot(const QString &folder)
{
    const QDir root(folder);
    return QFileInfo(root.filePath(QStringLiteral("index/db.sqlite"))).isFile() &&
           QFileInfo(root.filePath(QStringLiteral("drivers"))).isDir();
}
// Looks in each place, in its folders, and in the folders of those inside them that carry
// a driver name. It never walks a whole disk, and it gives up when the time is over.
inline QString findRoot(const QStringList &places, int milliseconds, const std::atomic<bool> &stop)
{
    QElapsedTimer clock;
    clock.start();
    const auto over = [&]() { return stop.load() || clock.elapsed() > milliseconds; };
    const QStringList system = {QStringLiteral("windows"), QStringLiteral("program files"),
                                QStringLiteral("program files (x86)"), QStringLiteral("programdata"),
                                QStringLiteral("users")};
    QStringList folders;
    for (const QString &place : places)
    {
        if (over())
            return QString();
        if (isRoot(place))
            return QDir(place).absolutePath();
        for (const QFileInfo &entry : QDir(place).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks))
            if (!system.contains(entry.fileName().toLower()))
                folders << entry.absoluteFilePath();
    }
    for (const QString &folder : folders)
    {
        if (over())
            return QString();
        if (isRoot(folder))
            return folder;
    }
    for (const QString &folder : folders)
    {
        if (over())
            return QString();
        for (const QFileInfo &entry : QDir(folder).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks))
        {
            const QString name = entry.fileName().toLower();
            if ((name.contains(QStringLiteral("driver")) || name.startsWith(QStringLiteral("drp"))) &&
                isRoot(entry.absoluteFilePath()))
                return entry.absoluteFilePath();
        }
    }
    return QString();
}
// Disks, USB drives and discs of this computer; network drives can hang and are left out.
inline QStringList usualPlaces()
{
    QStringList places;
    for (const QFileInfo &drive : QDir::drives())
    {
        const QString root = drive.absoluteFilePath();
        if (root.startsWith(QLatin1Char('A'), Qt::CaseInsensitive) || root.startsWith(QLatin1Char('B'), Qt::CaseInsensitive))
            continue;
#ifdef Q_OS_WIN
        const UINT type = GetDriveTypeW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(root).utf16()));
        if (type != DRIVE_FIXED && type != DRIVE_REMOVABLE && type != DRIVE_CDROM)
            continue;
#endif
        places << root;
    }
    places << QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)
           << QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    places.removeAll(QString());
    return places;
}
} // namespace DriverPackLibrary

class LibraryFinder : public QThread
{
public:
    explicit LibraryFinder(QObject *parent) : QThread(parent), m_stop(false) {}
    ~LibraryFinder()
    {
        m_stop.store(true);
        wait();
    }
    QString found;

protected:
    void run() Q_DECL_OVERRIDE
    {
#ifdef Q_OS_WIN
        // An empty card reader must not open a Windows "insert a disk" message.
        SetErrorMode(SetErrorMode(SEM_FAILCRITICALERRORS) | SEM_FAILCRITICALERRORS);
#endif
        found = DriverPackLibrary::findRoot(DriverPackLibrary::usualPlaces(), 4000, m_stop);
    }

private:
    std::atomic<bool> m_stop;
};
#endif
