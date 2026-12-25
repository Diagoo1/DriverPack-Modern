// SPDX-License-Identifier: GPL-3.0-or-later
#include "opening_scene.h"
#include "appearance.h"
#include "motion.h"
#include "theme.h"
#include "ui_font.h"
#include "vector_icons.h"
#include <QPainter>
#include <QPaintEvent>
#include <QtMath>

static QPixmap canvas(const QWidget *on, const QSize &size)
{
    const qreal dpr = on->devicePixelRatioF();
    QPixmap image(QSize(qCeil(size.width() * dpr), qCeil(size.height() * dpr)));
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    return image;
}
static QPixmap emblemPicture(const QWidget *on, int side)
{
    QPixmap logo(QStringLiteral(":/sdio/assets/driverpack-emblem.png"));
    const qreal dpr = on->devicePixelRatioF();
    logo = logo.scaled(qRound(side * dpr), qRound(side * dpr), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    logo.setDevicePixelRatio(dpr);
    return logo;
}

OpeningStage::OpeningStage(QWidget *parent) : QWidget(parent) { setAttribute(Qt::WA_OpaquePaintEvent); }
void OpeningStage::refresh()
{
    m_ground = QPixmap();
    update();
}
QPixmap OpeningStage::ground(const QRect &area)
{
    if (m_ground.isNull() || m_ground.size() != canvas(this, size()).size())
    {
        m_ground = canvas(this, size());
        QPainter painter(&m_ground);
        painter.fillRect(rect(), frameBrush(this));
        painter.setRenderHint(QPainter::Antialiasing);
        const bool modern = Theme::modern(), dark = Theme::isDark(this);
        paintWaves(&painter, QRectF(rect()), layoutDirection() == Qt::RightToLeft, modern ? Theme::color("accentSoft") : Theme::color("link", dark));
    }
    const qreal dpr = devicePixelRatioF();
    QPixmap part = m_ground.copy(QRectF(area.x() * dpr, area.y() * dpr, area.width() * dpr, area.height() * dpr).toRect());
    part.setDevicePixelRatio(dpr);
    return part;
}
void OpeningStage::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.drawPixmap(event->rect().topLeft(), ground(event->rect()));
}

OpeningArt::OpeningArt(QWidget *parent) : QWidget(parent), m_tick(this), m_fill(this)
{
    setObjectName(QStringLiteral("openingArt"));
    setFixedSize(Side, Side);
    m_tick.setInterval(33);
    connect(&m_tick, &QTimer::timeout, this,
            [this]()
            {
                if (!m_running || !isVisible() || !Motion::allowed())
                {
                    m_tick.stop();
                    return;
                }
                if (window()->isMinimized())
                    return;
                m_at += .02;
                if (m_at >= 1)
                    m_at -= 1;
                update();
            });
    m_fill.setEasingCurve(QEasingCurve::OutCubic);
    connect(&m_fill, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value)
            {
                m_span = value.toReal();
                update();
            });
}
void OpeningArt::spanTo(qreal value, int duration)
{
    m_fill.stop();
    if (!Motion::allowed() || !isVisible())
    {
        m_span = value;
        update();
        return;
    }
    m_fill.setDuration(duration);
    m_fill.setStartValue(m_span);
    m_fill.setEndValue(value);
    m_fill.start();
}
void OpeningArt::run()
{
    m_fill.stop();
    m_sign.clear();
    m_tone = QColor();
    m_known = false;
    m_running = true;
    m_span = .25;
    if (isVisible() && Motion::allowed())
        m_tick.start();
    update();
}
void OpeningArt::progress(qreal part)
{
    if (!m_running)
        return;
    const qreal wanted = qBound(.25, .25 + .7 * part, .95);
    if (m_known && wanted <= m_fill.endValue().toReal())
        return;
    m_known = true;
    spanTo(wanted, 260);
}
void OpeningArt::finish(bool moving)
{
    m_tick.stop();
    m_running = false;
    m_sign.clear();
    m_tone = QColor();
    if (moving)
        spanTo(1, 320);
    else
    {
        m_fill.stop();
        m_span = 1;
        update();
    }
}
void OpeningArt::mark(const QString &sign, const QColor &color)
{
    finish(false);
    m_sign = sign;
    m_tone = color;
    update();
}
void OpeningArt::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if (m_running && Motion::allowed())
        m_tick.start();
}
void OpeningArt::hideEvent(QHideEvent *event)
{
    m_tick.stop();
    QWidget::hideEvent(event);
}
void OpeningArt::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const bool dark = Theme::isDark(this), modern = Theme::modern();
    const QRectF circle = QRectF(rect()).adjusted(7, 7, -7, -7);
    const QColor tone = m_tone.isValid() ? m_tone : modern ? Theme::glow() : Theme::fill(false, dark);
    QColor track = Theme::frameInk(dark);
    track.setAlpha(modern ? 42 : 26);
    painter.setPen(QPen(track, 7));
    painter.drawEllipse(circle);
    if (m_span >= 1)
        painter.setPen(QPen(tone, 7));
    else
        painter.setPen(QPen(tone, 7, Qt::SolidLine, Qt::RoundCap));
    painter.drawArc(circle, qRound((90 - m_at * 360) * 16), -qRound(qMin(m_span, qreal(1)) * 360 * 16));
    if (m_bare)
        return;
    if (!m_sign.isEmpty())
        VectorIcons::paint(&painter, m_sign, QRectF(width() / 2. - 26, height() / 2. - 26, 52, 52), tone);
    else
    {
        static QPixmap logo;
        static qreal made = 0;
        if (made != devicePixelRatioF())
        {
            made = devicePixelRatioF();
            logo = emblemPicture(this, Emblem);
        }
        painter.drawPixmap(emblem().topLeft(), logo);
    }
}

