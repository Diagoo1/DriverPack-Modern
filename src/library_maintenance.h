#pragma once
#include <QStringList>
namespace LibraryMaintenance
{
QStringList preview(const QString &library);
void clean(const QString &library);
// Stops before any change when the files to delete are not all in the reviewed list.
void clean(const QString &library, const QStringList &reviewed);
int dialog(const QString &library);
} // namespace LibraryMaintenance
