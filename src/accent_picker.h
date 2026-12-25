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
    // For a colour of its own beside the application colour: no blends, soft suggestions, and empty means this one.
    void setOriginal(const QColor &color){m_original=color;setFixedSize(sizeHint());}
    QSize sizeHint()const Q_DECL_OVERRIDE{return QSize(m_original.isValid()?44:112,40);}
    QWidget *openPanel();
signals:
    void chosen(const QString &start,const QString &end);
    void panelClosed();
protected:
    void paintEvent(QPaintEvent*) Q_DECL_OVERRIDE;
private:
    void choose(const QString &start,const QString &end);
    QColor first()const;
    QString m_start,m_end;
    QColor m_original;
};
#endif
