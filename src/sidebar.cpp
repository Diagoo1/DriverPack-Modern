#include "ui_font.h"
#include "ui_language.h"
#include "sidebar.h"
#include "appearance.h"
#include "motion.h"
#include "theme.h"
#include "vector_icons.h"
#include <QEasingCurve>
#include <QEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QVBoxLayout>

namespace {
enum { ItemHeight=46, IconSize=22, IconAt=17, FullItem=Sidebar::Wide-2*Sidebar::Inside, FooterHeight=26 };
// The words come in during the second half of the movement.
qreal wordsAt(qreal spread){return qBound(0.,(spread-.35)/.65,1.);}
}
SidebarItem::SidebarItem(const QString &symbol,QWidget *parent) : QAbstractButton(parent),m_iconName(symbol)
{
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
    setProperty("ownHover",true);
    setFixedHeight(ItemHeight);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
}
void SidebarItem::setCount(int count)
{
    if(count==m_count)return;
    m_count=count;
    setAccessibleName(count?text()+QLatin1Char(' ')+QString::number(count):text());
    update();
}
void SidebarItem::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing,true);
    const bool dark=Theme::isDark(this),rtl=layoutDirection()==Qt::RightToLeft;
    const QColor frame=Theme::frameInk(dark),ink=frame;
    VectorIcons::paint(&p,m_iconName,QRectF(rtl?width()-IconAt-IconSize:IconAt,(height()-IconSize)/2,IconSize,IconSize),isChecked() && !Theme::modern()?Theme::color("link",dark):ink);
    const qreal words=wordsAt(m_spread);
    if(m_count>0 && words<1){
        // Without words a point beside the icon says that something waits here.
        p.setOpacity(1-words);p.setPen(Qt::NoPen);p.setBrush(Theme::modern()?isChecked()?QColor(Qt::white):Theme::glow():Theme::color("link",dark));
        p.drawEllipse(QPointF(rtl?width()-IconAt-IconSize-2:IconAt+IconSize+2,13),3.5,3.5);
    }
    if(words<=0)return;
    p.setOpacity(words);
    QFont f=font();f.setFamily(UiFont::family());f.setPixelSize(14);
    f.setWeight(isChecked()?QFont::Bold:QFont::Normal);
    const int start=IconAt+IconSize+13;int end=14;
    const int side=Qt::AlignAbsolute|Qt::AlignVCenter;
    if(m_count>0){
        QFont small=f;small.setPixelSize(13);p.setFont(small);
        const QString number=QString::number(m_count);const int wide=p.fontMetrics().width(number)+2;
        QColor quiet=ink;quiet.setAlpha(isChecked()?255:185);p.setPen(quiet);
        p.drawText(QRect(rtl?end+1:width()-end-1-wide,0,wide,height()),side|Qt::AlignHCenter,number);
        end+=wide+8;
    }
    // Measured for the open menu, so the words stand still while its edge moves over them.
    const int room=FullItem-start-end;
    p.setFont(f);p.setPen(ink);
    p.drawText(QRect(rtl?width()-start-room:start,0,room,height()),side|(rtl?Qt::AlignRight:Qt::AlignLeft),p.fontMetrics().elidedText(text(),Qt::ElideRight,room));
}

DeviceCard::DeviceCard(QWidget *parent) : QAbstractButton(parent)
{
    setObjectName(QStringLiteral("deviceCard"));
    setProperty("ownHover",true);
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(68);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
}
void DeviceCard::setNote(const QString &note){m_note=note;setAccessibleName(text()+QLatin1Char(' ')+note);update();}
void DeviceCard::setSpread(qreal value){m_spread=value;setFixedHeight(ItemHeight+qRound(22*value));update();}
void DeviceCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool rtl=layoutDirection()==Qt::RightToLeft,dark=Theme::isDark(this),modern=Theme::modern();
    const bool lit=underMouse() || (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange));
    QColor fill=modern?QColor(255,255,255,30):Theme::color("surface",dark);
    if(lit)fill=modern?QColor(255,255,255,46):Theme::mix(fill,Theme::color("text",dark),.05);
    p.setPen(Qt::NoPen);p.setBrush(fill);p.drawRoundedRect(QRectF(rect()),14,14);
    const QColor ink=Theme::frameInk(dark);
    VectorIcons::paint(&p,QStringLiteral("laptop"),QRectF(rtl?width()-IconAt-IconSize:IconAt,(height()-IconSize)/2.,IconSize,IconSize),modern?Theme::glow():Theme::color("link",dark));
    const qreal words=wordsAt(m_spread);
    if(words<=0)return;
    p.setOpacity(words);
    const int start=IconAt+IconSize+13,room=FullItem-start-10,x=rtl?width()-start-room:start;
    const int side=Qt::AlignAbsolute|Qt::AlignVCenter|(rtl?Qt::AlignRight:Qt::AlignLeft);
    QFont f=font();f.setFamily(UiFont::family());f.setPixelSize(13);f.setWeight(QFont::Bold);
    p.setFont(f);p.setPen(ink);
    // A long name loses its last words first, usually the code of the maker.
    QString name=text();
    while(p.fontMetrics().width(name)>room && name.count(QLatin1Char(' '))>1)name=name.left(name.lastIndexOf(QLatin1Char(' ')));
    p.drawText(QRect(x,height()/2-21,room,21),side,p.fontMetrics().elidedText(name,Qt::ElideRight,room));
    f.setPixelSize(12);f.setWeight(QFont::Normal);p.setFont(f);
    QColor quiet=ink;quiet.setAlpha(190);p.setPen(quiet);
    p.drawText(QRect(x,height()/2+1,room,19),side,p.fontMetrics().elidedText(m_note,Qt::ElideRight,room));
}

