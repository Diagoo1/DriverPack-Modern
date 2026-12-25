#ifndef SDIOMODERN_SIDEBAR_H
#define SDIOMODERN_SIDEBAR_H

#include <QWidget>
#include <QVector>
#include <QAbstractButton>
class QPropertyAnimation;
class QVBoxLayout;
class QLabel;

// One page of the menu: an icon, its name and, on some pages, how many things wait there.
class SidebarItem : public QAbstractButton
{
    Q_OBJECT
public:
    SidebarItem(const QString &iconName, QWidget *parent=0);
    void setLabelFade(qreal value) { m_labelFade=value; update(); }
    void setCount(int count);
protected:
    void nextCheckState() Q_DECL_OVERRIDE {}
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;
private:
    QString m_iconName;
    int m_count=0;
    qreal m_labelFade=1;
};
// The computer itself, near the end of the menu. It leads back to the start page.
class DeviceCard : public QAbstractButton
{
    Q_OBJECT
public:
    explicit DeviceCard(QWidget *parent);
    void setNote(const QString &note);
protected:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;
    void enterEvent(QEvent *event) Q_DECL_OVERRIDE { update(); QAbstractButton::enterEvent(event); }
    void leaveEvent(QEvent *event) Q_DECL_OVERRIDE { update(); QAbstractButton::leaveEvent(event); }
private:
    QString m_note;
};

// A rounded panel that floats beside the page. The open page has the colour of its tile.
class Sidebar : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(qreal labelFade READ labelFade WRITE setLabelFade)
    Q_PROPERTY(qreal activeY READ activeY WRITE setActiveY)
    Q_PROPERTY(qreal hoverY READ hoverY WRITE setHoverY)
    Q_PROPERTY(qreal hoverOpacity READ hoverOpacity WRITE setHoverOpacity)
public:
    enum { Wide=242, Narrow=84 };
    explicit Sidebar(QWidget *parent=0);
    // The tile of a page; pages without one get an invalid colour.
    static QColor pageColor(int page);
    qreal labelFade() const {return m_labelFade;}
    void setLabelFade(qreal value);
    void setMenuWidth(int width);
    void setCurrentPage(int page);
    void setCount(int page,int count);
    void setDevice(const QString &name,const QString &note);
    void setArabic(bool arabic);
    void setAnimations(bool enabled);
    qreal activeY() const {return m_activeY;}
    qreal hoverY() const {return m_hoverY;}
    qreal hoverOpacity() const {return m_hoverOpacity;}
    void setActiveY(qreal value){m_activeY=value;update();}
    void setHoverY(qreal value){m_hoverY=value;update();}
    void setHoverOpacity(qreal value){m_hoverOpacity=value;update();}
    bool isCollapsed() const { return m_collapsed; }

signals:
    void pageRequested(int index);
    void startRequested();

public slots:
    void toggleCollapsed();

protected:
    void paintEvent(QPaintEvent *event) Q_DECL_OVERRIDE;
    bool eventFilter(QObject *watched,QEvent *event) Q_DECL_OVERRIDE;
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE;
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE;
    void hideEvent(QHideEvent *event) Q_DECL_OVERRIDE;
    void changeEvent(QEvent *event) Q_DECL_OVERRIDE;

private:
    SidebarItem *makeButton(int index,const QString &en,const QString &ar,const QString &iconName);
    QRect panel() const;
    void placeItems();
    void refreshLabels();
    void updateActive();
    void syncHighlights();
    void moveHover(SidebarItem *button);
    void animatePosition(QPropertyAnimation *animation,qreal from,qreal to);
    bool motionEnabled() const;
    QVector<SidebarItem*> m_buttons;
    QVector<QString> m_english;
    QVector<QString> m_arabic;
    QPropertyAnimation *m_slide;
    QVBoxLayout *m_layout;
    QLabel *m_footer;
    DeviceCard *m_device;
    bool m_collapsed;
    bool m_arabicEnabled;
    bool m_animationsEnabled;
    int m_current;
    qreal m_labelFade=1;
    qreal m_activeY,m_hoverY,m_hoverOpacity;
    SidebarItem *m_hoverButton;
    QPropertyAnimation *m_activeMove,*m_hoverMove,*m_hoverFade;
};

#endif
