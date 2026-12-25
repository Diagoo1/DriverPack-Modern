#include "library_maintenance.h"
#include "software_catalog.h"
#ifndef MAINTENANCE_CORE_ONLY
#include "appearance.h"
#include "theme.h"
#include "app_settings.h"
#include "ui_language.h"
#include "ui_font.h"
#include <QLocale>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QSettings>
#include <QScopedPointer>
#include <QTimer>
#include <QThread>
#include <QCloseEvent>
#include <QVBoxLayout>
#include <QLabel>
#include <QTextEdit>
#include <QPushButton>
#include <QCheckBox>
#include <QApplication>
#endif
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QSaveFile>
#include <QSet>
#include <QHash>
#include <QUrl>
#include <QRegularExpression>
#include <stdexcept>
#include <algorithm>
#ifdef Q_OS_WIN
#include <windows.h>
#include <tlhelp32.h>
#include <shellapi.h>
#include <objbase.h>
#endif
namespace LibraryMaintenance
{
static void ordinary(const QString &path)
{
    const QFileInfo info(path);
    if (info.isSymLink())
        throw std::runtime_error("Links are not allowed in cleanup paths.");
#ifdef Q_OS_WIN
    const DWORD flags = GetFileAttributesW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16()));
    if (flags != INVALID_FILE_ATTRIBUTES && (flags & FILE_ATTRIBUTE_REPARSE_POINT))
        throw std::runtime_error("Junctions and reparse points are not allowed in cleanup paths.");
