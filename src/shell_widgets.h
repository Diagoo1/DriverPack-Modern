// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_SHELL_WIDGETS_H
#define DRIVERPACK_SHELL_WIDGETS_H
// Cards used from the start page to the result page: number tiles, icon tiles, state pills and steps.
#include "appearance.h"
#include "motion.h"
#include "theme.h"
#include "vector_icons.h"
#include <QAbstractButton>
#include <QApplication>
#include <QLabel>
#include <QPainter>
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
inline QColor ink(const QColor &tone, bool dark) { const QColor own = Theme::tileInk(tone); return own.isValid() ? own : Theme::mix(tone, dark ? Qt::white : Qt::black, dark ? .45 : .28); }
inline QColor wash(const QColor &tone, bool dark) { return Theme::tileInk(tone).isValid() ? tone : Theme::mix(Theme::color("surface", dark), tone, dark ? .26 : .12); }
// The tile of a device type. Icons and tiles paint it as it is, with its own ink.
inline QColor device(const QString &icon)
{
    if (icon == QStringLiteral("monitor") || icon == QStringLiteral("layers") || icon == QStringLiteral("storage") ||
        icon == QStringLiteral("usb"))
        return Theme::tile(Theme::Blue);
    if (icon == QStringLiteral("network") || icon == QStringLiteral("bluetooth"))
        return Theme::tile(Theme::Green);
    if (icon == QStringLiteral("audio"))
        return Theme::tile(Theme::Pink);
    if (icon == QStringLiteral("mouse") || icon == QStringLiteral("keyboard") || icon == QStringLiteral("printer") ||
        icon == QStringLiteral("camera"))
        return Theme::tile(Theme::Purple);
    if (icon == QStringLiteral("apps"))
        return quiet();
    return Theme::tile(Theme::Yellow);
}
// The tile of a page, by its icon in the menu.
inline QColor page(const QString &icon)
{
    if (icon == QStringLiteral("wrench"))
        return Theme::tile(Theme::Green);
    if (icon == QStringLiteral("apps"))
        return Theme::tile(Theme::Purple);
    if (icon == QStringLiteral("shield"))
        return Theme::tile(Theme::Pink);
    if (icon == QStringLiteral("activity"))
        return Theme::tile(Theme::Yellow);
    if (icon == QStringLiteral("layers"))
        return Theme::tile(Theme::Blue);
    return quiet();
}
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
    painter->setBrush(Tone::wash(tone, dark));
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
    bool stage = false, filled = false;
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
    // The whole tile takes its colour, not only the icon.
    void useFill() { filled = true; }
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
        if (stage)
        {
            paintOnStage(&painter, rtl, focused ? 1 : amount);
            return;
        }
        QColor face = Theme::color("surface", dark);
        if (isChecked() || filled)
            face = Tone::wash(tone, dark);
        painter.setPen(filled ? QPen(Qt::NoPen) : QPen(Theme::color("border", dark), 1));
        painter.setBrush(face);
        painter.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 16, 16);
        painter.setPen(Qt::NoPen);
        painter.setBrush(hoverVeil(dark, focused ? 1 : amount));
        painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 15, 15);
        const bool tight = width() < 200;
        const int side = tight ? 38 : 44, pad = tight ? 12 : 18;
        const QRectF spot(rtl ? width() - pad - side : pad, (height() - side) / 2, side, side);
        if (filled)
        {
            painter.setBrush(QColor(255, 255, 255, 105));
            painter.drawRoundedRect(spot, side * .28, side * .28);
            VectorIcons::paint(&painter, icon, spot.adjusted(side * .24, side * .24, -side * .24, -side * .24), Tone::ink(tone, dark));
        }
        else
            paintIconTile(&painter, spot, icon, color, dark);
        const int start = pad + side + (tight ? 10 : 14), end = tight ? 8 : 12;
        const QRect area = rtl ? QRect(end, 0, width() - start - end, height()) : QRect(start, 0, width() - start - end, height());
        const int align = Qt::AlignAbsolute | (rtl ? Qt::AlignRight : Qt::AlignLeft);
        QFont big = font();
        big.setPixelSize(lead);
        big.setWeight(QFont::Bold);
        painter.setFont(big);
        painter.setPen(filled ? Tone::ink(tone, dark) : isEnabled() ? Theme::color("text", dark) : Theme::color("muted", dark));
        const bool up = raised();
        painter.drawText(area.adjusted(0, up ? 5 : 14, 0, -height() / 2 + (up ? -5 : 4)), align | Qt::AlignVCenter,
                         painter.fontMetrics().elidedText(number, Qt::ElideRight, area.width()));
        painter.setPen(filled ? Tone::ink(tone, dark) : Theme::color("muted", dark));
        drawCaption(&painter, area.adjusted(0, height() / 2 + (up ? -4 : 7), 0, 0), align);
    }

  private:
    void paintOnStage(QPainter *painter, bool rtl, qreal light)
    {
        const bool quiet = !isEnabled();
        painter->setPen(isChecked() ? QPen(QColor(255, 255, 255, 120), 1) : QPen(Qt::NoPen));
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
        return QSize(14 + (icon.isEmpty() ? 0 : 25) + words.width(text()) + 8 + words.width(count) + 16, 38);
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
        const QRectF area = QRectF(rect()).adjusted(.5, .5, -.5, -.5);
        painter.setPen(QPen(isChecked() ? Theme::color("accent", dark) : Theme::color("border", dark), 1));
        painter.setBrush(isChecked() ? Tone::wash(Tone::update(), dark) : Theme::color("surface", dark));
        painter.drawRoundedRect(area, 12, 12);
        painter.setPen(Qt::NoPen);
        painter.setBrush(hoverVeil(dark, focused ? 1 : amount));
        painter.drawRoundedRect(area, 12, 12);
        const QColor ink = isChecked() ? Tone::ink(Tone::update(), dark) : Theme::color("text", dark);
        int at = 14;
        auto place = [&](int size) { const int x = rtl ? width() - at - size : at; at += size; return x; };
        if (!icon.isEmpty())
        {
            VectorIcons::paint(&painter, icon, QRectF(place(17), (height() - 17) / 2., 17, 17),
                               isChecked() ? ink : Theme::color("muted", dark));
            at += 8;
        }
        const int wide = QFontMetrics(face(true)).width(text()) + 1, narrow = QFontMetrics(face(true)).width(count) + 1;
        painter.setFont(face(isChecked()));
        painter.setPen(ink);
        painter.drawText(QRect(place(wide), 0, wide, height()), Qt::AlignCenter, text());
        at += 7;
        painter.setFont(face(true));
        painter.setPen(isChecked() ? ink : Theme::color("muted", dark));
        painter.drawText(QRect(place(narrow), 0, narrow, height()), Qt::AlignCenter, count);
    }
};
// A device type: a coloured tile with its icon, name and what waits there. Pressing it shows only
// that type; the other tiles turn plain until it is pressed again.
class KindTile : public QAbstractButton
{
    QString icon, note;
    QColor tone;
    bool plain;
    QVariantAnimation hover;
    qreal amount = 0;
    void shine(qreal target)
    {
        hover.stop();
        if (!qApp->property("reduceMotion").toBool())
        {
            hover.setStartValue(amount);
            hover.setEndValue(target);
            hover.start();
            return;
        }
        amount = target;
        update();
    }
    QFont face(bool bold) const
    {
        QFont value = font();
        value.setPixelSize(bold ? 15 : 13);
        value.setWeight(bold ? QFont::Bold : QFont::Normal);
        return value;
    }

