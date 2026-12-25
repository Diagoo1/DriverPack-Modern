// SPDX-License-Identifier: GPL-3.0-or-later
#include "shell_frame.h"
#include "appearance.h"
#include "motion.h"
#include "sidebar.h"
#include "theme.h"
#include <QApplication>
#include <QPainter>
#include <QPainterPath>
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
                           m_after = picture(source, rect());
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
// Two pictures of the page, before and after its width changed, held at the edge of the menu.
class SlidePictures : public QWidget
{
  public:
    explicit SlidePictures(QWidget *parent) : QWidget(parent)
    {
        setAttribute(Qt::WA_OpaquePaintEvent);
        hide();
    }
    QPixmap before, after;
    int edge = 0;
    qreal at = 0;

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        painter.fillRect(rect(), Theme::color("background", Theme::isDark(this)));
        auto draw = [&](const QPixmap &image, qreal opacity)
        {
            if (image.isNull() || opacity <= 0)
                return;
            const int wide = qRound(image.width() / image.devicePixelRatio());
            painter.setOpacity(opacity);
            painter.drawPixmap(rtl ? width() - edge - wide : edge, 0, image);
        };
        draw(before, 1);
        draw(after, at);
    }
};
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
    : QWidget(parent), m_corner(new FrameCorner(this)), m_slide(new SlidePictures(this)), m_move(this)
{
    m_move.setDuration(260);
    m_move.setEasingCurve(QEasingCurve::InOutCubic);
    connect(&m_move, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) { placeMenu(value.toReal()); });
    connect(&m_move, &QVariantAnimation::finished, this, [this]() { finish(); });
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
    auto pictures = static_cast<SlidePictures *>(m_slide);
    if (pictures->isVisible())
    {
        const qreal from = m_move.startValue().toReal(), to = m_move.endValue().toReal();
        pictures->edge = wide;
        pictures->at = qFuzzyCompare(from, to) ? 1 : (spread - from) / (to - from);
        pictures->update();
    }
}
void ShellFrame::place()
{
    if (!m_side)
        return;
    if (isMoving())
        m_move.stop();
    finish();
    m_pages->setGeometry(pageArea(Sidebar::widthFor(m_side->isCollapsed() ? 0 : 1)));
    placeMenu(m_side->isCollapsed() ? 0 : 1);
}
void ShellFrame::finish()
{
    auto pictures = static_cast<SlidePictures *>(m_slide);
    pictures->hide();
    pictures->before = pictures->after = QPixmap();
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
    auto pictures = static_cast<SlidePictures *>(m_slide);
    const QRect target = pageArea(Sidebar::widthFor(to));
    if (isMoving())
    {
        // Half way back: the two pictures change places.
        m_move.stop();
        qSwap(pictures->before, pictures->after);
        m_pages->setGeometry(target);
    }
    else
    {
        pictures->before = Curtain::picture(m_pages, m_pages->rect());
        pictures->setGeometry(rect());
        pictures->edge = m_side->width();
        pictures->at = 0;
        pictures->show();
        pictures->raise();
        m_corner->raise();
        m_side->raise();
        m_pages->setGeometry(target);
        // The page settles behind its picture, before the movement starts.
        for (int pass = 0; pass < 4; ++pass)
            QCoreApplication::sendPostedEvents(0, QEvent::LayoutRequest);
        pictures->after = Curtain::picture(m_pages, m_pages->rect());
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
