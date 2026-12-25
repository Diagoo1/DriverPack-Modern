// SPDX-License-Identifier: GPL-3.0-or-later
// Every colour the picker can produce must stay readable, and the original palette must not move.
#include "../src/theme.h"
#include <QCoreApplication>
#include <cstdio>
#include <stdexcept>
static int failures=0,checks=0;
static void check(bool value,const char *name){++checks;if(!value){++failures;std::printf("FAILED %s\n",name);}}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);
    const QString sheet=QStringLiteral("a{color:#00aaa9;background:rgba(0,181,166,27);border:1px solid #ffffff;}");
    const QJsonObject original=Theme::document();
    check(Theme::tinted(sheet)==sheet && Theme::tint(QColor("#00aaa9"))==QColor("#00aaa9") && !Theme::customColors(),"the original palette changes nothing");
    int tried=0,rejected=0;
    for(int hue=0;hue<360;hue+=12)for(int saturation=20;saturation<=100;saturation+=40)for(int light=15;light<=90;light+=15)for(int blend=0;blend<3;++blend){
        const QColor first=QColor::fromHsl(hue,saturation*255/100,light*255/100),second=blend==0?QColor():blend==1?QColor::fromHsl((hue+50)%360,saturation*255/100,light*255/100):QColor::fromHsl((hue+180)%360,255,(100-light)*255/100);
        ++tried;try{Theme::validate(Theme::fromAccent(first,second));}catch(const std::exception &e){if(!rejected++)std::printf("%s %s: %s\n",qPrintable(first.name()),qPrintable(second.name()),e.what());}
    }
    check(tried>=1600 && !rejected,"every colour and blend passes the contrast rules");
    for(const char *edge:{"#000000","#FFFFFF","#808080"})try{Theme::fromAccent(QColor(QLatin1String(edge)),QColor());++checks;}catch(const std::exception&){check(false,edge);}
    Theme::setAccent(QStringLiteral("#8B5CF6"),QString());
    const QColor moved=Theme::tint(QColor("#00aaa9"));
    check(moved.hslHue()>230 && moved.hslHue()<290 && Theme::tint(moved)==moved,"a chosen colour moves teal once");
    const QString violet=Theme::tinted(sheet);
    check(violet!=sheet && violet.contains(QStringLiteral("#ffffff")) && Theme::tinted(violet)==violet,"a style sheet is moved once and keeps white");
    check(Theme::customColors() && Theme::accentStart()==QStringLiteral("#8B5CF6") && Theme::accentEnd().isEmpty(),"the choice is reported");
    Theme::setAccent(QStringLiteral("#F43F5E"),QStringLiteral("#FB923C"));
    const QColor rose=Theme::tint(QColor("#00aaa9"));
    check(rose!=moved && (rose.hslHue()>320 || rose.hslHue()<20),"a second choice does not reuse the first one");
    Theme::setAccent(QString(),QString());
    check(Theme::document()==original && Theme::tinted(sheet)==sheet && Theme::accentStart().isEmpty(),"clearing the choice restores the original palette");
    for(const char *name:{"blue","violet","rose","green","graphite"})check(QColor(Theme::namedAccent(QLatin1String(name)).first()).isValid(),name);
    check(Theme::namedAccent(QStringLiteral("teal")).first().isEmpty(),"the old default stays the default");
    int unreadable=0;
    for(int hue=0;hue<360;hue+=10)for(int saturation=0;saturation<=100;saturation+=25)for(int light=0;light<=100;light+=5){
        const QColor fill=QColor(QColor::fromHsl(hue,saturation*255/100,light*255/100).name());if(Theme::contrastOf(Theme::inkFor(fill),fill)<4.5)++unreadable;}
    check(!unreadable,"text stays readable on a tile of any colour");
    for(int i=0;i<Theme::Tiles;++i)check(Theme::contrastOf(Theme::tileInk(Theme::tile(i)),Theme::tile(i))>=7,"the original tiles are easy to read");
    Theme::setTiles(QStringList()<<QStringLiteral("#123456"));
    check(Theme::tile(0)==QColor("#123456") && Theme::tile(1)==Theme::defaultTile(1) && !Theme::tileInk(Theme::defaultTile(0)).isValid(),"one tile changes alone");
    Theme::setTiles(QStringList());check(Theme::tile(0)==Theme::defaultTile(0),"clearing brings the original tiles back");
    std::printf("%d theme checks passed, %d failed, %d colours tried.\n",checks-failures,failures,tried);
    return failures?1:0;
}