  public:
    KindTile(const QString &symbol, const QString &name, const QString &caption, const QColor &color, bool quiet,
             QWidget *parent)
        : QAbstractButton(parent), icon(symbol), note(caption), tone(color), plain(quiet), hover(this)
    {
        setObjectName(QStringLiteral("kindTile"));
        setProperty("ownHover", true);
        setText(name);
        setAccessibleName(name + QLatin1Char(' ') + caption);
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
    bool isCut() const
    {
        const int room = width() - 28;
        return QFontMetrics(face(true)).width(text()) > room || QFontMetrics(face(false)).width(note) > room;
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
        const QColor fill = plain ? Theme::color("surface", dark) : Tone::wash(tone, dark);
        const QColor ink = plain ? Theme::color("text", dark) : Tone::ink(tone, dark);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Theme::mix(fill, plain && !dark ? QColor(Qt::black) : QColor(Qt::white),
                                    (focused ? 1 : amount) * (plain ? .04 : .25)));
        painter.drawRoundedRect(QRectF(rect()), 16, 16);
        VectorIcons::paint(&painter, icon, QRectF(rtl ? width() - 14 - 22 : 14, 13, 22, 22), ink);
        const int side = Qt::AlignAbsolute | Qt::AlignVCenter | (rtl ? Qt::AlignRight : Qt::AlignLeft), room = width() - 28;
        painter.setFont(face(true));
        painter.setPen(ink);
        painter.drawText(QRect(14, 42, room, 22), side, painter.fontMetrics().elidedText(text(), Qt::ElideRight, room));
        painter.setFont(face(false));
        painter.setPen(plain ? Theme::color("muted", dark) : ink);
        painter.drawText(QRect(14, 65, room, 20), side, painter.fontMetrics().elidedText(note, Qt::ElideRight, room));
    }
};
// Tiles of one size in even rows.
class TileGrid : public QWidget
{
    int arrange(int room, bool move)
    {
        const auto tiles = findChildren<QAbstractButton *>(QString(), Qt::FindDirectChildrenOnly);
        if (tiles.isEmpty())
            return 0;
        const int gap = 10, tall = 96, most = qMax(2, (room + gap) / (176 + gap));
        const int rows = (tiles.size() + most - 1) / most, columns = (tiles.size() + rows - 1) / rows;
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        for (int i = 0; move && i < tiles.size(); ++i)
        {
            // A last row that is not full stretches over the whole width as well.
            const int row = i / columns, inRow = qMin(columns, tiles.size() - row * columns), at = i % columns;
            const int left = (room + gap) * at / inRow, right = (room + gap) * (at + 1) / inRow - gap;
            tiles[i]->setGeometry(rtl ? room - right : left, row * (tall + gap), right - left, tall);
        }
        return rows * (tall + gap) - gap;
    }

