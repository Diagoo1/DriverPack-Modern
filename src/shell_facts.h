// SPDX-License-Identifier: GPL-3.0-or-later
// Cards of facts about the computer: every computer reports others, so nothing here has a fixed height.
#ifndef DRIVERPACK_SHELL_FACTS_H
#define DRIVERPACK_SHELL_FACTS_H
#include "shell_common.h"
#include <QSharedPointer>
#include <QTextLayout>
#include "steady_part.h"

struct FactRecord
{
    QString title;
    QVector<QPair<QString, QString>> facts;
    qreal part = -1; // A bar under the title: how much is in use or charged.
    bool alarm = false;
};
// Names and values under each other, painted by one widget. A long value goes on in the next line,
// inside a word when it must, so nothing is ever cut.
class FactList : public QWidget
{
    enum { Gap = 16, Line = 9, Between = 18 };
    QVector<FactRecord> records;
    mutable QHash<int, int> heights;
    mutable QHash<QString, int> widths;
    // Shaped once; a new width only breaks the lines again.
    mutable QHash<QString, QSharedPointer<QTextLayout>> shaped;

    QFont face(bool title = false) const
    {
        QFont result = font();
        result.setPixelSize(title ? 15 : 14);
        result.setBold(title);
        return result;
    }
    int widthOf(const QString &text) const
    {
        auto known = widths.constFind(text);
        if (known == widths.constEnd())
            known = widths.insert(text, QFontMetrics(face()).width(text) + 2);
        return *known;
    }
    // Lays the text out and paints it when there is a painter. Returns its height.
    int words(const QString &text, const QFont &font, int x, int y, int width, bool measured, QPainter *painter) const
    {
        const int single = QFontMetrics(font).height();
        if (!painter && measured && widthOf(text) <= width)
            return single;
        auto &kept = shaped[text + QString::number(font.pixelSize())];
        if (!kept)
            kept = QSharedPointer<QTextLayout>(new QTextLayout(text, font));
        QTextLayout &layout = *kept;
        QTextOption option;
        // An identifier without spaces fills its lines; breaking it at its marks leaves holes.
        option.setWrapMode(text.contains(QLatin1Char(' ')) ? QTextOption::WrapAtWordBoundaryOrAnywhere : QTextOption::WrapAnywhere);
        option.setTextDirection(text.isRightToLeft() ? Qt::RightToLeft : Qt::LeftToRight);
        option.setAlignment(Qt::AlignAbsolute | (layoutDirection() == Qt::RightToLeft ? Qt::AlignRight : Qt::AlignLeft));
        layout.setTextOption(option);
        layout.beginLayout();
        qreal height = 0;
        for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine())
        {
            line.setLineWidth(qMax(20, width));
            line.setPosition(QPointF(0, height));
            height += line.height();
        }
        layout.endLayout();
        if (painter)
            layout.draw(painter, QPointF(x, y));
        return qMax(single, qCeil(height));
    }
    // One walk over the records for measuring, painting and finding the fact under the pointer.
    int walk(int width, QPainter *painter, const QRect &wanted, const QPoint &point, QPair<QString, QString> *found) const
    {
        const bool rtl = layoutDirection() == Qt::RightToLeft, dark = Theme::isDark(this);
        int names = 0;
        for (const auto &record : records)
            for (const auto &fact : record.facts)
                names = qMax(names, widthOf(fact.first));
        names = qMin(names, width * 42 / 100);
        const int values = width - names - Gap;
        const int nameX = rtl ? width - names : 0, valueX = rtl ? 0 : names + Gap;
        int y = 0;
        for (int i = 0; i < records.size(); ++i)
        {
            const auto &record = records[i];
            if (i)
            {
                if (painter)
                {
                    painter->setPen(QPen(Theme::color("border", dark), 1));
                    painter->drawLine(0, y + Between / 2, width, y + Between / 2);
                }
                y += Between;
            }
            if (!record.title.isEmpty())
            {
                if (painter)
                    painter->setPen(Theme::color("text", dark));
                y += words(record.title, face(true), 0, y, width, false, painter) + Line;
            }
            if (record.part >= 0)
            {
                if (painter)
                {
                    const QRectF track(0, y, width, 7);
                    QRectF filled = track;
                    filled.setWidth(qMax<qreal>(7, width * qBound<qreal>(0, record.part, 1)));
                    if (rtl)
                        filled.moveRight(width);
                    painter->setPen(Qt::NoPen);
                    painter->setBrush(Theme::color("elevated", dark));
                    painter->drawRoundedRect(track, 3.5, 3.5);
                    painter->setBrush(record.alarm ? Tone::ink(Tone::warning(), dark) : Theme::color("link", dark));
                    painter->drawRoundedRect(filled, 3.5, 3.5);
                }
                y += 7 + Line + 2;
            }
            for (int n = 0; n < record.facts.size(); ++n)
            {
                const auto &fact = record.facts[n];
                const int tall = qMax(words(fact.first, face(), nameX, y, names, true, 0),
                                      words(fact.second, face(), valueX, y, values, true, 0));
                if (painter && y + tall >= wanted.top() && y <= wanted.bottom())
                {
                    painter->setPen(Theme::color("muted", dark));
                    words(fact.first, face(), nameX, y, names, true, painter);
                    painter->setPen(Theme::color("text", dark));
                    words(fact.second, face(), valueX, y, values, true, painter);
                }
                if (found && point.y() >= y - Line / 2 && point.y() < y + tall + Line / 2)
                    *found = fact;
                y += tall + (n + 1 < record.facts.size() ? Line : 0);
            }
        }
        return y;
    }
    QPair<QString, QString> factAt(const QPoint &point) const
    {
        QPair<QString, QString> found;
        walk(width(), 0, QRect(), point, &found);
        return found;
    }

  public:
    FactList(const QVector<FactRecord> &list, QWidget *parent) : QWidget(parent), records(list)
    {
        setObjectName(QStringLiteral("factList"));
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
        QStringList all;
        for (const auto &record : records)
        {
            if (!record.title.isEmpty())
                all << record.title;
            for (const auto &fact : record.facts)
                all << fact.first + QStringLiteral(": ") + fact.second;
        }
        setAccessibleName(all.join(QLatin1Char('\n')));
    }
    int heightForWidth(int width) const Q_DECL_OVERRIDE
    {
        if (heights.contains(width))
            return heights.value(width);
        if (heights.size() > 200)
            heights.clear();
        const int tall = walk(width, 0, QRect(), QPoint(), 0);
        heights.insert(width, tall);
        return tall;
    }
    QSize sizeHint() const Q_DECL_OVERRIDE { return QSize(340, heightForWidth(340)); }
    QSize minimumSizeHint() const Q_DECL_OVERRIDE { return QSize(160, 0); }

  protected:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        walk(width(), &painter, event->rect(), QPoint(), 0);
    }
    void changeEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        QWidget::changeEvent(event);
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange)
        {
            heights.clear();
            widths.clear();
            shaped.clear();
            updateGeometry();
        }
    }
    void mouseDoubleClickEvent(QMouseEvent *event) Q_DECL_OVERRIDE
    {
        const QString value = factAt(event->pos()).second;
        if (event->button() == Qt::LeftButton && !value.isEmpty())
            QApplication::clipboard()->setText(value);
    }
    void contextMenuEvent(QContextMenuEvent *event) Q_DECL_OVERRIDE
    {
        const auto fact = factAt(event->pos());
        if (fact.second.isEmpty())
            return;
        ProjectMenu menu(this);
        auto value = menu.addAction(UiLanguage::text(QStringLiteral("Copy value"), QString::fromUtf8("نسخ القيمة")));
        auto row = menu.addAction(UiLanguage::text(QStringLiteral("Copy row"), QString::fromUtf8("نسخ السطر")));
        connect(value, &QAction::triggered, this, [fact]() { QApplication::clipboard()->setText(fact.second); });
        connect(row, &QAction::triggered, this,
                [fact]() { QApplication::clipboard()->setText(fact.first + QStringLiteral(": ") + fact.second); });
        menu.exec(event->globalPos());
    }
};
// Cards in columns. Each card is as tall as its own content and goes under the shortest column.
class CardColumns : public QWidget, public SteadyPart
{
    enum { Space = 16 };
    QVector<QWidget *> cards;
    mutable QHash<int, int> heights;
    int settled = -1;

