#include "page_scroll.h"
#include "ui_font.h"
#include "appearance.h"
#include "ui_language.h"
#include "theme.h"
#include "vector_icons.h"
#include "ui_elements.h"
#include <QApplication>
#include <QScrollBar>
#include <QAbstractScrollArea>
#include <QStyleOptionSlider>
#include <QCursor>
#include <QAbstractButton>
#include <QCheckBox>
#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QEvent>
#include <QShowEvent>
#include <QHideEvent>
#include <QShowEvent>
#include <QEasingCurve>
#include <QScrollArea>
#include <QComboBox>
#include <QTabBar>
#include <QStyleOptionButton>
#include <QCursor>
#include <QMouseEvent>
#include <QLinearGradient>
#include <QStyleOptionMenuItem>
#include <QLineEdit>
#include <QTextEdit>
#include <QPlainTextEdit>
#include <QContextMenuEvent>
#include <QClipboard>
#include <QScopedPointer>
#include <QHelpEvent>
#include <QToolTip>
#include <QDesktopWidget>
#include <QPointer>
#include <QElapsedTimer>
#include <QTimer>

TitleButton::TitleButton(QWidget *parent)
    : QToolButton(parent), m_hover(0), m_animation(this, "hoverAmount", this)
{
    m_animation.setDuration(155);
    m_animation.setEasingCurve(QEasingCurve::OutCubic);
}
void TitleButton::animateHover(qreal value)
{
    m_animation.stop();
    if (qApp->property("reduceMotion").toBool())
    {
        setHoverAmount(value);
        return;
    }
    m_animation.setStartValue(m_hover);
    m_animation.setEndValue(value);
    m_animation.start();
}
void TitleButton::enterEvent(QEvent *event)
{
    if (isEnabled())
        animateHover(1);
    QToolButton::enterEvent(event);
}
void TitleButton::leaveEvent(QEvent *event)
{
    animateHover(0);
    QToolButton::leaveEvent(event);
}
void TitleButton::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::EnabledChange && !isEnabled())
    {
        m_animation.stop();
        setHoverAmount(0);
    }
    QToolButton::changeEvent(event);
}
void TitleButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const bool close = objectName().contains(QStringLiteral("Close"), Qt::CaseInsensitive);
    const QRectF target = QRectF(rect()).adjusted(7, 10, -7, -10);
    // The bar of the main window has the colour of the page; other bars are dark.
    const bool plain = parentWidget() && parentWidget()->objectName() == QStringLiteral("customTitleBar");
    QColor color = close ? QColor("#DC5363") : plain ? Theme::frameInk(Theme::isDark(this)) : QColor(Qt::white);
    const bool keyboardFocus = hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
    color.setAlpha(qRound((close ? 175 : 25) * (isDown() ? 1 : qMax(m_hover, keyboardFocus ? .45 : 0.0))));
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawRoundedRect(target, 10, 10);
    const QSize size = iconSize();
    const QRect symbol((width() - size.width()) / 2, (height() - size.height()) / 2, size.width(),
                       size.height());
    icon().paint(&painter, symbol, Qt::AlignCenter, isEnabled() ? QIcon::Normal : QIcon::Disabled);
}

