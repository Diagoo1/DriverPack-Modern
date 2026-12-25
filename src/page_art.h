#ifndef PAGE_ART_H
#define PAGE_ART_H
#include <QtGui>
#include "theme.h"
// The quiet drawing behind the title of a page: thin lines about what the page does.
namespace PageArt
{
enum { Wide = 760, Tall = 180 };
inline QPainterPath gear(const QPointF &centre, qreal radius, int teeth)
{
    QPainterPath path;
    const qreal step = 2 * M_PI / teeth;
    for (int i = 0; i < teeth; ++i)
    {
        const qreal at = i * step;
        const qreal angles[] = {at - step * .30, at - step * .17, at + step * .17, at + step * .30};
        const qreal reach[] = {radius * .82, radius, radius, radius * .82};
        for (int k = 0; k < 4; ++k)
        {
            const QPointF point = centre + QPointF(qCos(angles[k]), qSin(angles[k])) * reach[k];
            if (!i && !k)
                path.moveTo(point);
            else
                path.lineTo(point);
        }
    }
    path.closeSubpath();
    path.addEllipse(centre, radius * .55, radius * .55);
    path.addEllipse(centre, radius * .24, radius * .24);
    return path;
}
inline QPainterPath shield(const QPointF &centre, qreal size)
{
    QPainterPath path;
    path.moveTo(0, -1);
    path.cubicTo(.3, -.78, .58, -.7, .84, -.68);
    path.lineTo(.84, -.05);
    path.cubicTo(.84, .52, .42, .86, 0, 1.04);
    path.cubicTo(-.42, .86, -.84, .52, -.84, -.05);
    path.lineTo(-.84, -.68);
    path.cubicTo(-.58, -.7, -.3, -.78, 0, -1);
    return QTransform::fromTranslate(centre.x(), centre.y()).scale(size, size).map(path);
}
inline void draw(QPainter *p, const QString &kind, const QColor &ink, bool mirrored)
{
    const int way = mirrored ? -1 : 1; // a tick is never turned around
    // The heart of each drawing stands between the title and the buttons of its page.
    p->translate(kind == QLatin1String("drivers") ? -215 : kind == QLatin1String("offline") ? -85
                 : kind == QLatin1String("settings") ? 40 : kind == QLatin1String("diagnostics") ? 0 : 160, 0);
    auto tone = [&](qreal strength) { QColor c = ink; c.setAlphaF(strength); return c; };
    auto line = [&](qreal strength, qreal width = 1.6)
    {
        p->setPen(QPen(tone(strength), width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p->setBrush(Qt::NoBrush);
    };
    auto fill = [&](qreal strength) { p->setPen(Qt::NoPen); p->setBrush(tone(strength)); };
    if (kind == QLatin1String("drivers"))
    {
        // A chip and the paths that leave it.
        const QPointF c(410, 92);
        fill(.08);
        p->drawRoundedRect(QRectF(c.x() - 46, c.y() - 46, 92, 92), 14, 14);
        line(.42);
        p->drawRoundedRect(QRectF(c.x() - 46, c.y() - 46, 92, 92), 14, 14);
        p->drawRoundedRect(QRectF(c.x() - 26, c.y() - 26, 52, 52), 8, 8);
        for (int i = 0; i < 5; ++i)
        {
            const qreal o = (i - 2) * 16;
            const int away = 34 + 26 * (2 - qAbs(i - 2));
            for (int side = -1; side < 2; side += 2)
            {
                QPainterPath path(QPointF(c.x() + side * 46, c.y() + o));
                path.lineTo(c.x() + side * (46 + away), c.y() + o);
                const QPointF end(c.x() + side * (46 + away + 24 + 10 * qAbs(o) / 8), c.y() + o + (o > 0 ? 1 : o < 0 ? -1 : 0) * 22);
                path.lineTo(c.x() + side * (46 + away + 22), end.y());
                path.lineTo(end + QPointF(side * 46, 0));
                line(.34);
                p->drawPath(path);
                fill(.42);
                p->drawEllipse(end + QPointF(side * 50, 0), 3.4, 3.4);
                line(.34);
                p->drawLine(QPointF(c.x() + o, c.y() + side * 46), QPointF(c.x() + o, c.y() + side * (62 + 14 * (i % 2))));
            }
        }
    }
    else if (kind == QLatin1String("software"))
    {
        // Programs side by side; some already have their place.
        for (int column = 3; column < 9; ++column)
            for (int row = 0; row < 4; ++row)
            {
                const QRectF tile(52 + column * 62, -22 + row * 62 - (column % 2) * 28, 48, 48);
                const int pick = (column * 5 + row * 3) % 7;
                if (pick < 2)
                {
                    fill(.13);
                    p->drawRoundedRect(tile, 13, 13);
                }
                line(.32);
                p->drawRoundedRect(tile, 13, 13);
                const QPointF c = tile.center();
                if (pick == 0)
                {
                    p->drawLine(c - QPointF(0, 9), c + QPointF(0, 6));
                    p->drawPolyline(QPolygonF() << c + QPointF(-6, 0) << c + QPointF(0, 6) << c + QPointF(6, 0));
                    p->drawLine(c + QPointF(-8, 11), c + QPointF(8, 11));
                }
                else if (pick == 3)
                    p->drawEllipse(c, 9, 9);
                else if (pick == 5)
                    p->drawPolyline(QPolygonF() << c + QPointF(-8 * way, 0) << c + QPointF(-2 * way, 6) << c + QPointF(9 * way, -6));
            }
    }
    else if (kind == QLatin1String("security"))
    {
        const QPointF c(420, 88);
        fill(.09);
        p->drawPath(shield(c, 50));
        const qreal sizes[] = {50, 80, 114, 152, 194};
        for (int i = 0; i < 5; ++i)
        {
            line(.46 - i * .075);
            p->drawPath(shield(c, sizes[i]));
        }
        line(.5, 3);
        p->drawPolyline(QPolygonF() << c + QPointF(-17 * way, 1) << c + QPointF(-4 * way, 14) << c + QPointF(19 * way, -13));
    }
    else if (kind == QLatin1String("diagnostics"))
    {
        // A pulse over measuring paper.
        fill(.24);
        for (int x = 20; x < Wide; x += 22)
            for (int y = 14; y < Tall; y += 22)
                p->drawEllipse(QPointF(x, y), 1.1, 1.1);
        QPolygonF pulse;
        for (int start = 0; start < Wide; start += 230)
            pulse << QPointF(start, 100) << QPointF(start + 70, 100) << QPointF(start + 84, 80) << QPointF(start + 98, 100)
                  << QPointF(start + 116, 100) << QPointF(start + 132, 26) << QPointF(start + 152, 158)
                  << QPointF(start + 168, 100) << QPointF(start + 188, 100) << QPointF(start + 200, 86) << QPointF(start + 212, 100);
        line(.46, 2.2);
        p->drawPolyline(pulse);
        fill(.14);
        p->drawEllipse(QPointF(362, 26), 13, 13);
        fill(.5);
        p->drawEllipse(QPointF(362, 26), 4.5, 4.5);
    }
    else if (kind == QLatin1String("offline"))
    {
        // Packages kept in layers and the way they arrive.
        const QPointF c(420, 72);
        auto layer = [&](qreal y) { return QPolygonF() << c + QPointF(0, y - 40) << c + QPointF(104, y) << c + QPointF(0, y + 40) << c + QPointF(-104, y); };
        fill(.1);
        p->drawPolygon(layer(0));
        line(.44);
        p->drawPolygon(layer(0));
        for (int i = 1; i < 5; ++i)
        {
            line(.42 - i * .07);
            p->drawPolyline(QPolygonF() << c + QPointF(-104, i * 24) << c + QPointF(0, i * 24 + 40) << c + QPointF(104, i * 24));
        }
        line(.5, 2.4);
        p->drawLine(c + QPointF(0, -62), c + QPointF(0, 6));
        p->drawPolyline(QPolygonF() << c + QPointF(-13, -7) << c + QPointF(0, 6) << c + QPointF(13, -7));
        QPen dots(tone(.3), 1.6, Qt::DotLine, Qt::RoundCap);
        p->setPen(dots);
        p->drawEllipse(c + QPointF(0, 24), 150, 96);
        p->drawEllipse(c + QPointF(0, 24), 206, 134);
    }
    else if (kind == QLatin1String("settings"))
    {
        struct { qreal x, y, r; int teeth; qreal strength; } wheels[] = {{424, 104, 84, 14, .42}, {298, 48, 48, 10, .36}, {548, 32, 58, 11, .34}, {196, 134, 40, 9, .28}};
        for (const auto &wheel : wheels)
        {
            const QPainterPath path = gear(QPointF(wheel.x, wheel.y), wheel.r, wheel.teeth);
            fill(.05);
            p->drawPath(path);
            line(wheel.strength);
            p->drawPath(path);
        }
    }
    else if (kind == QLatin1String("about"))
    {
        // Lines of code between their brackets.
        line(.4, 3);
        p->drawPolyline(QPolygonF() << QPointF(292, 44) << QPointF(244, 90) << QPointF(292, 136));
        p->drawPolyline(QPolygonF() << QPointF(524, 44) << QPointF(572, 90) << QPointF(524, 136));
        const int lines[][3] = {{326, 50, 70}, {408, 50, 34}, {344, 77, 112}, {344, 104, 52}, {408, 104, 82}, {326, 131, 96}};
        for (const auto &word : lines)
        {
            fill(.17);
            p->drawRoundedRect(QRectF(word[0], word[1] - 5, word[2], 10), 5, 5);
        }
    }
}
// Drawn once for each page and look; it fades out on the way to the title.
inline void paint(QPainter *painter, const QRect &band, const QString &kind, bool dark, bool mirrored)
{
    if (kind.isEmpty() || band.height() <= 0)
        return;
    const qreal dpr = painter->device()->devicePixelRatioF();
    const QColor ink = Theme::color("link", dark);
    const QString key = kind + ink.name() + QString::number(dpr) + (mirrored ? QLatin1Char('m') : QLatin1Char('n')) + QLatin1Char(dark ? 'd' : 'l');
    static QHash<QString, QPixmap> kept;
    if (!kept.contains(key))
    {
        if (kept.size() > 20)
            kept.clear();
        QPixmap sheet(QSize(Wide, Tall) * dpr);
        sheet.setDevicePixelRatio(dpr);
        sheet.fill(Qt::transparent);
        QPainter art(&sheet);
        art.setRenderHint(QPainter::Antialiasing);
        if (mirrored)
        {
            art.translate(Wide, 0);
            art.scale(-1, 1);
        }
        draw(&art, kind, ink, mirrored);
        QLinearGradient fade(0, 0, Wide, 0);
        fade.setColorAt(0, QColor(0, 0, 0, 0));
        fade.setColorAt(kind == QLatin1String("software") || kind == QLatin1String("diagnostics") ? .7 : .2, QColor(0, 0, 0, dark ? 130 : 150));
        fade.setColorAt(1, QColor(0, 0, 0, dark ? 130 : 150));
        art.setCompositionMode(QPainter::CompositionMode_DestinationIn);
        art.fillRect(QRect(0, 0, Wide, Tall), fade);
        art.end();
        kept.insert(key, sheet);
    }
    // In a narrow window the title needs that place, so the drawing moves under the buttons.
    const int aside = qBound(0, 1080 - band.width(), 260);
    painter->save();
    painter->setClipRect(band, Qt::IntersectClip);
    painter->drawPixmap(mirrored ? band.left() - aside : band.right() + 1 - Wide + aside, band.top() + (band.height() - Tall) / 2, kept.value(key));
    painter->restore();
}
} // namespace PageArt
#endif
