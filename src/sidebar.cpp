#include "ui_font.h"
#include "ui_language.h"
#include "sidebar.h"
#include "theme.h"
#include "vector_icons.h"
#include <QApplication>
#include <QEasingCurve>
#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QVBoxLayout>

namespace {
enum { Edge=12, Inside=8, ItemHeight=46, IconSize=22 };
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
    const QColor page=Sidebar::pageColor(property("pageIndex").toInt());
    const QColor ink=isChecked() && page.isValid()?Theme::inkFor(page):Theme::color("text",dark);
    const int icon=width()<100?(width()-IconSize)/2:13;
    VectorIcons::paint(&p,m_iconName,QRectF(rtl?width()-icon-IconSize:icon,(height()-IconSize)/2,IconSize,IconSize),ink);
    if(width()<100)return;
    p.setOpacity(m_labelFade);
    QFont f=font();f.setFamily(UiFont::family());f.setPixelSize(14);
    f.setWeight(isChecked()?QFont::Bold:QFont::Normal);
    const int start=icon+IconSize+13;int end=12;
    const int side=Qt::AlignAbsolute|Qt::AlignVCenter;
    if(m_count>0){
        QFont small=f;small.setPixelSize(13);p.setFont(small);
        const QString number=QString::number(m_count);const int wide=p.fontMetrics().width(number)+2;
        p.setPen(isChecked()?ink:Theme::color("muted",dark));
        p.drawText(QRect(rtl?end+1:width()-end-1-wide,0,wide,height()),side|Qt::AlignHCenter,number);
        end+=wide+8;
    }
    p.setFont(f);p.setPen(ink);
    const int room=qMax(8,width()-start-end);
    p.drawText(QRect(rtl?end:start,0,room,height()),side|(rtl?Qt::AlignRight:Qt::AlignLeft),p.fontMetrics().elidedText(text(),Qt::ElideRight,room));
}

DeviceCard::DeviceCard(QWidget *parent) : QAbstractButton(parent)
{
    setObjectName(QStringLiteral("deviceCard"));
    setProperty("ownHover",true);
    setCursor(Qt::PointingHandCursor);
    setFixedHeight(98);
    setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
}
void DeviceCard::setNote(const QString &note){m_note=note;setAccessibleName(text()+QLatin1Char(' ')+note);update();}
void DeviceCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool rtl=layoutDirection()==Qt::RightToLeft;
    const QColor fill=Theme::tile(Theme::Green),ink=Theme::inkFor(fill);
    p.setPen(Qt::NoPen);
    p.setBrush(underMouse() || (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange))?Theme::mix(fill,Qt::white,.22):fill);
    p.drawRoundedRect(QRectF(rect()),14,14);
    VectorIcons::paint(&p,QStringLiteral("laptop"),QRectF(rtl?width()-13-26:13,11,26,26),ink);
    const int side=Qt::AlignAbsolute|Qt::AlignVCenter|(rtl?Qt::AlignRight:Qt::AlignLeft),room=width()-26;
    QFont f=font();f.setFamily(UiFont::family());f.setPixelSize(14);f.setWeight(QFont::Bold);
    p.setFont(f);p.setPen(ink);
    // A long name loses its last words first, usually the code of the maker.
    QString name=text();
    while(p.fontMetrics().width(name)>room && name.count(QLatin1Char(' '))>1)name=name.left(name.lastIndexOf(QLatin1Char(' ')));
    p.drawText(QRect(13,42,room,22),side,p.fontMetrics().elidedText(name,Qt::ElideRight,room));
    f.setPixelSize(12);f.setWeight(QFont::Normal);p.setFont(f);
    p.drawText(QRect(13,65,room,20),side,p.fontMetrics().elidedText(m_note,Qt::ElideRight,room));
}