static bool darkSurface(QWidget *widget) { return Theme::isDark(widget); }
QPainterPath windowClip(QWidget *widget, qreal radius)
{
    const QPoint origin = widget->mapTo(widget->window(), QPoint());
    QPainterPath path;
    path.addRoundedRect(QRectF(widget->window()->rect()).translated(-origin.x(), -origin.y()),
                        widget->window()->isMaximized() ? 0 : radius,
                        widget->window()->isMaximized() ? 0 : radius);
    return path;
}
QColor popupColor(bool dark)
{
    return dark ? Theme::mix(Theme::color("surface", true), Qt::white, .045) : Theme::color("surface", false);
}
QColor popupItemColor(bool dark, bool selected)
{
    return Theme::mix(popupColor(dark), Theme::color("link", dark),
                      dark ? (selected ? .2 : .1) : (selected ? .13 : .07));
}
void fadeInPanel(QWidget *panel)
{
    auto fade = panel->findChild<QPropertyAnimation *>(QStringLiteral("panelFade"), Qt::FindDirectChildrenOnly);
    if (fade)
        fade->stop();
    if (qApp->property("reduceMotion").toBool())
    {
        panel->setWindowOpacity(1);
        return;
    }
    if (!fade)
    {
        fade = new QPropertyAnimation(panel, "windowOpacity", panel);
        fade->setObjectName(QStringLiteral("panelFade"));
        fade->setDuration(150);
        fade->setStartValue(0.);
        fade->setEndValue(1.);
        fade->setEasingCurve(QEasingCurve::OutCubic);
    }
    panel->setWindowOpacity(0);
    // It starts once the panel has painted itself, so no step is lost.
    QTimer::singleShot(0, fade, [fade]() { fade->start(); });
}
DropLink::DropLink(QWidget *field) : QVariantAnimation(field), m_field(field)
{
    setDuration(190);
    setEasingCurve(QEasingCurve::OutCubic);
    connect(this, &QVariantAnimation::valueChanged, field,
            [this](const QVariant &value)
            {
                m_turn = value.toReal();
                m_field->update();
            });
}
void DropLink::setPanel(QWidget *panel) { panel->installEventFilter(this); }
void DropLink::setOpen(bool open, bool moving)
{
    stop();
    if (moving && m_field->isVisible() && !qApp->property("reduceMotion").toBool())
    {
        setStartValue(m_turn);
        setEndValue(open ? 1. : 0.);
        start();
        return;
    }
    m_turn = open ? 1 : 0;
    m_field->update();
}
bool DropLink::closes(QWidget *panel, QWidget *field, const QPoint &global)
{
    if (!field || !QRect(field->mapToGlobal(QPoint()), field->size()).contains(global))
        return false;
    panel->setAttribute(Qt::WA_NoMouseReplay);
    panel->close();
    return true;
}
bool DropLink::eventFilter(QObject *object, QEvent *event)
{
    auto panel = static_cast<QWidget *>(object);
    if (event->type() == QEvent::Show || event->type() == QEvent::Hide)
    {
        if (event->type() == QEvent::Show)
            panel->setAttribute(Qt::WA_NoMouseReplay, false);
        setOpen(event->type() == QEvent::Show);
    }
    else if (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonDblClick)
    {
        const auto press = static_cast<QMouseEvent *>(event);
        if (closes(panel, m_field, press->globalPos()))
            return true;
        // The gutter around the panel only holds its shadow.
        if (!panel->contentsRect().contains(press->pos()))
        {
            panel->close();
            return true;
        }
    }
    return QVariantAnimation::eventFilter(object, event);
}
void ProjectMenu::mousePressEvent(QMouseEvent *event)
{
    if (!DropLink::closes(this, m_anchor, event->globalPos()))
        QMenu::mousePressEvent(event);
}
void paintDropField(QWidget *field, bool active, qreal turn)
{
    QPainter p(field);
    p.setRenderHint(QPainter::Antialiasing);
    const bool dark = darkSurface(field), rtl = field->layoutDirection() == Qt::RightToLeft;
    const bool focused = field->hasFocus() && field->window()->testAttribute(Qt::WA_KeyboardFocusChange);
    p.setPen(Qt::NoPen);
    p.setBrush(Theme::mix(Theme::field(dark), Theme::color("link", dark),
                          field->isEnabled() && (active || focused) ? (dark ? .16 : .12) : 0));
    p.drawRoundedRect(QRectF(field->rect()).adjusted(.5, .5, -.5, -.5), 10, 10);
    if (!field->isEnabled())
        p.setOpacity(.5);
    p.translate(rtl ? 19 : field->width() - 19, field->height() / 2.);
    p.rotate(180 * turn);
    VectorIcons::paint(&p, QStringLiteral("chevron-down"), QRectF(-7, -7, 14, 14), Theme::color("muted", dark));
}
RoundedActivityBar::RoundedActivityBar(QWidget *parent)
    : QProgressBar(parent),m_tick(this),m_phase(0),m_visual(0),m_fill(this,"visualProgress",this)
{
    setRange(0,0);setTextVisible(false);setFixedHeight(10);
    m_tick.setInterval(40);m_fill.setEasingCurve(QEasingCurve::InOutCubic);
    connect(&m_tick,&QTimer::timeout,this,[this](){
        if(!isVisible() || minimum()!=0 || maximum()!=0 || qApp->property("reduceMotion").toBool()){m_tick.stop();return;}
        if(window()->isMinimized())return;
        m_phase=(m_phase+1)%80;update();
    });
    connect(this,&QProgressBar::valueChanged,this,[this](int){animateValue();});
}
void RoundedActivityBar::setVisualProgress(qreal value){m_visual=qBound(qreal(0),value,qreal(1));update();}
int RoundedActivityBar::remainingAnimationMs()const{
    return m_fill.state()==QAbstractAnimation::Running?qMax(0,m_fill.duration()-m_fill.currentTime()):0;
}
void RoundedActivityBar::animateValue(){
    m_fill.stop();
    if(minimum()==0 && maximum()==0){m_visual=0;update();return;}
    m_tick.stop();
    const qreal target=qBound(qreal(0),(qreal(value())-minimum())/qMax(qreal(1),qreal(maximum())-minimum()),qreal(1));
    if(!isVisible() || target<=m_visual || qApp->property("reduceMotion").toBool()) {setVisualProgress(target);return;}
    // The model value and valueChanged signal stay exact. Only the painted fill
    // interpolates; no worker, byte count or installation stage is delayed.
    m_fill.setDuration(qBound(360,360+qRound((target-m_visual)*440),800));
    m_fill.setStartValue(m_visual);m_fill.setEndValue(target);m_fill.start();
}
void RoundedActivityBar::showEvent(QShowEvent *event){
    QProgressBar::showEvent(event);
    m_fill.stop();
    if(minimum()==0 && maximum()==0){m_visual=0;if(!qApp->property("reduceMotion").toBool())m_tick.start();}
    else setVisualProgress(qBound(qreal(0),(qreal(value())-minimum())/qMax(qreal(1),qreal(maximum())-minimum()),qreal(1)));
}
void RoundedActivityBar::hideEvent(QHideEvent *event){m_tick.stop();m_fill.stop();QProgressBar::hideEvent(event);}
void RoundedActivityBar::paintEvent(QPaintEvent *){
    const bool busy=minimum()==0 && maximum()==0;
    if(busy){m_fill.stop();m_visual=0;if(isVisible() && !m_tick.isActive() && !qApp->property("reduceMotion").toBool())m_tick.start();}
    else m_tick.stop();
    QPainter painter(this);painter.setRenderHint(QPainter::Antialiasing);
    const bool dark=darkSurface(this),hero=property("heroProgress").toBool() && Theme::modern();
    const QRectF face=QRectF(rect()).adjusted(.5,.5,-.5,-.5);const qreal radius=face.height()/2;
    QPainterPath clip;clip.addRoundedRect(face,radius,radius);
    painter.fillPath(clip,hero?QColor(255,255,255,35):Theme::color("elevated",dark));painter.setClipPath(clip);
    QRectF fill=face;
    if(busy){fill.setWidth(face.width()*.30);fill.moveLeft(face.left()+(face.width()+fill.width())*(qApp->property("reduceMotion").toBool()?.5:qreal(m_phase)/79)-fill.width());}
    else fill.setWidth(face.width()*m_visual);
    if((layoutDirection()==Qt::RightToLeft)!=invertedAppearance())fill.moveLeft(face.right()-(fill.right()-face.left()));
    QLinearGradient gradient(fill.topLeft(),fill.topRight());
    gradient.setColorAt(0,hero?Theme::tint(QColor("#31bfd1")):Theme::fill(false,dark));
    gradient.setColorAt(1,hero?Theme::tint(QColor("#4bddb6")):Theme::fill(true,dark));
    painter.setPen(Qt::NoPen);painter.setBrush(gradient);painter.drawRoundedRect(fill,radius,radius);
    if(!busy && isTextVisible()){
        QFont face=font();face.setWeight(QFont::Bold);painter.setFont(face);
        painter.setPen(hero?QColor(Qt::white):Theme::color("text",dark));painter.drawText(rect(),Qt::AlignCenter,text());
        // Over the bright fill the same number is dark, so it reads at every value.
        painter.setClipRect(fill,Qt::IntersectClip);painter.setPen(hero?QColor("#05303a"):Theme::fillInk(dark));painter.drawText(rect(),Qt::AlignCenter,text());
    }
}

