// SPDX-License-Identifier: GPL-3.0-or-later
#include "accent_picker.h"
#include "appearance.h"
#include "theme.h"
#include "ui_elements.h"
#include "ui_language.h"
#include "vector_icons.h"
#include <QApplication>
#include <QDesktopWidget>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QTimer>
#include <cmath>

namespace {
QString t(const char *english,const char *arabic){return UiLanguage::text(QString::fromUtf8(english),QString::fromUtf8(arabic));}
void fillBlend(QPainter *p,const QRectF &area,qreal radius,const QString &start,const QString &end){
    QLinearGradient blend(area.topLeft(),area.bottomRight());const QColor first=start.isEmpty()?Theme::defaultAccent(false):QColor(start);
    blend.setColorAt(0,first);blend.setColorAt(1,start.isEmpty()?Theme::defaultAccent(true):end.isEmpty()?first:QColor(end));
    p->setPen(Qt::NoPen);p->setBrush(blend);p->drawRoundedRect(area,radius,radius);
}
class ColorTile : public QAbstractButton {
public:
    ColorTile(const QString &start,const QString &end,bool circle,QWidget *parent):QAbstractButton(parent),first(start),second(end),m_circle(circle){
        setCheckable(true);setProperty("ownHover",true);setCursor(Qt::PointingHandCursor);setFixedSize(circle?QSize(40,40):QSize(66,40));setObjectName(QStringLiteral("colorTile"));}
    QString first,second;QColor original;
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);const qreal inset=(underMouse() || hasFocus()) && !isChecked()?2.5:4;const QRectF area=QRectF(rect()).adjusted(inset,inset,-inset,-inset);const qreal radius=m_circle?area.height()/2:9;
        fillBlend(&p,area,radius,first.isEmpty() && original.isValid()?original.name():first,second);
        if(isChecked()){p.setBrush(Qt::NoBrush);p.setPen(QPen(Theme::color("text",Theme::isDark(this)),2));p.drawRoundedRect(QRectF(rect()).adjusted(1,1,-1,-1),radius+3,radius+3);}
        if(isChecked())VectorIcons::paint(&p,QStringLiteral("check"),QRectF(area.center()-QPointF(8,8),QSizeF(16,16)),original.isValid()?Theme::inkFor(first.isEmpty()?original:QColor(first)):QColor(Qt::white));
    }
    void enterEvent(QEvent *e) Q_DECL_OVERRIDE{update();QAbstractButton::enterEvent(e);}
    void leaveEvent(QEvent *e) Q_DECL_OVERRIDE{update();QAbstractButton::leaveEvent(e);}