    int place(int width, bool move)
    {
        if (isGliding())
        {
            if (move)
                placeGliding();
            return glidingHeight();
        }
        if (!move && heights.contains(width))
            return heights.value(width);
        const int count = qMin(qMax(1, cards.size()), width >= 1240 ? 3 : width >= 700 ? 2 : 1);
        const int each = (width - (count - 1) * Space) / count;
        QVector<int> bottoms(count, 0);
        QVector<int> last(count, -1);
        QVector<QRect> places(cards.size());
        for (int i = 0; i < cards.size(); ++i)
        {
            int column = 0;
            for (int c = 1; c < count; ++c)
                if (bottoms[c] < bottoms[column])
                    column = c;
            auto inside = cards[i]->layout();
            const int tall = inside && inside->hasHeightForWidth() ? inside->totalHeightForWidth(each)
                                                                   : cards[i]->sizeHint().height();
            const int x = column * (each + Space);
            places[i] = QRect(layoutDirection() == Qt::RightToLeft ? width - x - each : x, bottoms[column], each, tall);
            bottoms[column] += tall + Space;
            last[column] = i;
        }
        int full = 0;
        for (int bottom : bottoms)
            full = qMax(full, bottom);
        if (move)
        {
            // Columns that end almost together end exactly together.
            for (int c = 0; c < count; ++c)
                if (last[c] >= 0 && full - bottoms[c] <= 44)
                    places[last[c]].setHeight(places[last[c]].height() + full - bottoms[c]);
            for (int i = 0; i < cards.size(); ++i)
                cards[i]->setGeometry(places[i]);
        }
        if (heights.size() > 200)
            heights.clear();
        heights.insert(width, qMax(0, full - Space));
        return qMax(0, full - Space);
    }

