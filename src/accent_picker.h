// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_ACCENT_PICKER_H
#define DRIVERPACK_ACCENT_PICKER_H
#include <QAbstractButton>
#include <functional>
class QLineEdit;
class QWidget;
class ToggleSwitch;
// The color of the application: one color or a two-color blend. The button shows the
// choice in use and opens suggested colors, blends and a free choice.
class AccentPicker : public QAbstractButton {
    Q_OBJECT
public:
    explicit AccentPicker(QWidget *parent=0);
    QString start()const{return m_start;}
    QString end()const{return m_end;}
    // Empty strings mean the original blue and green blend.
    void setChoice(const QString &start,const QString &end);
    QSize sizeHint()const Q_DECL_OVERRIDE{return QSize(112,40);}
    QWidget *openPanel();
    // The panel may belong to another picker; the arrow still shows that it is open.
    void setOpen(bool open,bool moving=true);
signals:
    void chosen(const QString &start,const QString &end);
    void panelClosed();
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
private:
    void choose(const QString &start,const QString &end);
    QString m_start,m_end;
    class DropLink *m_link;
};
#endif
