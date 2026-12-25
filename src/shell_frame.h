// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_SHELL_FRAME_H
#define DRIVERPACK_SHELL_FRAME_H
#include <functional>
#include <QPixmap>
#include <QPointer>
#include <QVariantAnimation>
#include <QWidget>
class Sidebar;
class SteadyWords;
// A picture of the old page above the new one. The old picture fades while the new one rises into
// place, so the page itself is laid out once and never redrawn on every frame.
class Curtain : public QWidget
{
  public:
    // Covers an area with its present picture; nothing happens (0) where animations are off.
    static Curtain *over(QWidget *host, const QRect &area);
    // Lifts it from the page that is ready now. The page gets a moment to finish its layout.
    // "rise" is how far the new page comes from below; 0 for the same page with other contents.
    void reveal(QWidget *page, int rise);
    void reveal(QWidget *page, const QPoint &from);
    static QPixmap picture(QWidget *widget, const QRect &area);
    // The same over an area whose old picture was taken elsewhere, for a page of another height.
    static Curtain *holding(QWidget *host, const QRect &area, const QPixmap &before);
    // Called once when it is gone.
    std::function<void()> done;

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE;

  private:
    explicit Curtain(QWidget *host);
    void leave();
    QPixmap m_before, m_after;
    QVariantAnimation m_move;
    qreal m_at = 0;
    QPoint m_from;
    bool m_loose = false;
};
// The menu and the pages beside it. The page follows the edge of the menu with its real layout: what
// stands at the far side keeps its place on every step.
class ShellFrame : public QWidget
{
  public:
    explicit ShellFrame(QWidget *parent = 0);
    void setParts(Sidebar *side, QWidget *pages);
    void setCollapsed(bool collapsed, bool animated);
    bool isMoving() const { return m_move.state() != QAbstractAnimation::Stopped; }
    // For the visual checks, which go through the movement step by step.
    QVariantAnimation *movement() { return &m_move; }
    // A curtain over the pages only; the menu stays live.
    Curtain *cover();

  protected:
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE;
    void changeEvent(QEvent *event) Q_DECL_OVERRIDE;

  private:
    void place();
    void placeMenu(qreal spread);
    void placePage(int menu);
    QRect pageArea(int menu) const;
    Sidebar *m_side = 0;
    QWidget *m_pages = 0, *m_corner;
    QVariantAnimation m_move;
    SteadyWords *m_words;
};
#endif
