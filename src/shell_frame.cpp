// SPDX-License-Identifier: GPL-3.0-or-later
#include "shell_frame.h"
#include "appearance.h"
#include "motion.h"
#include "sidebar.h"
#include "steady_words.h"
#include "theme.h"
#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QScrollArea>
#include <QScrollBar>
#include <QTimer>
#include <QtMath>

QPixmap Curtain::picture(QWidget *widget, const QRect &area)
{
    const qreal dpr = widget->devicePixelRatioF();
    QPixmap image(QSize(qCeil(area.width() * dpr), qCeil(area.height() * dpr)));
    image.setDevicePixelRatio(dpr);
    image.fill(Theme::color("background", Theme::isDark(widget)));
    // Only what stands on the page; its ground is already there.
    widget->render(&image, QPoint(), QRegion(area), QWidget::DrawChildren);
    return image;
}
Curtain::Curtain(QWidget *host) : QWidget(host), m_move(this)
{
    setObjectName(QStringLiteral("curtain"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_move.setDuration(210);
    m_move.setStartValue(0.);
    m_move.setEndValue(1.);
    m_move.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_move, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value)
            {
                m_at = value.toReal();
                update();
            });
    connect(&m_move, &QVariantAnimation::finished, this,
            [this]() { leave(); });
}
void Curtain::leave()
{
    hide();
    deleteLater();
    if (done)
        done();
    done = nullptr;
}
Curtain *Curtain::holding(QWidget *host, const QRect &area, const QPixmap &before)
{
    auto curtain = new Curtain(host);
    curtain->m_before = before;
    curtain->m_loose = true;
    curtain->setGeometry(area);
    curtain->show();
    curtain->raise();
    return curtain;
}
Curtain *Curtain::over(QWidget *host, const QRect &area)
{
    if (!Motion::allowed() || !host->isVisible() || host->window()->isMinimized() || area.isEmpty())
        return 0;
    // A curtain that is still moving belongs to the picture, so a quick second click never jumps.
    const QPixmap now = picture(host, area);
    for (QObject *child : host->children())
        if (auto old = dynamic_cast<Curtain *>(child))
        {
            old->hide();
            old->deleteLater();
        }
    auto curtain = new Curtain(host);
    curtain->m_before = now;
    curtain->setGeometry(area);
    curtain->show();
    curtain->raise();
    return curtain;
}
void Curtain::reveal(QWidget *page, int rise) { reveal(page, QPoint(0, rise)); }
void Curtain::reveal(QWidget *page, const QPoint &from)
{
    m_from = from;
    QPointer<QWidget> source(page);
    QTimer::singleShot(30, this,
                       [this, source]()
                       {
                           if (!source || !source->isVisible() || (!m_loose && source->size() != size()))
                           {
                               leave();
                               return;
                           }
                           // It must not be a part of its own picture.
                           const bool inside = source->isAncestorOf(this);
                           if (inside)
                               hide();
                           m_after = picture(source, source == parentWidget() ? geometry() : rect());
                           if (inside)
                           {
                               show();
                               raise();
                           }
                           m_move.start();
                       });
}
void Curtain::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.fillRect(rect(), Theme::color("background", Theme::isDark(this)));
    // The old page stays under the new one, so what they share never dims for a moment.
    painter.drawPixmap(0, 0, m_before);
    if (!m_after.isNull() && m_at > 0)
    {
        painter.setOpacity(m_at);
        painter.drawPixmap(QPoint(qRound((1 - m_at) * m_from.x()), qRound((1 - m_at) * m_from.y())), m_after);
    }
}
namespace
{
enum { CornerRadius = 18 };
// The page meets the coloured frame with a round corner.
class FrameCorner : public QWidget
{
  public:
    explicit FrameCorner(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        resize(CornerRadius, CornerRadius);
    }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        QPainterPath all, page;
        all.addRect(QRectF(rect()));
        page.addEllipse(QRectF(rtl ? -CornerRadius : 0, 0, 2 * CornerRadius, 2 * CornerRadius));
        painter.fillPath(all.subtracted(page), frameBrush(this));
    }
};
} // namespace
ShellFrame::ShellFrame(QWidget *parent)
    : QWidget(parent), m_corner(new FrameCorner(this)), m_move(this), m_words(new SteadyWords(this))
{
    m_move.setDuration(260);
    m_move.setEasingCurve(QEasingCurve::InOutCubic);
    connect(&m_move, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value)
            {
                placeMenu(value.toReal());
                m_words->move(value.toReal());
                placePage(m_side->width());
            });
    connect(&m_move, &QVariantAnimation::finished, this,
            [this]()
            {
                m_words->release();
                for (int round = 0; round < 2; ++round)
                    placePage(m_side->width());
            });
}
void ShellFrame::setParts(Sidebar *side, QWidget *pages)
{
    m_side = side;
    m_pages = pages;
    m_pages->lower();
    m_corner->raise();
    m_side->raise();
    place();
}
QRect ShellFrame::pageArea(int menu) const
{
    return QRect(layoutDirection() == Qt::RightToLeft ? 0 : menu, 0, qMax(0, width() - menu), height());
}
void ShellFrame::placeMenu(qreal spread)
{
    const int wide = Sidebar::widthFor(spread);
    const bool rtl = layoutDirection() == Qt::RightToLeft;
    m_side->setSpread(spread);
    m_side->setGeometry(rtl ? width() - wide : 0, 0, wide, height());
    m_corner->move(rtl ? width() - wide - CornerRadius : wide, 0);
}
// The page is laid out for the width it really has, so what stands at its far edge never moves.
void ShellFrame::placePage(int menu)
{
    m_pages->setGeometry(pageArea(menu));
    // Heights that follow the width settle before anything is painted.
    for (int pass = 0; pass < 3; ++pass)
        QCoreApplication::sendPostedEvents(0, QEvent::LayoutRequest);
}
void ShellFrame::place()
{
    if (!m_side)
        return;
    if (isMoving())
        m_move.stop();
    m_words->release();
    m_pages->setGeometry(pageArea(Sidebar::widthFor(m_side->isCollapsed() ? 0 : 1)));
    placeMenu(m_side->isCollapsed() ? 0 : 1);
}
void ShellFrame::setCollapsed(bool collapsed, bool animated)
{
    const qreal from = m_side->spread(), to = collapsed ? 0 : 1;
    m_side->setCollapsed(collapsed);
    if (!animated || !Motion::allowed() || !isVisible())
    {
        place();
        return;
    }
    m_move.stop();
    // A second click on the way back keeps the forms that are already there.
    if (!m_words->isHolding())
    {
        QVector<QPair<QScrollBar *, int>> places;
        for (auto area : m_pages->findChildren<QScrollArea *>())
            places << qMakePair(area->verticalScrollBar(), area->verticalScrollBar()->value());
        m_words->hold(m_pages, from > .5, [this](int end) { placePage(Sidebar::widthFor(end)); });
        placePage(m_side->width());
        for (const auto &place : places)
            place.first->setValue(place.second);
    }
    m_move.setStartValue(from);
    m_move.setEndValue(to);
    m_move.start();
}
Curtain *ShellFrame::cover()
{
    if (isMoving())
        place();
    // The corner stays live above the picture; inside it as well, its soft edge would darken for a moment.
    m_corner->hide();
    Curtain *curtain = Curtain::over(this, m_pages->geometry());
    m_corner->show();
    m_corner->raise();
    m_side->raise();
    return curtain;
}
void ShellFrame::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    place();
}
void ShellFrame::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::LayoutDirectionChange)
        place();
}