Sidebar::Sidebar(QWidget *parent)
  : QWidget(parent),m_layout(new QVBoxLayout(this)),m_device(0),m_collapsed(false),m_arabicEnabled(false),m_current(0),
    m_activeY(-1),m_hoverY(-1),m_hoverOpacity(0),m_hoverButton(0),
    m_activeMove(new QPropertyAnimation(this,"activeY",this)),
    m_hoverMove(new QPropertyAnimation(this,"hoverY",this)),
    m_hoverFade(new QPropertyAnimation(this,"hoverOpacity",this))
{
    m_activeMove->setDuration(260);m_hoverMove->setDuration(170);m_hoverFade->setDuration(140);
    for(QPropertyAnimation *animation:{m_activeMove,m_hoverMove,m_hoverFade})animation->setEasingCurve(QEasingCurve::OutCubic);
    setObjectName(QStringLiteral("sidebar"));
    resize(Wide,400);
    m_layout->setContentsMargins(Inside,6,Inside,FooterHeight+4);
    m_layout->setSpacing(4);
    m_layout->setSizeConstraint(QLayout::SetNoConstraint);
    makeButton(0,QStringLiteral("Drivers"),QString::fromUtf8("التعريفات"),QStringLiteral("wrench"));
    makeButton(1,QStringLiteral("Software"),QString::fromUtf8("البرامج"),QStringLiteral("apps"));
    makeButton(2,QStringLiteral("Security"),QString::fromUtf8("الحماية"),QStringLiteral("shield"));
    makeButton(3,QStringLiteral("Diagnostics"),QString::fromUtf8("تشخيص الجهاز"),QStringLiteral("activity"));
    makeButton(4,QStringLiteral("DriverPack Offline"),QString::fromUtf8("درايفر باك أوفلاين"),QStringLiteral("layers"));
    m_layout->addStretch(1);
    m_device=new DeviceCard(this);m_device->hide();
    connect(m_device,&QAbstractButton::clicked,this,&Sidebar::startRequested);
    m_layout->addWidget(m_device);
    m_layout->addSpacing(4);
    makeButton(6,QStringLiteral("About"),QString::fromUtf8("حول البرنامج"),QStringLiteral("info"));
    makeButton(5,QStringLiteral("Settings"),QString::fromUtf8("الإعدادات"),QStringLiteral("settings"));
    setArabic(false);
    placeItems();
    updateActive();
}
SidebarItem *Sidebar::makeButton(int index,const QString &en,const QString &ar,const QString &symbol)
{
    SidebarItem *button=new SidebarItem(symbol,this);
    button->setProperty("pageIndex",index);
    button->installEventFilter(this);
    m_buttons.append(button);
    m_english.append(en);
    m_arabic.append(ar);
    connect(button,&SidebarItem::clicked,this,[this,index](){emit pageRequested(index);});
    m_layout->addWidget(button);
    return button;
}
void Sidebar::placeItems()
{
    // A low window keeps its room for the pages.
    const bool shown=!m_device->text().isEmpty() && height()>=510;
    if(m_device->isHidden()==shown)m_device->setVisible(shown);
    m_layout->activate();
    syncHighlights();
}
bool Sidebar::event(QEvent *event)
{
    const bool done=QWidget::event(event);
    // A page that appears or leaves the menu moves the ones below it, and the highlight with them.
    if(event->type()==QEvent::LayoutRequest){m_layout->activate();syncHighlights();}
    return done;
}
void Sidebar::setSpread(qreal value)
{
    m_spread=value;
    for(SidebarItem *button:m_buttons)button->setSpread(value);
    m_device->setSpread(value);
    m_layout->activate();
    syncHighlights();
    update();
}
void Sidebar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    paintFrame(&p,this);
    p.setPen(Qt::NoPen);
    const bool dark=Theme::isDark(this),modern=Theme::modern(),rtl=layoutDirection()==Qt::RightToLeft;
    const int wide=width()-2*Inside;
    QPainterPath active;
    if(m_activeY>=0){
        const QRectF face(Inside,m_activeY,wide,ItemHeight);
        active.addRoundedRect(face,12,12);
        if(modern)p.fillPath(active,QColor(255,255,255,48));
        else{
            p.fillPath(active,softBlend(face,rtl,dark));
            // The mark of the open page, as in the settings of Windows.
            p.setBrush(Theme::color("link",dark));p.drawRoundedRect(QRectF(rtl?face.right()-3:face.left(),face.center().y()-9,3,18),1.5,1.5);
        }
        for(SidebarItem *button:m_buttons)if(button->isChecked() && button->isDown())p.fillPath(active,QColor(0,0,0,22));
    }
    if(m_hoverY>=0 && m_hoverOpacity>.001){
        QPainterPath hover;hover.addRoundedRect(QRectF(Inside,m_hoverY,wide,ItemHeight),12,12);
        QColor light=Theme::frameInk(dark);light.setAlphaF((modern?.10:.06)*m_hoverOpacity);
        p.fillPath(hover.subtracted(active),light);
    }
    const qreal words=wordsAt(m_spread);
    if(words>0){
        p.setOpacity(words);
        QFont f=font();f.setFamily(UiFont::family());f.setPixelSize(11);p.setFont(f);
        QColor quiet=Theme::frameInk(dark);quiet.setAlpha(150);p.setPen(quiet);
        p.drawText(QRect(rtl?width()-Wide:0,height()-FooterHeight-2,Wide,FooterHeight-4),Qt::AlignCenter,m_arabicEnabled?QString::fromUtf8("واجهة طارق صادق © 2026"):QStringLiteral("UI © 2026 Tarek Sadek"));
    }
}
bool Sidebar::motionEnabled()const{return Motion::allowed() && isVisible();}
void Sidebar::animatePosition(QPropertyAnimation *animation,qreal from,qreal to){
    animation->stop();
    if(!motionEnabled() || from<0 || qAbs(from-to)<.1){animation->targetObject()->setProperty(animation->propertyName().constData(),to);return;}
    animation->setStartValue(from);animation->setEndValue(to);animation->start();
}
void Sidebar::moveHover(SidebarItem *button){
    m_hoverButton=button;m_hoverFade->stop();
    if(button){if(m_hoverOpacity<.01)setHoverY(button->y());animatePosition(m_hoverMove,m_hoverY,button->y());}
    else m_hoverMove->stop();
    if(!motionEnabled()){setHoverOpacity(button?1:0);return;}
    m_hoverFade->setStartValue(m_hoverOpacity);m_hoverFade->setEndValue(button?1.0:0.0);m_hoverFade->start();
}
bool Sidebar::eventFilter(QObject *watched,QEvent *event){
    SidebarItem *button=qobject_cast<SidebarItem*>(watched);
    if(button && button->isEnabled()){
        const bool keys=window()->testAttribute(Qt::WA_KeyboardFocusChange);
        if(event->type()==QEvent::Enter || (event->type()==QEvent::FocusIn && keys))moveHover(button);
        else if((event->type()==QEvent::Leave || event->type()==QEvent::FocusOut) && m_hoverButton==button)moveHover(0);
        else if(event->type()==QEvent::MouseButtonPress || event->type()==QEvent::MouseButtonRelease || event->type()==QEvent::KeyPress || event->type()==QEvent::KeyRelease)update();
    }
    return QWidget::eventFilter(watched,event);
}
// Follows the buttons after a layout. A highlight on its way to the same place is left alone.
void Sidebar::syncHighlights(){
    for(SidebarItem *button:m_buttons)if(button->property("pageIndex").toInt()==m_current){
        if(m_activeMove->state()==QAbstractAnimation::Running && qAbs(m_activeMove->endValue().toReal()-button->y())<.5)break;
        m_activeMove->stop();setActiveY(button->y());break;
    }
    if(m_hoverButton){m_hoverMove->stop();setHoverY(m_hoverButton->y());}
}
void Sidebar::resizeEvent(QResizeEvent *event){QWidget::resizeEvent(event);placeItems();}
void Sidebar::showEvent(QShowEvent *event){QWidget::showEvent(event);placeItems();}
void Sidebar::hideEvent(QHideEvent *event){m_activeMove->stop();m_hoverMove->stop();m_hoverFade->stop();m_hoverButton=0;setHoverOpacity(0);QWidget::hideEvent(event);}
void Sidebar::setCurrentPage(int page)
{m_current=page;updateActive();}
void Sidebar::setCount(int page,int count)
{for(SidebarItem *button:m_buttons)if(button->property("pageIndex").toInt()==page)button->setCount(count);}
void Sidebar::setDevice(const QString &name,const QString &note)
{
    m_device->setText(name);m_device->setNote(note);m_device->setToolTip(name);
    placeItems();
}
void Sidebar::setArabic(bool arabic)
{m_arabicEnabled=arabic;refreshLabels();update();}
void Sidebar::refreshLabels()
{
    for (int i=0;i<m_buttons.size();++i) {
        const QString label=m_arabicEnabled?m_arabic.at(i):UiLanguage::text(m_english.at(i),m_arabic.at(i));
        m_buttons.at(i)->setText(label);
        m_buttons.at(i)->setToolTip(label);
        m_buttons.at(i)->setAccessibleName(label);
    }
}
void Sidebar::updateActive()
{
    SidebarItem *active=0;
    for (SidebarItem *button:m_buttons) {
        button->setChecked(button->property("pageIndex").toInt()==m_current);
        button->update();
        if(button->isChecked())active=button;
    }
    if(active)animatePosition(m_activeMove,m_activeY,active->y());
}
