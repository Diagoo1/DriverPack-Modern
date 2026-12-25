#include "theme.h"
#include <QFile>
#include <QSaveFile>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QtMath>
#include <QHash>
#include <QSet>
#include <cmath>
#include <stdexcept>

namespace Theme {
static QJsonObject active;static QColor activeAccent;static QString accentFirst,accentSecond;
static bool modernLook=false;static QJsonObject modernShades[2];
// Colours already moved, and the ones that must not be moved again.
static QHash<QRgb,QRgb> moved;static QSet<QRgb> results;
static void fail(const char *message){throw std::runtime_error(message);}
QJsonObject defaultDocument(){
    static const QByteArray json=R"JSON({"schema":1,"id":"classic-teal","name":"Classic Teal","author":"Tarek Sadek","light":{"background":"#F0F2F4","surface":"#FFFFFF","elevated":"#EDF0F3","text":"#1B1B1B","muted":"#5A5D61","border":"#E3E7EB","scrollbar":"#B5BAC0","link":"#00736B"},"dark":{"background":"#202020","surface":"#2B2B2B","elevated":"#363636","text":"#F5F5F5","muted":"#B4B4B4","border":"#3B3B3B","scrollbar":"#6A6A6A","link":"#73DED2"},"colors":{"accent":"#00857D","accentHover":"#006A64","accentSoft":"#BDF7EF","headerStart":"#075078","headerMiddle":"#075266","headerEnd":"#08605B","sidebarStart":"#064E7B","sidebarMiddle":"#064B74","sidebarEnd":"#063F68","heroStart":"#084E76","heroMiddle":"#076477","heroEnd":"#087E74"}})JSON";
    return QJsonDocument::fromJson(json).object();
}
QJsonObject document(){return active.isEmpty()?defaultDocument():active;}
static double luminance(const QColor &c){auto linear=[](double n){n/=255.;return n<=.04045?n/12.92:qPow((n+.055)/1.055,2.4);};return .2126*linear(c.red())+.7152*linear(c.green())+.0722*linear(c.blue());}
static double contrast(const QColor &a,const QColor &b){const double x=luminance(a),y=luminance(b);return (qMax(x,y)+.05)/(qMin(x,y)+.05);}
void validate(const QJsonObject &pack){
    if(pack.value(QStringLiteral("schema")).toInt()!=1)fail("Unsupported theme schema.");
    static const QRegularExpression id(QStringLiteral("^[a-z0-9][a-z0-9-]{0,47}$")),hex(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    if(!id.match(pack.value(QStringLiteral("id")).toString()).hasMatch())fail("Use a short lowercase theme ID.");
    for(const char *key:{"name","author"}){const QString value=pack.value(QLatin1String(key)).toString();if(value.isEmpty() || value.size()>80 || value.contains(QLatin1Char('<')) || value.contains(QLatin1Char('>')) || value.contains(QLatin1Char('\n')))fail("Invalid theme name or author.");}
    const QJsonObject defaults=defaultDocument();
    for(const char *group:{"light","dark","colors"}){
        const QJsonObject values=pack.value(QLatin1String(group)).toObject(),required=defaults.value(QLatin1String(group)).toObject();
        if(values.size()!=required.size())fail("Theme palette keys do not match the documented schema.");
        for(auto it=required.constBegin();it!=required.constEnd();++it)if(!hex.match(values.value(it.key()).toString()).hasMatch())fail("Theme colors must be opaque #RRGGBB values.");
        if(QLatin1String(group)!=QLatin1String("colors")){
            const QColor text(values.value(QStringLiteral("text")).toString()),muted(values.value(QStringLiteral("muted")).toString()),link(values.value(QStringLiteral("link")).toString());
            for(const char *surface:{"background","surface","elevated"}){const QColor background(values.value(QLatin1String(surface)).toString());if(contrast(text,background)<4.5 || contrast(muted,background)<3 || contrast(link,background)<4.5)fail("Theme text contrast is too low.");}
        }
    }
    const QJsonObject colors=pack.value(QStringLiteral("colors")).toObject();
    for(const char *role:{"accent","accentHover","headerStart","headerMiddle","headerEnd","heroStart","heroMiddle","heroEnd"})if(contrast(Qt::white,QColor(colors.value(QLatin1String(role)).toString()))<4.5)fail("Theme header or button contrast is too low.");
}
QJsonObject readPack(const QString &path){QFile file(path);if(!file.open(QIODevice::ReadOnly) || file.size()>65536)fail("Cannot read this bounded theme file.");QJsonParseError error;const QJsonDocument data=QJsonDocument::fromJson(file.readAll(),&error);if(error.error!=QJsonParseError::NoError || !data.isObject())fail("Invalid theme JSON.");validate(data.object());return data.object();}
static QColor hsl(qreal h,qreal s,qreal l){return QColor(QColor::fromHslF(qBound(0.,h,.999),qBound(0.,s,1.),qBound(0.,l,1.)).name());}
// The same hue, darker or lighter until it can be read against the other color.
static QColor readable(QColor c,const QColor &against,qreal wanted,bool darker){for(int i=0;i<100 && contrast(c,against)<wanted;++i)c=hsl(qMax(0.,c.hslHueF()),c.hslSaturationF(),c.lightnessF()+(darker?-.01:.01));return c;}
QColor defaultAccent(bool second){return second?QColor("#0E9A8C"):QColor("#1277B0");}
QJsonObject fromAccent(const QColor &start,const QColor &end){
    QJsonObject pack=defaultDocument();const QColor last=end.isValid()?end:start;
    pack.insert(QStringLiteral("id"),QStringLiteral("color-")+start.name().mid(1)+(end.isValid()?QStringLiteral("-")+end.name().mid(1):QString()));
    pack.insert(QStringLiteral("name"),start.name().toUpper()+(end.isValid()?QStringLiteral(" / ")+end.name().toUpper():QString()));
    const qreal hue=qMax(0.,start.hslHueF());
    // Light and dark stay neutral; only links and marks take the colour.
    for(const char *group:{"light","dark"}){
        const bool dark=QLatin1String(group)==QLatin1String("dark");QJsonObject palette=pack.value(QLatin1String(group)).toObject();
        const QColor ground(palette.value(QStringLiteral("elevated")).toString()),page(palette.value(QStringLiteral("background")).toString());
        QColor link=readable(start,ground,4.7,!dark);link=readable(link,page,4.7,!dark);palette.insert(QStringLiteral("link"),link.name().toUpper());
        pack.insert(QLatin1String(group),palette);
    }
    QJsonObject colors;const auto put=[&colors](const char *role,const QColor &c){colors.insert(QLatin1String(role),c.name().toUpper());};
    const auto deep=[](const QColor &c,qreal wanted){return readable(hsl(qMax(0.,c.hslHueF()),qMin(c.hslSaturationF(),.6),qMin(c.lightnessF(),.42)),Qt::white,wanted,true);};
    const auto mid=[](const QColor &a,const QColor &b){return QColor((a.red()+b.red())/2,(a.green()+b.green())/2,(a.blue()+b.blue())/2);};
    const QColor accent=readable(hsl(hue,qMin(start.hslSaturationF(),.76),start.lightnessF()),Qt::white,4.6,true);put("accent",accent);put("accentHover",readable(accent,Qt::white,6.2,true));put("accentSoft",hsl(hue,qMin(1.,start.hslSaturationF()),.86));
    const QColor headA=deep(start,8.4),headB=deep(last,7.4);put("headerStart",headA);put("headerMiddle",deep(mid(headA,headB),7.6));put("headerEnd",headB);
    put("sidebarStart",headA);put("sidebarMiddle",deep(headA,9));put("sidebarEnd",deep(headA,10.5));
    const QColor heroA=deep(start,8),heroB=deep(last,5.2);put("heroStart",heroA);put("heroMiddle",deep(mid(heroA,heroB),6));put("heroEnd",heroB);
    pack.insert(QStringLiteral("colors"),colors);validate(pack);return pack;
}
void setDocument(const QJsonObject &pack){
    if(!pack.isEmpty())validate(pack);
    active=pack;activeAccent=QColor();accentFirst.clear();accentSecond.clear();modernShades[0]=modernShades[1]=QJsonObject();moved.clear();results.clear();
    const QJsonObject colors=document().value(QStringLiteral("colors")).toObject();
    if(colors==defaultDocument().value(QStringLiteral("colors")).toObject())return;
    activeAccent=QColor(colors.value(QStringLiteral("accent")).toString());
    for(const char *group:{"light","dark","colors"})for(const QJsonValue &value:pack.value(QLatin1String(group)).toObject())results.insert(QColor(value.toString()).rgb());
}
QString accentStart(){return accentFirst;}
QString accentEnd(){return accentSecond;}
bool customColors(){return !active.isEmpty();}
void setAccent(const QString &start,const QString &end){
    const QColor first(start),second(end);
    if(!first.isValid()){setDocument(QJsonObject());return;}
    setDocument(fromAccent(first,second));accentFirst=first.name().toUpper();accentSecond=second.isValid()?second.name().toUpper():QString();modernShades[0]=modernShades[1]=QJsonObject();
}
double contrastOf(const QColor &a,const QColor &b){return contrast(a,b);}
void setModern(bool on){modernLook=on;}
bool modern(){return modernLook;}
// The palettes of the modern look: calm shades of the application colour.
static QJsonObject modernPalette(bool dark){
    QJsonObject &shades=modernShades[dark];
    if(!shades.isEmpty())return shades;
    static const char *const night[][2]={{"background","#101E27"},{"surface","#182A35"},{"elevated","#223845"},{"text","#EDF6F9"},{"muted","#A8BFCA"},{"border","#28414F"},{"scrollbar","#4A6878"},{"link","#6FE0D3"}};
    static const char *const day[][2]={{"background","#EAF3F6"},{"surface","#FFFFFF"},{"elevated","#DFECF1"},{"text","#12303F"},{"muted","#48606F"},{"border","#D3E2E8"},{"scrollbar","#A6C1CC"},{"link","#006E67"}};
    if(!active.isEmpty() && accentFirst.isEmpty())return shades=active.value(dark?QStringLiteral("dark"):QStringLiteral("light")).toObject();
    const QColor start(accentFirst);
    for(const auto &pair:dark?night:day){
        QColor c=QColor(QLatin1String(pair[1]));
        if(start.isValid())c=hsl(qMax(0.,start.hslHueF()),c.hslSaturationF()*qMin(1.,start.hslSaturationF()/.6)*.9,c.lightnessF());
        shades.insert(QLatin1String(pair[0]),c.name().toUpper());
    }
    if(start.isValid()){
        const QColor ground(shades.value(QStringLiteral("elevated")).toString());
        const auto put=[&](const char *role,const QColor &c,qreal wanted){shades.insert(QLatin1String(role),readable(c,ground,wanted,!dark).name().toUpper());};
        put("text",QColor(shades.value(QStringLiteral("text")).toString()),9);
        put("muted",QColor(shades.value(QStringLiteral("muted")).toString()),4.6);
        put("link",start,4.7);
        for(const QJsonValue &value:shades)results.insert(QColor(value.toString()).rgb());
    }
    return shades;
}
QColor frameInk(bool dark){return modernLook?QColor(Qt::white):color("text",dark);}
// In light the frame has the cool tone of the Windows 11 title bar; the page beside it is nearly white.
QColor frameColor(bool dark){return dark?mix(color("background",true),Qt::black,.36):mix(color("background"),QColor("#5B7FA8"),.11);}
QString calmAccent(bool second){return second?QStringLiteral("#3B9EE5"):QStringLiteral("#5CCBEA");}
QColor fill(bool second,bool dark){
    if(modernLook || !dark){
        if(!customColors())return QColor(second?"#009A8C":"#00809A");
        return color(second && !accentSecond.isEmpty()?"heroEnd":"accent");
    }
    // On the neutral dark pages the chosen colours keep their full light; the words on them are dark.
    const QColor chosen=accentFirst.isEmpty()?color("link",true):QColor(second && !accentSecond.isEmpty()?accentSecond:accentFirst);
    return readable(chosen,color("elevated",true),4.6,false);
}
QColor flat(bool dark){return modernLook?color("accent"):fill(false,dark);}
static QColor deep(qreal saturation,qreal light){
    const QColor c=flat(true);
    return hsl(qMax(0.,c.hslHueF()),saturation*qMin(1.,c.hslSaturationF()/.5),light);
}
QColor band(bool dark){return dark?deep(modernLook?.46:.38,.155):mix(color("surface"),flat(false),.17);}
QColor onBand(bool dark,qreal strength,qreal lift){
    return dark?deep((modernLook?.40:.33),.225+.05*strength+.045*lift):mix(band(false),color("surface"),qMin(1.,.2+.8*strength+.25*lift));
}
QColor groupHead(bool dark){
    // The same step away from the rows for a pale and for a deep colour, so the words stay readable.
    const QColor rows=color("surface",dark),tone=dark?color("link",true):flat(false);
    qreal part=dark?.15:.26;
    QColor head=mix(rows,tone,part);
    while(part>.04 && contrastOf(head,rows)>(dark?1.34:1.33))head=mix(rows,tone,part-=.01);
    return head;
}
QColor box(bool dark){return mix(color("surface",dark),color("link",dark),dark?.30:.24);}
QColor field(bool dark){return dark?color("elevated",true):mix(color("background"),color("link"),.10);}
QString frameless(QString sheet){
    static const QRegularExpression frame(QStringLiteral("border:\\s*1px\\s+solid\\s+(?!transparent)[^;}]+")),edge(QStringLiteral("border-color:[^;}]+"));
    return sheet.replace(frame,QStringLiteral("border:1px solid transparent")).replace(edge,QStringLiteral("border-color:transparent"));
}
QColor fillInk(bool dark){return modernLook || !dark?QColor(Qt::white):mix(fill(false,true),Qt::black,.86);}
QColor stageInk(bool dark){return modernLook?QColor(Qt::white):color("text",dark);}
QColor stageNote(bool dark){return modernLook?tint(QColor("#C4EBEC")):color("muted",dark);}
QString stageSheet(bool dark){return QStringLiteral("QLabel{color:%1;background:transparent;} QLabel#caption{color:%2;}").arg(stageInk(dark).name(),stageNote(dark).name());}
QColor glow(){const QColor c=color("accent");return readable(hsl(qMax(0.,c.hslHueF()),qMin(.78,c.hslSaturationF()),.72),Qt::black,9,false);}
QColor glowInk(){const QColor c=color("accent");return readable(hsl(qMax(0.,c.hslHueF()),qMin(.7,c.hslSaturationF()),.14),glow(),7,true);}
QStringList namedAccent(const QString &name){
    static const QHash<QString,QString> colors{{QStringLiteral("blue"),QStringLiteral("#3B82F6")},{QStringLiteral("violet"),QStringLiteral("#8B5CF6")},{QStringLiteral("rose"),QStringLiteral("#EC4899")},{QStringLiteral("green"),QStringLiteral("#22C55E")},{QStringLiteral("graphite"),QStringLiteral("#94A3B8")}};
    return QStringList()<<colors.value(name)<<QString();
}
void writePack(const QString &path,const QJsonObject &pack){validate(pack);QSaveFile file(path);const QByteArray data=QJsonDocument(pack).toJson();if(!file.open(QIODevice::WriteOnly) || file.write(data)!=data.size() || !file.commit())fail("Cannot save the theme pack.");}
QColor color(const char *role,bool dark){const QJsonObject pack=document();const QString key=QLatin1String(role);const QJsonObject palette=modernLook?modernPalette(dark):pack.value(dark?QStringLiteral("dark"):QStringLiteral("light")).toObject();const QString value=palette.contains(key)?palette.value(key).toString():pack.value(QStringLiteral("colors")).toObject().value(key).toString();return QColor(value);}
QColor tint(const QColor &color){
    if(!activeAccent.isValid() || !color.isValid())return color;
    const QRgb key=color.rgb();QColor result;
    if(results.contains(key))return color;
    if(moved.contains(key))result=QColor(moved.value(key));
    else{
        const int hue=color.hslHue();const qreal saturation=color.hslSaturationF();
        if(hue<150 || hue>215 || saturation<.12)return color;
        // Same brightness to the eye, not only the same number: blue and purple need more light than teal.
        const qreal target=qMax(0.,activeAccent.hslHueF()),wanted=luminance(color);
        qreal strength=qMin(.85,saturation*qMin(1.,activeAccent.hslSaturationF()/.6));
        if(wanted<.08 && (target<.2 || target>.8))strength*=.65; // dark warm surfaces stay calm, as in fromAccent
        qreal low=0,high=1;
        for(int i=0;i<14;++i){const qreal middle=(low+high)/2;(luminance(QColor::fromHslF(target,strength,middle))<wanted?low:high)=middle;}
        result=QColor::fromHslF(target,strength,(low+high)/2).toRgb();
        moved.insert(key,result.rgb());results.insert(result.rgb());
    }
    result.setAlpha(color.alpha());return result;
}
QColor mix(const QColor &from,const QColor &to,qreal amount){return QColor(qRound(from.red()+(to.red()-from.red())*amount),qRound(from.green()+(to.green()-from.green())*amount),qRound(from.blue()+(to.blue()-from.blue())*amount));}
QString tinted(const QString &given){
    const QString sheet=frameless(given);
    if(!activeAccent.isValid())return sheet;
    static const QRegularExpression colors(QStringLiteral("#[0-9a-fA-F]{6}\\b|rgba\\((\\d+), ?(\\d+), ?(\\d+)"));
    QString output;int position=0;auto match=colors.globalMatch(sheet);
    while(match.hasNext()){
        const auto found=match.next();output+=sheet.mid(position,found.capturedStart()-position);position=found.capturedEnd();
        if(found.captured(1).isEmpty())output+=tint(QColor(found.captured())).name();
        else{const QColor c=tint(QColor(found.captured(1).toInt(),found.captured(2).toInt(),found.captured(3).toInt()));output+=QStringLiteral("rgba(%1,%2,%3").arg(c.red()).arg(c.green()).arg(c.blue());}
    }
    return output+sheet.mid(position);
}
}