enum { FindHeight = 32, FindGap = 8 };
OpeningFinds::OpeningFinds(QWidget *parent) : QWidget(parent), m_come(this)
{
    setObjectName(QStringLiteral("openingFinds"));
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    // The room is there from the start, so nothing moves when the names come.
    setFixedHeight(2 * FindHeight + FindGap);
    connect(&m_come, &QVariantAnimation::valueChanged, this, [this]() { update(); });
}
void OpeningFinds::show(const QStringList &names)
{
    m_come.stop();
    m_names = names;
    setAccessibleName(names.join(QStringLiteral(", ")));
    m_come.setStartValue(0.);
    m_come.setEndValue(qreal(names.size() + 1));
    m_come.setDuration(110 * (names.size() + 1));
    if (Motion::allowed() && isVisible())
        m_come.start();
    else
        m_come.setCurrentTime(m_come.duration());
    update();
}
void OpeningFinds::clear()
{
    m_come.stop();
    m_names.clear();
    update();
}
void OpeningFinds::paintEvent(QPaintEvent *)
{
    if (m_names.isEmpty())
        return;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const bool dark = Theme::isDark(this), modern = Theme::modern(), rtl = layoutDirection() == Qt::RightToLeft;
    QFont face = font();
    face.setFamily(UiFont::family());
    face.setPixelSize(13);
    painter.setFont(face);
    QVector<int> wide;
    int whole = -FindGap;
    for (const QString &name : m_names)
    {
        wide << painter.fontMetrics().width(name) + 28;
        whole += wide.last() + FindGap;
    }
    // Two lines share the names evenly when one is too short for them.
    const int lines = whole > width() ? 2 : 1, first = lines == 1 ? m_names.size() : (m_names.size() + 1) / 2;
    const qreal come = m_come.state() == QAbstractAnimation::Running ? m_come.currentValue().toReal() : m_names.size() + 1;
    for (int line = 0; line < lines; ++line)
    {
        const int from = line ? first : 0, to = line ? m_names.size() : first;
        int length = -FindGap;
        for (int i = from; i < to; ++i)
            length += wide[i] + FindGap;
        int x = (width() - length) / 2;
        for (int i = from; i < to; ++i)
        {
            const qreal here = qBound(0., come - i, 1.);
            const QRectF pill(rtl ? width() - x - wide[i] : x, line * (FindHeight + FindGap) + (1 - here) * 5, wide[i], FindHeight);
            painter.setOpacity(here);
            painter.setPen(Qt::NoPen);
            painter.setBrush(modern ? QColor(255, 255, 255, 34) : Theme::color("surface", dark));
            painter.drawRoundedRect(pill, FindHeight / 2., FindHeight / 2.);
            painter.setPen(Theme::frameInk(dark));
            painter.drawText(pill, Qt::AlignCenter, m_names[i]);
            x += wide[i] + FindGap;
        }
    }
}

