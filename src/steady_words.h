// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef STEADY_WORDS_H
#define STEADY_WORDS_H
#include "steady_part.h"
#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QPointer>
#include <QSharedPointer>
#include <QStyle>
#include <QTextDocument>
#include <QTextLayout>
#include <QtMath>

// Wrapped words while the page beside the menu changes its width. Breaking the lines again on every step
// makes whole rows jump; here each text goes from its first form to its last one: its height grows step by
// step, words that keep their place stay as they are and only the others fade over.
class SteadyWords : public QObject
{
    struct Form
    {
        int width = 0, height = 0;
        qreal tall = 0;
        QSharedPointer<QTextLayout> text;
    };
    struct Words
    {
        QPointer<QLabel> label;
        int least = 0, most = 0;
        bool loose = false;
        Form ends[2];
        QRegion shared;
    };
    QVector<Words> m_words;
    // Whole rows of a card: what stands in them may share the height in many ways, the row itself just glides.
    struct Row
    {
        QPointer<QWidget> widget;
        int least = 0, most = 0, ends[2];
    };
    QVector<Row> m_rows;
    // Their widgets, to know that they still live.
    QVector<QPair<QPointer<QWidget>, SteadyPart *>> m_parts;
    bool m_holding = false;
    qreal m_at = 0;

    static QSharedPointer<QTextLayout> shape(QLabel *label, Qt::Alignment side, int width, qreal *tall)
    {
        QSharedPointer<QTextLayout> text(new QTextLayout(label->text(), label->font(), label));
        QTextOption option(side & Qt::AlignHorizontal_Mask);
        option.setWrapMode(QTextOption::WordWrap);
        option.setTextDirection(label->layoutDirection());
        text->setTextOption(option);
        text->setCacheEnabled(true);
        const qreal leading = label->fontMetrics().leading();
        qreal y = -leading;
        text->beginLayout();
        for (QTextLine line = text->createLine(); line.isValid(); line = text->createLine())
        {
            line.setLineWidth(width);
            y += leading;
            line.setPosition(QPointF(0, y));
            y += line.height();
        }
        text->endLayout();
        *tall = y;
        return text;
    }
    // The part of the narrow form where both forms show the same words, counted from its corner.
    static QRegion sharedPart(const QTextLayout &a, const QTextLayout &b, int width, int otherWidth, bool right)
    {
        QRegion part;
        for (int i = 0; i < qMin(a.lineCount(), b.lineCount()); ++i)
        {
            const QTextLine one = a.lineAt(i), two = b.lineAt(i);
            const int top = qFloor(one.y()), bottom = qCeil(one.y() + one.height());
            if (one.textLength() == two.textLength())
            {
                part += QRect(right ? width - 20000 : 0, top, 20000, bottom - top);
                continue;
            }
            const bool first = one.textLength() < two.textLength();
            const QTextLine &longer = first ? two : one;
            const int until = longer.textStart() + qMin(one.textLength(), two.textLength());
            const int room = first ? otherWidth : width;
            const qreal x = longer.cursorToX(until);
            const int length = qMax(0, qRound(right ? room - x : x));
            part += QRect(right ? width - length : 0, top, length, bottom - top);
            break;
        }
        return part;
    }

