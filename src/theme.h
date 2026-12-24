#ifndef SDIOMODERN_THEME_H
#define SDIOMODERN_THEME_H
#include <QString>
#include <QStringList>
#include <QColor>
#include <QJsonObject>
class QWidget;
namespace Theme {
bool isDark(const QWidget *widget);
QString styleSheet(bool dark);
QJsonObject defaultDocument();
QJsonObject document();
QJsonObject readPack(const QString &path);
void validate(const QJsonObject &pack);
void setDocument(const QJsonObject &pack);
void writePack(const QString &path,const QJsonObject &pack);
QColor color(const char *role,bool dark=false);
// Accent of the built-in palette. The default "teal" leaves every colour untouched.
QStringList accents();
QString accent();
void setAccent(const QString &id);
// Moves a teal or blue interface colour to the chosen accent and keeps its luminance, so text
// contrast stays the same. Neutral colours and colours already moved are returned unchanged.
QColor tint(const QColor &color);
QString tinted(const QString &styleSheet);
QJsonObject tintedDocument();
}
#endif
