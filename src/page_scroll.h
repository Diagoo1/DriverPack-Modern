#ifndef PAGE_SCROLL_H
#define PAGE_SCROLL_H
#include <QElapsedTimer>
#include <QEvent>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>

// A scroll area that always comes to rest. At some widths the scroll bar makes wrapped words need another
// height, that height takes the bar away again, and Qt follows the two for ever until the stack is full.
// Here a bar that goes on and off without a reason stays on until the window has another width.
class PageScroll : public QScrollArea
{
    enum { Deepest = 3, Turns = 4, Moment = 400 };
    int m_depth = 0, m_turns = 0;
    bool m_bar = false, m_restless = false, m_held = false;
    QElapsedTimer m_since;

    void settle()
    {
        if (!m_restless || m_depth)
            return;
        m_restless = false;
        m_turns = 0;
        if (verticalScrollBarPolicy() != Qt::ScrollBarAsNeeded)
            return;
        m_held = true;
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    }

  public:
    explicit PageScroll(QWidget *parent = 0) : QScrollArea(parent)
    {
        connect(verticalScrollBar(), &QScrollBar::rangeChanged, this,
                [this](int, int most)
                {
                    if ((most > 0) == m_bar)
                        return;
                    m_bar = most > 0;
                    if (!m_since.isValid() || m_since.elapsed() > Moment)
                    {
                        m_since.start();
                        m_turns = 0;
                    }
                    if (++m_turns >= Turns)
                        m_restless = true;
                });
    }

  protected:
    bool event(QEvent *event) Q_DECL_OVERRIDE
    {
        if (event->type() == QEvent::Resize)
        {
            auto resized = static_cast<QResizeEvent *>(event);
            if (resized->size().width() != resized->oldSize().width())
            {
                m_turns = 0;
                m_restless = false;
                if (m_held)
                {
                    m_held = false;
                    setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
                }
            }
        }
        const bool handled = QScrollArea::event(event);
        settle();
        return handled;
    }
    bool eventFilter(QObject *object, QEvent *event) Q_DECL_OVERRIDE
    {
        if (object != widget() || event->type() != QEvent::Resize)
        {
            const bool handled = QScrollArea::eventFilter(object, event);
            settle();
            return handled;
        }
        if (m_depth >= Deepest)
        {
            m_restless = true;
            return false;
        }
        ++m_depth;
        const bool handled = QScrollArea::eventFilter(object, event);
        --m_depth;
        settle();
        return handled;
    }
};
#endif
