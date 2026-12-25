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
// Light and dark are neutral, as everywhere in Windows. The modern look takes the application
// colour for the window frame and a share of it for the pages; it has a light and a dark form.
void setModern(bool on);
bool modern();
// Words and icons on the window frame, and the frame itself in the neutral looks.
QColor frameInk(bool dark);
QColor frameColor(bool dark);
// The blend of the main buttons and marks, and words on it.
QColor fill(bool second,bool dark);
// The one flat colour of chosen parts and main buttons.
QColor flat(bool dark);
// The soft colour behind the title of a page.
QColor band(bool dark);
// A button (strength 1) or a closed tab (0) on that band; lift runs from 0 to 1 under the pointer.
QColor onBand(bool dark,qreal strength,qreal lift);
// The head of a card with rows: it must be seen against the page and against the rows.
QColor groupHead(bool dark);
// An empty check box: a quiet fill instead of an outline.
QColor box(bool dark);
// A place to write in: it must be seen on a card and on the ground of a dialog.
QColor field(bool dark);
// Nothing in the program has an outline: every frame of a style sheet becomes clear and keeps its room.
QString frameless(QString sheet);
QColor fillInk(bool dark);
// Words on the large surface of the start page and of the page headers.
QColor stageInk(bool dark);
QColor stageNote(bool dark);
QString stageSheet(bool dark);
// The blend that light and dark start with; Modern Color starts with defaultAccent().
QString calmAccent(bool second);
// The bright form of the application colour for the deep surfaces, and words on it.
QColor glow();
QColor glowInk();
double contrastOf(const QColor &a,const QColor &b);
// Moves a teal or blue interface colour to the chosen accent and keeps its luminance, so text
// contrast stays the same. Neutral colours and colours already moved are returned unchanged.
QColor tint(const QColor &color);
// A colour between two others; 0 keeps the first one.
QColor mix(const QColor &from,const QColor &to,qreal amount);
QString tinted(const QString &styleSheet);
}
#endif
