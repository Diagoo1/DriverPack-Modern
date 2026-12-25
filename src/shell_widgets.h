// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_SHELL_WIDGETS_H
#define DRIVERPACK_SHELL_WIDGETS_H
// Cards used from the start page to the result page: number tiles, icon tiles, state pills and steps.
#include "appearance.h"
#include "steady_part.h"
#include "motion.h"
#include "theme.h"
#include "vector_icons.h"
#include <QAbstractButton>
#include <QApplication>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariantAnimation>

namespace shellui
{
// State colours. They mean the same thing on every page and do not follow the chosen accent.
namespace Tone
{
inline QColor update() { return Theme::color("accent"); }
inline QColor good() { return QColor("#2f9e62"); }
inline QColor warning() { return QColor("#d98a1f"); }
inline QColor bad() { return QColor("#d9506a"); }
inline QColor quiet() { return QColor("#7d8d99"); }
// Text and icons in a tone stay readable on the cards of both themes.
inline QColor ink(const QColor &tone, bool dark) { return Theme::mix(tone, dark ? Qt::white : Qt::black, dark ? .45 : .28); }
inline QColor wash(const QColor &tone, bool dark) { return Theme::mix(Theme::color("surface", dark), tone, dark ? .26 : .12); }
} // namespace Tone

// The same quiet light under the pointer on rows, tiles and buttons; amount runs from 0 to 1.
inline QColor hoverVeil(bool dark, qreal amount, bool bright = false)
{
    QColor veil = dark || bright ? QColor(Qt::white) : Theme::color("accent");
    veil.setAlpha(qRound((bright ? 26 : dark ? 13 : 15) * amount));
    return veil;
}
inline void paintIconTile(QPainter *painter, const QRectF &area, const QString &icon, const QColor &tone, bool dark)
{
    painter->setPen(Qt::NoPen);
    // Colour is kept for what means something; a usual sign stands on the neutral shade.
    painter->setBrush(tone == Tone::update() ? Theme::color("elevated", dark) : Tone::wash(tone, dark));
    painter->drawRoundedRect(area, area.width() * .28, area.width() * .28);
    const qreal side = area.width() * .52;
    VectorIcons::paint(painter, icon, QRectF(area.center().x() - side / 2, area.center().y() - side / 2, side, side),
                       Tone::ink(tone, dark));
}
// An icon on a soft square of its own colour.
class IconTile : public QWidget
{
    QString icon;
    QColor tone;

  public:
    IconTile(const QString &name, const QColor &color, QWidget *parent, int side = 46)
        : QWidget(parent), icon(name), tone(color)
    {
        setFixedSize(side, side);
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        paintIconTile(&painter, QRectF(rect()), icon, tone, Theme::isDark(this));
    }
};
// One word about the state of a row.
class StatePill : public QWidget
{
    QString text;
    QColor tone;

  public:
    StatePill(const QString &value, const QColor &color, QWidget *parent) : QWidget(parent), text(value), tone(color)
    {
        setAttribute(Qt::WA_TransparentForMouseEvents);
        QFont face = font();
        face.setPixelSize(12);
        face.setWeight(QFont::Bold);
        setFont(face);
        setFixedSize(QFontMetrics(face).width(text) + 20, 22);
    }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::isDark(this);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Tone::wash(tone, dark));
        painter.drawRoundedRect(QRectF(rect()), height() / 2., height() / 2.);
        QFont face = font();
        face.setPixelSize(12);
        face.setWeight(QFont::Bold);
        painter.setFont(face);
        painter.setPen(Tone::ink(tone, dark));
        painter.drawText(rect(), Qt::AlignCenter, text);
    }
};
// A number with its meaning. Clickable tiles open or filter the matching list.
class StatTile : public QAbstractButton
{
    QString icon, number, label;
    QColor tone;
    QVariantAnimation hover;
    qreal amount = 0;
    bool link;
    int lead = 24;
    bool stage = false;
    void animate(qreal target)
    {
        hover.stop();
        if (qApp->property("reduceMotion").toBool())
        {
            amount = target;
            update();
            return;
        }
        hover.setStartValue(amount);
        hover.setEndValue(target);
        hover.start();
    }

