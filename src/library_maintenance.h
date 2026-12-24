#pragma once
#include <QStringList>
namespace LibraryMaintenance
{
QStringList preview(const QString &library);
void clean(const QString &library);
// Stops before any change when the files to delete are not all in the reviewed list.
void clean(const QString &library, const QStringList &reviewed);
// True when deleted files of this library can go to the Recycle Bin.
bool recyclable(const QString &library);
int dialog(const QString &library);
} // namespace LibraryMaintenance