QColor Sidebar::pageColor(int page)
{
    static const int kinds[]={Theme::Green,Theme::Purple,Theme::Pink,Theme::Yellow,Theme::Blue};
    return page>=0 && page<5?Theme::tile(kinds[page]):QColor();
}
Sidebar::Sidebar(QWidget *parent)
  : QWidget(parent),m_slide(new QPropertyAnimation(this,"labelFade",this)),
    m_layout(new QVBoxLayout(this)),m_footer(0),m_device(0),m_collapsed(false),m_arabicEnabled(false),
    m_animationsEnabled(true),m_current(0),
    m_activeY(-1),m_hoverY(-1),m_hoverOpacity(0),m_hoverButton(0),
    m_activeMove(new QPropertyAnimation(this,"activeY",this)),
    m_hoverMove(new QPropertyAnimation(this,"hoverY",this)),
    m_hoverFade(new QPropertyAnimation(this,"hoverOpacity",this))
{
    m_activeMove->setDuration(200);m_hoverMove->setDuration(170);m_hoverFade->setDuration(120);
    for(QPropertyAnimation *animation:{m_activeMove,m_hoverMove,m_hoverFade})animation->setEasingCurve(QEasingCurve::OutCubic);
    setObjectName(QStringLiteral("sidebar"));
    setFixedWidth(Wide);
    m_layout->setSpacing(4);
    makeButton(0,QStringLiteral("Drivers"),QString::fromUtf8("التعريفات"),QStringLiteral("wrench"));
    makeButton(1,QStringLiteral("Software"),QString::fromUtf8("البرامج"),QStringLiteral("apps"));
    makeButton(2,QStringLiteral("Security"),QString::fromUtf8("الحماية"),QStringLiteral("shield"));
    makeButton(3,QStringLiteral("Diagnostics"),QString::fromUtf8("تشخيص الجهاز"),QStringLiteral("activity"));
    makeButton(4,QStringLiteral("DriverPack Offline"),QString::fromUtf8("درايفر باك أوفلاين"),QStringLiteral("layers"));
    m_layout->addStretch(1);
    m_device=new DeviceCard(this);m_device->hide();
    connect(m_device,&QAbstractButton::clicked,this,&Sidebar::startRequested);
    m_layout->addWidget(m_device);
    makeButton(6,QStringLiteral("About"),QString::fromUtf8("حول البرنامج"),QStringLiteral("info"));
    makeButton(5,QStringLiteral("Settings"),QString::fromUtf8("الإعدادات"),QStringLiteral("settings"));
    m_footer=new QLabel(this);
    m_footer->setObjectName(QStringLiteral("sidebarFooter"));
    m_footer->setAlignment(Qt::AlignCenter);
    m_footer->setFixedHeight(20);
    m_footer->setProperty("skipTranslation",true);
    m_layout->addWidget(m_footer);
    m_slide->setDuration(160);
    m_slide->setEasingCurve(QEasingCurve::OutCubic);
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
// The panel keeps a gap to the window; the page brings its own gap on the other side.
QRect Sidebar::panel()const
{
    const bool rtl=layoutDirection()==Qt::RightToLeft;
    return rect().adjusted(rtl?0:Edge,2,rtl?-Edge:0,-Edge);
}
void Sidebar::placeItems()
{
    const bool rtl=layoutDirection()==Qt::RightToLeft;
    m_layout->setContentsMargins((rtl?0:Edge)+Inside,2+Inside,(rtl?Edge:0)+Inside,Edge+Inside);
    const bool wide=width()>=144;
    m_footer->setVisible(wide);
    // A low window keeps its room for the pages.
    m_device->setVisible(wide && !m_device->text().isEmpty() && height()>=540);
    m_layout->activate();
    syncHighlights();
}
void Sidebar::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    const bool dark=Theme::isDark(this);
    const QRect face=panel();
    p.setBrush(Theme::color("surface",dark));
    p.drawRoundedRect(QRectF(face),16,16);
    const int left=face.x()+Inside,wide=face.width()-2*Inside;
    QPainterPath active;
    if(m_activeY>=0){
        active.addRoundedRect(QRectF(left,m_activeY,wide,ItemHeight),12,12);
        QColor fill=pageColor(m_current);if(!fill.isValid())fill=Theme::color("elevated",dark);
        for(SidebarItem *button:m_buttons)if(button->isChecked() && button->isDown())fill=fill.darker(105);
        p.fillPath(active,fill);
    }
    if(m_hoverY>=0 && m_hoverOpacity>.001){
        QPainterPath hover;hover.addRoundedRect(QRectF(left,m_hoverY,wide,ItemHeight),12,12);
        QColor light=Theme::color("text",dark);light.setAlphaF(.055*m_hoverOpacity);
        p.fillPath(hover.subtracted(active),light);
    }
}
bool Sidebar::motionEnabled()const{return m_animationsEnabled && !qApp->property("reduceMotion").toBool() && isVisible();}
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
void Sidebar::syncHighlights(){
    m_activeMove->stop();m_hoverMove->stop();
    for(SidebarItem *button:m_buttons)if(button->property("pageIndex").toInt()==m_current){setActiveY(button->y());break;}
    if(m_hoverButton)setHoverY(m_hoverButton->y());
}
void Sidebar::resizeEvent(QResizeEvent *event){QWidget::resizeEvent(event);placeItems();}
void Sidebar::showEvent(QShowEvent *event){QWidget::showEvent(event);placeItems();}
void Sidebar::hideEvent(QHideEvent *event){m_activeMove->stop();m_hoverMove->stop();m_hoverFade->stop();m_hoverButton=0;setHoverOpacity(0);QWidget::hideEvent(event);}
void Sidebar::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if(event->type()==QEvent::LayoutDirectionChange && m_footer)placeItems();
}
void Sidebar::setLabelFade(qreal value)
{
    m_labelFade=value;
    for(SidebarItem *button:m_buttons)button->setLabelFade(value);
}
void Sidebar::setMenuWidth(int value)
{
    setFixedWidth(value);
    resize(value,height());
    placeItems();
}
void Sidebar::toggleCollapsed()
{
    m_collapsed=!m_collapsed;
    m_slide->stop();
    // The page beside the menu is laid out once. Animating the width would lay
    // out every driver row again on each frame.
    setMenuWidth(m_collapsed ? Narrow : Wide);
    if (motionEnabled() && !m_collapsed) {
        m_slide->setStartValue(0.0);
        m_slide->setEndValue(1.0);
        m_slide->start();
    } else setLabelFade(1);
}
void Sidebar::setAnimations(bool enabled)
{
    m_animationsEnabled=enabled;
    if(enabled)return;
    m_slide->stop();
    setLabelFade(1);
    setMenuWidth(m_collapsed?Narrow:Wide);
    m_hoverFade->stop();setHoverOpacity(m_hoverButton?1:0);
}
void Sidebar::setCurrentPage(int page)
{m_current=page;updateActive();}
void Sidebar::setCount(int page,int count)
{for(SidebarItem *button:m_buttons)if(button->property("pageIndex").toInt()==page)button->setCount(count);}
void Sidebar::setDevice(const QString &name,const QString &note)
{
    const bool appears=m_device->text().isEmpty()!=name.isEmpty();
    m_device->setText(name);m_device->setNote(note);m_device->setToolTip(name);
    if(appears)placeItems();
}
void Sidebar::setArabic(bool arabic)
{m_arabicEnabled=arabic;m_footer->setText(arabic?QString::fromUtf8("واجهة طارق صادق © 2026"):QStringLiteral("UI © 2026 Tarek Sadek"));refreshLabels();}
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