  public:
    StatTile(const QString &symbol, const QString &value, const QString &caption, const QColor &color, QWidget *parent,
             bool clickable = true)
        : QAbstractButton(parent), icon(symbol), number(value), label(caption), tone(color), hover(this), link(clickable)
    {
        setObjectName(QStringLiteral("statTile"));
        setText(value + QLatin1Char(' ') + caption);
        setAccessibleName(text());
        setProperty("ownHover", true);
        setFixedHeight(84);
        setMinimumWidth(130);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFocusPolicy(clickable ? Qt::StrongFocus : Qt::NoFocus);
        if (clickable)
            setCursor(Qt::PointingHandCursor);
        else
            setAttribute(Qt::WA_TransparentForMouseEvents);
        hover.setDuration(150);
        hover.setEasingCurve(QEasingCurve::OutCubic);
        connect(&hover, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value)
                {
                    amount = value.toReal();
                    update();
                });
    }
    QFont captionFont() const
    {
        QFont face = font();
        face.setPixelSize(stage || width() < 200 ? 12 : 13);
        face.setWeight(QFont::Normal);
        return face;
    }
    int captionWidth() const
    {
        const bool tight = width() < 200;
        return stage ? width() - 70 : width() - (tight ? 12 + 38 + 10 + 8 : 18 + 44 + 14 + 12);
    }
    bool isLong() const { return QFontMetrics(captionFont()).width(label) > captionWidth(); }
    // Tiles of one row keep their numbers on one line: a long caption moves them all up.
    bool raised() const
    {
        if (parentWidget())
            for (auto other : parentWidget()->children())
                if (auto tile = dynamic_cast<StatTile *>(other))
                    if (tile->isVisibleTo(parentWidget()) && tile->y() == y() && tile->isLong())
                        return true;
        return isLong();
    }
    bool isCut() const
    {
        const QFontMetrics metrics(captionFont());
        for (const QString &word : label.split(QLatin1Char(' ')))
            if (metrics.width(word) > captionWidth())
                return true;
        return metrics.boundingRect(QRect(0, 0, captionWidth(), 999), Qt::TextWordWrap, label).height() >
               metrics.lineSpacing() * 2;
    }
    void drawCaption(QPainter *painter, const QRect &area, int align) const
    {
        painter->setFont(captionFont());
        if (isCut())
            painter->drawText(area, align | Qt::AlignTop,
                              painter->fontMetrics().elidedText(label, Qt::ElideRight, area.width()));
        else
            painter->drawText(area, align | Qt::AlignTop | Qt::TextWordWrap, label);
    }
    // Words instead of a number: the first line becomes a title.
    void useTitle() { lead = 16; }
    // Sits on the lit header: a see-through face with white words.
    void useStage()
    {
        stage = true;
        lead = 21;
        setFixedHeight(64);
    }
    QSize sizeHint() const Q_DECL_OVERRIDE { return QSize(220, 84); }

  protected:
    void enterEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        if (link && isEnabled())
            animate(1);
        QAbstractButton::enterEvent(event);
    }
    void leaveEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        animate(0);
        QAbstractButton::leaveEvent(event);
    }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::isDark(this), rtl = layoutDirection() == Qt::RightToLeft;
        const bool focused = hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
        const QColor color = isEnabled() ? tone : Tone::quiet();
        if (stage && Theme::modern())
        {
            paintOnStage(&painter, rtl, focused ? 1 : amount);
            return;
        }
        QColor face = Theme::color("surface", dark);
        if (isChecked())
            face = Tone::wash(tone, dark);
        painter.setPen(Qt::NoPen);
        painter.setBrush(face);
        painter.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 16, 16);
        painter.setPen(Qt::NoPen);
        painter.setBrush(hoverVeil(dark, focused ? 1 : amount));
        painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 15, 15);
        const bool tight = width() < 200;
        const int side = tight ? 38 : 44, pad = tight ? 12 : 18;
        const QRectF spot(rtl ? width() - pad - side : pad, (height() - side) / 2, side, side);
        paintIconTile(&painter, spot, icon, color, dark);
        const int start = pad + side + (tight ? 10 : 14), end = tight ? 8 : 12;
        const QRect area = rtl ? QRect(end, 0, width() - start - end, height()) : QRect(start, 0, width() - start - end, height());
        const int align = Qt::AlignAbsolute | (rtl ? Qt::AlignRight : Qt::AlignLeft);
        QFont big = font();
        big.setPixelSize(lead);
        big.setWeight(QFont::Bold);
        painter.setFont(big);
        painter.setPen(isEnabled() ? Theme::color("text", dark) : Theme::color("muted", dark));
        const bool up = raised();
        painter.drawText(area.adjusted(0, up ? 5 : 14, 0, -height() / 2 + (up ? -5 : 4)), align | Qt::AlignVCenter,
                         painter.fontMetrics().elidedText(number, Qt::ElideRight, area.width()));
        painter.setPen(Theme::color("muted", dark));
        drawCaption(&painter, area.adjusted(0, height() / 2 + (up ? -4 : 7), 0, 0), align);
    }

  private:
    void paintOnStage(QPainter *painter, bool rtl, qreal light)
    {
        const bool quiet = !isEnabled();
        painter->setPen(Qt::NoPen);
        painter->setBrush(QColor(255, 255, 255, quiet ? 12 : qRound((isChecked() ? 54 : 24) + 14 * light)));
        painter->drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 14, 14);
        const int side = 36, pad = 14, start = pad + side + 12;
        const QRectF spot(rtl ? width() - pad - side : pad, (height() - side) / 2., side, side);
        painter->setPen(Qt::NoPen);
        painter->setBrush(quiet ? QColor(255, 255, 255, 16) : Theme::mix(tone, Qt::black, .12));
        painter->drawRoundedRect(spot, 11, 11);
        VectorIcons::paint(painter, icon, spot.adjusted(9, 9, -9, -9), QColor(255, 255, 255, quiet ? 120 : 255));
        const QRect area = rtl ? QRect(8, 0, width() - start - 8, height()) : QRect(start, 0, width() - start - 8, height());
        const int align = Qt::AlignAbsolute | Qt::AlignVCenter | (rtl ? Qt::AlignRight : Qt::AlignLeft);
        QFont face = font();
        face.setPixelSize(lead);
        face.setWeight(QFont::Bold);
        painter->setFont(face);
        painter->setPen(QColor(255, 255, 255, quiet ? 150 : 255));
        const bool up = raised();
        painter->drawText(area.adjusted(0, up ? 1 : 8, 0, up ? -37 : -28), align, number);
        painter->setPen(QColor(255, 255, 255, quiet ? 130 : 205));
        drawCaption(painter, area.adjusted(0, up ? 28 : 37, 0, 0), align & ~Qt::AlignVCenter);
    }
};
// One choice of a filter row: an icon, a name and how many items it holds.
class FilterChip : public QAbstractButton
{
    QString icon, count;
    QVariantAnimation hover;
    qreal amount = 0;
    void shine(qreal target)
    {
        hover.stop();
        if (qApp->property("reduceMotion").toBool())
        {
            amount = target;
            update();
            return;
        }
        hover.setStartValue(amount);
        hover.setEndValue(target);
        hover.start();
    }
    QFont face(bool bold) const
    {
        QFont value = font();
        value.setPixelSize(14);
        value.setWeight(bold ? QFont::Bold : QFont::Normal);
        return value;
    }

