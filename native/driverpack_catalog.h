// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_MODERN_CATALOG_H
#define DRIVERPACK_MODERN_CATALOG_H
#include <QString>
#include <QVector>
#include <QStringList>
#include <QElapsedTimer>
#include <memory>
#include <functional>
#include <exception>
struct sqlite3;
namespace driverpack
{
struct Match
{
    QString key, groupKey, hardwareId, manufacturer, name, version, date, pack, directory, inf, section, allow,
        disallow, hooks, dependencies, type, deviceClass;
    int build = 0, signature = 0;
    double rank = 0;
    bool fallback = false;
};
class Catalog
{
  public:
    explicit Catalog(const QString &file, const std::function<void()> &checkpoint = std::function<void()>(), quint64 operationBudget = 50000000);
    ~Catalog();
    QVector<Match> find(const QString &hardwareId, const QString &system, int build, int limit = 256,
                        bool fallback = false, bool includeLowRank = false);
    QString path() const { return m_path; }

  private:
    bool m_supportFallback = false;
    bool m_supportDeviceClass = false;
    sqlite3 *m_db;
    QString m_path;
    std::function<void()> m_checkpoint;
    std::exception_ptr m_checkpointError;
    quint64 m_operations = 0, m_operationBudget;
    bool m_budgetExceeded = false;
    static int interrupt(void *self);
    Catalog(const Catalog &) = delete;
    Catalog &operator=(const Catalog &) = delete;
};
QString normalizedDriverDate(const QString &date);
unsigned driverState(bool installed, const QString &currentVersion, const QString &currentDate,
                     const QString &availableVersion, const QString &availableDate,
                     bool bothFromMicrosoft = false);
// Windows 2000, XP and Server 2003 accept an unsigned driver after asking the user. Later versions
// refuse or restrict them, so they stay blocked there.
inline bool allowsUnsigned(int windowsMajor) { return windowsMajor == 5; }
QString mainHardwareId(const QString &id);
// The program a catalog row names instead of an INF installation. Only the plain form
// {"before":[],"after":[],"instead":["Name.exe /S"]} is accepted; anything else returns an empty name.
QString ownInstaller(const Match &row);
bool platformApplicable(const Match &match, const QStringList &markers);
// Catalog vendor names that this computer's manufacturer text satisfies.
QStringList vendorMarkers(const QString &manufacturer);
// Manufacturer from raw SMBIOS tables (mssmbios\Data\SMBiosData, 8-byte header included).
// Windows XP has no HARDWARE\DESCRIPTION\System\BIOS key. Empty when unreadable.
QString smbiosManufacturer(const QByteArray &data);
bool hasInstallerRules(const Match &match);
bool originalDriverClassVisible(const Match &match);
QString originalGroupKey(const QByteArray &deviceId, const QByteArray &sectionId);
QString normalizedHardwareId(const QString &id);
bool higherPriority(const Match &a, const Match &b);
bool safeRelative(const QString &path, bool archive = false);
bool hasPlatformRestrictions(const Match &match);
int compareVersions(const QString &a, const QString &b, bool *valid = 0);
} // namespace driverpack
#endif
