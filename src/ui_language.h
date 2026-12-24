#ifndef SDIO_UI_LANGUAGE_H
#define SDIO_UI_LANGUAGE_H
#include <QString>
#include <QList>
#include <QPair>
namespace UiLanguage {
void install();
void setLanguage(const QString &language);
QString language();
bool isRtl();
QString text(const QString &english,const QString &arabic=QString());
// An error or progress message made while working: every line and the detail inside it are translated when known.
QString message(const QString &english);
// Languages with a complete translation come first.
QList<QPair<QString,QString> > available();
// Native name, followed by the translated share when the language is incomplete.
QString label(const QString &language);
void refresh();
}
#endif
