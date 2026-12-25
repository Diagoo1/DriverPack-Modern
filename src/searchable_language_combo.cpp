#include "searchable_language_combo.h"
#include "appearance.h"
#include "ui_language.h"
#include "theme.h"
#include <QAbstractItemModel>
#include <QPropertyAnimation>
#include <QFrame>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QVBoxLayout>
#include <QApplication>
#include <QDesktopWidget>
#include <QScrollBar>
#include <QPainter>
#include <QFontDatabase>
#include <QStyledItemDelegate>
#include <QAbstractItemView>

namespace {
// The default Windows fallback for East Asian names is a small bitmap font; prefer the smooth system one.
QFont faceFor(const QString &text,QFont face){
    static const QStringList families=QFontDatabase().families();
    const char *wanted[3]={0,0,0};
    for(const QChar c:text){
        const ushort u=c.unicode();
        if(u>=0xac00 && u<=0xd7a3){wanted[0]="Malgun Gothic";break;}
        if(u>=0x3040 && u<=0x30ff){wanted[0]="Yu Gothic UI";wanted[1]="Meiryo UI";break;}
        if(u>=0x4e00 && u<=0x9fff){wanted[0]="Microsoft YaHei UI";wanted[1]="Microsoft YaHei";wanted[2]="Microsoft JhengHei";}
    }
    for(const char *name:wanted)if(name && families.contains(QLatin1String(name))){face.setFamily(QLatin1String(name));break;}
    return face;
}
// A rounded row; the current one also has a short accent bar at its beginning.
class ChoiceDelegate : public QStyledItemDelegate {
public:explicit ChoiceDelegate(QObject *parent):QStyledItemDelegate(parent){}
    void paint(QPainter *p,const QStyleOptionViewItem &option,const QModelIndex &index)const Q_DECL_OVERRIDE{
        const bool dark=Theme::isDark(option.widget),enabled=index.flags()&Qt::ItemIsEnabled,rtl=option.direction==Qt::RightToLeft;
        const bool current=enabled && index.data(Qt::UserRole+1).toBool(),over=enabled && (option.state&(QStyle::State_MouseOver|QStyle::State_Selected));
        const QRectF row=QRectF(option.rect).adjusted(0,1,0,-1);p->save();p->setRenderHint(QPainter::Antialiasing);p->setPen(Qt::NoPen);
        if(current || over){p->setBrush(popupItemColor(dark,current));p->drawRoundedRect(row,popupItemRadius,popupItemRadius);}
        if(current){p->setBrush(Theme::color("link",dark));p->drawRoundedRect(QRectF(rtl?row.right()-3:row.left(),row.center().y()-8,3,16),1.5,1.5);}
        const QString text=index.data().toString();p->setFont(faceFor(text,option.font));p->setPen(Theme::color(enabled?"text":"muted",dark));if(!enabled)p->setOpacity(.6);
        const QRect area=option.rect.adjusted(14,0,-14,0);p->drawText(area,Qt::AlignAbsolute|Qt::AlignVCenter|(rtl?Qt::AlignRight:Qt::AlignLeft),p->fontMetrics().elidedText(text,Qt::ElideRight,area.width()));p->restore();
    }
};
const int rowHeight=40;
}
SearchableLanguageCombo::SearchableLanguageCombo(QWidget *parent)
    : QComboBox(parent),m_popup(new RoundedPanel(this)),
      m_filter(new QLineEdit(m_popup)),m_list(new QListWidget(m_popup)),m_link(new DropLink(this))
{
    m_link->setPanel(m_popup);
    setProperty("projectCombo",true);setAttribute(Qt::WA_Hover);
    m_popup->setWindowFlags(Qt::Popup|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint);
    m_popup->setObjectName(QStringLiteral("languagePopup"));
    m_popup->setProperty("darkMode",Theme::isDark(this));
    m_popup->setFocusPolicy(Qt::StrongFocus);
    QVBoxLayout *layout=new QVBoxLayout(m_popup);
    layout->setContentsMargins(6,6,6,6);layout->setSpacing(6);
    m_filter->setObjectName(QStringLiteral("languageSearch"));
    m_filter->setPlaceholderText(UiLanguage::text(QStringLiteral("Search..."),QString::fromUtf8("ابحث...")));
    m_filter->setClearButtonEnabled(true);
    m_list->setObjectName(QStringLiteral("languageChoices"));
    m_list->setUniformItemSizes(true);m_list->setMouseTracking(true);m_list->setItemDelegate(new ChoiceDelegate(m_list));
    m_list->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->setSelectionMode(QAbstractItemView::SingleSelection);
    m_list->setFocusPolicy(Qt::StrongFocus);
    layout->addWidget(m_filter);
    layout->addWidget(m_list,1);
    connect(m_filter,&QLineEdit::textChanged,this,[this](const QString &text){filterItems(text);});
    connect(m_list,&QListWidget::itemClicked,this,[this](QListWidgetItem *item){choose(item);});
    connect(m_list,&QListWidget::itemActivated,this,[this](QListWidgetItem *item){choose(item);});
    connect(m_filter,&QLineEdit::returnPressed,this,[this](){
        for(int i=0;i<m_list->count();++i)if(!m_list->item(i)->isHidden() && (m_list->item(i)->flags()&Qt::ItemIsEnabled)){
            choose(m_list->item(i));return;
        }
    });
}
void SearchableLanguageCombo::filterItems(const QString &query)
{
    for(int i=0;i<m_list->count();++i){
        QListWidgetItem *item=m_list->item(i);
        const int index=item->data(Qt::UserRole).toInt();
        item->setHidden(!query.trimmed().isEmpty() &&
            !itemText(index).contains(query,Qt::CaseInsensitive) &&
            !itemData(index).toString().contains(query,Qt::CaseInsensitive));
    }
}
void SearchableLanguageCombo::choose(QListWidgetItem *item)
{
    if(!item || !(item->flags()&Qt::ItemIsEnabled))return;
    const int index=item->data(Qt::UserRole).toInt();
    if(index<0 || index>=count())return;
    setCurrentIndex(index);
    hidePopup();
    // A custom popup must preserve QComboBox's user-activation contract.
    // Close it first: an activation handler may rebuild/delete this combo.
    emit activated(index);
}
void SearchableLanguageCombo::showPopup()
{
    m_popup->setProperty("darkMode",Theme::isDark(this));
    m_filter->setPlaceholderText(property("languageSelector").toBool()?
        UiLanguage::text(QStringLiteral("Search languages..."),QString::fromUtf8("ابحث عن لغة...")):
        objectName()==QStringLiteral("candidatePicker")?
        UiLanguage::text(QStringLiteral("Search versions..."),QString::fromUtf8("ابحث عن إصدار...")):
        UiLanguage::text(QStringLiteral("Search..."),QString::fromUtf8("ابحث...")));
    m_popup->setLayoutDirection(layoutDirection());
    m_filter->setAlignment(Qt::AlignAbsolute|(UiLanguage::isRtl()?Qt::AlignRight:Qt::AlignLeft));
    m_list->clear();
    for(int i=0;i<count();++i){
        QListWidgetItem *entry=new QListWidgetItem(itemText(i),m_list);
        entry->setData(Qt::UserRole,i);
        entry->setData(Qt::UserRole+1,i==currentIndex());entry->setSizeHint(QSize(0,rowHeight));
        if(!(model()->flags(model()->index(i,modelColumn(),rootModelIndex()))&Qt::ItemIsEnabled))entry->setFlags(entry->flags()&~Qt::ItemIsEnabled);
        if(i==currentIndex())m_list->setCurrentItem(entry);
    }
    m_filter->clear();m_filter->setVisible(count()>8 && objectName()!=QStringLiteral("interfaceZoom"));
    // The face of the list lines up with the field; the panel reserves a gutter around it for the shadow.
    const QMargins gutter=m_popup->contentsMargins();const bool rtl=layoutDirection()==Qt::RightToLeft;const int gap=4;
    int face=qMax(width(),m_filter->isHidden()?0:220);for(int i=0;i<count();++i)face=qMax(face,QFontMetrics(faceFor(itemText(i),m_list->font())).width(itemText(i))+56);
    const QRect screen=QApplication::desktop()->availableGeometry(this);
    const int w=qMin(face+gutter.left()+gutter.right(),screen.width()-24);
    m_filter->ensurePolished();const int h=qMin(gutter.top()+gutter.bottom()+12+(count()<=10?count():8)*rowHeight+(m_filter->isHidden()?0:m_filter->sizeHint().height()+6),screen.height()-24);
    QPoint pos=mapToGlobal(QPoint(rtl?width()+gutter.right()-w:-gutter.left(),height()+gap-gutter.top()));
    if(pos.y()+h>screen.bottom())pos.setY(mapToGlobal(QPoint(0,-gap-h+gutter.bottom())).y());
    pos.setY(qMax(screen.top(),pos.y()));pos.setX(qBound(screen.left(),pos.x(),qMax(screen.left(),screen.right()-w)));
    m_popup->setGeometry(QRect(pos,QSize(w,h)));
    m_popup->show();m_popup->raise();
    if(m_filter->isVisible())m_filter->setFocus(Qt::PopupFocusReason);else m_list->setFocus(Qt::PopupFocusReason);
    if(m_list->currentItem())m_list->scrollToItem(m_list->currentItem(),QAbstractItemView::EnsureVisible);
    if(!qApp->property("reduceMotion").toBool()){
        QPropertyAnimation *fade=new QPropertyAnimation(m_popup,"windowOpacity",m_popup);
        fade->setDuration(160);fade->setStartValue(.0);fade->setEndValue(1.0);fade->start(QAbstractAnimation::DeleteWhenStopped);
    }
}
void SearchableLanguageCombo::hidePopup()
{
    m_popup->hide();
}

void SearchableLanguageCombo::paintEvent(QPaintEvent*)
{
    paintDropField(this,underMouse() || m_popup->isVisible(),m_link->turn());
    QPainter p(this);const bool rtl=layoutDirection()==Qt::RightToLeft;p.setFont(faceFor(currentText(),font()));
    p.setPen(Theme::color(isEnabled()?"text":"muted",Theme::isDark(this)));
    const QRect area=rect().adjusted(rtl?34:14,0,rtl?-14:-34,0);
    p.drawText(area,Qt::AlignAbsolute|Qt::AlignVCenter|(rtl?Qt::AlignRight:Qt::AlignLeft),p.fontMetrics().elidedText(currentText(),Qt::ElideRight,area.width()));
}