#endif
}
static QString rootPath(const QString &library)
{
    const QString absolute = QFileInfo(library).absoluteFilePath();
    QString ancestor = absolute;
    while (!ancestor.isEmpty())
    {
        ordinary(ancestor);
        const QString up = QFileInfo(ancestor).dir().absolutePath();
        if (up == ancestor)
            break;
        ancestor = up;
    }
    const QString root = QFileInfo(absolute).canonicalFilePath();
    if (root.isEmpty() || QDir(root).isRoot() ||
        !QFileInfo(QDir(root).filePath(QStringLiteral("index/db.sqlite"))).isFile() ||
        !QFileInfo(QDir(root).filePath(QStringLiteral("drivers"))).isDir())
        throw std::runtime_error(
            "Choose a DriverPack library containing drivers and index/db.sqlite; drive roots are refused.");
    return root;
}
static QStringList files(const QString &path)
{
    ordinary(path);
    QStringList result;
    const QFileInfo info(path);
    if (!info.exists())
        return result;
    if (info.isFile())
    {
        result << path;
        return result;
    }
    for (const auto &entry :
         QDir(path).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System))
        result << files(entry.absoluteFilePath());
    return result;
}
static QByteArray digest(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        throw std::runtime_error("Cannot verify a preserved file.");
    QCryptographicHash hash(QCryptographicHash::Sha256);
    while (!file.atEnd())
    {
        const QByteArray block = file.read(256 * 1024);
        if (block.isEmpty() && file.error() != QFile::NoError)
            throw std::runtime_error("File verification read failed.");
        hash.addData(block);
    }
    return hash.result();
}
static void preserve(const QString &source, const QString &target)
{
    ordinary(source);
    ordinary(target);
    ordinary(QFileInfo(target).dir().absolutePath());
    if (!QDir().mkpath(QFileInfo(target).dir().absolutePath()) ||
        (!QFileInfo(target).exists() && !QFile::copy(source, target)) || digest(source) != digest(target))
        throw std::runtime_error("A required icon or legal notice could not be preserved. Cleanup stopped.");
}
static bool retained(const QString &relative)
{
    const QString path = relative.toLower(), name = QFileInfo(path).fileName(),
                  suffix = QFileInfo(path).suffix();
    if (path == QStringLiteral("driverpackmodern.exe"))
        return true;
    if (path.startsWith(QStringLiteral("licenses/")))
        return path == QStringLiteral("licenses/originaldriverpack-notices.txt");
    // Session markers let old logs be pruned safely later.
    if (path.startsWith(QStringLiteral("logs/")) &&
        (name == QStringLiteral(".driverpack-session") || name == QStringLiteral("active.lock")))
        return true;
    if (path.startsWith(QStringLiteral("logs/")))
        return QStringList({QStringLiteral("log"), QStringLiteral("jsonl"), QStringLiteral("txt"),
                            QStringLiteral("dmp")})
            .contains(suffix);
    if (path.startsWith(QStringLiteral("index/")))
        return path == QStringLiteral("index/db.sqlite") || path == QStringLiteral("index/db.sqlite-wal") ||
               path == QStringLiteral("index/db.sqlite-shm") ||
               path == QStringLiteral("index/db.sqlite-journal");
    if (path.startsWith(QStringLiteral("drivers/.driverpack-modern-downloads/")))
        return true;
    if (path.startsWith(QStringLiteral("drivers/")))
        return QStringList({QStringLiteral("7z"), QStringLiteral("zip"), QStringLiteral("cab"),
                            QStringLiteral("bin")})
            .contains(suffix);
    if (path.startsWith(QStringLiteral("programs/")))
    {
        if (path == QStringLiteral("programs/catalog.json"))
            return true;
        if (DriverPackSoftware::promotionalPackage(name))
            return false;
        if (path.startsWith(QStringLiteral("programs/icons/")))
            return QStringList({QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                QStringLiteral("ico"), QStringLiteral("svg")})
                .contains(suffix);
        return QStringList({QStringLiteral("exe"), QStringLiteral("msi"), QStringLiteral("msp"),
                            QStringLiteral("dll"), QStringLiteral("dat"), QStringLiteral("bin"),
                            QStringLiteral("ini"), QStringLiteral("cab"), QStringLiteral("7z"),
                            QStringLiteral("zip")})
            .contains(suffix);
    }
    return !path.contains(QLatin1Char('/')) &&
           (name.startsWith(QStringLiteral("license")) || name.startsWith(QStringLiteral("licence")) ||
            name.startsWith(QStringLiteral("copyright")) || name.startsWith(QStringLiteral("copying")) ||
            name.startsWith(QStringLiteral("notice")));
}
// What the original program and those who packed it are known to put into a library. Everything else may
// belong to the person, so it stays.
static bool original(const QString &relative, qint64 size, const QHash<QString, qint64> &packed)
{
    const QString path = relative.toLower(), name = QFileInfo(path).fileName(), suffix = QFileInfo(path).suffix(),
                  folder = path.contains(QLatin1Char('/')) ? path.section(QLatin1Char('/'), 0, 0) : QString();
    if (folder == QStringLiteral("bin") || folder == QStringLiteral("catalog") ||
        path.startsWith(QStringLiteral("licenses/originaldriverpack/")))
        return true;
    const bool own = folder.isEmpty() || folder == QStringLiteral("index") || folder == QStringLiteral("drivers") ||
                     folder == QStringLiteral("programs");
    if (!own)
        return false;
    if (folder.isEmpty() &&
        ((suffix == QStringLiteral("exe") && name.startsWith(QStringLiteral("driverpack"))) || suffix == QStringLiteral("hta") ||
         name == QStringLiteral("autorun.inf") || name == QStringLiteral("autorun.ico") || name == QStringLiteral("readme.txt") ||
         name == QStringLiteral("clean driverpack.cmd")))
        return true;
    if (folder == QStringLiteral("programs") &&
        (DriverPackSoftware::promotionalPackage(name) || name == QStringLiteral("empty.cmd")))
        return true;
    // The same advertising lies in every folder, also in those of the old interface.
    return suffix == QStringLiteral("url") || name == QStringLiteral("read_me_important.txt") ||
           packed.value(name, -1) == size;
}
static QStringList removals(const QString &root, QStringList *others = 0)
{
    QStringList result;
    QSet<QString> requiredIcons;
    for (const auto &row : DriverPackSoftware::catalogRecords(root, false))
    {
        const QString icon = DriverPackSoftware::iconPath(root, row);
        if (icon.startsWith(root + QLatin1Char('/')))
            requiredIcons.insert(QDir(root).relativeFilePath(icon).toLower());
    }
    const QStringList all = files(root);
    QHash<QString, qint64> packed;
    for (const QString &path : all)
    {
        const QString relative = QDir(root).relativeFilePath(path).toLower();
        if (relative.startsWith(QStringLiteral("bin/")) || relative.startsWith(QStringLiteral("catalog/")))
            packed.insert(QFileInfo(relative).fileName(), QFileInfo(path).size());
    }
    for (const QString &path : all)
    {
        const QString relative = QDir(root).relativeFilePath(path);
        if (retained(relative) || requiredIcons.contains(relative.toLower()))
            continue;
        if (original(relative, QFileInfo(path).size(), packed))
            result << relative;
        else if (others)
            *others << relative;
    }
    return result;
}
// A folder that goes completely is one entry for the Recycle Bin instead of thousands.
static bool wholeFolders(const QString &path, const QString &keep, const QSet<QString> &unwanted, QStringList *result)
{
    QStringList inside;
    bool whole = true;
    for (const auto &entry :
         QDir(path).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System))
    {
        const QString at = entry.absoluteFilePath();
        if (entry.isDir() ? wholeFolders(at, keep, unwanted, &inside) : unwanted.contains(at))
            inside << at;
        else
            whole = false;
    }
    if (whole && !inside.isEmpty() && path.compare(keep, Qt::CaseInsensitive) != 0)
        return true;
    *result += inside;
    return false;
}
static void emptyFolders(const QString &path, const QString &root)
{
    ordinary(path);
    for (const auto &entry :
         QDir(path).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System))
        emptyFolders(entry.absoluteFilePath(), root);
    // Without its folder for drivers a library would not be one any more.
    if (path != root && path.compare(root + QStringLiteral("/drivers"), Qt::CaseInsensitive) != 0 &&
        QDir(path).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System).isEmpty())
        QDir().rmdir(path);
}
QStringList preview(const QString &library, QStringList *others)
{
    return removals(rootPath(library), others);
}
bool isOriginal(const QString &library)
{
    const QDir root(library);
    if (!QFileInfo(root.filePath(QStringLiteral("index/db.sqlite"))).isFile() ||
        !QFileInfo(root.filePath(QStringLiteral("drivers"))).isDir())
        return false;
    for (const QString &part : {QStringLiteral("DriverPack.exe"), QStringLiteral("bin/DriverPackSolution.html"),
                                QStringLiteral("bin/run.hta"), QStringLiteral("catalog/node.exe")})
        if (QFileInfo(root.filePath(part)).isFile())
            return true;
    return false;
}
static void moveFile(const QString &source, const QString &target)
{
    ordinary(source);
    ordinary(QFileInfo(target).dir().absolutePath());
    ordinary(target);
    if (QFileInfo(target).exists())
        throw std::runtime_error("Destination already exists; no installer will be overwritten.");
    if (!QDir().mkpath(QFileInfo(target).dir().absolutePath()) || !QFile::rename(source, target))
        throw std::runtime_error(
            "Could not move a library file. Cleanup stopped before removing the legacy interface.");
}
bool recyclable(const QString &library)
{
#ifdef Q_OS_WIN
#ifdef MAINTENANCE_CORE_ONLY
    // Automatic tests must not fill the user's Recycle Bin.
    if (qgetenv("DRIVERPACK_TEST_RECYCLE") != "1")
        return false;
#else
    if (!qgetenv("DRIVERPACK_MODERN_TEST_SETTINGS").isEmpty())
        return false;
#endif
    // Windows keeps a Recycle Bin on fixed drives only; elsewhere it would delete for good.
    const QString drive = QDir::toNativeSeparators(QFileInfo(library).absoluteFilePath()).left(3);
    return GetDriveTypeW(reinterpret_cast<LPCWSTR>(drive.utf16())) == DRIVE_FIXED;
#else
    Q_UNUSED(library);
    return false;
#endif
}
static void recycle(const QString &root, const QStringList &paths)
{
#ifdef Q_OS_WIN
    if (paths.isEmpty())
        return;
    for (const QString &path : paths)
    {
        ordinary(path);
        if (path.size() >= MAX_PATH)
            throw std::runtime_error("A file path is too long for the Recycle Bin. Nothing was deleted.");
    }
    QStringList entries;
    wholeFolders(root, root + QStringLiteral("/drivers"), paths.toSet(), &entries);
    std::wstring list;
    for (const QString &path : entries)
    {
        list += QDir::toNativeSeparators(path).toStdWString();
        list += L'\0';
    }
    const HRESULT com = CoInitializeEx(0, COINIT_APARTMENTTHREADED);
    SHFILEOPSTRUCTW operation = {};
    operation.wFunc = FO_DELETE;
    operation.pFrom = list.c_str(); // Ends with two null characters.
    // Windows still asks when a file does not fit in the Recycle Bin.
    operation.fFlags =
        FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT | FOF_WANTNUKEWARNING;
    const int error = SHFileOperationW(&operation);
    if (SUCCEEDED(com))
        CoUninitialize();
    if (error || operation.fAnyOperationsAborted)
        throw std::runtime_error(
            "Windows could not move every file to the Recycle Bin. The remaining files were kept.");
#else
    Q_UNUSED(root);
    Q_UNUSED(paths);
#endif
}
static void erase(const QString &path)
{
    ordinary(path);
    const QFileInfo info(path);
    if (!info.exists())
        return;
    if (info.isDir())
    {
        for (const auto &entry :
             QDir(path).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System))
            erase(entry.absoluteFilePath());
        if (!QDir().rmdir(path))
            throw std::runtime_error(
                QStringLiteral("Windows could not remove folder: %1").arg(path).toUtf8().constData());
    }
    else if (!QFile::remove(path))
        throw std::runtime_error(
            QStringLiteral("Windows could not remove file: %1").arg(path).toUtf8().constData());
}
void clean(const QString &library) { clean(library, preview(library)); }
void clean(const QString &library, const QStringList &reviewed)
{
    const QString root = rootPath(library);
    const QSet<QString> approved = reviewed.toSet();
    for (const QString &name : removals(root))
        if (!approved.contains(name))
            throw std::runtime_error(
                "The library changed after this list was shown. Nothing was deleted; open cleanup again.");
#ifdef Q_OS_WIN
#ifndef MAINTENANCE_CORE_ONLY
    const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE)
        throw std::runtime_error("Cannot check whether the original DriverPack is closed.");
    PROCESSENTRY32W process = {};
    process.dwSize = sizeof(process);
    bool open = false;
    if (Process32FirstW(snapshot, &process))
        do
        {
            if (QString::fromWCharArray(process.szExeFile)
                    .compare(QStringLiteral("DriverPack.exe"), Qt::CaseInsensitive) == 0)
                open = true;
        } while (Process32NextW(snapshot, &process));
    CloseHandle(snapshot);
    if (open)
        throw std::runtime_error("Close the original DriverPack.exe before cleaning its library.");