  public:
    explicit CardColumns(QWidget *parent) : QWidget(parent), SteadyPart(this)
    {
        setObjectName(QStringLiteral("diagnosticCardGrid"));
        QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }
    void addCard(QWidget *card)
    {
        // Its place is counted from the corner of the columns.
        card->setParent(this);
        cards << card;
        heights.clear();
        updateGeometry();
    }
    bool isEmpty() const { return cards.isEmpty(); }
    int heightForWidth(int width) const Q_DECL_OVERRIDE { return const_cast<CardColumns *>(this)->place(width, false); }
    QSize sizeHint() const Q_DECL_OVERRIDE { return QSize(700, const_cast<CardColumns *>(this)->place(700, false)); }
    QSize minimumSizeHint() const Q_DECL_OVERRIDE { return QSize(200, 0); }
    // For the visual checks: no card stands on another, is cut or has an empty half.
    bool isTidy() const
    {
        for (int i = 0; i < cards.size(); ++i)
        {
            const int needed = cards[i]->layout()->totalHeightForWidth(cards[i]->width());
            if (cards[i]->parentWidget() != this || cards[i]->height() < needed || cards[i]->height() > needed + 45 || !rect().contains(cards[i]->geometry()))
                return false;
            for (int k = 0; k < i; ++k)
                if (cards[i]->geometry().intersects(cards[k]->geometry()))
                    return false;
        }
        return true;
    }

  protected:
    void takeHeight() Q_DECL_OVERRIDE { updateGeometry(); }
    void placeAgain() Q_DECL_OVERRIDE
    {
        heights.clear();
        settled = place(width(), true);
        updateGeometry();
    }
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE
    {
        QWidget::resizeEvent(event);
        settled = place(width(), true);
    }
    bool event(QEvent *event) Q_DECL_OVERRIDE
    {
        if (event->type() == QEvent::LayoutRequest || event->type() == QEvent::LayoutDirectionChange)
        {
            // Cards report every small change inside; the page hears of it only when it needs another height.
            heights.clear();
            const int tall = place(width(), true);
            if (tall != settled)
                updateGeometry();
            settled = tall;
        }
        return QWidget::event(event);
    }
};
#endif