  public:
    explicit SteadyWords(QObject *parent) : QObject(parent) {}
    bool isHolding() const { return m_holding; }
    // "lay" gives the page the width it has at one end: 0 beside the icons, 1 beside the open menu.
    template <class Lay> void hold(QWidget *page, int now, Lay lay)
    {
        release();
        m_holding = true;
        for (auto widget : page->findChildren<QWidget *>())
            if (widget->isVisible())
            {
                if (auto part = dynamic_cast<SteadyPart *>(widget))
                    m_parts << qMakePair(QPointer<QWidget>(widget), part);
                if ((widget->parentWidget()->objectName() == QStringLiteral("groupCard") || widget->objectName() == QStringLiteral("pageHero")) && widget->minimumHeight() != widget->maximumHeight())
                {
                    Row row;
                    row.widget = widget;
                    row.least = widget->minimumHeight();
                    row.most = widget->maximumHeight();
                    m_rows << row;
                }
            }
        QVector<Words> found;
        for (auto label : page->findChildren<QLabel *>())
        {
            if (!label->isVisible() || !label->wordWrap() || label->pixmap() || label->text().isEmpty() ||
                label->textFormat() == Qt::RichText || (label->textFormat() == Qt::AutoText && Qt::mightBeRichText(label->text())) ||
                label->minimumHeight() == label->maximumHeight())
                continue;
            Words words;
            words.label = label;
            words.least = label->minimumHeight();
            words.most = label->maximumHeight();
            found << words;
        }
        for (int end : {1 - now, now})
        {
            // Columns that step aside in a narrow row need another round before the heights are final.
            for (int round = 0; round < 3; ++round)
            {
                for (const Words &words : found)
                    words.label->updateGeometry();
                lay(end);
            }
            for (Words &words : found)
            {
                words.ends[end].width = words.label->contentsRect().width();
                words.ends[end].height = words.label->height();
                // A label that only fills spare room of its row does not decide the height of anything.
                words.loose = words.loose || words.label->height() > words.label->heightForWidth(words.label->width()) + 1;
            }
            for (const auto &part : m_parts)
                part.second->remember(end);
            for (Row &row : m_rows)
                row.ends[end] = row.widget->height();
        }
        for (Words &words : found)
        {
            QLabel *label = words.label;
            const Qt::Alignment side = QStyle::visualAlignment(label->layoutDirection(), label->alignment());
            Form *ends = words.ends;
            if (ends[0].width == ends[1].width || (side & (Qt::AlignHCenter | Qt::AlignJustify)))
                continue;
            for (int end = 0; end < 2; ++end)
                ends[end].text = shape(label, side, ends[end].width, &ends[end].tall);
            if (ends[0].text->lineCount() == 1 && ends[1].text->lineCount() == 1 && ends[0].height == ends[1].height)
                continue;
            words.shared = sharedPart(*ends[0].text, *ends[1].text, ends[0].width, ends[1].width, side & Qt::AlignRight);
            label->installEventFilter(this);
            m_words << words;
        }
        move(now);
    }
    void move(qreal at)
    {
        m_at = at;
        for (const Words &words : m_words)
            if (words.label)
            {
                const int height = qRound(words.ends[0].height + (words.ends[1].height - words.ends[0].height) * at);
                if (words.loose)
                {
                    words.label->update();
                    continue;
                }
                if (words.label->minimumHeight() != height || words.label->maximumHeight() != height)
                    words.label->setFixedHeight(height);
                words.label->update();
            }
        for (const Row &row : m_rows)
            if (row.widget)
                row.widget->setFixedHeight(qRound(row.ends[0] + (row.ends[1] - row.ends[0]) * at));
        for (const auto &part : m_parts)
            if (part.first)
                part.second->glide(at);
    }
    void release()
    {
        m_holding = false;
        for (const Words &words : m_words)
            if (words.label)
            {
                words.label->removeEventFilter(this);
                words.label->setMinimumHeight(words.least);
                words.label->setMaximumHeight(words.most);
                words.label->update();
            }
        m_words.clear();
        for (const Row &row : m_rows)
            if (row.widget)
            {
                row.widget->setMinimumHeight(row.least);
                row.widget->setMaximumHeight(row.most);
            }
        m_rows.clear();
        for (const auto &part : m_parts)
            if (part.first)
                part.second->letGo();
        m_parts.clear();
    }

  protected:
    bool eventFilter(QObject *object, QEvent *event) Q_DECL_OVERRIDE
    {
        if (event->type() != QEvent::Paint)
            return QObject::eventFilter(object, event);
        for (const Words &words : m_words)
        {
            if (words.label != object)
                continue;
            QLabel *label = words.label;
            const QRect area = label->contentsRect();
            const Qt::Alignment side = QStyle::visualAlignment(label->layoutDirection(), label->alignment());
            const bool right = side & Qt::AlignRight;
            const qreal tall = words.ends[0].tall + (words.ends[1].tall - words.ends[0].tall) * m_at;
            const qreal top = area.top() + (side & Qt::AlignVCenter ? (area.height() - tall) / 2 : side & Qt::AlignBottom ? area.height() - tall : 0);
            QPainter painter(label);
            painter.setPen(label->palette().color(label->foregroundRole()));
            // Each form keeps its own width, counted from the side where the reading begins.
            const auto corner = [&](int end) { return QPointF(right ? area.right() + 1 - words.ends[end].width : area.left(), top); };
            const QRegion shared = words.shared.translated(qRound(corner(0).x()), qRound(top));
            painter.setClipRegion(shared);
            words.ends[0].text->draw(&painter, corner(0));
            painter.setClipRegion(QRegion(label->rect()).subtracted(shared));
            for (int end = 0; end < 2; ++end)
            {
                painter.setOpacity(end ? m_at : 1 - m_at);
                words.ends[end].text->draw(&painter, corner(end));
            }
            return true;
        }
        return QObject::eventFilter(object, event);
    }
};
#endif