ActionButton::ActionButton(const QString &text, QWidget *parent)
    : QPushButton(text, parent), m_hover(0), m_animation(this, "hoverAmount", this)
{
    setCursor(Qt::PointingHandCursor);
    setMinimumHeight(38);
    m_animation.setDuration(155);
    m_animation.setEasingCurve(QEasingCurve::OutCubic);
}
QSize ActionButton::sizeHint() const
{
    const QSize native = QPushButton::sizeHint();
    return QSize(qMax(native.width(),
                      fontMetrics().width(text()) + 32 + (icon().isNull() ? 0 : iconSize().width() + 9)),
                 qMax(38, native.height()));
}
void ActionButton::animate(qreal value)
{
    m_animation.stop();
    if (qApp->property("reduceMotion").toBool())
    {
        setHoverAmount(value);
        return;
    }
    m_animation.setStartValue(m_hover);
    m_animation.setEndValue(value);
    m_animation.start();
}
void ActionButton::enterEvent(QEvent *event)
{
    if (isEnabled())
        animate(1);
    QPushButton::enterEvent(event);
}
void ActionButton::leaveEvent(QEvent *event)
{
    animate(0);
    QPushButton::leaveEvent(event);
}
static void paintActionSurface(QAbstractButton *button, qreal hoverAmount)
{
    QPainter p(button);
    p.setRenderHint(QPainter::Antialiasing);
    const bool dark = darkSurface(button);
    const bool command = button->property("workspaceCommand").toBool();
    const bool primary =
        button->objectName() == QStringLiteral("primaryButton") || button->property("primaryAction").toBool();
    const bool quiet = button->objectName().contains(QStringLiteral("Link"), Qt::CaseInsensitive);
    // Keyboard focus looks like hover; no outline is drawn around the button.
    const bool focused = button->hasFocus() && button->window()->testAttribute(Qt::WA_KeyboardFocusChange);
    const qreal amount = button->isEnabled() ? (button->isDown() || focused ? 1 : hoverAmount) : 0;
    QColor base = primary ? Theme::color("accent", dark) : Theme::tint(QColor(dark ? "#2a4a5b" : "#e3eef0"));
    QColor hover =
        primary ? Theme::color("accentHover", dark) : Theme::tint(QColor(dark ? "#375f73" : "#d0e4e6"));
    // Beside the neutral pages the plain buttons are neutral too, with a breath of the accent.
    const bool neutral = !primary && !Theme::modern();
    if (neutral)
    {
        base = Theme::mix(Theme::color("elevated", dark), Theme::color("link", dark), .04);
        hover = Theme::mix(Theme::color("elevated", dark), Theme::color("link", dark), .2);
    }
    // On the light ground of a page a plain button needs a clearer face than on a white card.
    const bool onGround = !primary && !dark && button->property("onGround").toBool();
    if (onGround)
    {
        base = Theme::mix(Theme::color("background"), Theme::color("link"), .15);
        hover = Theme::mix(Theme::color("background"), Theme::color("link"), .34);
    }
    auto mix = [amount](int a, int b) { return qRound(a + (b - a) * amount * .55); };
    QColor fill(mix(base.red(), hover.red()), mix(base.green(), hover.green()),
                mix(base.blue(), hover.blue()));
    if (quiet && !command)
    {
        const QColor resting = Theme::color("elevated", dark);
        fill = QColor(mix(resting.red(), hover.red()), mix(resting.green(), hover.green()),
                      mix(resting.blue(), hover.blue()));
    }
    if (command)
    {
        const QColor rest = Theme::color("elevated", dark), ink = Theme::color("link", dark);
        const qreal tint = amount * .10;
        fill = QColor(qRound(rest.red() * (1 - tint) + ink.red() * tint),
                      qRound(rest.green() * (1 - tint) + ink.green() * tint),
                      qRound(rest.blue() * (1 - tint) + ink.blue() * tint));
    }
    if (!button->isEnabled())
        p.setOpacity(.45);
    p.setPen(Qt::NoPen);
    p.setBrush(fill);
    if (primary)
    {
        // The same colours as the main buttons of the pages.
        const int lighter = 100 + qRound(10 * amount);
        QLinearGradient shade(0, 0, button->width(), 0);
        shade.setColorAt(0, Theme::fill(false, dark).lighter(lighter));
        shade.setColorAt(1, Theme::fill(true, dark).lighter(lighter));
        p.setBrush(shade);
    }
    p.drawRoundedRect(QRectF(button->rect()), 12, 12);
    p.setPen(primary
                 ? Theme::fillInk(dark)
                 : (command || neutral || onGround ? Theme::color("text", dark) : (dark ? Theme::tint(QColor("#E6F7FA")) : Theme::tint(QColor("#226071")))));
    QFont face = button->font();
    face.setFamily(UiFont::family());
    face.setStyleHint(QFont::SansSerif);
    face.setStyleStrategy(QFont::PreferAntialias);
    if (command)
        face.setWeight(QFont::Normal);
    p.setFont(face);
    QRect area = button->rect().adjusted(14, 0, -14, 0);
    if (!button->icon().isNull())
    {
        const int total = p.fontMetrics().width(button->text()) + button->iconSize().width() + 9;
        const bool rtl = button->layoutDirection() == Qt::RightToLeft;
        const int x =
            rtl ? (button->width() + total) / 2 - button->iconSize().width() : (button->width() - total) / 2;
        button->icon().paint(&p, QRect(x, (button->height() - button->iconSize().height()) / 2,
                                       button->iconSize().width(), button->iconSize().height()));
        if (rtl)
            area.setRight(x - 9);
        else
            area.setLeft(x + button->iconSize().width() + 9);
        p.drawText(area, Qt::AlignAbsolute | (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                   button->text());
    }
    else
        p.drawText(area, Qt::AlignCenter, button->text());
}
void ActionButton::paintEvent(QPaintEvent *) { paintActionSurface(this, m_hover); }
CommandToolButton::CommandToolButton(QWidget *parent)
    : QToolButton(parent), m_hover(0), m_animation(this, "hoverAmount", this)
{
    setProperty("workspaceCommand", true);
    setCursor(Qt::PointingHandCursor);
    setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    setIconSize(QSize(18, 18));
    setFixedHeight(40);
    m_animation.setDuration(155);
    m_animation.setEasingCurve(QEasingCurve::OutCubic);
}
QSize CommandToolButton::sizeHint() const
{
    return QSize(fontMetrics().width(text()) + 32 + (icon().isNull() ? 0 : iconSize().width() + 9), 40);
}
void CommandToolButton::animate(qreal value)
{
    m_animation.stop();
    if (qApp->property("reduceMotion").toBool())
    {
        setHoverAmount(value);
        return;
    }
    m_animation.setStartValue(m_hover);
    m_animation.setEndValue(value);
    m_animation.start();
}
void CommandToolButton::enterEvent(QEvent *event)
{
    if (isEnabled())
        animate(1);
    QToolButton::enterEvent(event);
}
void CommandToolButton::leaveEvent(QEvent *event)
{
    animate(0);
    QToolButton::leaveEvent(event);
}
void CommandToolButton::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::EnabledChange && !isEnabled())
    {
        m_animation.stop();
        setHoverAmount(0);
    }
    QToolButton::changeEvent(event);
}
void CommandToolButton::paintEvent(QPaintEvent *) { paintActionSurface(this, m_hover); }
DialogHeader::DialogHeader(const QString &title, const QString &symbol, QDialog *dialog, bool arabic)
    : QWidget(dialog), m_dragging(false)
{
    setFixedHeight(64);
    setObjectName(QStringLiteral("dialogHeader"));
    QHBoxLayout *line = new QHBoxLayout(this);
    // Margins do not mirror themselves in right-to-left windows.
    line->setContentsMargins(arabic ? 9 : 22, 0, arabic ? 22 : 9, 0);
    line->setSpacing(12);
    QLabel *icon = new QLabel(this);
    const bool modern = Theme::modern(), dark = Theme::isDark(dialog);
    const QColor ink = Theme::stageInk(dark);
    icon->setPixmap(VectorIcons::pixmap(symbol, modern ? Theme::tint(QColor("#BDF7F1")) : Theme::color("link", dark), 25));
    line->addWidget(icon);
    QLabel *name = new QLabel(title, this);
    name->setAlignment(Qt::AlignAbsolute | (arabic ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter);
    name->setStyleSheet(QStringLiteral("background:transparent;color:%1;font-size:17px;font-weight:700;").arg(ink.name()));
    line->addWidget(name, 1);
    TitleButton *close = new TitleButton(this);
    close->setObjectName(QStringLiteral("windowClose"));
    close->setIcon(VectorIcons::icon(QStringLiteral("close"), ink, 19));
    close->setIconSize(QSize(19, 19));
    close->setFixedSize(48, 54);
    close->setCursor(Qt::PointingHandCursor);
    close->setToolTip(arabic ? QString::fromUtf8("إغلاق") : QStringLiteral("Close"));
    line->addWidget(close);
    connect(close, &QToolButton::clicked, dialog, &QDialog::reject);
}
void DialogHeader::paintEvent(QPaintEvent *) { /* Painted once by RoundedDialog to preserve outer alpha. */ }
void DialogHeader::mousePressEvent(QMouseEvent *e)
{
    if (e->button() == Qt::LeftButton)
    {
        m_dragging = true;
        m_offset = e->globalPos() - window()->pos();
        e->accept();
    }
    else
        QWidget::mousePressEvent(e);
}
void DialogHeader::mouseMoveEvent(QMouseEvent *e)
{
    if (m_dragging && (e->buttons() & Qt::LeftButton))
    {
        window()->move(e->globalPos() - m_offset);
        e->accept();
    }
    else
        QWidget::mouseMoveEvent(e);
}
void DialogHeader::mouseReleaseEvent(QMouseEvent *e)
{
    m_dragging = false;
    QWidget::mouseReleaseEvent(e);
}
// Quiet curves at the far edge of a page header; drawn once, never animated.
void paintWaves(QPainter *painter, const QRectF &area, bool mirrored, const QColor &ink)
{
    painter->save();
    painter->setBrush(Qt::NoBrush);
    if (mirrored)
    {
        painter->translate(area.left() + area.right(), 0);
        painter->scale(-1, 1);
    }
    const qreal width = qMin(area.width() * .62, qreal(560)), left = area.right() - width;
    QColor clear = ink, full = ink;
    clear.setAlpha(0);
    for (int i = 0; i < 8; ++i)
    {
        const qreal lift = area.height() * (.18 + i * .115);
        full.setAlpha(62 - i * 6);
        QLinearGradient fade(left, 0, area.right(), 0);
        fade.setColorAt(0, clear);
        fade.setColorAt(.55, full);
        fade.setColorAt(1, full);
        QPainterPath wave;
        wave.moveTo(left, area.bottom() + 4);
        wave.cubicTo(left + width * .34, area.bottom() - 4, left + width * .42,
                     area.top() + lift - area.height() * .3, left + width * .66, area.top() + lift);
        wave.cubicTo(left + width * .82, area.top() + lift + area.height() * .2, left + width * .9,
                     area.top() + lift + area.height() * .42, area.right() + 4,
                     area.top() + lift + area.height() * .3);
        painter->setPen(QPen(QBrush(fade), 1.1));
        painter->drawPath(wave);
    }
    painter->restore();
}
QBrush frameBrush(const QWidget *part)
{
    const bool dark = Theme::isDark(part);
    if (!Theme::modern())
        return Theme::frameColor(dark);
    const QWidget *window = part->window();
    const QPointF from = part->mapTo(window, QPoint());
    const bool rtl = window->layoutDirection() == Qt::RightToLeft;
    QLinearGradient blend(QPointF(rtl ? window->width() : 0, 0) - from,
                          QPointF(rtl ? 0 : window->width(), window->height()) - from);
    const QColor night(4, 14, 22);
    blend.setColorAt(0, Theme::mix(Theme::color("heroStart"), night, dark ? .16 : 0));
    blend.setColorAt(.8, Theme::mix(Theme::color("heroEnd"), night, dark ? .2 : 0));
    return blend;
}
void paintFrame(QPainter *painter, const QWidget *part) { painter->fillRect(part->rect(), frameBrush(part)); }
QLinearGradient accentBlend(const QRectF &area, bool mirrored, bool dark)
{
    QLinearGradient blend(mirrored ? area.topRight() : area.topLeft(), mirrored ? area.topLeft() : area.topRight());
    blend.setColorAt(0, Theme::fill(false, dark));
    blend.setColorAt(1, Theme::fill(true, dark));
    return blend;
}
QLinearGradient softBlend(const QRectF &area, bool mirrored, bool dark)
{
    QLinearGradient blend = accentBlend(area, mirrored, dark);
    QGradientStops stops = blend.stops();
    for (auto &stop : stops)
        stop.second.setAlphaF(dark ? .24 : .15);
    blend.setStops(stops);
    return blend;
}
void paintTab(QPainter *painter, const QRectF &area, bool dark, bool chosen, qreal hover, bool standing)
{
    // A tab is round above and stands with a straight foot on the page; the chosen one has the colour of the page.
    const qreal round = 12;
    QPainterPath path;
    if (standing)
    {
        path.moveTo(area.left(), area.bottom());
        path.lineTo(area.left(), area.top() + round);
        path.arcTo(QRectF(area.left(), area.top(), 2 * round, 2 * round), 180, -90);
        path.lineTo(area.right() - round, area.top());
        path.arcTo(QRectF(area.right() - 2 * round, area.top(), 2 * round, 2 * round), 90, -90);
        path.lineTo(area.right(), area.bottom());
        path.closeSubpath();
    }
    else
        path.addRoundedRect(area, round, round);
    painter->fillPath(path, chosen ? Theme::color("background", dark) : Theme::onBand(dark, 0, hover));
}
void paintChoice(QPainter *painter, const QRectF &area, bool dark, bool chosen, qreal hover)
{
    // One flat colour for the chosen one, a clear outline for the others.
    if (chosen)
    {
        painter->setPen(Qt::NoPen);
        painter->setBrush(Theme::flat(dark));
        painter->drawRoundedRect(area, 11, 11);
        return;
    }
    // It always stands on the band: clearly lighter than it, without an outline.
    painter->setPen(Qt::NoPen);
    painter->setBrush(Theme::onBand(dark, 1, hover));
    painter->drawRoundedRect(area, 12, 12);
    if (!dark && hover > 0)
    {
        QColor wash = Theme::color("link", dark);
        wash.setAlphaF(.10 * hover);
        painter->setBrush(wash);
        painter->drawRoundedRect(area, 12, 12);
    }
}
static void paintCalmStage(QPainter *painter, const QRectF &area, qreal radius, bool mirrored, bool dark)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(area, radius, radius);
    painter->setClipPath(clip);
    painter->fillRect(area, Theme::color("surface", dark));
    auto light = [&](const QPointF &centre, qreal reach, QColor color, int strength)
    {
        QRadialGradient glow(centre, reach);
        color.setAlpha(strength);
        glow.setColorAt(0, color);
        color.setAlpha(0);
        glow.setColorAt(1, color);
        painter->fillRect(area, glow);
    };
    const qreal trail = mirrored ? area.left() : area.right(), lead = mirrored ? area.right() : area.left();
    light(QPointF(trail, area.top()), qMax(area.height() * 1.2, area.width() * .5), Theme::fill(true, dark), dark ? 46 : 52);
    light(QPointF(lead, area.bottom()), qMax(area.height(), area.width() * .38), Theme::fill(false, dark), dark ? 26 : 32);
    paintWaves(painter, area, mirrored, Theme::fill(true, dark));
    painter->setClipping(false);
    painter->restore();
}
void paintStage(QPainter *painter, const QWidget *on, const QRectF &area, qreal radius, bool mirrored, qreal depth)
{
    if (!Theme::modern())
    {
        paintCalmStage(painter, area, radius, mirrored, Theme::isDark(on));
        return;
    }
    if (Theme::isDark(on))
        depth = qMin(.6, depth + .2);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    const QColor shade(4, 14, 22);
    const QColor first = Theme::mix(Theme::color("heroStart"), shade, depth),
                 last = Theme::mix(Theme::color("heroEnd"), shade, depth * 1.1);
    const qreal lead = mirrored ? area.right() : area.left(), trail = mirrored ? area.left() : area.right();
    QPainterPath clip;
    clip.addRoundedRect(area, radius, radius);
    painter->setClipPath(clip);
    QLinearGradient base(lead, area.top(), trail, area.bottom());
    base.setColorAt(0, first);
    base.setColorAt(1, last);
    painter->fillRect(area, base);
    // Two soft lights: a wide one at the far top corner and a faint one below the title.
    QColor light = Theme::color("heroEnd").lighter(150);
    const qreal reach = qMax(area.height() * 1.7, qMin(area.width() * .5, qreal(620)));
    QRadialGradient glow(QPointF(trail, area.top()), reach);
    light.setAlpha(120);
    glow.setColorAt(0, light);
    light.setAlpha(0);
    glow.setColorAt(1, light);
    painter->fillRect(area, glow);
    light = Theme::color("heroStart").lighter(165);
    QRadialGradient low(QPointF(lead + (trail - lead) * .18, area.bottom()), reach * .8);
    light.setAlpha(70);
    low.setColorAt(0, light);
    light.setAlpha(0);
    low.setColorAt(1, light);
    painter->fillRect(area, low);
    paintWaves(painter, area, mirrored, Theme::color("accentSoft"));
    painter->setClipping(false);
    painter->restore();
}
void paintLaptop(QPainter *painter, const QWidget *on, const QRectF &area, qreal from, qreal span, const QString &words,
                 const QString &symbol, const QColor &tone)
{
    const qreal scale = qMin(area.width() / 260, area.height() / 156);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->translate(area.center().x() - 130 * scale, area.center().y() - 78 * scale);
    painter->scale(scale, scale);
    painter->setPen(Qt::NoPen);
    const bool modern = Theme::modern(), dark = Theme::isDark(on);
    // The edge keeps the lid apart from a dark page.
    if (!modern && dark)
    {
        painter->setBrush(QColor("#4a4a4a"));
        painter->drawRoundedRect(QRectF(34, 1, 192, 136), 13, 13);
    }
    painter->setBrush(QColor(modern ? "#0b1c27" : "#151719"));
    painter->drawRoundedRect(QRectF(35, 2, 190, 134), 12, 12);
    QLinearGradient screen(43, 10, 217, 126);
    screen.setColorAt(0, Theme::mix(Theme::color("heroStart"), QColor(modern ? "#04121b" : "#101214"), .55));
    screen.setColorAt(1, Theme::mix(Theme::color("heroEnd"), QColor(modern ? "#04121b" : "#101214"), .5));
    painter->setBrush(screen);
    painter->drawRoundedRect(QRectF(43, 10, 174, 116), 6, 6);
    QPainterPath base;
    base.moveTo(12, 136);
    base.lineTo(248, 136);
    base.lineTo(248, 141);
    base.quadTo(248, 152, 236, 152);
    base.lineTo(24, 152);
    base.quadTo(12, 152, 12, 141);
    base.closeSubpath();
    QLinearGradient metal(0, 136, 0, 152);
    metal.setColorAt(0, QColor("#dfe8ec"));
    metal.setColorAt(1, QColor("#a9b9c2"));
    painter->fillPath(base, metal);
    painter->setBrush(QColor("#8b9da7"));
    painter->drawRoundedRect(QRectF(108, 136, 44, 5), 2, 2);
    const QRectF circle(86, 24, 88, 88);
    painter->setBrush(Qt::NoBrush);
    painter->setPen(QPen(QColor(255, 255, 255, 38), 7));
    painter->drawEllipse(circle);
    const QColor light = tone.isValid() ? tone : modern ? Theme::glow() : Theme::fill(false, true);
    if (span > .001)
    {
        QLinearGradient ring(circle.topLeft(), circle.bottomRight());
        ring.setColorAt(0, light);
        ring.setColorAt(1, modern || tone.isValid() ? light : Theme::fill(true, true));
        painter->setPen(QPen(QBrush(ring), 7, Qt::SolidLine, Qt::RoundCap));
        painter->drawArc(circle, qRound((90 - from * 360) * 16), -qRound(qMin(span, qreal(1)) * 360 * 16));
    }
    if (!words.isEmpty())
    {
        QFont face = painter->font();
        face.setPixelSize(words.size() > 3 ? 22 : 31);
        face.setWeight(QFont::Bold);
        painter->setFont(face);
        painter->setPen(Qt::white);
        painter->drawText(circle, Qt::AlignCenter, words);
    }
    else if (span >= 1)
        VectorIcons::paint(painter, symbol, QRectF(111, 49, 38, 38), light);
    painter->restore();
}
void AccentCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    paintStage(&p, this, QRectF(rect()), 18, layoutDirection() == Qt::RightToLeft);
}
void SurfaceCard::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool dark = darkSurface(this);
    p.setPen(Qt::NoPen);
    p.setBrush(Theme::color("surface", dark));
    p.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 16, 16);
}
ProjectMenu::ProjectMenu(QWidget *parent) : QMenu(parent), m_highlightY(-1), m_slide(this, "highlightY", this)
{
    setMinimumWidth(240);
    setStyleSheet(Theme::tinted(QStringLiteral("QMenu{background:transparent;border:0;padding:14px;font-size:13px;font-"
                                 "weight:400;} QMenu::item{background:transparent;padding:11px 22px;} "
                                 "QMenu::separator{height:1px;background:%1;margin:5px 10px;}")
                      .arg(Theme::color("border", darkSurface(this)).name())));
    setWindowFlags(Qt::Popup | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    m_slide.setDuration(120);
    m_slide.setEasingCurve(QEasingCurve::OutCubic);
    connect(this, &QMenu::hovered, this,
            [this](QAction *action)
            {
                if (!action || !action->isEnabled() || action->isSeparator())
                    return;
                const qreal y = actionGeometry(action).top();
                m_slide.stop();
                if (m_highlightY < 0 || qApp->property("reduceMotion").toBool())
                {
                    setHighlightY(y);
                    return;
                }
                m_slide.setStartValue(m_highlightY);
                m_slide.setEndValue(y);
                m_slide.start();
            });
}
void ProjectMenu::showEvent(QShowEvent *event)
{
    QMenu::showEvent(event);
    if (!parentWidget())
        return;
    const QRect bounds = QApplication::desktop()->availableGeometry(this).intersected(
        parentWidget()->window()->frameGeometry().adjusted(10, 10, -10, -10));
    if (bounds.isEmpty())
        return;
    move(qBound(bounds.left(), x(), qMax(bounds.left(), bounds.right() - width() + 1)),
         qBound(bounds.top(), y(), qMax(bounds.top(), bounds.bottom() - height() + 1)));
}
void ProjectMenu::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool dark = darkSurface(this);
    const QRectF face = QRectF(rect()).adjusted(6.5, 6.5, -6.5, -8.5);
    paintPopupShadow(&p, face, popupRadius, dark);
    p.setPen(Qt::NoPen);
    p.setBrush(popupColor(dark));
    p.drawRoundedRect(face, popupRadius, popupRadius);
    QAction *active = activeAction();
    if (active && active->isEnabled() && !active->isSeparator())
    {
        QRectF target = actionGeometry(active).adjusted(4, 1, -4, -1);
        if (m_highlightY >= 0)
            target.moveTop(m_highlightY + 1);
        p.setPen(Qt::NoPen);
        p.setBrush(popupItemColor(dark, true));
        p.drawRoundedRect(target, popupItemRadius, popupItemRadius);
    }
    for (QAction *action : actions())
    {
        if (!action->isVisible())
            continue;
        const QRect area = actionGeometry(action);
        if (action->isSeparator())
        {
            p.setPen(Theme::color("border", dark));
            p.drawLine(area.left() + 10, area.center().y(), area.right() - 10, area.center().y());
            continue;
        }
        QFont face = font();
        face.setFamily(UiFont::family());
        face.setStyleHint(QFont::SansSerif);
        face.setStyleStrategy(QFont::PreferAntialias);
        p.setFont(face);
        p.setPen(Theme::color(action->isEnabled() ? "text" : "muted", dark));
        p.setOpacity(action->isEnabled() ? 1 : .6);
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        QRect label = area.adjusted(22, 0, -22, 0);
        const QString text = action->text().section(QLatin1Char('\t'), 0, 0).remove(QLatin1Char('&'));
        const QString shortcut = action->text().contains(QLatin1Char('\t'))
                                     ? action->text().section(QLatin1Char('\t'), 1)
                                     : action->shortcut().toString(QKeySequence::NativeText);
        if (!shortcut.isEmpty())
        {
            const int reserve = p.fontMetrics().width(shortcut) + 24;
            QRect key = label;
            if (rtl)
            {
                label.adjust(reserve, 0, 0, 0);
                key.setRight(label.left() - 12);
            }
            else
            {
                label.adjust(0, 0, -reserve, 0);
                key.setLeft(label.right() + 12);
            }
            p.save();
            p.setPen(Theme::color("muted", dark));
            p.drawText(key, Qt::AlignAbsolute | (rtl ? Qt::AlignLeft : Qt::AlignRight) | Qt::AlignVCenter,
                       shortcut);
            p.restore();
        }
        p.drawText(label, Qt::AlignAbsolute | (rtl ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignVCenter,
                   text);
        if (action->isCheckable() && action->isChecked())
            VectorIcons::paint(
                &p, QStringLiteral("check"),
                QRectF(rtl ? area.right() - 19 : area.left() + 3, area.center().y() - 7, 14, 14),
                Theme::tint(QColor("#00A99E")));
    }
}
// A few translucent rounded layers in a reserved gutter; no live blur or graphics effect.
void paintPopupShadow(QPainter *painter, const QRectF &face, qreal radius, bool dark)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setPen(Qt::NoPen);
    for (int spread = 6; spread >= 1; --spread)
    {
        painter->setBrush(QColor(0, 0, 0, dark ? 9 : 5));
        painter->drawRoundedRect(face.translated(0, 1).adjusted(-spread, -spread, spread, spread),
                                 radius + spread, radius + spread);
    }
    painter->restore();
}
RoundedPanel::RoundedPanel(QWidget *p) : QWidget(p)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setContentsMargins(6, 6, 6, 8);
}
void RoundedPanel::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF face = QRectF(contentsRect()).adjusted(.5, .5, -.5, -.5);
    paintPopupShadow(&p, face, popupRadius, darkSurface(this));
    p.setPen(Qt::NoPen);
    p.setBrush(popupColor(darkSurface(this)));
    p.drawRoundedRect(face, popupRadius, popupRadius);
}
RoundedDialog::RoundedDialog(QWidget *p) : QDialog(p, Qt::Dialog | Qt::FramelessWindowHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setContentsMargins(6, 6, 6, 8);
    setModal(true);
}
void RoundedDialog::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF face = QRectF(contentsRect());
    paintPopupShadow(&p, face, 22, darkSurface(this));
    QPainterPath frame;
    frame.addRoundedRect(face, 22, 22);
    p.setPen(Qt::NoPen);
    QWidget *header = findChild<QWidget *>(QStringLiteral("dialogHeader"));
    if (header)
    {
        const QRect bar = header->geometry();
        p.save();
        p.setClipRect(QRect(0, bar.bottom() + 1, width(), height() - bar.height()));
        p.setBrush(Theme::color("background", darkSurface(this)));
        p.drawPath(frame);
        p.restore();
        QLinearGradient g(0, 0, width(), 0);
        const bool modern = Theme::modern(), dark = darkSurface(this);
        g.setColorAt(0, modern ? Theme::color("headerStart") : Theme::frameColor(dark));
        g.setColorAt(1, modern ? Theme::color("headerEnd") : Theme::frameColor(dark));
        p.save();
        p.setClipRect(bar);
        p.setBrush(g);
        p.drawPath(frame);
        p.restore();
    }
    else
    {
        p.setBrush(Theme::color("background", darkSurface(this)));
        p.drawPath(frame);
    }
}
void RoundedDialog::showEvent(QShowEvent *e)
{
    QDialog::showEvent(e);
    if (qApp->property("reduceMotion").toBool())
        return;
    QPropertyAnimation *fade = new QPropertyAnimation(this, "windowOpacity", this);
    fade->setDuration(180);
    fade->setStartValue(.0);
    fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::OutCubic);
    fade->start(QAbstractAnimation::DeleteWhenStopped);
}
HoverSurface::HoverSurface(QWidget *p) : QWidget(p), m_amount(0), m_animation(this, "amount", this)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);
    setAttribute(Qt::WA_NoSystemBackground);
    setObjectName(QStringLiteral("motionHighlight"));
    m_animation.setDuration(180);
    m_animation.setEasingCurve(QEasingCurve::OutCubic);
    setGeometry(p->rect());
    show();
}
void HoverSurface::transition(bool entered)
{
    m_animation.stop();
    if (qApp->property("reduceMotion").toBool())
    {
        setAmount(entered ? 1 : 0);
        return;
    }
    m_animation.setStartValue(m_amount);
    m_animation.setEndValue(entered ? 1.0 : 0.0);
    m_animation.start();
}
void HoverSurface::paintEvent(QPaintEvent *)
{
    if (m_amount < .001)
        return;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool close = parentWidget()->objectName().contains(QStringLiteral("Close"), Qt::CaseInsensitive);
    const QColor tint = close ? QColor("#E24F65") : Theme::tint(QColor("#00B7AB"));
    QColor fill = tint;
    fill.setAlpha(qRound((close ? 60 : 11) * m_amount));
    p.setBrush(fill);
    p.setPen(Qt::NoPen);
    QRectF area = QRectF(rect()).adjusted(1, 1, -1, -1);
    if (QCheckBox *check = qobject_cast<QCheckBox *>(parentWidget()))
    {
        QStyleOptionButton option;
        option.initFrom(check);
        option.text = check->text();
        area = check->style()
                   ->subElementRect(QStyle::SE_CheckBoxIndicator, &option, check)
                   .adjusted(-2, -2, 2, 2);
    }
    p.drawRoundedRect(area, 5, 5);
}
static bool textContextMenu(QWidget *widget, QContextMenuEvent *event)
{
    if (!widget || widget->contextMenuPolicy() != Qt::DefaultContextMenu)
        return false;
    if (widget->parentWidget() && (qobject_cast<QTextEdit *>(widget->parentWidget()) ||
                                   qobject_cast<QPlainTextEdit *>(widget->parentWidget())))
        widget = widget->parentWidget();
    QScopedPointer<QMenu> standard;
    QLabel *label = qobject_cast<QLabel *>(widget);
    if (QLineEdit *edit = qobject_cast<QLineEdit *>(widget))
        standard.reset(edit->createStandardContextMenu());
    else if (QTextEdit *edit = qobject_cast<QTextEdit *>(widget))
        standard.reset(edit->createStandardContextMenu());
    else if (QPlainTextEdit *edit = qobject_cast<QPlainTextEdit *>(widget))
        standard.reset(edit->createStandardContextMenu());
    else if (!label ||
             !(label->textInteractionFlags() & (Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard)))
        return false;
    ProjectMenu menu(widget);
    menu.setObjectName(QStringLiteral("textContextMenu"));
    menu.setLayoutDirection(UiLanguage::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    if (standard)
    {
        for (QAction *action : standard->actions())
        {
            const QString original = action->text(),
                          name = original.section(QLatin1Char('\t'), 0, 0).remove(QLatin1Char('&'));
            const QStringList keys = QStringList() << QStringLiteral("Undo") << QStringLiteral("Redo")
                                                   << QStringLiteral("Cut") << QStringLiteral("Copy")
                                                   << QStringLiteral("Paste") << QStringLiteral("Delete")
                                                   << QStringLiteral("Select all");
            for (const QString &key : keys)
                if (name.compare(key, Qt::CaseInsensitive) == 0)
                {
                    action->setText(UiLanguage::text(key) +
                                    (original.contains(QLatin1Char('\t'))
                                         ? QLatin1Char('\t') + original.section(QLatin1Char('\t'), 1)
                                         : QString()));
                    break;
                }
            menu.addAction(action);
        }
    }
    else
    {
        QAction *copy = menu.addAction(UiLanguage::text(QStringLiteral("Copy"), QString::fromUtf8("نسخ")));
        copy->setShortcut(QKeySequence::Copy);
        copy->setEnabled(!label->text().isEmpty());
        QObject::connect(copy, &QAction::triggered, label,
                         [label]()
                         {
                             QString value = label->hasSelectedText() ? label->selectedText() : label->text();
                             value.remove(QChar(0x202a));
                             value.remove(QChar(0x202c));
                             qApp->clipboard()->setText(value);
                         });
        menu.addSeparator();
        QAction *all =
            menu.addAction(UiLanguage::text(QStringLiteral("Select all"), QString::fromUtf8("تحديد الكل")));
        all->setShortcut(QKeySequence::SelectAll);
        all->setEnabled(!label->text().isEmpty());
        QObject::connect(all, &QAction::triggered, label,
                         [label]() { label->setSelection(0, label->text().size()); });
    }
    menu.exec(event->globalPos());
    event->accept();
    return true;
}
class RoundedScrollBar : public QScrollBar
{
  public:
    RoundedScrollBar(Qt::Orientation orientation, QWidget *parent) : QScrollBar(orientation, parent)
    {
        setProperty("paintedScroll", true);
        setMouseTracking(true);
    }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QStyleOptionSlider option;
        initStyleOption(&option);
        if (maximum() <= minimum())
            return;
        const QRect thumb =
            style()->subControlRect(QStyle::CC_ScrollBar, &option, QStyle::SC_ScrollBarSlider, this);
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(thumb.contains(mapFromGlobal(QCursor::pos()))
                             ? Theme::color("link", darkSurface(this))
                             : Theme::color("scrollbar", darkSurface(this)));
        if (window()->property("readOnlyPreview").toBool() && property("paintedThumb").toRect() != thumb)
            setProperty("paintedThumb", thumb);
        const QRectF face = QRectF(thumb).adjusted(2, 2, -2, -2);
        painter.drawRoundedRect(face, qMin(face.width(), face.height()) / 2,
                                qMin(face.width(), face.height()) / 2);
    }
};
class ProjectTip : public RoundedPanel
{
  public:
    explicit ProjectTip(QWidget *owner, const QString &text, const QPoint &position) : RoundedPanel(owner)
    {
        setObjectName(QStringLiteral("projectTooltip"));
        setProperty("tipText", text);
        setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
        setAttribute(Qt::WA_ShowWithoutActivating);
        setProperty("darkMode", Theme::isDark(owner));
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(18, 14, 18, 16);
        auto label = new QLabel(text, this);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        label->setMaximumWidth(310);
        label->setStyleSheet(Theme::tinted(
            QStringLiteral("color:%1;font-size:12px;background:transparent;border:0;padding:0;")
                .arg(Theme::color("text", Theme::isDark(owner)).name())));
        label->ensurePolished();
        label->setMinimumWidth(qMin(310, label->fontMetrics().width(text) + 4));
        layout->addWidget(label);
        adjustSize();
        QRect screen = QApplication::desktop()->availableGeometry(owner).intersected(
            owner->window()->frameGeometry().adjusted(10, 10, -10, -10));
        if (screen.isEmpty())
            screen = QApplication::desktop()->availableGeometry(owner);
        setMaximumSize(screen.size());
        QPoint point = position + QPoint(14, 20);
        point.setX(qBound(screen.left() + 4, point.x(), screen.right() - width() - 4));
        if (point.y() + height() > screen.bottom() - 4)
            point.setY(position.y() - height() - 8);
        point.setY(
            qBound(screen.top() + 4, point.y(), qMax(screen.top() + 4, screen.bottom() - height() - 4)));
        move(point);
        QTimer::singleShot(7000, this, &QWidget::close);
    }
};
class InterfaceMotion : public QObject
{
    QPointer<ProjectTip> tip;
    QElapsedTimer lastClick;