  public:
    FilterChip(const QString &symbol, const QString &name, int number, QWidget *parent)
        : QAbstractButton(parent), icon(symbol), count(QString::number(number)), hover(this)
    {
        setObjectName(QStringLiteral("filterChip"));
        setProperty("ownHover", true);
        setText(name);
        setAccessibleName(name + QLatin1Char(' ') + count);
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        hover.setDuration(150);
        hover.setEasingCurve(QEasingCurve::OutCubic);
        connect(&hover, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value)
                {
                    amount = value.toReal();
                    update();
                });
    }
    QSize sizeHint() const Q_DECL_OVERRIDE
    {
        const QFontMetrics words(face(true));
        return QSize(14 + (icon.isEmpty() ? 0 : 25) + words.width(text()) + 1 + 10 + words.width(count) + 15 + 14, 44);
    }

  protected:
    void enterEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        shine(1);
        QAbstractButton::enterEvent(event);
    }
    void leaveEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        shine(0);
        QAbstractButton::leaveEvent(event);
    }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::isDark(this), rtl = layoutDirection() == Qt::RightToLeft;
        const bool focused = hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
        const int tall = height();
        const bool standing = !parentWidget() || geometry().bottom() >= parentWidget()->height() - 1;
        paintTab(&painter, QRectF(rect()), dark, isChecked(), focused ? 1 : amount, standing);
        const QColor ink = Theme::color(isChecked() ? "link" : "text", dark);
        int at = 14;
        auto place = [&](int size) { const int x = rtl ? width() - at - size : at; at += size; return x; };
        if (!icon.isEmpty())
        {
            VectorIcons::paint(&painter, icon, QRectF(place(17), (tall - 17) / 2., 17, 17),
                               isChecked() ? ink : Theme::color("link", dark));
            at += 8;
        }
        const int wide = QFontMetrics(face(true)).width(text()) + 1, narrow = QFontMetrics(face(true)).width(count) + 1;
        painter.setFont(face(isChecked()));
        painter.setPen(ink);
        painter.drawText(QRect(place(wide), 0, wide, tall), Qt::AlignCenter, text());
        // The number stands in its own small badge.
        at += 10;
        const QRect badge(place(narrow + 14), (tall - 22) / 2, narrow + 14, 22);
        QColor wash = isChecked() ? ink : Theme::color("link", dark);
        wash.setAlphaF(dark ? .22 : .13);
        painter.setPen(Qt::NoPen);
        painter.setBrush(wash);
        painter.drawRoundedRect(badge, 11, 11);
        painter.setFont(face(true));
        painter.setPen(ink);
        painter.drawText(badge, Qt::AlignCenter, count);
    }
};
// A device type: a small button with its icon and number. Under the pointer it opens and says its name and what
// waits there. Pressing it shows only that type.
class KindTile : public QAbstractButton
{
    friend class KindRow;
    QString icon, note, number;
    bool waiting, pointed = false;
    qreal open = 0;
    int full = 0;
    std::function<void()> changed;
    QFont face(bool bold) const
    {
        QFont value = font();
        value.setPixelSize(bold ? 14 : 12);
        value.setWeight(bold ? QFont::Bold : QFont::Normal);
        return value;
    }
    enum { Side = 24, Pad = 14, Start = Pad + Side + 12, End = 16 };

