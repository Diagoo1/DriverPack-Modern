// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_EXTRACTED_FOLDERS_H
#define DRIVERPACK_EXTRACTED_FOLDERS_H
#include <QHash>
#include <QString>
#include <QStringList>
#include <memory>
namespace driverpack
{
// Devices that use the same driver folder share one extraction during a single operation.
// A folder is dropped after its last planned use, and only a few wait on disk at a time.
template <class Folder> class ExtractedFolders
{
  public:
    static QString key(const QString &archive, const QString &directory)
    {
        return archive.toLower() + QLatin1Char('|') + directory.toLower();
    }
    void expect(const QString &key) { ++m_uses[key]; }
    // Counts one use. Returns the folder of an earlier device, or an empty pointer.
    std::shared_ptr<Folder> take(const QString &key)
    {
        const int left = --m_uses[key];
        const std::shared_ptr<Folder> folder = m_folders.value(key);
        if (left <= 0)
            drop(key);
        return folder;
    }
    // Call only after the files were extracted and verified.
    void keep(const QString &key, const std::shared_ptr<Folder> &folder)
    {
        if (m_uses.value(key) <= 0 || m_folders.contains(key))
            return;
        while (m_order.size() >= Limit)
            drop(m_order.first());
        m_folders.insert(key, folder);
        m_order.append(key);
    }
    void clear()
    {
        m_folders.clear();
        m_order.clear();
    }
    int waiting() const { return m_folders.size(); }
    enum { Limit = 3 };

  private:
    void drop(const QString &key)
    {
        const QString name = key; // The argument may live in the list below.
        m_folders.remove(name);
        m_order.removeAll(name);
    }
    QHash<QString, int> m_uses;
    QHash<QString, std::shared_ptr<Folder>> m_folders;
    QStringList m_order;
};
}
#endif
