// SPDX-License-Identifier: GPL-3.0-or-later
// The one scene the program opens with. It stands on the colour of the window frame, so at the end the page
// slides in from the far side and what is left of the scene simply is the side menu.
#ifndef DRIVERPACK_OPENING_SCENE_H
#define DRIVERPACK_OPENING_SCENE_H
#include <functional>
#include <QElapsedTimer>
#include <QPixmap>
#include <QTimer>
#include <QVariantAnimation>
#include <QVector>
#include <QWidget>
// The ground. It is painted once for a size; a computer without a graphics driver only copies it.
class OpeningStage : public QWidget
{
  public:
    explicit OpeningStage(QWidget *parent);
    void refresh();
    // The bare ground of a part of the stage.
    QPixmap ground(const QRect &area);

  protected:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;

  private:
    QPixmap m_ground;
};
// The emblem in its ring. The ring runs around while nobody knows how long it takes and follows the
// real progress as soon as the engine reports one.
class OpeningArt : public QWidget
{
  public:
    enum { Side = 148, Emblem = 78 };
    explicit OpeningArt(QWidget *parent);
    void run();
    void progress(qreal part);
    void finish(bool moving);
    // Something the person has to look at: a sign in the ring instead of the emblem.
    void mark(const QString &sign, const QColor &color);
    bool isRunning() const { return m_running; }
    // Without its emblem, for the picture of the scene from which the emblem flies away.
    void setBare(bool bare) { m_bare = bare; }
    QRect emblem() const { return QRect((width() - Emblem) / 2, (height() - Emblem) / 2, Emblem, Emblem); }

  protected:
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE;
    void hideEvent(QHideEvent *event) Q_DECL_OVERRIDE;
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE;

  private:
    void spanTo(qreal value, int duration);
    QTimer m_tick;
    QVariantAnimation m_fill;
    QString m_sign;
    QColor m_tone;
    qreal m_at = 0, m_span = .25;
    bool m_running = false, m_bare = false, m_known = false;
};
// What was found in the computer so far. The names come one after the other.
class OpeningFinds : public QWidget
{
  public:
    explicit OpeningFinds(QWidget *parent);
    void show(const QStringList &names);
    void clear();
    int count() const { return m_names.size(); }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE;

  private:
    QStringList m_names;
    QVariantAnimation m_come;
};
// From the scene to the pages. It holds two pictures and never lays anything out while it moves.
class OpeningMove : public QWidget
{
  public:
    struct Flight
    {
        QPixmap picture;
        QRectF from, to;
    };
    // Covers the window with its present picture; "words" is what fades away, the flights are what stays.
    static OpeningMove *over(QWidget *window, OpeningStage *stage, OpeningArt *art, QWidget *name);
    // The emblem and the name land on these parts of the title bar while the page comes in.
    void reveal(const QRect &page, const QRect &emblem, const QRect &name);
    QVariantAnimation *movement() { return &m_move; }
    std::function<void()> done;

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE;

  private:
    explicit OpeningMove(QWidget *window);
    void leave();
    QPixmap m_ground, m_words, m_after;
    QRect m_wordsAt, m_page;
    QVector<Flight> m_flights;
    QVariantAnimation m_move;
    qreal m_at = 0;
    int m_slow = 0;
};
#endif