  public:
    enum { Tall = 52, Small = 88, Least = 54 };
    KindTile(const QString &symbol, const QString &name, const QString &caption, int count, bool updates, QWidget *parent)
        : QAbstractButton(parent), icon(symbol), note(caption), number(QString::number(count)), waiting(updates)
    {
        setObjectName(QStringLiteral("kindTile"));
        setProperty("ownHover", true);
        setText(name);
        setAccessibleName(name + QLatin1Char(' ') + caption);
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
    }
    // As wide as its longest line needs when it is open.
    QSize sizeHint() const Q_DECL_OVERRIDE
    {
        return QSize(Start + End + 2 + qMax(QFontMetrics(face(true)).width(text()), QFontMetrics(face(false)).width(note)), Tall);
    }
    bool isCut() const { return full && sizeHint().width() > full; }
    bool isOpen() const { return full && width() == full; }

  protected:
    void enterEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        pointed = true;
        if (changed)
            changed();
        QAbstractButton::enterEvent(event);
    }
    void leaveEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        pointed = false;
        if (changed)
            changed();
        QAbstractButton::leaveEvent(event);
    }
    void focusInEvent(QFocusEvent *event) Q_DECL_OVERRIDE
    {
        QAbstractButton::focusInEvent(event);
        if (changed)
            changed();
    }
    void focusOutEvent(QFocusEvent *event) Q_DECL_OVERRIDE
    {
        QAbstractButton::focusOutEvent(event);
        if (changed)
            changed();
    }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::isDark(this), rtl = layoutDirection() == Qt::RightToLeft, chosen = isChecked();
        const QRectF area = QRectF(rect()).adjusted(.5, .5, -.5, -.5);
        const QColor link = Theme::color("link", dark), ink = chosen ? Theme::fillInk(dark) : Theme::color("text", dark);
        painter.setPen(Qt::NoPen);
        painter.setBrush(chosen ? Theme::flat(dark) : Theme::mix(Theme::color("surface", dark), link, (dark ? .16 : .20) * open));
        painter.drawRoundedRect(area, 13, 13);
        // The icon grows a little while the tile opens.
        const qreal side = Side - 2 + 5 * open, middle = rtl ? width() - Pad - Side / 2. : Pad + Side / 2.;
        VectorIcons::paint(&painter, icon, QRectF(middle - side / 2, (height() - side) / 2, side, side), chosen ? ink : link);
        const qreal closed = qMax<qreal>(0, 1 - open * 2.5), spoken = qMax<qreal>(0, open * 1.6 - .6);
        if (closed > 0 && width() >= Small - 8)
        {
            painter.setOpacity(closed);
            painter.setFont(face(true));
            const int narrow = painter.fontMetrics().width(number) + 14, at = Pad + Side + 8;
            const QRectF badge(rtl ? width() - at - narrow : at, (height() - 22) / 2., narrow, 22);
            QColor wash = chosen ? ink : waiting ? link : Theme::color("muted", dark);
            wash.setAlphaF(chosen ? .2 : dark ? .24 : .13);
            painter.setPen(Qt::NoPen);
            painter.setBrush(wash);
            painter.drawRoundedRect(badge, 11, 11);
            painter.setPen(chosen || waiting ? ink : Theme::color("muted", dark));
            painter.drawText(badge, Qt::AlignCenter, number);
        }
        if (spoken > 0)
        {
            painter.setOpacity(spoken);
            const int align = Qt::AlignAbsolute | Qt::AlignVCenter | (rtl ? Qt::AlignRight : Qt::AlignLeft), room = full - Start - End;
            // The words keep their place while the tile opens around them.
            const int x = rtl ? width() - Start - room : Start;
            painter.setFont(face(true));
            painter.setPen(ink);
            painter.drawText(QRect(x, height() / 2 - 19, room, 20), align, painter.fontMetrics().elidedText(text(), Qt::ElideRight, room));
            painter.setFont(face(false));
            painter.setPen(chosen ? Theme::mix(Theme::flat(dark), ink, .86) : waiting ? link : Theme::color("muted", dark));
            painter.drawText(QRect(x, height() / 2 + 1, room, 18), align, painter.fontMetrics().elidedText(note, Qt::ElideRight, room));
        }
    }
};
// All device types in one row. One of them is open: the one under the pointer, or else the chosen one. Every open
// tile has the same width, so the tile the pointer goes to stays under it while the other one closes.
class KindRow : public QWidget, public SteadyPart
{
    QVariantAnimation move;
    QTimer calm;
    QVector<qreal> from;
    int target = -1;
    QVector<KindTile *> tiles() const
    {
        QVector<KindTile *> all;
        for (auto child : findChildren<QAbstractButton *>(QString(), Qt::FindDirectChildrenOnly))
            all << static_cast<KindTile *>(child);
        return all;
    }
    int wanted() const
    {
        const auto all = tiles();
        const bool keys = window()->testAttribute(Qt::WA_KeyboardFocusChange);
        int chosen = -1, focused = -1;
        for (int i = 0; i < all.size(); ++i)
        {
            if (all[i]->pointed)
                return i;
            if (keys && all[i]->hasFocus())
                focused = i;
            if (all[i]->isChecked())
                chosen = i;
        }
        return focused >= 0 ? focused : chosen;
    }
    void place()
    {
        const auto all = tiles();
        if (all.isEmpty())
            return;
        const int gap = 8, others = all.size() - 1;
        int full = 170;
        for (auto tile : all)
            full = qMax(full, tile->sizeHint().width());
        full = qMin(full, qMax<int>(KindTile::Small, width() - others * (KindTile::Least + gap)));
        const int small = others ? qBound<int>(KindTile::Least, (width() - full) / others - gap, KindTile::Small) : int(KindTile::Small);
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        qreal at = 0;
        for (auto tile : all)
        {
            tile->full = full;
            const qreal next = at + small + (full - small) * tile->open;
            const int left = qRound(at), right = qRound(next);
            tile->setGeometry(rtl ? width() - right : left, 0, right - left, KindTile::Tall);
            tile->update();
            at = next + gap;
        }
    }
    void follow(bool now)
    {
        const int next = wanted();
        const auto all = tiles();
        if (next == target && !now)
            return;
        target = next;
        move.stop();
        if (now || !Motion::allowed())
        {
            for (int i = 0; i < all.size(); ++i)
                all[i]->open = i == target;
            if (!isGliding())
                place();
            return;
        }
        from.clear();
        for (auto tile : all)
            from << tile->open;
        move.setStartValue(0.);
        move.setEndValue(1.);
        move.start();
    }