private:bool m_circle;
};
// Hue from side to side, light to dark from top to bottom.
class ColorField : public QWidget {
public:
    ColorField(QWidget *parent):QWidget(parent){setFixedHeight(116);setCursor(Qt::CrossCursor);setObjectName(QStringLiteral("colorField"));}
    std::function<void(const QColor&)> picked;
    void setColor(const QColor &c){m_color=c;update();}
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE{
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setPen(Qt::NoPen);
        QLinearGradient hue(0,0,width(),0);for(int i=0;i<=6;++i)hue.setColorAt(i/6.,QColor::fromHslF(qMin(i/6.,.999),.78,.5));
        p.setBrush(hue);p.drawRoundedRect(rect(),10,10);
        QLinearGradient shade(0,0,0,height());shade.setColorAt(0,QColor(255,255,255,150));shade.setColorAt(.5,QColor(128,128,128,0));shade.setColorAt(1,QColor(0,0,0,150));p.setBrush(shade);p.drawRoundedRect(rect(),10,10);
        const QPointF at(qMax(0.,m_color.hslHueF())*width(),qBound(0.,(.75-m_color.lightnessF())/.5,1.)*height());
        p.setBrush(m_color);p.setPen(QPen(Qt::white,2.5));p.drawEllipse(QPointF(qBound(9.,at.x(),width()-9.),qBound(9.,at.y(),height()-9.)),8,8);
    }
    void mousePressEvent(QMouseEvent *e) Q_DECL_OVERRIDE{take(e->pos());}
    void mouseMoveEvent(QMouseEvent *e) Q_DECL_OVERRIDE{if(e->buttons()&Qt::LeftButton)take(e->pos());}
private:
    void take(const QPoint &at){m_color=QColor::fromHslF(qBound(0.,at.x()/qreal(width()),.999),.72,.75-.5*qBound(0.,at.y()/qreal(height()),1.));update();if(picked)picked(m_color);}
    QColor m_color;
};
}
AccentPicker::AccentPicker(QWidget *parent):QAbstractButton(parent){
    setObjectName(QStringLiteral("accentPicker"));setCursor(Qt::PointingHandCursor);setAttribute(Qt::WA_Hover);setProperty("ownHover",true);setFixedSize(sizeHint());
    connect(this,&QAbstractButton::clicked,this,[this](){openPanel();});
}
QColor AccentPicker::first()const{return m_original.isValid()?m_original:Theme::defaultAccent(false);}
void AccentPicker::setChoice(const QString &start,const QString &end){m_start=start;m_end=end;update();}
void AccentPicker::choose(const QString &start,const QString &end){if(start==m_start && end==m_end)return;setChoice(start,end);emit chosen(start,end);}
void AccentPicker::paintEvent(QPaintEvent*){
    if(m_original.isValid()){
        QPainter p(this);p.setRenderHint(QPainter::Antialiasing);p.setPen(Qt::NoPen);const QColor fill=m_start.isEmpty()?m_original:QColor(m_start);
        const bool lit=underMouse() || (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange));p.setBrush(lit?Theme::mix(fill,Qt::white,.25):fill);p.drawRoundedRect(QRectF(rect()).adjusted(2,0,-2,0),12,12);
        VectorIcons::paint(&p,QStringLiteral("edit"),QRectF(width()/2.-8,height()/2.-8,16,16),Theme::inkFor(fill));return;
    }
    paintDropField(this,underMouse() || isDown());
    QPainter p(this);p.setRenderHint(QPainter::Antialiasing);
    fillBlend(&p,QRectF(layoutDirection()==Qt::RightToLeft?34:12,10,width()-46,20),6,m_start,m_end);
}
QWidget *AccentPicker::openPanel(){
    static const char *const colors[]={"#5CC8FF","#3B82F6","#6366F1","#8B5CF6","#D946EF","#EC4899","#F43F5E","#FB923C","#D4AF37","#22C55E","#14B8A6","#94A3B8"};
    static const char *const blends[][2]={{"",""},{"#5CCBEA","#3B9EE5"},{"#22D3EE","#4ADE80"},{"#5CC8FF","#8B5CF6"},{"#8B5CF6","#EC4899"},{"#F43F5E","#FB923C"},{"#3B82F6","#14B8A6"},{"#D4AF37","#EF4444"},{"#6366F1","#22D3EE"},{"#94A3B8","#475569"},{"#EC4899","#FBBF24"},{"#5EEAD4","#6366F1"}};
    static const char *const soft[]={"","#B9E6D3","#D3CFF6","#F7CFDD","#FBDC9F","#C3DEF6","#F6C9B8","#D9E8A8","#B5E3EA","#E9C8F0","#E0D7C8","#CFD6DE"};
    const bool single=m_original.isValid();const QColor original=first();
    RoundedPanel *panel=new RoundedPanel(window());connect(panel,&QObject::destroyed,this,&AccentPicker::panelClosed);panel->setAttribute(Qt::WA_DeleteOnClose);panel->setObjectName(QStringLiteral("accentPanel"));
    panel->setWindowFlags(Qt::Popup|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint);panel->setLayoutDirection(layoutDirection());
    const auto restyle=[panel,this](){panel->setProperty("darkMode",Theme::isDark(this));panel->setStyleSheet(Theme::styleSheet(Theme::isDark(this)));};restyle();
    QVBoxLayout *body=new QVBoxLayout(panel);body->setContentsMargins(18,14,18,16);body->setSpacing(10);
    const auto title=[&](const QString &text){QLabel *label=new QLabel(text,panel);label->setObjectName(QStringLiteral("settingTitle"));body->addWidget(label);};
    QGridLayout *plain=new QGridLayout,*mixed=new QGridLayout;plain->setHorizontalSpacing(12);plain->setVerticalSpacing(8);mixed->setHorizontalSpacing(8);mixed->setVerticalSpacing(8);
    if(!single){title(t("Blends","تدرّجات"));body->addLayout(mixed);}title(t("Suggested colors","ألوان مقترحة"));body->addLayout(plain);
    QList<ColorTile*> *tiles=new QList<ColorTile*>;connect(panel,&QObject::destroyed,[tiles](){delete tiles;});

    QWidget *own=new QWidget(panel);QVBoxLayout *ownBox=new QVBoxLayout(own);ownBox->setContentsMargins(0,0,0,0);ownBox->setSpacing(10);
    QHBoxLayout *line=new QHBoxLayout;QLabel *two=new QLabel(t("Two colors","لونان"),own);two->setObjectName(QStringLiteral("settingTitle"));ToggleSwitch *blend=new ToggleSwitch(own);blend->setObjectName(QStringLiteral("accentTwoColors"));blend->setDark(Theme::isDark(this));line->addWidget(two,1);line->addWidget(blend);ownBox->addLayout(line);
    QHBoxLayout *ends=new QHBoxLayout;ends->setSpacing(8);ActionButton *firstEnd=new ActionButton(t("First color","اللون الأول"),own),*secondEnd=new ActionButton(t("Second color","اللون الثاني"),own);ends->addWidget(firstEnd,1);ends->addWidget(secondEnd,1);ownBox->addLayout(ends);
    ColorField *field=new ColorField(own);ownBox->addWidget(field);
    QLineEdit *hex=new QLineEdit(own);hex->setObjectName(QStringLiteral("accentHex"));hex->setLayoutDirection(Qt::LeftToRight);hex->setAlignment(Qt::AlignLeft);hex->setMaxLength(7);hex->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("#?[0-9a-fA-F]{0,6}")),hex));ownBox->addWidget(hex);
    // The panel keeps its own draft while the pointer moves; the application follows at most every 120 ms.
    QTimer *later=new QTimer(panel);later->setSingleShot(true);later->setInterval(120);
    struct Draft{QString start,end;bool second;};Draft *draft=new Draft;draft->second=false;connect(panel,&QObject::destroyed,[draft](){delete draft;});
    const auto show=[=](){
        for(ColorTile *tile:*tiles)tile->setChecked(tile->first==draft->start && tile->second==draft->end);
        const bool two=!draft->end.isEmpty();if(!two)draft->second=false;
        {QSignalBlocker quiet(blend);blend->setMotionEnabled(false);blend->setChecked(two);blend->setPosition(two?1.0:0.0);}
        firstEnd->setVisible(two);secondEnd->setVisible(two);
        firstEnd->setObjectName(draft->second?QStringLiteral("outlineButton"):QStringLiteral("primaryButton"));secondEnd->setObjectName(draft->second?QStringLiteral("primaryButton"):QStringLiteral("outlineButton"));firstEnd->update();secondEnd->update();
        const QColor now=draft->start.isEmpty()?original:QColor(draft->second?draft->end:draft->start);field->setColor(now);if(!hex->hasFocus())hex->setText(now.name().toUpper());
    };
    const auto apply=[=](){choose(draft->start,draft->end);restyle();show();panel->update();};
    connect(later,&QTimer::timeout,panel,apply);
    const auto edit=[=](const QColor &c){if(draft->start.isEmpty()){draft->start=original.name().toUpper();}(draft->second?draft->end:draft->start)=c.name().toUpper();if(!hex->hasFocus())hex->setText(c.name().toUpper());if(!later->isActive())later->start();};
    const auto add=[&](QGridLayout *grid,int index,int columns,const QString &start,const QString &end,bool circle){ColorTile *tile=new ColorTile(start,end,circle,panel);if(single)tile->original=original;tile->setAccessibleName((circle?t("Color %1","لون %1"):t("Blend %1","تدرّج %1")).arg(index+1));if(start.isEmpty())tile->setToolTip(t("Original colors","الألوان الأصلية"));*tiles<<tile;grid->addWidget(tile,index/columns,index%columns,Qt::AlignCenter);connect(tile,&QAbstractButton::clicked,panel,[=](){draft->start=tile->first;draft->end=tile->second;hex->clearFocus();apply();});};
    if(single){two->hide();blend->hide();}else for(int i=0;i<12;++i)add(mixed,i,4,QLatin1String(blends[i][0]),QLatin1String(blends[i][1]),false);
    for(int i=0;i<12;++i){
        // The original is already the first choice; another soft colour takes its second place.
        const bool twice=single && i && QColor(QLatin1String(soft[i]))==original;
        add(plain,i,6,twice?QStringLiteral("#BFE0AE"):QString(QLatin1String((single?soft:colors)[i])),QString(),true);
    }
    ActionButton *open=new ActionButton(t("Choose your own color","اختر لونك بنفسك"),panel);open->setObjectName(QStringLiteral("accentOwn"));body->addWidget(open);body->addWidget(own);own->hide();
    const auto place=[=](){panel->adjustSize();const QRect screen=QApplication::desktop()->availableGeometry(this);const QSize size=panel->size();const QPoint corner=mapToGlobal(QPoint(0,0));const QMargins gutter=panel->contentsMargins();int x=layoutDirection()==Qt::RightToLeft?corner.x()-gutter.left():corner.x()+width()-size.width()+gutter.right();int y=corner.y()+height()+4-gutter.top();if(y+size.height()>screen.bottom())y=corner.y()-size.height()-4+gutter.bottom();panel->move(qBound(screen.left()+4,x,qMax(screen.left()+4,screen.right()-size.width()-4)),qBound(screen.top()+4,y,qMax(screen.top()+4,screen.bottom()-size.height()-4)));};
    connect(open,&QPushButton::clicked,panel,[=](){own->setVisible(!own->isVisible());place();});
    field->picked=edit;
    connect(hex,&QLineEdit::textEdited,panel,[=](const QString &typed){QString value=typed;if(!value.startsWith(QLatin1Char('#')))value.prepend(QLatin1Char('#'));if(value.size()==7 && QColor(value).isValid())edit(QColor(value));});
    connect(blend,&ToggleSwitch::toggled,panel,[=](bool two){if(draft->start.isEmpty())draft->start=Theme::defaultAccent(false).name().toUpper();if(two){QColor next=QColor(draft->start);draft->end=QColor::fromHslF(std::fmod(qMax(0.,next.hslHueF())+.14,1.),next.hslSaturationF(),next.lightnessF()).name().toUpper();}else draft->end.clear();draft->second=two;apply();place();});
    connect(firstEnd,&QPushButton::clicked,panel,[=](){draft->second=false;show();});connect(secondEnd,&QPushButton::clicked,panel,[=](){draft->second=true;show();});
    draft->start=m_start;draft->end=m_end;show();place();panel->show();panel->raise();return panel;
}
