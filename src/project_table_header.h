// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_PROJECT_TABLE_HEADER_H
#define DRIVERPACK_PROJECT_TABLE_HEADER_H
#include "theme.h"
#include "ui_language.h"
#include <QCursor>
#include <QHeaderView>
#include <QPainter>
#include <QPainterPath>
// The rounded gradient header shared by every table.
class ProjectTableHeader : public QHeaderView
{
  public:
    explicit ProjectTableHeader(QWidget *parent) : QHeaderView(Qt::Horizontal, parent)
    {
        setMinimumHeight(50);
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
        heading.setWeight(QFont::DemiBold);
        const QString label =
            model() ? model()->headerData(section, Qt::Horizontal).toString() : QString();
        size.setWidth(qMax(size.width(), QFontMetrics(heading).width(label) + 34));
        return size;
    }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(viewport());
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF face = QRectF(viewport()->rect()).adjusted(0, 0, -1, -1);
        QPainterPath clip;
        clip.addRoundedRect(face, 12, 12);
        painter.setClipPath(clip);
        QLinearGradient fill(face.topLeft(), face.topRight());
        fill.setColorAt(0, Theme::color("headerStart"));
        fill.setColorAt(1, Theme::color("headerEnd"));
        painter.fillRect(face, fill);
        QFont heading = font();
        heading.setPixelSize(13);
        heading.setWeight(QFont::DemiBold);
        painter.setFont(heading);
        for (int visual = 0; visual < count(); ++visual)
        {
            const int section = logicalIndex(visual);
            if (isSectionHidden(section))
                continue;
            QRect area(sectionViewportPosition(section), 0, sectionSize(section), height());
            if (!area.intersects(viewport()->rect()))
                continue;
            if (underMouse() && area.contains(viewport()->mapFromGlobal(QCursor::pos())))
                painter.fillRect(area, QColor(255, 255, 255, 12));
            painter.setPen(QColor(255, 255, 255, 22));
            painter.drawLine(area.right(), 12, area.right(), height() - 12);
            const QString label =
                model() ? model()->headerData(section, Qt::Horizontal).toString() : QString();
            painter.setPen(Theme::tint(QColor(QStringLiteral("#edfbfb"))));
            painter.drawText(
                area.adjusted(14, 0, -14, 0), Qt::AlignCenter,
                painter.fontMetrics().elidedText(label, Qt::ElideRight, qMax(0, area.width() - 28)));
        }
    }
};
#endif