  public:
    explicit TileGrid(QWidget *parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("tileGrid"));
        setMinimumWidth(200);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(96);
    }
    // The height for a known width, so the page is right from its first moment.
    void fit(int room) { setFixedHeight(arrange(room, false)); }

  protected:
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE
    {
        QWidget::resizeEvent(event);
        setFixedHeight(arrange(width(), true));
    }
};
// The laptop of the start page. While the computer is read its ring runs around; afterwards the
// ring is full and holds the number of drivers that are ready.
class LaptopArt : public QWidget
{
    QTimer tick;
    QVariantAnimation fill;
    QString words;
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
        running = true;
        span = .28;
        if (isVisible() && Motion::allowed())
            tick.start();
        update();
    }
    void finish(int ready, bool moving)
    {
        tick.stop();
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
        paintLaptop(&painter, QRectF(0, (height() - tall) / 2, width(), tall), at, span, words);
    }
};
// The large green tile of the start and loading pages.
class HomeTile : public QWidget
{
  public:
    explicit HomeTile(QWidget *parent) : QWidget(parent) {}

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Theme::tile(Theme::Green));
        painter.drawRoundedRect(QRectF(rect()), 18, 18);
    }
};
// Puts its children side by side and starts a new line when the window is too narrow.
class ChipRow : public QWidget
{
    int arrange(int room, bool move)
    {
        int x = 0, y = 0;
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        int tall = 38;
        for (auto chip : findChildren<QAbstractButton *>(QString(), Qt::FindDirectChildrenOnly))
        {
            const QSize size = chip->sizeHint().expandedTo(chip->minimumSize());
            tall = qMax(tall, size.height());
            if (x && x + size.width() > room)
            {
                x = 0;
                y += tall + 8;
            }
            if (move)
                chip->setGeometry(rtl ? room - x - size.width() : x, y, size.width(), size.height());
            x += size.width() + 8;
        }
        return y + tall;
    }

  public:
    explicit ChipRow(QWidget *parent) : QWidget(parent)
    {
        setObjectName(QStringLiteral("chipRow"));
        setMinimumWidth(200);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(38);
    }

  protected:
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE
    {
        QWidget::resizeEvent(event);
        setFixedHeight(arrange(width(), true));
    }
};
// Rows that belong together share one card; a thin line separates them.
class GroupCard : public SurfaceCard
{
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

  protected:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE
    {
        SurfaceCard::paintEvent(event);
        QPainter painter(this);
        painter.setPen(QPen(Theme::color("border", Theme::isDark(this)), 1));
        for (int i = 1; i < layout()->count(); ++i)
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
    enum State { Waiting, Active, Done, Skipped };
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
        const QColor tone = current == Done ? Tone::good() : current == Skipped ? Tone::warning() : Tone::update();
        const bool quiet = current == Waiting;
        painter.setPen(QPen(Theme::color("border", dark), 1));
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
        if (current == Done || current == Skipped)
            VectorIcons::paint(&painter, current == Done ? QStringLiteral("check") : QStringLiteral("minimize"),
                               circle.adjusted(10, 10, -10, -10), Tone::ink(tone, dark));
        else
        {
            painter.setPen(quiet ? Theme::color("muted", dark) : QColor(Qt::white));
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