  public:
    explicit InterfaceMotion(QObject *p) : QObject(p) {}
    bool showTip(QWidget *owner,const QString &text,const QPoint &position) {
        if(!owner || text.isEmpty())return false;
        if(lastClick.isValid() && lastClick.elapsed()<900)return true;
        if(tip && tip->isVisible() && tip->parentWidget()==owner && tip->property("tipText").toString()==text)return true;
        if(tip)delete tip.data();
        QToolTip::hideText();tip=new ProjectTip(owner,text,position);tip->show();return true;
    }
    bool eventFilter(QObject *object, QEvent *event) Q_DECL_OVERRIDE
    {
        if (event->type() == QEvent::ToolTip)
        {
            if (QWidget *owner = qobject_cast<QWidget *>(object))
            {
                if (!owner->toolTip().isEmpty())
                {
                    auto help = static_cast<QHelpEvent *>(event);
                    showTip(owner,owner->toolTip(),help->globalPos());
                    event->accept();
                    return true;
                }
            }
        }
        if (event->type() == QEvent::MouseButtonPress)
            lastClick.restart();
        if (event->type() == QEvent::Leave || event->type() == QEvent::MouseButtonPress ||
            event->type() == QEvent::Wheel)
        {
            if (tip)
                tip->hide();
        }
        if (event->type() == QEvent::Polish)
        {
            if (QLabel *tip = qobject_cast<QLabel *>(object))
                if (tip->windowType() == Qt::ToolTip)
                {
                    tip->setMaximumWidth(360);
                    tip->setWordWrap(true);
                    tip->setStyleSheet(Theme::tinted(
                        QStringLiteral("QLabel{font-size:12px;padding:7px 10px;border-radius:8px;}")));
                }
        }
        // An empty field follows the keyboard language; its hint must follow the language of the window.
        if (event->type() == QEvent::Show)
            if (auto field = qobject_cast<QLineEdit *>(object))
                if (field->placeholderText().isRightToLeft() && (field->text().isEmpty() || field->text().isRightToLeft()))
                    field->setAlignment(Qt::AlignRight | Qt::AlignAbsolute | Qt::AlignVCenter);
        if (event->type() == QEvent::Polish)
        {
            if (auto area = qobject_cast<QAbstractScrollArea *>(object))
            {
                if (!area->verticalScrollBar()->property("paintedScroll").toBool())
                    area->setVerticalScrollBar(new RoundedScrollBar(Qt::Vertical, area));
                if (!area->horizontalScrollBar()->property("paintedScroll").toBool())
                    area->setHorizontalScrollBar(new RoundedScrollBar(Qt::Horizontal, area));
            }
        }
        if (QScrollBar *scroll = qobject_cast<QScrollBar *>(object))
        {
            if (scroll->property("paintedScroll").toBool())
                return false;
            if (event->type() == QEvent::Polish)
            {
                scroll->setAttribute(Qt::WA_OpaquePaintEvent, false);
                scroll->setAutoFillBackground(false);
            }
            if (event->type() == QEvent::Paint)
            {
                if (scroll->maximum() > scroll->minimum())
                {
                    QStyleOptionSlider option;
                    option.initFrom(scroll);
                    option.orientation = scroll->orientation();
                    option.minimum = scroll->minimum();
                    option.maximum = scroll->maximum();
                    option.sliderPosition = scroll->sliderPosition();
                    option.sliderValue = scroll->value();
                    option.pageStep = scroll->pageStep();
                    option.singleStep = scroll->singleStep();
                    option.upsideDown =
                        scroll->invertedAppearance() ^ (scroll->orientation() == Qt::Horizontal &&
                                                        scroll->layoutDirection() == Qt::RightToLeft);
                    option.direction = Qt::LeftToRight;
                    if (scroll->orientation() == Qt::Horizontal)
                        option.state |= QStyle::State_Horizontal;
                    const QRect thumb = scroll->style()->subControlRect(QStyle::CC_ScrollBar, &option,
                                                                        QStyle::SC_ScrollBarSlider, scroll);
                    QPainter painter(scroll);
                    painter.setRenderHint(QPainter::Antialiasing);
                    painter.setPen(Qt::NoPen);
                    painter.setBrush(thumb.contains(scroll->mapFromGlobal(QCursor::pos()))
                                         ? Theme::color("link", darkSurface(scroll))
                                         : Theme::color("scrollbar", darkSurface(scroll)));
                    const QRectF shape = QRectF(thumb).adjusted(1, 1, -1, -1);
                    painter.drawRoundedRect(shape, qMin(shape.width(), shape.height()) / 2,
                                            qMin(shape.width(), shape.height()) / 2);
                }
                return true;
            }
        }
        if (event->type() == QEvent::ContextMenu)
        {
            QWidget *widget = qobject_cast<QWidget *>(object);
            if (widget && textContextMenu(widget, static_cast<QContextMenuEvent *>(event)))
                return true;
        }
        if (QAbstractButton *action = qobject_cast<QAbstractButton *>(object))
            if (event->type() == QEvent::Polish || event->type() == QEvent::EnabledChange)
                action->setCursor(action->isEnabled() ? Qt::PointingHandCursor : Qt::ArrowCursor);
        if (event->type() == QEvent::Polish || event->type() == QEvent::EnabledChange)
        {
            QWidget *interactive = qobject_cast<QComboBox *>(object);
            if (!interactive)
                interactive = qobject_cast<QTabBar *>(object);
            if (interactive)
                interactive->setCursor(interactive->isEnabled() ? Qt::PointingHandCursor : Qt::ArrowCursor);
        }
        return false;
    }
};
static QPointer<InterfaceMotion> interfaceMotion;
void installInterfaceMotion() {
    if(interfaceMotion)return;
    interfaceMotion=new InterfaceMotion(qApp);qApp->installEventFilter(interfaceMotion);
}
bool showProjectToolTip(QWidget *owner,const QString &text,const QPoint &position) {
    return interfaceMotion && interfaceMotion->showTip(owner,text,position);
}
bool projectMessage(QWidget *parent, const QString &title, const QString &message, bool question, bool arabic)
{
    arabic = arabic || UiLanguage::isRtl();
    RoundedDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("projectDialog"));
    dialog.setWindowTitle(title);
    dialog.setLayoutDirection(arabic ? Qt::RightToLeft : Qt::LeftToRight);
    dialog.setStyleSheet(Theme::styleSheet(darkSurface(parent)));
    dialog.setMinimumWidth(480);
    dialog.setMaximumWidth(560);
    QVBoxLayout *frame = new QVBoxLayout(&dialog);
    frame->setContentsMargins(0, 0, 0, 0);
    frame->setSpacing(0);
    frame->addWidget(new DialogHeader(title, question ? QStringLiteral("shield") : QStringLiteral("info"),
                                      &dialog, arabic));
    QWidget *content = new QWidget(&dialog);
    QVBoxLayout *layout = new QVBoxLayout(content);
    layout->setContentsMargins(26, 23, 26, 23);
    layout->setSpacing(18);
    QLabel *brand = new QLabel(arabic ? QString::fromUtf8("درايفر باك مودرن · واجهة طارق صادق")
                                      : QStringLiteral("DriverPack Modern · UI by Tarek Sadek"),
                               content);
    brand->setObjectName(QStringLiteral("detailHeading"));
    brand->setStyleSheet(QStringLiteral("color:%1;").arg(Theme::color("link", darkSurface(parent)).name()));
    brand->setProperty("skipTranslation", true);
    brand->setAlignment(Qt::AlignAbsolute | (arabic ? Qt::AlignRight : Qt::AlignLeft));
    layout->addWidget(brand);
    QLabel *body = new QLabel(message, content);
    body->setObjectName(QStringLiteral("bodyText"));
    body->setWordWrap(true);
    body->setTextFormat(Qt::PlainText);
    body->setAlignment(Qt::AlignAbsolute | (arabic ? Qt::AlignRight : Qt::AlignLeft) | Qt::AlignTop);
    body->setMinimumWidth(420);
    if (message.size() > 500 || message.count(QLatin1Char('\n')) > 6)
    {
        QScrollArea *scroll = new PageScroll(content);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidget(body);
        scroll->setMinimumHeight(180);
        scroll->setMaximumHeight(320);
        layout->addWidget(scroll);
    }
    else
        layout->addWidget(body);
    QHBoxLayout *actions = new QHBoxLayout;
    actions->setSpacing(10);
    actions->addStretch();
    if (question)
    {
        QPushButton *cancel =
            new ActionButton(arabic ? QString::fromUtf8("إلغاء") : QStringLiteral("Cancel"), content);
        cancel->setObjectName(QStringLiteral("outlineButton"));
        cancel->setDefault(true);
        cancel->setFocus();
        actions->addWidget(cancel);
        QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    }
    QPushButton *accept =
        new ActionButton(arabic ? (question ? QString::fromUtf8("متابعة") : QString::fromUtf8("حسنًا"))
                                : (question ? QStringLiteral("Continue") : QStringLiteral("OK")),
                         content);
    accept->setObjectName(QStringLiteral("primaryButton"));
    accept->setDefault(!question);
    actions->addWidget(accept);
    QObject::connect(accept, &QPushButton::clicked, &dialog, &QDialog::accept);
    for (auto button : content->findChildren<ActionButton *>())
    {
        button->setStyleSheet(QStringLiteral("font-size:14px;font-weight:700;"));
        button->setFixedHeight(44);
        button->setMinimumWidth(130);
    }
    layout->addLayout(actions);
    frame->addWidget(content);
    return dialog.exec() == QDialog::Accepted;
}
