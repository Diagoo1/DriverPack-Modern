#ifndef SDIOMODERN_APPEARANCE_H
#define SDIOMODERN_APPEARANCE_H
#include <QDialog>
#include <QWidget>
#include <QFrame>
#include <QToolButton>
#include <QPushButton>
#include <QPainterPath>
#include <QMenu>
#include <QProgressBar>
#include <QTimer>
#include <QPropertyAnimation>
#include <QPointer>

class QPainter;

class RoundedActivityBar : public QProgressBar {
    Q_OBJECT
    Q_PROPERTY(qreal visualProgress READ visualProgress WRITE setVisualProgress)
public:explicit RoundedActivityBar(QWidget *parent=0);
    qreal visualProgress()const{return m_visual;}
    void setVisualProgress(qreal value);
    int remainingAnimationMs()const;
protected:void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;void showEvent(QShowEvent*) Q_DECL_OVERRIDE;void hideEvent(QHideEvent*) Q_DECL_OVERRIDE;
private:
    void animateValue();
    QTimer m_tick;int m_phase;
    qreal m_visual;
    QPropertyAnimation m_fill;
};

class TitleButton : public QToolButton {
    Q_OBJECT
    Q_PROPERTY(qreal hoverAmount READ hoverAmount WRITE setHoverAmount)
public:
    explicit TitleButton(QWidget *parent=0);
    qreal hoverAmount()const{return m_hover;}
    void setHoverAmount(qreal value){m_hover=value;update();}
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
    void enterEvent(QEvent*) Q_DECL_OVERRIDE;
    void leaveEvent(QEvent*) Q_DECL_OVERRIDE;
    void changeEvent(QEvent*) Q_DECL_OVERRIDE;
private:
    void animateHover(qreal value);
    qreal m_hover;
    QPropertyAnimation m_animation;
};

class RoundedPanel : public QWidget {
public:
    explicit RoundedPanel(QWidget *parent=0);
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
};

class RoundedDialog : public QDialog {
public:
    explicit RoundedDialog(QWidget *parent=0);
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
    void showEvent(QShowEvent*) Q_DECL_OVERRIDE;
};

// The deep, softly lit surface behind page headers, the start page and the loading screens.
// "shade" is how much of the colours is given to the dark.
// Light and dark show their own card colour there with a breath of the chosen blend.
void paintStage(QPainter *painter,const QWidget *on,const QRectF &area,qreal radius,bool mirrored,qreal shade=.42);
// The thin waves in the far part of such a surface.
void paintWaves(QPainter *painter,const QRectF &area,bool mirrored,const QColor &ink);
// The frame of the main window: a quiet neutral shade, or one blend over the title bar and the menu.
QBrush frameBrush(const QWidget *part);
void paintFrame(QPainter *painter,const QWidget *part);
// The blend of the main buttons.
QLinearGradient accentBlend(const QRectF &area,bool mirrored,bool dark);
// The same blend as a thin wash, for what is chosen.
QLinearGradient softBlend(const QRectF &area,bool mirrored,bool dark);
// A laptop with a ring on its screen. The ring starts at "from" and covers "span", both parts of a
// whole turn; the words stand inside it, or a check mark when they are empty and the ring is full.
void paintLaptop(QPainter *painter,const QWidget *on,const QRectF &area,qreal from,qreal span,const QString &words,const QString &symbol=QStringLiteral("check"),const QColor &tone=QColor());
// One of several choices beside each other. It is a button at first sight: its own face and outline,
// and the chosen one is filled with the colour of the program.
// A tab that stands on the lower edge of the band; the chosen one is open to the page below.
void paintTab(QPainter *painter,const QRectF &area,bool dark,bool chosen,qreal hover,bool standing=true);
void paintChoice(QPainter *painter,const QRectF &area,bool dark,bool chosen,qreal hover);
QPainterPath windowClip(QWidget *widget,qreal radius=20);
void paintPopupShadow(QPainter *painter,const QRectF &face,qreal radius,bool dark);
// One look for every drop-down, menu and small panel.
const int popupRadius=14,popupItemRadius=8;
QColor popupColor(bool dark);
QColor popupItemColor(bool dark,bool selected);
// The closed field of a drop-down, with its arrow. Active means hovered or open.
void paintDropField(QWidget *field,bool active,qreal turn=0);
// Joins a field with its panel: a second press on the field closes the panel instead of opening it
// again, and the arrow turns with it.
// Call it before show(): the panel comes in from nothing. Shown first and faded afterwards, its whole face
// would flash for one frame.
void fadeInPanel(QWidget *panel);
class DropLink : public QVariantAnimation {
public:
    explicit DropLink(QWidget *field);
    void setPanel(QWidget *panel);
    void setOpen(bool open,bool moving=true);
    qreal turn()const{return m_turn;}
    // A press that would close "panel" stands on "field": the panel closes and the press ends there.
    static bool closes(QWidget *panel,QWidget *field,const QPoint &global);
protected:
    bool eventFilter(QObject*,QEvent*) Q_DECL_OVERRIDE;
private:
    QWidget *m_field;
    qreal m_turn=0;
};
// Uses the same command surface and sizing as ActionButton in workspace toolbars.
class CommandToolButton : public QToolButton {
    Q_OBJECT
    Q_PROPERTY(qreal hoverAmount READ hoverAmount WRITE setHoverAmount)
public:
    explicit CommandToolButton(QWidget *parent=0);
    QSize sizeHint()const Q_DECL_OVERRIDE;
    QSize minimumSizeHint()const Q_DECL_OVERRIDE{return sizeHint();}
    qreal hoverAmount()const{return m_hover;}
    void setHoverAmount(qreal value){m_hover=value;update();}
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
    void enterEvent(QEvent*) Q_DECL_OVERRIDE;
    void leaveEvent(QEvent*) Q_DECL_OVERRIDE;
    void changeEvent(QEvent*) Q_DECL_OVERRIDE;
private:
    void animate(qreal value);
    qreal m_hover;
    QPropertyAnimation m_animation;
};