#endif
#endif
    auto rows = DriverPackSoftware::catalogRecords(root, false);
    QVector<QByteArray> available;
    for (const auto &row : rows)
    {
        const QString path = DriverPackSoftware::localProgram(root, row, true);
        available << (path.isEmpty() ? QByteArray() : digest(path));
    }
    // Save legal notices and referenced icons before deleting their legacy containers.
    for (const QString &folder : {QStringLiteral("bin"), QStringLiteral("catalog")})
        for (const QString &source : files(QDir(root).filePath(folder)))
        {
            const QString name = QFileInfo(source).fileName().toLower();
            if (!(name.startsWith(QStringLiteral("license")) || name.startsWith(QStringLiteral("licence")) ||
                  name.startsWith(QStringLiteral("copying")) ||
                  name.startsWith(QStringLiteral("copyright")) || name.startsWith(QStringLiteral("notice")) ||
                  name == QStringLiteral("authors")))
                continue;
            const QString key = QString::fromLatin1(
                QCryptographicHash::hash(source.toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
            const QString target = QDir(root).filePath(QStringLiteral("licenses/OriginalDriverPack/") + key +
                                                       QLatin1Char('-') + QFileInfo(source).fileName());
            preserve(source, target);
        }
    const QString notices = QDir(root).filePath(QStringLiteral("licenses/OriginalDriverPack-NOTICES.txt"));
    QByteArray legalBytes;
    QFile previous(notices);
    if (previous.exists())
    {
        if (previous.size() > 32 * 1024 * 1024 || !previous.open(QIODevice::ReadOnly))
            throw std::runtime_error("Cannot preserve existing legal notices.");
        legalBytes = previous.readAll();
        if (previous.error() != QFile::NoError)
            throw std::runtime_error("Cannot read existing legal notices.");
        previous.close();
    }
    QSet<QByteArray> recorded;
    auto hashes = QRegularExpression(QStringLiteral("SHA256 ([0-9a-f]{64})"))
                      .globalMatch(QString::fromLatin1(legalBytes));
    while (hashes.hasNext())
        recorded.insert(hashes.next().captured(1).toLatin1());
    for (const QString &source : files(QDir(root).filePath(QStringLiteral("licenses"))))
    {
        if (QFileInfo(source).absoluteFilePath() == QFileInfo(notices).absoluteFilePath())
            continue;
        QFile input(source);
        if (input.size() > 8 * 1024 * 1024 || legalBytes.size() + input.size() > 32 * 1024 * 1024 ||
            !input.open(QIODevice::ReadOnly))
            throw std::runtime_error("Cannot consolidate legal notices.");
        const QByteArray bytes = input.readAll();
        if (input.error() != QFile::NoError)
            throw std::runtime_error("Legal notice read failed.");
        const QByteArray hash = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
        if (recorded.contains(hash))
            continue;
        recorded.insert(hash);
        legalBytes += QByteArray("\n----- ") + QDir(root).relativeFilePath(source).toUtf8() +
                      QByteArray(" | SHA256 ") + hash + QByteArray(" -----\n") + bytes + QByteArray("\n");
    }
    if (!legalBytes.isEmpty())
    {
        ordinary(notices);
        QDir().mkpath(QFileInfo(notices).dir().absolutePath());
        QSaveFile output(notices);
        if (!output.open(QIODevice::WriteOnly) || output.write(legalBytes) != legalBytes.size() ||
            !output.commit() ||
            digest(notices) != QCryptographicHash::hash(legalBytes, QCryptographicHash::Sha256))
            throw std::runtime_error("Legal notice consolidation failed; originals were not removed.");
    }
    for (auto &row : rows)
    {
        const QString icon = DriverPackSoftware::iconPath(root, row);
        if (icon.startsWith(root + QLatin1Char('/')) &&
            (icon.contains(QStringLiteral("/bin/")) || icon.contains(QStringLiteral("/catalog/"))))
        {
            const QString name =
                QString::fromLatin1(
                    QCryptographicHash::hash(icon.toUtf8(), QCryptographicHash::Sha256).toHex().left(16)) +
                QLatin1Char('-') + QFileInfo(icon).fileName();
            row.icon = QStringLiteral("programs/icons/") + name;
            const QString target = QDir(root).filePath(row.icon);
            preserve(icon, target);
        }
    }
    const QString programs = QDir(root).filePath(QStringLiteral("programs"));
    QDir().mkpath(programs);
    const QString legacySource = QDir(root).filePath(QStringLiteral("bin/programs"));
    if (QFileInfo(legacySource).exists())
    {
        const QString legacyTarget = QDir(programs).filePath(QStringLiteral("Legacy"));
        if (QFileInfo(legacyTarget).exists() || !QDir().rename(legacySource, legacyTarget))
            throw std::runtime_error(
                "Cannot preserve the original installer bundle without overwriting an existing folder.");
    }
    auto categories = rows;
    QFile embedded(QStringLiteral(":/driverpack/software-base.json"));
    if (embedded.open(QIODevice::ReadOnly))
        categories += DriverPackSoftware::parseJsonCatalog(embedded.readAll());
    auto categoryFor = [&](const QString &name)
    {
        QString normal = name.toLower();
        normal.remove(QRegularExpression(QStringLiteral("_light(?=\\.exe$)")));
        for (const auto &row : categories)
        {
            const QString candidate =
                (row.fileName.isEmpty() ? QUrl(row.url).fileName() : row.fileName).toLower();
            if (normal == candidate)
                return DriverPackSoftware::categoryFolder(row.category);
        }
        if (normal.startsWith(QStringLiteral("avast")) || normal.startsWith(QStringLiteral("360ts")))
            return QStringLiteral("Security");
        if (normal.startsWith(QStringLiteral("7-zip")))
            return QStringLiteral("Tools");
        if (normal.startsWith(QStringLiteral("flashplayer")))
            return QStringLiteral("Media");
        return QStringLiteral("Other");
    };
    // Process ordinary folders first, then retained legacy bundle copies.
    QStringList sources = files(programs);
    sources += files(QDir(root).filePath(QStringLiteral("bin/programs")));
    std::stable_sort(sources.begin(), sources.end(),
                     [](const QString &a, const QString &b)
                     {
                         const bool al = a.contains(QStringLiteral("/Legacy/")) ||
                                         a.contains(QStringLiteral("/bin/programs/"));
                         const bool bl = b.contains(QStringLiteral("/Legacy/")) ||
                                         b.contains(QStringLiteral("/bin/programs/"));
                         return al < bl;
                     });
    QStringList duplicates;
    for (const QString &source : sources)
    {
        const QFileInfo file(source);
        if (file.suffix().compare(QStringLiteral("exe"), Qt::CaseInsensitive) != 0 ||
            DriverPackSoftware::promotionalPackage(file.fileName()))
            continue;
        const QString category = categoryFor(file.fileName());
        const bool legacy =
            source.contains(QStringLiteral("/Legacy/")) || source.contains(QStringLiteral("/bin/programs/"));
        if (legacy && category == QStringLiteral("Other"))
        {
            if (source.contains(QStringLiteral("/bin/programs/")))
            {
                const QString relative =
                    QDir(QDir(root).filePath(QStringLiteral("bin/programs"))).relativeFilePath(source);
                moveFile(source, QDir(programs).filePath(QStringLiteral("Legacy/") + relative));
            }
            continue;
        }
        QString target = QDir(programs).filePath(category + QLatin1Char('/') + file.fileName());
        if (QFileInfo(target).absoluteFilePath() == file.absoluteFilePath())
            continue;
        if (QFileInfo(target).exists())
        {
            if (QFileInfo(target).size() == file.size() && digest(source) == digest(target))
            {
                duplicates << source;
                continue;
            }
            if (!legacy)
                throw std::runtime_error(
                    "Two different installers have the same destination. Neither was overwritten.");
            bool identical = false;
            for (const auto &other :
                 QDir(QFileInfo(target).dir())
                     .entryInfoList(QStringList() << QStringLiteral("*.exe"), QDir::Files))
                if (other.size() == file.size() && digest(other.absoluteFilePath()) == digest(source))
                {
                    identical = true;
                    break;
                }
            if (identical)
            {
                duplicates << source;
                continue;
            }
            target = QDir(programs).filePath(
                category + QLatin1Char('/') + file.completeBaseName() + QLatin1Char('-') +
                QString::fromLatin1(digest(source).toHex().left(10)) + QStringLiteral(".exe"));
            if (QFileInfo(target).exists() && digest(target) == digest(source))
            {
                duplicates << source;
                continue;
            }
        }
        moveFile(source, target);
        const QString companion = QFileInfo(source).dir().filePath(QStringLiteral("PotPlayerMini.ini"));
        if (file.fileName().compare(QStringLiteral("PotPlayer.exe"), Qt::CaseInsensitive) == 0 &&
            QFileInfo(companion).exists())
            moveFile(companion, QFileInfo(target).dir().filePath(QStringLiteral("PotPlayerMini.ini")));
    }
    DriverPackSoftware::writeCatalog(root, rows);
    for (int i = 0; i < rows.size(); ++i)
        if (!available[i].isEmpty())
        {
            const QString path = DriverPackSoftware::localProgram(root, rows[i], true);
            if (path.isEmpty() || digest(path) != available[i])
                throw std::runtime_error("Installer verification failed; legacy deletion was not started.");
        }
    QStringList unwanted;
    for (const QString &name : removals(root))
        unwanted << QDir(root).filePath(name);
    for (const QString &duplicate : duplicates)
        if (QFileInfo(duplicate).exists() && !unwanted.contains(duplicate))
            unwanted << duplicate;
    if (recyclable(root))
        recycle(root, unwanted);
    else
        for (const QString &path : unwanted)
            erase(path);
    emptyFolders(root, root);
}
} // namespace LibraryMaintenance