  public:
    explicit KindRow(QWidget *parent) : QWidget(parent), SteadyPart(this), move(this), calm(this)
    {
        setObjectName(QStringLiteral("kindRow"));
        setMinimumWidth(200);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(KindTile::Tall);
        move.setDuration(210);
        move.setEasingCurve(QEasingCurve::OutCubic);
        connect(&move, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value)
                {
                    const auto all = tiles();
                    for (int i = 0; i < qMin(all.size(), from.size()); ++i)
                        all[i]->open = from[i] + ((i == target) - from[i]) * value.toReal();
                    if (!isGliding())
                        place();
                });
        // Crossing the gap between two tiles does not close anything.
        calm.setSingleShot(true);
        calm.setInterval(70);
        connect(&calm, &QTimer::timeout, this, [this]() { follow(false); });
    }
    void add(KindTile *tile)
    {
        tile->changed = [this, tile]()
        {
            if (tile->pointed)
            {
                calm.stop();
                follow(false);
            }
            else
                calm.start();
        };
    }

  protected:
    void takeHeight() Q_DECL_OVERRIDE {}
    void placeAgain() Q_DECL_OVERRIDE { place(); }
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE
    {
        QWidget::showEvent(event);
        follow(true);
        // A row that is built again under the resting pointer starts with that tile open.
        if (!window()->isActiveWindow())
            return;
        const auto all = tiles();
        const int before = target;
        for (int i = 0; i < all.size(); ++i)
        {
            for (int k = 0; k < all.size(); ++k)
                all[k]->open = i == k;
            place();
            if (all[i]->geometry().contains(mapFromGlobal(QCursor::pos())))
            {
                all[i]->pointed = true;
                target = i;
                calm.stop();
                return;
            }
        }
        target = before;
        follow(true);
    }
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE
    {
        QWidget::resizeEvent(event);
        if (isGliding())
            placeGliding();
        else
            place();
    }
};
// The laptop of the start page. While the computer is read its ring runs around; afterwards the
// ring is full and holds the number of drivers that are ready.
class LaptopArt : public QWidget
{
    QTimer tick;
    QVariantAnimation fill;
    QString words, symbol = QStringLiteral("check");
    QColor tone;
    qreal at = 0, span = 1;
    bool running = false;

