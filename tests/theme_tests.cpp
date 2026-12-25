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
    const QString framed=QStringLiteral("a{color:#00aaa9;border:1px solid #d8ac4f;} b{border:1px solid rgba(1,2,3,90);border-radius:9px;}"),clear=Theme::tinted(framed);
    check(!clear.contains(QStringLiteral("solid #")) && !clear.contains(QStringLiteral("solid rgba")) && clear.count(QStringLiteral("border:1px solid transparent"))==2 && clear.contains(QStringLiteral("border-radius:9px")) && Theme::tinted(clear)==clear,"no style sheet draws an outline");
    const QString sheet=QStringLiteral("a{color:#00aaa9;background:rgba(0,181,166,27);selection-color:#ffffff;}");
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
            for(int dark=0;dark<2;++dark)if(Theme::contrastOf(Theme::color("text",dark),Theme::color(ground,dark))<7 || Theme::contrastOf(Theme::color("muted",dark),Theme::color(ground,dark))<4.5 || Theme::contrastOf(Theme::color("link",dark),Theme::color(ground,dark))<4.5)++unreadable;
        if(Theme::contrastOf(Theme::frameInk(false),Theme::color("heroStart"))<4.5 || Theme::contrastOf(Theme::frameInk(false),Theme::color("heroEnd"))<4.5 || Theme::contrastOf(Theme::glowInk(),Theme::glow())<6.5)++unreadable;
    }
    check(!unreadable,"the modern look stays readable in every colour");
    Theme::setAccent(QStringLiteral("#8B5CF6"),QString());const QColor page=Theme::color("background");
    check(page.hslHue()>230 && page.hslHue()<290 && Theme::tint(page)==page && Theme::color("background",true).lightness()<60 && Theme::color("background",true).hslHue()>230,"the modern pages follow the colour, light and dark");
    Theme::setModern(false);check(Theme::color("background")==QColor("#F0F2F4") && Theme::color("background",true)==QColor("#202020"),"light and dark stay neutral with a chosen colour");
    // The main buttons can be read in every look and every colour.
    int dim=0;
    for(int look=0;look<4;++look){Theme::setModern(look>1);const bool dark=look%2;
        for(int hue=-12;hue<360;hue+=12)for(int light=15;light<=90;light+=25){
            Theme::setAccent(hue<0?QString():QColor::fromHsl(hue,200,light*255/100).name(),hue<0?QString():QColor::fromHsl((hue+60)%360,200,light*255/100).name());
            for(int second=0;second<2;++second)if(Theme::contrastOf(Theme::fillInk(dark),Theme::fill(second,dark))<(hue<0 && !(dark && look<2)?3.4:4.4)){if(!dim++)std::printf("look %d hue %d light %d end %d: %.2f\n",look,hue,light,second,Theme::contrastOf(Theme::fillInk(dark),Theme::fill(second,dark)));}
        }}
    check(!dim,"the main buttons stay readable in every look");
    // The head of a group stands apart from the page and from its own rows, and its words can be read.
    int faint=0;
    for(int look=0;look<4;++look){Theme::setModern(look>1);const bool dark=look%2;
        for(int hue=-12;hue<360;hue+=12)for(int light=15;light<=90;light+=25){
            Theme::setAccent(hue<0?QString():QColor::fromHsl(hue,200,light*255/100).name(),QString());
            const QColor head=Theme::groupHead(dark);const double page=Theme::contrastOf(head,Theme::color("background",dark)),rows=Theme::contrastOf(head,Theme::color("surface",dark)),words=Theme::contrastOf(Theme::color("muted",dark),head);
            if(hue<0)std::printf("look %d head %s page %.2f rows %.2f words %.2f\n",look,qPrintable(head.name()),page,rows,words);
            if(page<1.1 || rows<1.18 || words<4.0){if(!faint++)std::printf("head: look %d hue %d light %d %s: page %.2f rows %.2f words %.2f\n",look,hue,light,qPrintable(head.name()),page,rows,words);}
        }}
    std::printf("%d faint heads\n",faint);check(!faint,"the head of a group can be seen and read in every look");Theme::setModern(false);
    Theme::setAccent(Theme::calmAccent(false),Theme::calmAccent(true));check(Theme::customColors() && Theme::contrastOf(Theme::frameColor(true),Theme::color("background",true))>1.12 && Theme::contrastOf(Theme::frameColor(false),Theme::color("background"))>1.1,"the frame stands apart from the page in light and dark");
    Theme::setAccent(QString(),QString());
    std::printf("%d theme checks passed, %d failed, %d colours tried.\n",checks-failures,failures,tried);
    return failures?1:0;
}
