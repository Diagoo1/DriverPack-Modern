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
    // The modern look: every colour gives pages, a frame and a bright button that can be read.
    Theme::setModern(true);int unreadable=0;
    for(int hue=-12;hue<360;hue+=12)for(int saturation=20;saturation<=100;saturation+=40)for(int light=15;light<=90;light+=25){
        Theme::setAccent(hue<0?QString():QColor::fromHsl(hue,saturation*255/100,light*255/100).name(),QString());
        for(const char *ground:{"background","surface","elevated"})
            if(Theme::contrastOf(Theme::color("text"),Theme::color(ground))<7 || Theme::contrastOf(Theme::color("muted"),Theme::color(ground))<4.5 || Theme::contrastOf(Theme::color("link"),Theme::color(ground))<4.5)++unreadable;
        if(Theme::contrastOf(Theme::frameInk(false),Theme::color("heroStart"))<4.5 || Theme::contrastOf(Theme::frameInk(false),Theme::color("heroEnd"))<4.5 || Theme::contrastOf(Theme::glowInk(),Theme::glow())<6.5)++unreadable;
    }
    check(!unreadable,"the modern look stays readable in every colour");
    Theme::setAccent(QStringLiteral("#8B5CF6"),QString());const QColor page=Theme::color("background");
    check(page.hslHue()>230 && page.hslHue()<290 && Theme::tint(page)==page && Theme::color("background",true)==QColor("#202020"),"the modern pages follow the colour and dark stays neutral");
    Theme::setModern(false);check(Theme::color("background")==QColor("#F3F3F3"),"light stays neutral with a chosen colour");
    Theme::setAccent(QString(),QString());
    std::printf("%d theme checks passed, %d failed, %d colours tried.\n",checks-failures,failures,tried);
    return failures?1:0;
}