class ActionButton : public QPushButton {
    Q_OBJECT
    Q_PROPERTY(qreal hoverAmount READ hoverAmount WRITE setHoverAmount)
public:
    explicit ActionButton(const QString &text,QWidget *parent=0);
    QSize sizeHint()const Q_DECL_OVERRIDE;
    QSize minimumSizeHint()const Q_DECL_OVERRIDE{return sizeHint();}
    qreal hoverAmount()const{return m_hover;}
    void setHoverAmount(qreal value){m_hover=value;update();}
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
    void enterEvent(QEvent*) Q_DECL_OVERRIDE;
    void leaveEvent(QEvent*) Q_DECL_OVERRIDE;
private:
    void animate(qreal value);
    qreal m_hover;
    QPropertyAnimation m_animation;
};
class DialogHeader : public QWidget {
public:
    explicit DialogHeader(const QString &title,const QString &symbol,QDialog *dialog,bool arabic=false);
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
    void mousePressEvent(QMouseEvent*) Q_DECL_OVERRIDE;
    void mouseMoveEvent(QMouseEvent*) Q_DECL_OVERRIDE;
    void mouseReleaseEvent(QMouseEvent*) Q_DECL_OVERRIDE;
private:
    QPoint m_offset;bool m_dragging;
};
class AccentCard : public QWidget {
public:
    explicit AccentCard(QWidget *parent=0):QWidget(parent){}
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
};
class SurfaceCard : public QFrame {
public:explicit SurfaceCard(QWidget *parent=0):QFrame(parent){setObjectName(QStringLiteral("softSurface"));}
protected:void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
};
class ProjectMenu : public QMenu {
    Q_OBJECT
    Q_PROPERTY(qreal highlightY READ highlightY WRITE setHighlightY)
public:
    // The button that opens the menu also closes it.
    void anchorTo(QWidget *button){m_anchor=button;}
    explicit ProjectMenu(QWidget *parent=0);
    qreal highlightY()const{return m_highlightY;}
    void setHighlightY(qreal value){m_highlightY=value;update();}
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
    void showEvent(QShowEvent*) Q_DECL_OVERRIDE;
    void mousePressEvent(QMouseEvent*) Q_DECL_OVERRIDE;
private:
    QPointer<QWidget> m_anchor;
    qreal m_highlightY;
    QPropertyAnimation m_slide;
};

class HoverSurface : public QWidget {
    Q_OBJECT
    Q_PROPERTY(qreal amount READ amount WRITE setAmount)
public:
    explicit HoverSurface(QWidget *parent);
    qreal amount()const{return m_amount;}
    void setAmount(qreal value){m_amount=value;update();}
    void transition(bool entered);
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
private:
    qreal m_amount;
    QPropertyAnimation m_animation;
};

void installInterfaceMotion();
// Show directly: never re-send a ToolTip event to the same viewport/tab.
bool showProjectToolTip(QWidget *owner,const QString &text,const QPoint &globalPosition);
bool projectMessage(QWidget *parent,const QString &title,const QString &message,bool question=false,bool arabic=false);
#endif
