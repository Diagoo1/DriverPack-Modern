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
// Application color: one color or a blend of two, as #RRGGBB. Empty strings mean the original palette.
QColor defaultAccent(bool second);
QJsonObject fromAccent(const QColor &start,const QColor &end);
void setAccent(const QString &start,const QString &end);
QString accentStart();
QString accentEnd();
// Colors come from a chosen accent or an imported theme instead of the original palette.
bool customColors();
// The color that replaces one of the names saved up to version 0.23.
QStringList namedAccent(const QString &name);
// The five colours of pages and device types, the same in light and dark. Every tile has an ink
// that stays readable on it; the user may change the tiles, and the inks follow.
enum Tile { Green, Purple, Pink, Yellow, Blue, Tiles };
QColor defaultTile(int kind);
QColor tile(int kind);
QColor inkFor(const QColor &fill);
// The ink of a colour that is a tile now, or an invalid colour for every other one.
QColor tileInk(const QColor &fill);
// One #RRGGBB for each tile; an empty text keeps the original.
void setTiles(const QStringList &colors);
double contrastOf(const QColor &a,const QColor &b);
// Moves a teal or blue interface colour to the chosen accent and keeps its luminance, so text
// contrast stays the same. Neutral colours and colours already moved are returned unchanged.
QColor tint(const QColor &color);
// A colour between two others; 0 keeps the first one.
QColor mix(const QColor &from,const QColor &to,qreal amount);
QString tinted(const QString &styleSheet);
}
#endif
