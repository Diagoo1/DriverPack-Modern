#pragma once
#include <QStringList>
namespace LibraryMaintenance
{
// True for a library that still holds the interface of the original DriverPack.
bool isOriginal(const QString &library);
// The files of the old interface and its advertising. "others" gets what is not known and therefore stays.
QStringList preview(const QString &library, QStringList *others = 0);
void clean(const QString &library);
// Stops before any change when the files to delete are not all in the reviewed list.
void clean(const QString &library, const QStringList &reviewed);
// True when deleted files of this library can go to the Recycle Bin.
bool recyclable(const QString &library);
} // namespace LibraryMaintenance