  public:
    explicit LaptopArt(QWidget *parent) : QWidget(parent), tick(this), fill(this)
    {
        setObjectName(QStringLiteral("laptopArt"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setMinimumSize(150, 96);
        tick.setInterval(33);
        connect(&tick, &QTimer::timeout, this,
                [this]()
                {
                    if (!running || !isVisible() || !Motion::allowed())
                    {
                        tick.stop();
                        return;
                    }
                    if (window()->isMinimized())
                        return;
                    at += .018;
                    if (at >= 1)
                        at -= 1;
                    update();
                });
        fill.setDuration(700);
        fill.setEasingCurve(QEasingCurve::OutCubic);
        connect(&fill, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value)
                {
                    span = value.toReal();
                    update();
                });
    }
    // Nobody knows how long reading takes, so the ring shows movement and never a percentage.
    void run()
    {
        fill.stop();
        words.clear();
        success();
        running = true;
        span = .28;
        if (isVisible() && Motion::allowed())
            tick.start();
        update();
    }
    void finish(int ready, bool moving)
    {
        tick.stop();
        success();
        running = false;
        at = 0;
        words = ready > 0 ? QString::number(ready) : QString();
        span = 1;
        if (moving && Motion::allowed())
        {
            fill.setStartValue(.0);
            fill.setEndValue(1.);
            fill.start();
        }
        update();
    }
    void success()
    {
        symbol = QStringLiteral("check");
        tone = QColor();
    }
    // An outcome other than success: its own sign and colour in the full ring.
    void mark(const QString &sign, const QColor &color)
    {
        symbol = sign;
        tone = color;
        update();
    }
    bool isRunning() const { return running; }

  protected:
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE
    {
        QWidget::showEvent(event);
        if (running && Motion::allowed())
            tick.start();
    }
    void hideEvent(QHideEvent *event) Q_DECL_OVERRIDE
    {
        tick.stop();
        QWidget::hideEvent(event);
    }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        const qreal tall = qMin(qreal(height()), qreal(230));
        paintLaptop(&painter, this, QRectF(0, (height() - tall) / 2, width(), tall), at, span, words, symbol, tone);
    }
};
// The large lit surface of the start and loading pages, in the colours of the application.
class HomeTile : public QWidget
{
  public:
    explicit HomeTile(QWidget *parent) : QWidget(parent) {}

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        paintStage(&painter, this, QRectF(rect()), 20, layoutDirection() == Qt::RightToLeft, .1);
    }
};
// Puts its children side by side and starts a new line when the window is too narrow.
class ChipRow : public QWidget, public SteadyPart
{
    int arrange(int room, bool move)
    {
        int x = 0, y = 0;
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        int tall = 44;
        for (auto chip : findChildren<QAbstractButton *>(QString(), Qt::FindDirectChildrenOnly))
        {
            const QSize size = chip->sizeHint().expandedTo(chip->minimumSize());
            tall = qMax(tall, size.height());
            if (x && x + size.width() > room)
            {
                x = 0;
                y += tall + 6;
            }
            if (move)
                chip->setGeometry(rtl ? room - x - size.width() : x, y, size.width(), size.height());
            x += size.width() + 6;
        }
        return y + tall;
    }

