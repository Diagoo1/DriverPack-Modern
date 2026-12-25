// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef STEADY_PART_H
#define STEADY_PART_H
#include <QPair>
#include <QPointer>
#include <QVector>
#include <QWidget>

// A part that puts its children in columns or lines of its own. While the menu moves, the children glide from
// their places at one width to those at the other instead of jumping where the number of columns changes.
class SteadyPart
{
    QWidget *m_self;
    QVector<QPair<QPointer<QWidget>, QRect>> m_ends[2];
    int m_tall[2] = {0, 0};
    qreal m_at = 0;
    bool m_held = false;

  public:
    explicit SteadyPart(QWidget *self) : m_self(self) {}
    virtual ~SteadyPart() {}
    // What the part looks like now belongs to this end: 0 beside the icons, 1 beside the open menu.
    void remember(int end)
    {
        m_ends[end].clear();
        for (QObject *child : m_self->children())
            if (auto widget = qobject_cast<QWidget *>(child))
                m_ends[end] << qMakePair(QPointer<QWidget>(widget), widget->geometry());
        m_tall[end] = m_self->height();
    }
    void glide(qreal at)
    {
        m_held = true;
        m_at = at;
        placeGliding();
        takeHeight();
    }
    void letGo()
    {
        if (!m_held)
            return;
        m_held = false;
        placeAgain();
    }

  protected:
    bool isGliding() const { return m_held; }
    int glidingHeight() const { return qRound(m_tall[0] + (m_tall[1] - m_tall[0]) * m_at); }
    void placeGliding()
    {
        const auto between = [this](int a, int b) { return qRound(a + (b - a) * m_at); };
        for (int i = 0; i < qMin(m_ends[0].size(), m_ends[1].size()); ++i)
        {
            QWidget *widget = m_ends[0][i].first;
            if (!widget || widget != m_ends[1][i].first)
                continue;
            const QRect a = m_ends[0][i].second, b = m_ends[1][i].second;
            const int left = between(a.left(), b.left()), top = between(a.top(), b.top());
            widget->setGeometry(left, top, between(a.right(), b.right()) - left + 1, between(a.bottom(), b.bottom()) - top + 1);
        }
    }
    virtual void takeHeight() = 0;
    virtual void placeAgain() = 0;
};
#endif
