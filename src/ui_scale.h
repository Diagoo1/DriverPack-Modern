#ifndef SDIO_UI_SCALE_H
#define SDIO_UI_SCALE_H
#include <QSize>
#include <QString>
namespace UiScale {
int fitPercent(int requested,const QSize &availableAt100);
void prepareEnvironment();
int effectivePercent();
bool restartAfterParent(int argc,char **argv);
bool administrator();
// Returns 0 once the elevated copy has started, otherwise the Windows error code.
quint32 restartElevated(const QString &library=QString());
// The same restart without asking for more rights.
quint32 restart(const QString &library=QString());
}
#endif