  public:
    explicit ChipRow(QWidget *parent) : QWidget(parent), SteadyPart(this)
    {
        setObjectName(QStringLiteral("chipRow"));
        setMinimumWidth(200);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(44);
    }

  protected:
    void takeHeight() Q_DECL_OVERRIDE { setFixedHeight(glidingHeight()); }
    void placeAgain() Q_DECL_OVERRIDE { setFixedHeight(arrange(width(), true)); }
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE
    {
        QWidget::resizeEvent(event);
        if (isGliding())
            placeGliding();
        else
            setFixedHeight(arrange(width(), true));
    }
};
// One section of a page is one card: a band with its title at the top and its rows below it.
class GroupCard : public SurfaceCard
{
    QWidget *title = 0;

  public:
    explicit GroupCard(QWidget *parent) : SurfaceCard(parent)
    {
        setObjectName(QStringLiteral("groupCard"));
        auto rows = new QVBoxLayout(this);
        rows->setContentsMargins(6, 6, 6, 6);
        rows->setSpacing(5);
        // Its rows may wrap in a narrow window, so it must be free to take the height they need.
        QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Minimum);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }
    QVBoxLayout *rows() const { return static_cast<QVBoxLayout *>(layout()); }
    void setHead(QWidget *head)
    {
        title = head;
        rows()->insertWidget(0, head);
    }
    QWidget *head() const { return title; }

  protected:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE
    {
        SurfaceCard::paintEvent(event);
        QPainter painter(this);
        const bool dark = Theme::isDark(this);
        const QColor line = Theme::color("border", dark);
        int first = 1;
        if (title && layout()->count() > 1)
        {
            painter.setRenderHint(QPainter::Antialiasing);
            const qreal edge = title->geometry().bottom() + 3;
            QPainterPath face, band;
            face.addRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 15, 15);
            band.addRect(QRectF(0, 0, width(), edge));
            painter.fillPath(face.intersected(band), Theme::mix(Theme::color("surface", dark), Theme::color("elevated", dark), .5));
            painter.setRenderHint(QPainter::Antialiasing, false);
            first = 2;
        }
        painter.setPen(QPen(line, 1));
        for (int i = first; i < layout()->count(); ++i)
            if (auto row = layout()->itemAt(i)->widget())
                if (row->isVisible())
                    painter.drawLine(20, row->y() - 3, width() - 20, row->y() - 3);
    }
};
// The round sign at the start of a lit page header.
class HeroEmblem : public QWidget
{
    QString icon;
    QColor ink;

