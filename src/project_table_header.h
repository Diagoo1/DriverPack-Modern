// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_PROJECT_TABLE_HEADER_H
#define DRIVERPACK_PROJECT_TABLE_HEADER_H
#include "theme.h"
#include "ui_language.h"
#include <QCursor>
#include <QHeaderView>
#include <QPainter>
#include <QPainterPath>
// The flat rounded header shared by every table.
class ProjectTableHeader : public QHeaderView
{
  public:
    explicit ProjectTableHeader(QWidget *parent) : QHeaderView(Qt::Horizontal, parent)
    {
        setMinimumHeight(44);
        setDefaultAlignment(Qt::AlignCenter);
        setMouseTracking(true);
        viewport()->setAutoFillBackground(false);
        setToolTip(UiLanguage::text(QStringLiteral("Drag a column border to resize"),
                                    QString::fromUtf8("اسحب حدود الأعمدة لتغيير حجمها")));
    }

  protected:
    // Matches the font and margins used by paintEvent, so fitted columns show their whole title.
    QSize sectionSizeFromContents(int section) const Q_DECL_OVERRIDE
    {
        QSize size = QHeaderView::sectionSizeFromContents(section);
        QFont heading = font();
        heading.setPixelSize(13);
        heading.setWeight(QFont::Bold);
        const QString label =
            model() ? model()->headerData(section, Qt::Horizontal).toString() : QString();
        size.setWidth(qMax(size.width(), QFontMetrics(heading).width(label) + 34));
        return size;
    }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        // A flat band: the rows carry the visual weight.
        QPainter painter(viewport());
        painter.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::isDark(this);
        QPainterPath clip;
        clip.addRoundedRect(QRectF(viewport()->rect()).adjusted(0, 0, -1, -3), 10, 10);
        painter.setClipPath(clip);
        painter.fillRect(viewport()->rect(), Theme::color("elevated", dark));
        QFont heading = font();
        heading.setPixelSize(13);
        heading.setWeight(QFont::Bold);
        painter.setFont(heading);
        for (int visual = 0; visual < count(); ++visual)
        {
            const int section = logicalIndex(visual);
            if (isSectionHidden(section))
                continue;
            const QRect area(sectionViewportPosition(section), 0, sectionSize(section), height() - 3);
            if (!area.intersects(viewport()->rect()))
                continue;
            if (underMouse() && area.contains(viewport()->mapFromGlobal(QCursor::pos())))
                painter.fillRect(area, Theme::mix(Theme::color("elevated", dark), Theme::color("link", dark),
                                                  dark ? .1 : .07));
            painter.setPen(Theme::color("border", dark));
            painter.drawLine(area.right(), 13, area.right(), area.bottom() - 13);
            const QString label =
                model() ? model()->headerData(section, Qt::Horizontal).toString() : QString();
            painter.setPen(Theme::color("muted", dark));
            painter.drawText(
                area.adjusted(14, 0, -14, 0), Qt::AlignVCenter | Qt::AlignAbsolute | (layoutDirection() == Qt::RightToLeft ? Qt::AlignRight : Qt::AlignLeft),
                painter.fontMetrics().elidedText(label, Qt::ElideRight, qMax(0, area.width() - 28)));
        }
    }
};
#endif