OpeningMove::OpeningMove(QWidget *window) : QWidget(window), m_move(this)
{
    setObjectName(QStringLiteral("openingMove"));
    setAttribute(Qt::WA_OpaquePaintEvent);
    m_move.setDuration(480);
    m_move.setStartValue(0.);
    m_move.setEndValue(1.);
    m_move.setEasingCurve(QEasingCurve::InOutCubic);
    connect(&m_move, &QVariantAnimation::valueChanged, this,
            [this](const QVariant &value)
            {
                m_at = value.toReal();
                update();
            });
    connect(&m_move, &QVariantAnimation::finished, this, [this]() { leave(); });
}
void OpeningMove::leave()
{
    hide();
    deleteLater();
    if (done)
        done();
    done = nullptr;
}
OpeningMove *OpeningMove::over(QWidget *window, OpeningStage *stage, OpeningArt *art, QWidget *name)
{
    if (!Motion::allowed() || !window->isVisible() || window->isMinimized() || !stage->isVisible())
        return 0;
    auto move = new OpeningMove(window);
    const QPoint at = stage->mapTo(window, QPoint());
    move->m_ground = canvas(window, window->size());
    {
        QPainter painter(&move->m_ground);
        painter.fillRect(window->rect(), frameBrush(window));
        painter.drawPixmap(at, stage->ground(stage->rect()));
    }
    // Everything that fades away stands in the middle; only that part is blended on every step.
    QRect words;
    for (QObject *child : stage->children())
        if (auto part = qobject_cast<QWidget *>(child))
            if (part->isVisible())
                words |= part->geometry();
    Flight emblem, title;
    emblem.from = QRectF(art->mapTo(window, art->emblem().topLeft()), art->emblem().size());
    emblem.picture = emblemPicture(window, OpeningArt::Emblem);
    title.from = QRectF(name->mapTo(window, QPoint()), name->size());
    title.picture = canvas(window, name->size());
    name->render(&title.picture, QPoint(), QRegion(), QWidget::DrawChildren);
    move->m_flights << emblem << title;
    art->setBare(true);
    move->m_words = canvas(window, words.size());
    {
        QPainter painter(&move->m_words);
        for (QObject *child : stage->children())
            if (auto part = qobject_cast<QWidget *>(child))
                if (part->isVisible() && part != name)
                    part->render(&painter, part->pos() - words.topLeft(), QRegion(), QWidget::DrawChildren);
    }
    art->setBare(false);
    move->m_wordsAt = words.translated(at);
    move->setGeometry(window->rect());
    move->show();
    move->raise();
    return move;
}
void OpeningMove::reveal(const QRect &page, const QRect &emblem, const QRect &name)
{
    // The page gets a moment to finish its layout; until then the scene stands still.
    QTimer::singleShot(40, this,
                       [this, page, emblem, name]()
                       {
                           QWidget *host = parentWidget();
                           if (size() != host->size())
                           {
                               leave();
                               return;
                           }
                           m_page = page;
                           m_flights[0].to = emblem;
                           // The name keeps its shape and only becomes smaller.
                           const qreal high = m_flights[1].from.height() * name.width() / qMax(qreal(1), m_flights[1].from.width());
                           m_flights[1].to = QRectF(name.x(), name.center().y() + .5 - high / 2, name.width(), high);
                           hide();
                           m_after = canvas(this, size());
                           {
                               QPainter painter(&m_after);
                               painter.fillRect(rect(), frameBrush(host));
                           }
                           host->render(&m_after, QPoint(), QRegion(rect()), QWidget::DrawChildren);
                           {
                               // The emblem and the name are still on their way there.
                               QPainter painter(&m_after);
                               painter.fillRect(emblem, frameBrush(host));
                               painter.fillRect(name, frameBrush(host));
                           }
                           show();
                           raise();
                           m_move.start();
                       });
}
void OpeningMove::paintEvent(QPaintEvent *)
{
    QElapsedTimer clock;
    clock.start();
    QPainter painter(this);
    painter.drawPixmap(0, 0, m_ground);
    const qreal words = m_after.isNull() ? 1 : qMax(0., 1 - 2.4 * m_at);
    if (words > 0)
    {
        painter.setOpacity(words);
        painter.drawPixmap(m_wordsAt.topLeft(), m_words);
    }
    if (!m_after.isNull())
    {
        const qreal dpr = devicePixelRatioF();
        auto part = [&](const QRect &from, const QPoint &to)
        { painter.drawPixmap(QRectF(to, from.size()), m_after, QRectF(from.x() * dpr, from.y() * dpr, from.width() * dpr, from.height() * dpr)); };
        // The frame around the page gets its words while the page itself comes from the far side.
        painter.setOpacity(m_at);
        const bool menuLeft = m_page.left() > 0;
        part(QRect(0, 0, width(), m_page.top()), QPoint(0, 0));
        part(menuLeft ? QRect(0, m_page.top(), m_page.left(), height() - m_page.top())
                      : QRect(m_page.right() + 1, m_page.top(), width() - m_page.right() - 1, height() - m_page.top()),
             QPoint(menuLeft ? 0 : m_page.right() + 1, m_page.top()));
        painter.setOpacity(1);
        const int away = qRound((1 - m_at) * m_page.width());
        part(m_page, m_page.topLeft() + QPoint(menuLeft ? away : -away, 0));
    }
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    for (const Flight &flight : m_flights)
    {
        const QRectF to = m_after.isNull() ? flight.from : flight.to;
        const auto between = [this](qreal a, qreal b) { return a + (b - a) * m_at; };
        painter.drawPixmap(QRectF(between(flight.from.x(), to.x()), between(flight.from.y(), to.y()), between(flight.from.width(), to.width()),
                                  between(flight.from.height(), to.height())),
                           flight.picture, QRectF(flight.picture.rect()));
    }
    // A computer that cannot keep up gets the page at once.
    if (m_move.state() == QAbstractAnimation::Running && clock.elapsed() > 55 && ++m_slow == 2)
        QTimer::singleShot(0, this, [this]() { m_move.setCurrentTime(m_move.duration()); });
}