  public:
    HeroEmblem(const QString &name, const QColor &color, QWidget *parent, int side = 54)
        : QWidget(parent), icon(name), ink(color)
    {
        setFixedSize(side, side);
    }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QColor wash = ink;
        wash.setAlpha(46);
        painter.setPen(Qt::NoPen);
        painter.setBrush(wash);
        painter.drawEllipse(QRectF(rect()));
        const qreal inset = width() * .25;
        VectorIcons::paint(&painter, icon, QRectF(rect()).adjusted(inset, inset, -inset, -inset), ink);
    }
};
// One step of the installation, with its number and state.
class StageStep : public QWidget
{
  public:
    enum State { Waiting, Active, Done, Skipped, Failed };
    StageStep(int index, const QString &title, const QStringList &stateNames, QWidget *parent)
        : QWidget(parent), number(index), heading(title), names(stateNames)
    {
        setFixedHeight(72);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }
    State state() const { return current; }
    void setState(State value)
    {
        current = value;
        update();
    }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::isDark(this), rtl = layoutDirection() == Qt::RightToLeft;
        const QColor tone = current == Done ? Tone::good() : current == Skipped ? Tone::warning() : current == Failed ? Tone::bad() : Tone::update();
        const bool quiet = current == Waiting;
        painter.setPen(Qt::NoPen);
        painter.setBrush(current == Active ? Tone::wash(tone, dark) : Theme::color("surface", dark));
        painter.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 16, 16);
        const QRectF circle(rtl ? width() - 16 - 38 : 16, (height() - 38) / 2., 38, 38);
        painter.setPen(Qt::NoPen);
        painter.setBrush(quiet ? Theme::color("elevated", dark) : current == Active ? tone : Tone::wash(tone, dark));
        painter.drawEllipse(circle);
        QFont face = font();
        face.setPixelSize(15);
        face.setWeight(QFont::Bold);
        painter.setFont(face);
        if (current == Done || current == Skipped || current == Failed)
            VectorIcons::paint(&painter, current == Done ? QStringLiteral("check") : current == Failed ? QStringLiteral("alert") : QStringLiteral("minimize"),
                               circle.adjusted(10, 10, -10, -10), Tone::ink(tone, dark));
        else
        {
            painter.setPen(quiet ? Theme::color("muted", dark) : QColor(Qt::white)); // Tone::update() is deep enough for white.
            painter.drawText(circle, Qt::AlignCenter, QString::number(number));
        }
        const QRect area = rtl ? QRect(12, 0, width() - 80, height()) : QRect(68, 0, width() - 80, height());
        const int align = Qt::AlignAbsolute | Qt::AlignVCenter | (rtl ? Qt::AlignRight : Qt::AlignLeft);
        painter.setPen(Theme::color("text", dark));
        painter.drawText(area.adjusted(0, 12, 0, -34), align,
                         painter.fontMetrics().elidedText(heading, Qt::ElideRight, area.width()));
        face.setPixelSize(12);
        face.setWeight(QFont::Normal);
        painter.setFont(face);
        painter.setPen(quiet ? Theme::color("muted", dark) : Tone::ink(tone, dark));
        painter.drawText(area.adjusted(0, 38, 0, -12), align, names.value(int(current)));
    }

  private:
    int number;
    QString heading;
    QStringList names;
    State current = Waiting;
};
} // namespace shellui
#endif
