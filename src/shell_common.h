// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_SHELL_COMMON_H
#define DRIVERPACK_SHELL_COMMON_H
// Widgets and helpers shared by the pages of DriverPackShell. Each page has its own
// shell_*.cpp file; this header is not meant for other parts of the program.
#include "driverpack_shell.h"
#include "driver_history_dialog.h"
#include "activity_log.h"
#include "crash_diagnostics.h"
#include "download_cache_cleanup.h"
#include "software_setup_status.h"
#include "about_page.h"
#include "motion.h"
#include "appearance.h"
#include "app_settings.h"
#include "engine_bridge.h"
#include "hardware_report.h"
#include "online_worker.h"
#include "portable_library.h"
#include "offline_paths.h"
#include "support_report.h"
#include "system_profile.h"
#include "theme.h"
#include "tools_drawer.h"
#include "title_bar.h"
#include "shell_frame.h"
#include "sidebar.h"
#include "searchable_language_combo.h"
#include "ui_elements.h"
#include "shell_widgets.h"
#include "automation_plan.h"
#include "ui_font.h"
#include "ui_language.h"
#include "ui_scale.h"
#include "vector_icons.h"
#include "workflow_queue.h"
#include <QJsonArray>
#include <QUrlQuery>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStorageInfo>
#include <QTemporaryDir>
#include <QtWidgets>
#include <functional>
#include <algorithm>
#include <QHelpEvent>
#include <QtMath>
#ifdef Q_OS_WIN
#include <windows.h>
#include <shellapi.h>
#include <wininet.h>
#include "windows_tls.h"
#include "windows_name.h"
#include "project_table_header.h"
#endif

namespace shellui
{
class GroupCheck : public QCheckBox
{
  public:
    explicit GroupCheck(QWidget *parent) : QCheckBox(parent) { setTristate(true); }

  protected:
    void nextCheckState() Q_DECL_OVERRIDE
    {
        setCheckState(checkState() == Qt::Checked ? Qt::Unchecked : Qt::Checked);
    }
};
inline int groupCandidate(const DriverCatalog *catalog, int row, int preferred = -1)
{
    if (row < 0 || row >= catalog->size() || catalog->isIgnored(row))
        return -1;
    const auto &entry = catalog->entryRef(row);
    auto eligible = [&](int index)
    {
        return index > 0 && index < entry.candidates.size() && entry.candidates[index].valid &&
               (!entry.candidates[index].local || catalog->canQueue(row));
    };
    if (preferred == 0)
        preferred = reinstallCandidateIndex(entry);
    if (eligible(preferred))
        return preferred;
    int first = -1;
    for (int index = 1; index < entry.candidates.size(); ++index)
        if (eligible(index))
        {
            if (first < 0 ||
                (entry.candidates[first].manualOnly() && !entry.candidates[index].manualOnly()))
                first = index;
            if (entry.candidates[index].recommended)
                return index;
        }
    return first;
}
// How much of a page lies outside its scroll area; a part of the page measures itself without it.
inline int hiddenWidth(const QWidget *part)
{
    for (QWidget *up = part->parentWidget(); up; up = up->parentWidget())
        if (auto area = qobject_cast<QScrollArea *>(up))
            return area->widget() ? qMax(0, area->widget()->width() - area->viewport()->width()) : 0;
    return 0;
}
class ClickRow : public QFrame
{
  public:
    std::function<void()> clicked, doubled;
    QTimer *clickTimer;
    bool suppressRelease = false;
    explicit ClickRow(QWidget *p) : QFrame(p)
    {
        clickTimer = new QTimer(this);
        clickTimer->setSingleShot(true);
        connect(clickTimer, &QTimer::timeout, this,
                [this]()
                {
                    if (clicked)
                        clicked();
                });
        setObjectName(QStringLiteral("drpRow"));
        light = new QVariantAnimation(this);
        light->setDuration(160);
        light->setEasingCurve(QEasingCurve::OutCubic);
        connect(light, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value)
                {
                    amount = value.toReal();
                    update();
                });
        setAttribute(Qt::WA_Hover);
        setMouseTracking(true);
        setCursor(Qt::PointingHandCursor);
    }

  protected:
    // Only rows that react to a click answer the pointer.
    bool event(QEvent *e) Q_DECL_OVERRIDE
    {
        if (e->type() == QEvent::HoverEnter && cursor().shape() == Qt::PointingHandCursor)
            shine(1);
        else if (e->type() == QEvent::HoverLeave)
            shine(0);
        return QFrame::event(e);
    }
    void paintEvent(QPaintEvent *e) Q_DECL_OVERRIDE
    {
        QFrame::paintEvent(e);
        if (amount <= 0)
            return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(Qt::NoPen);
        painter.setBrush(hoverVeil(Theme::isDark(this), amount));
        painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 12, 12);
    }
    // In a narrow window the name keeps its room and the installed version steps aside.
    void resizeEvent(QResizeEvent *e) Q_DECL_OVERRIDE
    {
        QFrame::resizeEvent(e);
        const int space = width() - hiddenWidth(this);
        bool changed = false;
        for (auto part : findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
        {
            const int needed = part->property("wideOnly").toInt();
            if (needed && part->isHidden() == (space >= needed))
            {
                part->setVisible(space >= needed);
                changed = true;
            }
        }
        // The words beside it have another width now and may need another line. This layout is still at
        // work and would not hear of it.
        if (changed)
            QTimer::singleShot(0, this,
                               [this]()
                               {
                                   for (auto label : findChildren<QLabel *>())
                                       if (label->wordWrap())
                                           label->updateGeometry();
                               });
    }
    void mouseReleaseEvent(QMouseEvent *e) Q_DECL_OVERRIDE
    {
        if (suppressRelease)
        {
            suppressRelease = false;
            return;
        }
        if (e->button() == Qt::LeftButton && rect().contains(e->pos()) && clicked)
        {
            clicked();
        }
        QFrame::mouseReleaseEvent(e);
    }
    void mouseDoubleClickEvent(QMouseEvent *e) Q_DECL_OVERRIDE
    {
        if (e->button() == Qt::LeftButton && doubled)
        {
            clickTimer->stop();
            suppressRelease = true;
            if (clicked)
                clicked(); // Restore the first-click selection before opening information.
            doubled();
        }
    }

  private:
    QVariantAnimation *light;
    qreal amount = 0;
    void shine(qreal target)
    {
        light->stop();
        if (!Motion::allowed())
        {
            amount = target;
            update();
            return;
        }
        light->setStartValue(amount);
        light->setEndValue(target);
        light->start();
    }
};
class TableDelegate : public QStyledItemDelegate
{
  public:
    explicit TableDelegate(QObject *parent) : QStyledItemDelegate(parent) {}
    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const Q_DECL_OVERRIDE
    {
        auto clean = option;
        clean.state &= ~(QStyle::State_HasFocus | QStyle::State_Selected | QStyle::State_MouseOver);
        clean.backgroundBrush = Qt::NoBrush;
        QStyledItemDelegate::paint(painter, clean, index);
    }

  protected:
    // Keeps Latin names in reading order in right-to-left tables; copied text stays unmarked.
    void initStyleOption(QStyleOptionViewItem *option, const QModelIndex &index) const Q_DECL_OVERRIDE
    {
        QStyledItemDelegate::initStyleOption(option, index);
        if (option->direction == Qt::RightToLeft && !option->text.isEmpty() &&
            !option->text.isRightToLeft())
            option->text = QString(QChar(0x202a)) + option->text + QChar(0x202c);
    }
};
class ProjectTable : public QTreeWidget
{
    QString m_measure;
    QVector<int> m_ideal, m_least;
    QTimer m_late;
    bool m_fitted = false, m_fitting = false;

  public:
    explicit ProjectTable(QWidget *parent) : QTreeWidget(parent)
    {
        setProperty("projectRecords", true);
        m_late.setSingleShot(true);
        m_late.setInterval(120);
        connect(&m_late, &QTimer::timeout, this, [this]() { fitColumns(); });
        setHeader(new ProjectTableHeader(this));
        setItemDelegate(new TableDelegate(this));
        setSelectionBehavior(QAbstractItemView::SelectRows);
        setEditTriggers(QAbstractItemView::NoEditTriggers);
        setContextMenuPolicy(Qt::CustomContextMenu);
        connect(this, &QWidget::customContextMenuRequested, this,
                [this](const QPoint &point)
                {
                    const QModelIndex index = indexAt(point);
                    if (!index.isValid())
                        return;
                    setCurrentIndex(index);
                    ProjectMenu menu(this);
                    auto value = menu.addAction(
                        UiLanguage::text(QStringLiteral("Copy value"), QString::fromUtf8("نسخ القيمة")));
                    auto row = menu.addAction(
                        UiLanguage::text(QStringLiteral("Copy row"), QString::fromUtf8("نسخ السطر")));
                    connect(value, &QAction::triggered, this,
                            [index]() { QApplication::clipboard()->setText(index.data().toString()); });
                    connect(row, &QAction::triggered, this,
                            [this, index]()
                            {
                                QStringList values;
                                for (int i = 0; i < columnCount(); ++i)
                                    values << index.sibling(index.row(), i).data().toString();
                                QApplication::clipboard()->setText(values.join(QLatin1Char('\t')));
                            });
                    menu.exec(viewport()->mapToGlobal(point));
                });
        connect(this, &QTreeWidget::itemChanged, this, [this]() { viewport()->update(); });
        setUniformRowHeights(true);
        setMouseTracking(true);
        viewport()->setMouseTracking(true);
        setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
        setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    }

  protected:
    bool viewportEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        if (event->type() == QEvent::ToolTip)
        {
            auto help = static_cast<QHelpEvent *>(event);
            const QModelIndex index = indexAt(help->pos());
            if (index.isValid())
            {
                const QString text=index.data(Qt::ToolTipRole).toString().isEmpty()
                                           ? index.data().toString()
                                           : index.data(Qt::ToolTipRole).toString();
                showProjectToolTip(viewport(),text,help->globalPos());
            }
            event->accept();
            return true;
        }
        if (event->type() == QEvent::MouseMove || event->type() == QEvent::Leave)
            viewport()->update();
        const bool handled = QTreeWidget::viewportEvent(event);
        const QString hint = event->type() == QEvent::Paint && !topLevelItemCount()
                                 ? property("emptyText").toString()
                                 : QString();
        if (!hint.isEmpty())
        {
            QPainter painter(viewport());
            painter.setPen(Theme::color("muted", Theme::isDark(this)));
            painter.drawText(viewport()->rect().adjusted(24, 12, -24, -12),
                             Qt::AlignCenter | Qt::TextWordWrap, hint);
        }
        return handled;
    }
    void mouseDoubleClickEvent(QMouseEvent *event) Q_DECL_OVERRIDE
    {
        const QModelIndex index = indexAt(event->pos());
        if (event->button() == Qt::LeftButton && index.isValid())
        {
            setCurrentIndex(index);
            QApplication::clipboard()->setText(index.data().toString());
            event->accept();
            return;
        }
        QTreeWidget::mouseDoubleClickEvent(event);
    }
    void keyPressEvent(QKeyEvent *event) Q_DECL_OVERRIDE
    {
        if (event->matches(QKeySequence::Copy) && currentIndex().isValid())
        {
            QApplication::clipboard()->setText(currentIndex().data().toString());
            event->accept();
            return;
        }
        QTreeWidget::keyPressEvent(event);
    }
    void drawRow(QPainter *painter, const QStyleOptionViewItem &option,
                 const QModelIndex &index) const Q_DECL_OVERRIDE
    {
        const bool selected = selectionModel()->isRowSelected(index.row(), index.parent()) ||
                              index.sibling(index.row(), 0).data(Qt::CheckStateRole).toInt() == Qt::Checked;
        const bool hovered = option.rect.contains(viewport()->mapFromGlobal(QCursor::pos()));
        QRectF face(1, option.rect.top() + 2, viewport()->width() - 3, option.rect.height() - 4);
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setPen(Qt::NoPen);
        const bool dark = Theme::isDark(this);
        if (selected || hovered)
        {
            const QColor card = Theme::color("surface", dark);
            painter->setBrush(selected ? Theme::mix(card, Theme::color("accent"), dark ? .34 : .13)
                                       : Theme::mix(card, Theme::color("elevated", dark), .6));
            painter->drawRoundedRect(face, 10, 10);
        }
        else
        {
            painter->setPen(QPen(Theme::color("border", dark), .6));
            painter->drawLine(QPointF(12, option.rect.bottom()),
                              QPointF(viewport()->width() - 12, option.rect.bottom()));
        }
        painter->restore();
        auto clean = option;
        clean.state &= ~(QStyle::State_Selected | QStyle::State_MouseOver | QStyle::State_HasFocus);
        clean.features &= ~QStyleOptionViewItem::Alternate;
        QTreeWidget::drawRow(painter, clean, index);
    }
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE
    {
        QTreeWidget::resizeEvent(event);
        if (property("diagnosticTable").toBool())
        {
            // While the menu moves the page changes on every step; a table nobody sees settles once at the end.
            if (m_fitted && isVisible() && visibleRegion().isEmpty())
                m_late.start();
            else
                fitColumns();
            return;
        }
        header()->setStretchLastSection(true);
        if (columnCount() == 3)
        {
            const int available = viewport()->width();
            header()->setSectionResizeMode(QHeaderView::Interactive);
            header()->setStretchLastSection(false);
            setColumnWidth(0, qMax(180, int(available * .48)));
            setColumnWidth(1, qMax(105, int(available * .22)));
            setColumnWidth(2, qMax(130, available - columnWidth(0) - columnWidth(1)));
        }
    }
    void fitColumns()
    {
        m_late.stop();
        m_fitted = true;
        // Columns, scroll bars and height depend on each other. At some widths they would answer each
        // other for ever, so a change made in here is followed once and no further.
        if (m_fitting)
            return;
        m_fitting = true;
        for (int pass = 0; pass < 2; ++pass)
        {
            const int room = viewport()->width();
            fitColumnsOnce();
            if (viewport()->width() == room)
                break;
        }
        m_fitting = false;
    }
    void fitColumnsOnce()
    {
        {
            header()->setStretchLastSection(false);
            const int available = viewport()->width();
            QVector<int> wanted, least;
            int total = 0, narrowest = 0;
            // The words are measured once; only the room for them changes with the window.
            const QString measure = font().key() + QString::number(topLevelItemCount()) + QLatin1Char('/') + QString::number(columnCount());
            if (measure != m_measure)
            {
                m_measure = measure;
                m_ideal.clear();
                m_least.clear();
                for (int col = 0; col < columnCount(); ++col)
                {
                    const int heading = fontMetrics().width(headerItem()->text(col)) + 32;
                    int ideal = heading;
                    // Addresses, numbers and versions are useless when cut; a name can be shortened.
                    bool sentence = false;
                    for (int row = 0; row < qMin(40, topLevelItemCount()); ++row)
                    {
                        const QString text = topLevelItem(row)->text(col);
                        sentence = sentence || text.contains(QLatin1Char(' ')) || text.size() > 24;
                        ideal = qMax(ideal, fontMetrics().width(text) + 32);
                    }
                    ideal = qBound(90, ideal, 380);
                    m_ideal << ideal;
                    m_least << qMin(ideal, col == 0 ? 190 : sentence ? qMax(heading, 120) : ideal);
                }
            }
            for (int col = 0; col < columnCount(); ++col)
            {
                wanted << m_ideal[col];
                least << m_least[col];
                total += m_ideal[col];
                narrowest += m_least[col];
            }
            // Side details leave a narrow table one by one; pointing at the name still shows them.
            for (const QVariant &value : property("sideColumns").toList())
            {
                const int col = value.toInt();
                const bool hide = narrowest > available;
                setColumnHidden(col, hide);
                if (hide)
                {
                    narrowest -= least[col];
                    total -= wanted[col];
                    wanted[col] = least[col] = 0;
                }
            }
            for (int col = columnCount() - 1; col >= 0 && total > available; --col)
            {
                const int spare = qMin(total - available, wanted[col] - least[col]);
                wanted[col] -= spare;
                total -= spare;
            }
            int used = 0, last = columnCount() - 1;
            while (last > 0 && isColumnHidden(last))
                --last;
            for (int col = 0; col < columnCount(); ++col)
            {
                if (isColumnHidden(col))
                    continue;
                // Columns keep the width their text needs; a wide table scrolls instead of
                // cutting every value.
                const int size = col == last ? qMax(wanted[col], available - used)
                                 : total > available      ? wanted[col]
                                                          : available * wanted[col] / qMax(1, total);
                setColumnWidth(col, size);
                used += size;
            }
            const int rowHeight = property("rowHeight").toInt();
            if (rowHeight)
            {
                // Everything around the rows is measured, so a short table never needs its own scroll bar.
                const int around = height() - viewport()->height() -
                                   (horizontalScrollBar()->isVisible() ? horizontalScrollBar()->height() : 0);
                const int line = qMax(rowHeight, topLevelItemCount() ? visualItemRect(topLevelItem(0)).height() : 0);
                setFixedHeight(qMin(390, around + topLevelItemCount() * line + (used > available ? 16 : 0)));
            }
        }
    }
};
class ContentLoader : public QWidget
{
    QTimer tick;
    int phase = 0;
    QString title, detail;
    QPixmap backdrop;
    QPointer<QWidget> header;

  public:
    // With a header it leaves that part of the page alone; nothing else is on such a page yet.
    ContentLoader(QWidget *parent, const QString &heading, const QString &caption, QWidget *below = 0)
        : QWidget(parent), title(heading), detail(caption), header(below)
    {
        setObjectName(QStringLiteral("contentLoader"));
        setAttribute(Qt::WA_StyledBackground, false);
        parent->installEventFilter(this);
        if (header)
            header->installEventFilter(this);
        cover();
        hide(); // Exclude this cover from the one-time parent snapshot.
        parent->ensurePolished();
        if (parent->layout())
            parent->layout()->activate();
        if (!header)
            takePicture(parent);
        tick.setInterval(33);
        connect(&tick, &QTimer::timeout, this,
                [this]()
                {
                    if (!Motion::onScreen(this))
                        return;
                    phase = (phase + 1) % 60;
                    update(QRect(width() / 2 - 40, height() / 2 - 78, 80, 80));
                });
        show();
        raise();
        tick.start();
    }

  protected:
    void cover()
    {
        const int top = header ? header->mapTo(parentWidget(), QPoint(0, header->height())).y() : 0;
        setGeometry(parentWidget()->rect().adjusted(0, qMax(0, top), 0, 0));
    }
    void takePicture(QWidget *parent)
    {
        const qreal dpr = parent->devicePixelRatioF();
        QImage source(QSize(qCeil(parent->width() * dpr), qCeil(parent->height() * dpr)),
                      QImage::Format_ARGB32_Premultiplied);
        source.setDevicePixelRatio(dpr);
        source.fill(Theme::color("background", Theme::isDark(parent)));
        {
            QPainter capture(&source);
            parent->render(&capture, QPoint(), QRegion(), QWidget::DrawChildren);
        }
        const auto small = source.scaled(qMax(1, source.width() / 10), qMax(1, source.height() / 10),
                                         Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
        backdrop =
            QPixmap::fromImage(small.scaled(source.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation));
    }
    bool eventFilter(QObject *object, QEvent *event) Q_DECL_OVERRIDE
    {
        if ((object == parentWidget() || object == header) && (event->type() == QEvent::Resize || event->type() == QEvent::Show))
        {
            cover();
            raise();
        }
        return false;
    }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        if (!backdrop.isNull())
            painter.drawPixmap(rect(), backdrop);
        const bool dark = Theme::isDark(this);
        QColor veil = Theme::color("background", dark);
        veil.setAlpha(header ? 255 : 205);
        painter.fillRect(rect(), veil);
        const QPointF center(width() / 2., height() / 2. - 38.);
        for (int i = 0; i < 6; ++i)
        {
            const qreal angle = phase * .105 - i * .39 - 1.5707963267948966;
            painter.setPen(Qt::NoPen);
            QColor dot = Theme::color("link", dark);
            dot.setAlpha(qBound(65, 240 - i * 29, 255));
            painter.setBrush(dot);
            const qreal radius = 3.1 + (5 - i) * .17;
            painter.drawEllipse(QPointF(center.x() + 34 * qCos(angle), center.y() + 34 * qSin(angle)), radius,
                                radius);
        }
        QFont heading = font();
        heading.setPixelSize(29);
        heading.setWeight(QFont::Bold);
        painter.setFont(heading);
        painter.setPen(Theme::color("text", dark));
        painter.drawText(QRect(24, height() / 2 + 54, width() - 48, 44), Qt::AlignCenter, title);
        heading.setPixelSize(16);
        heading.setWeight(QFont::Normal);
        painter.setFont(heading);
        painter.drawText(QRect(32, height() / 2 + 104, width() - 64, 60), Qt::AlignHCenter | Qt::TextWordWrap,
                         detail);
        heading.setPixelSize(12);
        painter.setFont(heading);
        painter.drawText(QRect(24, height() - 58, width() - 48, 26), Qt::AlignCenter,
                         UiLanguage::text(QStringLiteral("DriverPack Modern | UI: Tarek Sadek"),
                                          QString::fromUtf8("درايفر باك مودرن | واجهة طارق صادق")));
    }
};
// A symbol in the colour of the words beside it, whatever colour it was made in.
inline void paintTinted(QPainter *painter, const QIcon &icon, const QRect &spot, const QColor &ink, qreal dpr)
{
    QPixmap face(spot.size() * dpr);
    face.setDevicePixelRatio(dpr);
    face.fill(Qt::transparent);
    {
        QPainter tint(&face);
        const QRect whole(QPoint(), spot.size());
        icon.paint(&tint, whole);
        tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
        tint.fillRect(whole, ink);
    }
    painter->drawPixmap(spot.topLeft(), face);
}
class PillTabBar : public QTabBar
{
    QVariantAnimation slide;
    QRectF highlight;
    // As wide as its words; all of one width when the bar is too narrow for that.
    QRect place(int index) const
    {
        const int gap = 6;
        QFont label = font();
        label.setPixelSize(count() > 4 ? 13 : 14);
        label.setWeight(QFont::Bold);
        const QFontMetrics metrics(label);
        int total = -gap, before = 0, own = 0;
        for (int i = 0; i < count(); ++i)
        {
            const int wide = metrics.width(tabText(i)) + 70;
            total += wide + gap;
            if (i < index)
                before += wide + gap;
            if (i == index)
                own = wide;
        }
        if (total > width())
        {
            const int room = width() + gap;
            before = room * index / count();
            own = room * (index + 1) / count() - gap - before;
        }
        return QRect(layoutDirection() == Qt::RightToLeft ? width() - before - own : before, 0, own, height());
    }
    QRectF face(int index) const
    {
        if (index < 0 || index >= count())
            return QRectF();
        return QRectF(place(index)).adjusted(0, 16, 0, 0);
    }

  public:
    explicit PillTabBar(QWidget *parent) : QTabBar(parent), slide(this)
    {
        setDrawBase(false);
        setExpanding(true);
        setUsesScrollButtons(false);
        setFixedHeight(62);
        setMouseTracking(true);
        setCursor(Qt::PointingHandCursor);
        slide.setDuration(190);
        slide.setEasingCurve(QEasingCurve::OutCubic);
        connect(&slide, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value)
                {
                    highlight = value.toRectF();
                    update();
                });
        connect(this, &QTabBar::currentChanged, this,
                [this](int index)
                {
                    if (index < 0)
                        return;
                    const QRectF destination = face(index);
                    slide.stop();
                    if (!isVisible() || highlight.isEmpty() || qApp->property("reduceMotion").toBool())
                    {
                        highlight = destination;
                        update();
                        return;
                    }
                    slide.setStartValue(highlight);
                    slide.setEndValue(destination);
                    slide.start();
                });
    }
    bool isTransitioning() const { return slide.state() == QAbstractAnimation::Running; }
    QRect tabArea(int index) const
    {
        if (index < 0 || index >= count())
            return QRect();
        return place(index);
    }

  protected:
    bool event(QEvent *event) Q_DECL_OVERRIDE
    {
        if (event->type() == QEvent::ToolTip)
        {
            auto help = static_cast<QHelpEvent *>(event);
            for (int index = 0; index < count(); ++index)
                if (tabArea(index).contains(help->pos()))
                {
                    showProjectToolTip(this,tabToolTip(index).isEmpty()?tabText(index):tabToolTip(index),help->globalPos());
                    event->accept();
                    return true;
                }
            return true;
        }
        return QTabBar::event(event);
    }
    void mousePressEvent(QMouseEvent *event) Q_DECL_OVERRIDE
    {
        if (event->button() == Qt::LeftButton)
        {
            for (int index = 0; index < count(); ++index)
                if (tabArea(index).contains(event->pos()) && isTabEnabled(index))
                {
                    setCurrentIndex(index);
                    setFocus(Qt::MouseFocusReason);
                    event->accept();
                    return;
                }
        }
        QTabBar::mousePressEvent(event);
    }
    void mouseReleaseEvent(QMouseEvent *event) Q_DECL_OVERRIDE
    {
        if (event->button() == Qt::LeftButton)
        {
            event->accept();
            return;
        }
        QTabBar::mouseReleaseEvent(event);
    }
  public:
    // 0: usual; 1: smaller words; 2: words without their symbols; 3: still too long.
    int squeeze() const
    {
        const int room[] = {44, 36, 12};
        for (int step = 0; step < 3; ++step)
        {
            QFont label = font();
            label.setPixelSize(step ? 12 : count() > 4 ? 13 : 14);
            label.setWeight(QFont::Bold);
            const QFontMetrics metrics(label);
            bool fits = true;
            for (int i = 0; i < count(); ++i)
                fits = fits && metrics.width(tabText(i)) <= tabArea(i).width() - 10 - room[step];
            if (fits)
                return step;
        }
        return 3;
    }

  protected:
    QSize tabSizeHint(int) const Q_DECL_OVERRIDE { return QSize(qMax(1, width() / qMax(1, count())), 62); }
    QSize minimumTabSizeHint(int index) const Q_DECL_OVERRIDE { return tabSizeHint(index); }
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE
    {
        QTabBar::resizeEvent(event);
        slide.stop();
        highlight = face(currentIndex());
    }
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE
    {
        QTabBar::showEvent(event);
        highlight = face(currentIndex());
    }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::isDark(this), rtl = layoutDirection() == Qt::RightToLeft;
        for (int i = 0; i < count(); ++i)
            paintTab(&painter, face(i), dark, false, i != currentIndex() && face(i).contains(mapFromGlobal(QCursor::pos())) ? 1 : 0);
        if (!highlight.isEmpty())
            paintTab(&painter, highlight, dark, true, 0);
        const int step = squeeze(), symbol = step < 2 ? 28 : 0;
        for (int i = 0; i < count(); ++i)
        {
            const QRectF area = face(i);
            QFont label = font();
            label.setPixelSize(step ? 12 : count() > 4 ? 13 : 14);
            label.setWeight(i == currentIndex() ? QFont::Bold : QFont::Normal);
            painter.setFont(label);
            const QColor ink = Theme::color(i == currentIndex() ? "link" : "text", dark);
            painter.setPen(ink);
            const QString caption = painter.fontMetrics().elidedText(tabText(i), Qt::ElideRight,
                                                                     qMax(1, int(area.width()) - (symbol ? 34 : 8)));
            const int textWidth = painter.fontMetrics().width(caption) + 2;
            const qreal start = area.center().x() - (textWidth + symbol) / 2.;
            if (symbol)
            {
                const QRect spot(qRound(rtl ? start + textWidth + 8 : start), qRound(area.center().y()) - 10, 20, 20);
                paintTinted(&painter, tabIcon(i), spot, Theme::color("link", dark), devicePixelRatioF());
            }
            painter.drawText(QRectF(rtl ? start : start + symbol, area.top(), textWidth, area.height()),
                             Qt::AlignCenter, caption);
        }
    }
};
class SettingsTabs : public QTabWidget
{
    void fitBar()
    {
        tabBar()->setFixedWidth(width());
        tabBar()->setGeometry(0, 0, width(), 62);
    }

    // As tall as the open tab, so the page around it does all the scrolling.
    int m_last = 0;
    // The new tab takes the place of the old one: what both share stands still, the rest fades over.
    void slide(int index)
    {
        if (prepare)
            prepare(index);
        const bool still = window()->property("readOnlyPreview").toBool() && !window()->property("pageMotion").toBool();
        QWidget *before = widget(m_last), *now = currentWidget();
        m_last = index;
        if (!before || !now || before == now || still || !isVisible() || !Motion::allowed())
        {
            fitPage();
            return;
        }
        // Over everything below the tabs that can be seen, so the other height of the new tab never shows as a jump.
        QWidget *host = this;
        for (QWidget *up = parentWidget(); up; up = up->parentWidget())
            if (auto area = qobject_cast<QScrollArea *>(up))
            {
                host = area->viewport();
                break;
            }
        const int top = qMax(0, tabBar()->mapTo(host, QPoint(0, tabBar()->height())).y());
        const QRect whole(0, top, host->width(), host->height() - top);
        if (whole.isEmpty())
        {
            fitPage();
            return;
        }
        const QPixmap page = Curtain::picture(before, before->rect());
        QPixmap old(whole.size() * page.devicePixelRatio());
        old.setDevicePixelRatio(page.devicePixelRatio());
        old.fill(Theme::color("background", Theme::isDark(this)));
        QPainter(&old).drawPixmap(now->mapTo(host, QPoint()) - whole.topLeft(), page);
        for (QObject *child : host->children())
            if (auto last = dynamic_cast<Curtain *>(child))
            {
                last->hide();
                last->deleteLater();
            }
        auto cover = Curtain::holding(host, whole, old);
        fitPage();
        cover->reveal(host, 0);
    }
    void fitPage()
    {
        auto page = currentWidget();
        auto content = page ? page->layout() : 0;
        if (!content || width() <= 0)
            return;
        const int wanted = content->hasHeightForWidth() ? content->totalHeightForWidth(width())
                                                        : content->totalSizeHint().height();
        // The smallest height of wrapped words is the one they have in the narrowest column; it says nothing here.
        const int full = qMax(62, tabBar()->sizeHint().height()) + 8 +
                         (content->hasHeightForWidth() ? wanted : qMax(wanted, content->totalMinimumSize().height()));
        if (full != height() || minimumHeight() != full)
            setFixedHeight(full);
    }

  public:
    // Called before a tab opens, for tabs that are filled only then.
    std::function<void(int)> prepare;
    explicit SettingsTabs(QWidget *parent) : QTabWidget(parent)
    {
        setTabBar(new PillTabBar(this));
        tabBar()->setProperty("pageBand", true);
        setDocumentMode(true);
        setAutoFillBackground(false);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(this, &QTabWidget::currentChanged, this, [this](int index) { slide(index); });
    }
    // The tabs go one by one while the page is taken down; nobody should follow them any more.
    ~SettingsTabs() { blockSignals(true); }
    PillTabBar *navigation() const { return static_cast<PillTabBar *>(tabBar()); }
    QSize minimumSizeHint() const Q_DECL_OVERRIDE
    {
        return QSize(320, QTabWidget::minimumSizeHint().height());
    }

  protected:
    void tabInserted(int index) Q_DECL_OVERRIDE
    {
        QTabWidget::tabInserted(index);
        widget(index)->installEventFilter(this);
    }
    bool eventFilter(QObject *object, QEvent *event) Q_DECL_OVERRIDE
    {
        if (event->type() == QEvent::LayoutRequest && object == currentWidget())
            fitPage();
        return QTabWidget::eventFilter(object, event);
    }
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE
    {
        QTabWidget::resizeEvent(event);
        fitBar();
        fitPage();
    }
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE
    {
        QTabWidget::showEvent(event);
        fitBar();
        fitPage();
    }
};
class DriverChevron : public QAbstractButton
{
    QVariantAnimation animation;
    qreal amount = 0;

  public:
    DriverChevron(bool open, QWidget *parent) : QAbstractButton(parent), animation(this), amount(open ? 1 : 0)
    {
        setProperty("ownHover", true);
        setFixedSize(32, 36);
        setCursor(Qt::PointingHandCursor);
        animation.setDuration(180);
        animation.setEasingCurve(QEasingCurve::OutCubic);
        connect(&animation, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &v)
                {
                    amount = v.toReal();
                    update();
                });
    }
    void setOpen(bool open)
    {
        animation.stop();
        if (!Motion::allowed())
        {
            amount = open ? 1. : 0.;
            update();
            return;
        }
        animation.setStartValue(amount);
        animation.setEndValue(open ? 1. : 0.);
        animation.start();
    }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.translate(rect().center());
        painter.rotate(layoutDirection() == Qt::RightToLeft ? 180 - 90 * amount : 90 * amount);
        VectorIcons::paint(&painter, QStringLiteral("chevron-right"), QRectF(-9, -9, 18, 18),
                           Theme::color("link", Theme::isDark(this)));
    }
};
class DriverAlternatives : public QWidget
{
    QVariantAnimation animation;
    bool populated = false;
    bool opened = false;
    bool preparing = false;
    QWidget *content;
    int stableContentHeight = 0;
    int stableWidth = -1;
    int contentHeight() const
    {
        auto box = content->layout();
        return box ? (box->hasHeightForWidth() ? box->totalHeightForWidth(width()) : box->sizeHint().height())
                   : 0;
    }
    void placeContent()
    {
        if (stableWidth != width() || !isAnimating())
        {
            stableContentHeight = contentHeight();
            stableWidth = width();
        }
        content->setGeometry(0, 0, width(), stableContentHeight);
    }

  public:
    enum { Side = 9, Under = 9 };
    std::function<void()> populate;
    explicit DriverAlternatives(QWidget *parent)
        : QWidget(parent), animation(this), content(new QWidget(this))
    {
        setObjectName(QStringLiteral("driverAlternatives"));
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setFixedHeight(0);
        animation.setDuration(200);
        animation.setEasingCurve(QEasingCurve::OutCubic);
        connect(&animation, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &v) { setFixedHeight(v.toInt()); });
        connect(&animation, &QVariantAnimation::finished, this,
                [this]()
                {
                    if (!opened)
                        hide();
                });
    }
    QWidget *canvas() const { return content; }
    bool isAnimating() const { return animation.state() == QAbstractAnimation::Running; }

  protected:
    // A sunken table under the device: one panel over the whole width, thin lines between versions.
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        if (height() < 12)
            return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool dark = Theme::isDark(this);
        painter.setPen(Qt::NoPen);
        painter.setBrush(Theme::mix(Theme::color("surface", dark), Theme::color("background", dark), .7));
        painter.drawRoundedRect(QRectF(rect()).adjusted(Side + .5, .5, -Side - .5, -Under - .5), 12, 12);
        painter.setRenderHint(QPainter::Antialiasing, false);
        for (int i = 1; content->layout() && i < content->layout()->count(); ++i)
            if (auto part = content->layout()->itemAt(i)->widget())
                if (part->y() < height() - Under)
                    painter.drawLine(Side + 1, part->y() - 2, width() - Side - 2, part->y() - 2);
    }
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE
    {
        QWidget::resizeEvent(event);
        placeContent();
        if (opened && !preparing && !isAnimating() && height() != contentHeight())
            setFixedHeight(contentHeight());
    }

  public:
    void setOpen(bool open, bool motion)
    {
        QScopedValueRollback<bool> preparation(preparing, true);
        animation.stop();
        opened = open;
        if (parentWidget() && parentWidget()->layout())
        {
            const auto margins = parentWidget()->layout()->contentsMargins();
            resize(qMax(0, parentWidget()->contentsRect().width() - margins.left() - margins.right()),
                   height());
        }
        if (open && !populated)
        {
            populated = true;
            if (populate)
                populate();
        }
        // Animate a clipping viewport, never the layout's own minimum height.
        // Child rows retain their full geometry throughout the transition.
        placeContent();
        const int target = open ? contentHeight() : 0;
        if (!motion || qApp->property("reduceMotion").toBool())
        {
            setFixedHeight(target);
            setVisible(open);
            return;
        }
        animation.setStartValue(height());
        animation.setEndValue(target);
        animation.start();
        show();
    }
};
class DragHeader : public QWidget
{
    QPoint anchor;
    bool moving = false;

  public:
    explicit DragHeader(QWidget *p) : QWidget(p) {}

  protected:
    void mousePressEvent(QMouseEvent *e) Q_DECL_OVERRIDE
    {
        if (e->button() == Qt::LeftButton)
        {
            anchor = e->globalPos() - window()->frameGeometry().topLeft();
            moving = true;
        }
    }
    void mouseMoveEvent(QMouseEvent *e) Q_DECL_OVERRIDE
    {
        if (moving && !window()->isMaximized())
            window()->move(e->globalPos() - anchor);
    }
    void mouseReleaseEvent(QMouseEvent *) Q_DECL_OVERRIDE { moving = false; }
    void mouseDoubleClickEvent(QMouseEvent *) Q_DECL_OVERRIDE
    {
        window()->isMaximized() ? window()->showNormal() : window()->showMaximized();
    }
};
class DrpSwitch : public QCheckBox
{
    bool userGesture = false;
    bool controlDark = false;
    ToggleSwitch *control;

  public:
    explicit DrpSwitch(const QString &text, QWidget *parent)
        : QCheckBox(text, parent), control(new ToggleSwitch(this))
    {
        setMinimumHeight(28);
        setToolTip(text);
        setAccessibleName(text);
        setCursor(Qt::PointingHandCursor);
        control->setAttribute(Qt::WA_TransparentForMouseEvents);
        control->setFocusPolicy(Qt::NoFocus);
        control->setMotionEnabled(false);
        connect(this, &QCheckBox::toggled, this,
                [this](bool value)
                {
                    control->setMotionEnabled(userGesture && isVisible() &&
                                              !qApp->property("reduceMotion").toBool());
                    control->setChecked(value);
                    update();
                });
    }
    bool isAnimating() const
    {
        auto animation = control->findChild<QPropertyAnimation *>();
        return animation && animation->state() == QAbstractAnimation::Running;
    }
    QSize sizeHint() const Q_DECL_OVERRIDE
    {
        return QSize(text().isEmpty() ? 50 : 62 + fontMetrics().width(text()), qMax(28, fontMetrics().height() + 6));
    }

  protected:
    void nextCheckState() Q_DECL_OVERRIDE
    {
        userGesture = true;
        QCheckBox::nextCheckState();
        userGesture = false;
    }
    void showEvent(QShowEvent *event) Q_DECL_OVERRIDE
    {
        control->setMotionEnabled(false);
        control->setChecked(isChecked());
        control->setPosition(isChecked() ? 1. : 0.);
        QCheckBox::showEvent(event);
    }
    bool hitButton(const QPoint &point) const Q_DECL_OVERRIDE { return rect().contains(point); }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        const bool dark = Theme::isDark(this);
        if (dark != controlDark)
        {
            controlDark = dark;
            control->setDark(dark);
        }
        control->move(rtl ? width() - control->width() : 0, (height() - control->height()) / 2);
        QPainter painter(this);
        painter.setFont(font());
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(rect().adjusted(rtl ? 0 : 62, 0, rtl ? -62 : 0, 0),
                         Qt::AlignVCenter | (rtl ? Qt::AlignRight : Qt::AlignLeft), text());
    }
};
class HeroButton : public QPushButton
{
    QVariantAnimation hover;
    qreal amount = 0;
    void animate(qreal target)
    {
        hover.stop();
        if (!Motion::allowed())
        {
            amount = target;
            update();
            return;
        }
        hover.setStartValue(amount);
        hover.setEndValue(target);
        hover.start();
    }

  public:
    HeroButton(const QString &text, QWidget *parent) : QPushButton(text, parent), hover(this)
    {
        setFixedHeight(48);
        setCursor(Qt::PointingHandCursor);
        setToolTip(text);
        hover.setDuration(150);
        hover.setEasingCurve(QEasingCurve::OutCubic);
        connect(&hover, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value)
                {
                    amount = value.toReal();
                    update();
                });
    }
    QSize sizeHint() const Q_DECL_OVERRIDE
    {
        QFont face = font();
        face.setPixelSize(15);
        return QSize(QFontMetrics(face).width(text()) + 48 + (icon().isNull() ? 0 : 28), 48);
    }

  protected:
    void enterEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        animate(1);
        QPushButton::enterEvent(event);
    }
    void leaveEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        animate(0);
        QPushButton::leaveEvent(event);
    }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        if (!isEnabled())
            painter.setOpacity(.45);
        painter.setPen(Qt::NoPen);
        // Light glass on the deep card of Modern Color, a plain button on the neutral cards.
        const bool dark = Theme::isDark(this), prominent = property("prominent").toBool(), banner = prominent || property("onBanner").toBool();
        const QRectF whole = QRectF(rect()).adjusted(.5, .5, -.5, -.5);
        QColor ink = Theme::stageInk(dark), mark = Theme::modern() ? Theme::glow() : Theme::color("link", dark);
        if (banner)
        {
            ink = Theme::color("text", dark);
            mark = Theme::color("link", dark);
            paintChoice(&painter, whole, dark, prominent, amount);
            if (prominent)
            {
                ink = mark = Theme::fillInk(dark);
                painter.setPen(Qt::NoPen);
                painter.setBrush(QColor(255, 255, 255, qRound(38 * amount)));
                painter.drawRoundedRect(whole, 12, 12);
            }
        }
        else
        {
        painter.setBrush(Theme::modern() ? QColor(255, 255, 255, qRound(34 + amount * 16 + (isDown() ? 12 : 0)))
                                         : Theme::mix(Theme::color("elevated", dark), Theme::color("link", dark), .04 + amount * .06 + (isDown() ? .05 : 0)));
        painter.drawRoundedRect(QRectF(rect()), 12, 12);
        }
        QFont face = font();
        face.setPixelSize(15);
        painter.setFont(face);
        painter.setPen(ink);
        const int iconWidth = icon().isNull() ? 0 : 20;
        const int textWidth = painter.fontMetrics().width(text());
        const int total = textWidth + (iconWidth ? iconWidth + 8 : 0);
        const int start = (width() - total) / 2;
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        if (iconWidth)
            paintTinted(&painter, icon(), QRect(rtl ? start + textWidth + 8 : start, (height() - 20) / 2, 20, 20), mark, devicePixelRatioF());
        painter.drawText(QRect(start + (!rtl && iconWidth ? 28 : 0), 0, textWidth, height()), Qt::AlignCenter,
                         text());
    }
};
class DrpNavButton : public QPushButton
{
    QVariantAnimation *hoverAnimation;
    qreal hoverAmount = 0;

  public:
    explicit DrpNavButton(const QString &text, QWidget *parent) : QPushButton(text, parent)
    {
        setMouseTracking(true);
        hoverAnimation = new QVariantAnimation(this);
        hoverAnimation->setDuration(140);
        hoverAnimation->setEasingCurve(QEasingCurve::OutCubic);
        connect(hoverAnimation, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value)
                {
                    hoverAmount = value.toReal();
                    update();
                });
    }

  protected:
    void enterEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        hoverAnimation->stop();
        hoverAnimation->setStartValue(hoverAmount);
        hoverAnimation->setEndValue(1.0);
        hoverAnimation->start();
        QPushButton::enterEvent(event);
    }
    void leaveEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        hoverAnimation->stop();
        hoverAnimation->setStartValue(hoverAmount);
        hoverAnimation->setEndValue(0.0);
        hoverAnimation->start();
        QPushButton::leaveEvent(event);
    }
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QColor base = Theme::tint(QColor(QStringLiteral("#07517e")));
        if (window()->property("nativeCustomTheme").toBool())
            base = Theme::color("sidebarStart");
        painter.setPen(Qt::NoPen);
        painter.setBrush(base);
        painter.drawRoundedRect(rect().adjusted(4, 3, -4, -3), 14, 14);
        if (isChecked() || hoverAmount > 0)
        {
            painter.setBrush(isChecked() ? Theme::tint(QColor(QStringLiteral("#117caf")))
                                         : QColor(255, 255, 255, qRound(28 * hoverAmount)));
            painter.drawRoundedRect(rect().adjusted(8, 5, -8, -5), 13, 13);
        }
        if (isChecked())
        {
            painter.setBrush(Theme::tint(QColor(QStringLiteral("#83efdf"))));
            painter.drawRoundedRect(
                QRectF(layoutDirection() == Qt::RightToLeft ? width() - 5 : 1, 18, 4, height() - 36), 2, 2);
        }
        const bool rtl = layoutDirection() == Qt::RightToLeft;
        const int x = text().isEmpty() ? (width() - 24) / 2 : rtl ? width() - 42 : 18;
        VectorIcons::icon(property("drpNavigationIcon").toString(),
                          isChecked() ? Qt::white : Theme::tint(QColor(QStringLiteral("#bad2e0"))), 24)
            .paint(&painter, QRect(x, (height() - 24) / 2, 24, 24));
        QFont face = font();
        face.setPixelSize(17);
        face.setWeight(isChecked() ? QFont::Bold : QFont::Normal);
        while (face.pixelSize() > 14 && QFontMetrics(face).width(text()) > width() - 66)
            face.setPixelSize(face.pixelSize() - 1);
        painter.setFont(face);
        painter.setPen(isChecked() ? Qt::white : Theme::tint(QColor(QStringLiteral("#bad2e0"))));
        painter.drawText(rect().adjusted(rtl ? 12 : 54, 0, rtl ? -54 : -12, 0),
                         Qt::AlignVCenter | Qt::AlignAbsolute | (rtl ? Qt::AlignRight : Qt::AlignLeft),
                         text());
    }
};
inline bool offlineCategoryEnabled(QSettings &settings, const QString &category)
{
    const QMap<QString, int> index = {
        {QStringLiteral("Chipset"), 1}, {QStringLiteral("Monitor"), 2}, {QStringLiteral("TV tuner"), 3},
        {QStringLiteral("Video"), 4},   {QStringLiteral("Network"), 5}, {QStringLiteral("Printer"), 6},
        {QStringLiteral("Camera"), 7},  {QStringLiteral("Other"), 8},   {QStringLiteral("Storage"), 9},
        {QStringLiteral("Audio"), 10},  {QStringLiteral("Wi-Fi"), 11},  {QStringLiteral("Card reader"), 12},
        {QStringLiteral("Modem"), 13},  {QStringLiteral("Input"), 14}};
    return category == QStringLiteral("Indexes") ||
           settings.value(QStringLiteral("offline/category%1").arg(index.value(category, 8)), true).toBool();
}
inline QString ltr(const QString &s) { return QString(QChar(0x202a)) + s + QChar(0x202c); }
inline QString bytes(qint64 n, const QString &suffix = QString())
{
    const QString size =
        (n >= 1024LL * 1024 * 1024 ? QStringLiteral("%1 GB").arg(n / 1073741824.0, 0, 'f', 2)
         : n >= 1024 * 1024        ? QStringLiteral("%1 MB").arg(n / 1048576.0, 0, 'f', 1)
                                   : QStringLiteral("%1 KB").arg(n / 1024.0, 0, 'f', 1)) +
        suffix;
    return UiLanguage::isRtl() ? ltr(size) : size;
}
// One line that shortens with an ellipsis, so cards in a list keep the same height.
class OneLineLabel : public QLabel
{
  public:
    OneLineLabel(const QString &text, QWidget *parent, const char *role) : QLabel(text, parent)
    {
        setTextFormat(Qt::PlainText);
        setObjectName(QString::fromLatin1(role));
        setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    QSize minimumSizeHint() const Q_DECL_OVERRIDE { return QSize(0, QLabel::minimumSizeHint().height()); }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        style()->drawItemText(&painter, contentsRect(),
                              QStyle::visualAlignment(layoutDirection(), alignment()), palette(), isEnabled(),
                              fontMetrics().elidedText(text(), Qt::ElideRight, contentsRect().width()),
                              foregroundRole());
    }
};
// Leaves room between an icon and its label; the platform style draws them touching.
class IconTextButton : public QPushButton
{
  public:
    IconTextButton(const QString &text, QWidget *parent) : QPushButton(text, parent), hover(this)
    {
        hover.setDuration(160);
        hover.setEasingCurve(QEasingCurve::OutCubic);
        connect(&hover, &QVariantAnimation::valueChanged, this,
                [this](const QVariant &value)
                {
                    amount = value.toReal();
                    update();
                });
    }
    QSize sizeHint() const Q_DECL_OVERRIDE
    {
        QSize size = QPushButton::sizeHint();
        if (!icon().isNull() && !text().isEmpty())
            size.rwidth() += fontMetrics().width(gap());
        return size;
    }

  protected:
    void enterEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        shine(1);
        QPushButton::enterEvent(event);
    }
    void leaveEvent(QEvent *event) Q_DECL_OVERRIDE
    {
        shine(0);
        QPushButton::leaveEvent(event);
    }
    // The face, then a quiet light that fades in under the pointer, then the words at full contrast.
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QStylePainter painter(this);
        QStyleOptionButton option;
        initStyleOption(&option);
        if (!option.icon.isNull() && !option.text.isEmpty())
            option.text.prepend(gap());
        // Keyboard focus looks like hover; no outline is drawn around the button.
        const bool focused = hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
        const qreal level = !isEnabled() ? 0 : isDown() ? 1.8 : focused ? 1 : amount;
        option.state &= ~(QStyle::State_HasFocus | QStyle::State_MouseOver | QStyle::State_Sunken);
        option.state |= QStyle::State_Raised;
        painter.drawControl(QStyle::CE_PushButtonBevel, option);
        if (level > 0)
        {
            const bool bright = objectName() == QStringLiteral("drpPrimary") ||
                                property("mainAction").toBool();
            painter.save();
            painter.setRenderHint(QPainter::Antialiasing);
            painter.setPen(Qt::NoPen);
            painter.setBrush(hoverVeil(Theme::isDark(this), level, bright));
            painter.drawRoundedRect(QRectF(rect()), 12, 12);
            painter.restore();
        }
        option.rect = style()->subElementRect(QStyle::SE_PushButtonContents, &option, this);
        painter.drawControl(QStyle::CE_PushButtonLabel, option);
    }

  private:
    QVariantAnimation hover;
    qreal amount = 0;
    void shine(qreal target)
    {
        hover.stop();
        if (!Motion::allowed())
        {
            amount = target;
            update();
            return;
        }
        hover.setStartValue(amount);
        hover.setEndValue(target);
        hover.start();
    }
    static QString gap() { return QString(2, QChar(0x00a0)); }
};
// The lit band across the top of a page. It stays in place while the page below it scrolls.
class StageBand : public AccentCard
{
  public:
    explicit StageBand(QWidget *parent) : AccentCard(parent)
    {
        // Exactly as tall as its wrapped words need, never floating in spare room.
        QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Minimum);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        paintStage(&painter, this, QRectF(rect()), 0, layoutDirection() == Qt::RightToLeft);
        if (Theme::modern())
            painter.fillRect(QRect(0, 0, width(), 1), QColor(255, 255, 255, 30));
        painter.fillRect(QRect(0, height() - 1, width(), 1),
                         Theme::modern() ? QColor(0, 0, 0, 60) : Theme::color("border", Theme::isDark(this)));
    }
};
// The header of a page. It is a banner of its own: the only lit surface of the page, with more room below it
// than between any two cards. Below it stand the choices (outlined buttons, the chosen one filled), then the cards.
class PageHero : public AccentCard
{
    QHBoxLayout *line = 0, *foot = 0;
    QList<QPushButton *> buttons;
    bool roomy = true;

  public:
    enum { Side = 28, Top = 22, Under = 22 };
    explicit PageHero(QWidget *parent) : AccentCard(parent)
    {
        setObjectName(QStringLiteral("pageHero"));
        QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Minimum);
        policy.setHeightForWidth(true);
        setSizePolicy(policy);
    }
    void setLines(QHBoxLayout *title, QHBoxLayout *under)
    {
        line = title;
        foot = under;
    }

  protected:
    // The band behind it belongs to the page, see PageCanvas.
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE {}
    // The second line steps aside when the title and buttons need the room.
    void resizeEvent(QResizeEvent *event) Q_DECL_OVERRIDE
    {
        QWidget::resizeEvent(event);
        if (parentWidget())
            parentWidget()->update();
        if (roomy != (width() >= 860))
        {
            roomy = !roomy;
            if (auto note = findChild<QLabel *>(QStringLiteral("caption"), Qt::FindDirectChildrenOnly))
                note->setVisible(roomy);
            if (auto title = findChild<QLabel *>(QStringLiteral("title"), Qt::FindDirectChildrenOnly))
                title->setStyleSheet(roomy ? QString() : QStringLiteral("font-size:20px;"));
        }
        placeButtons();
    }
    // Buttons with long names in some languages move under the title instead of pushing the page wider.
    void placeButtons()
    {
        if (!line || !foot)
            return;
        if (buttons.isEmpty())
            for (int i = 0; i < line->count(); ++i)
                if (auto button = qobject_cast<QPushButton *>(line->itemAt(i)->widget()))
                    buttons << button;
        if (buttons.isEmpty())
            return;
        const int space = width() - hiddenWidth(this);
        int room = 2 * Side + 16;
        if (auto title = findChild<QLabel *>(QStringLiteral("title"), Qt::FindDirectChildrenOnly))
            room += qMax(230, title->minimumSizeHint().width());
        for (auto button : buttons)
            room += button->sizeHint().width() + line->spacing();
        const bool under = foot->count() > 0;
        if (under == (room > space))
            return;
        for (auto button : buttons)
        {
            (under ? foot : line)->removeWidget(button);
            if (under)
                line->addWidget(button, 0, Qt::AlignVCenter);
            else
                foot->addWidget(button, 1);
        }
    }
};
inline QLabel *countChip(int count, QWidget *parent)
{
    auto chip = new QLabel(QString::number(count), parent);
    chip->setObjectName(QStringLiteral("sectionCount"));
    chip->setAlignment(Qt::AlignCenter);
    chip->setFixedHeight(26);
    return chip;
}
inline QString deviceIcon(const QString &value)
{
    const QString s = value.toLower();
    if (s.contains(QStringLiteral("bluetooth")))
        return QStringLiteral("bluetooth");
    if (s.contains(QStringLiteral("keyboard")))
        return QStringLiteral("keyboard");
    if (s.contains(QStringLiteral("mouse")) || s.contains(QStringLiteral("hidclass")))
        return QStringLiteral("mouse");
    if (s.contains(QStringLiteral("printer")))
        return QStringLiteral("printer");
    if (s.contains(QStringLiteral("battery")))
        return QStringLiteral("battery");
    if (s.contains(QStringLiteral("usb")))
        return QStringLiteral("usb");
    if (s.contains(QStringLiteral("display")))
        return QStringLiteral("monitor");
    if (s.contains(QStringLiteral("media")) || s.contains(QStringLiteral("audio")))
        return QStringLiteral("audio");
    if (s.contains(QStringLiteral("net")))
        return QStringLiteral("network");
    if (s.contains(QStringLiteral("camera")) || s.contains(QStringLiteral("image")))
        return QStringLiteral("camera");
    if (s.contains(QStringLiteral("disk")) || s.contains(QStringLiteral("storage")))
        return QStringLiteral("storage");
    return QStringLiteral("chip");
}
inline void events(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, SLOT(quit()));
    loop.exec();
    QCoreApplication::sendPostedEvents(0, QEvent::DeferredDelete);
}
inline QString candidateKey(const DriverCandidate &c)
{
    return (QStringList() << c.packageSource << c.inf << c.section << c.hardwareId << c.version << c.date)
        .join(QLatin1Char('|'));
}
inline QJsonObject galleryHardware() {
    QJsonArray sections;
    auto add=[&](const char *klass,const char *name,const char *ar,const QJsonObject &item){QJsonObject row;row.insert(QStringLiteral("class"),QString::fromLatin1(klass));row.insert(QStringLiteral("name"),QString::fromUtf8(name));row.insert(QStringLiteral("arabic"),QString::fromUtf8(ar));row.insert(QStringLiteral("queryStatus"),QStringLiteral("0x00000000"));row.insert(QStringLiteral("items"),QJsonArray()<<item);sections<<row;};
    add("Win32_ComputerSystem","Computer","الكمبيوتر",{{QStringLiteral("Name"),QStringLiteral("DEMO-PC")},{QStringLiteral("Manufacturer"),QStringLiteral("Sample manufacturer")},{QStringLiteral("Model"),QStringLiteral("Demo workstation")},{QStringLiteral("TotalPhysicalMemory"),QStringLiteral("16 GB")}});
    add("Win32_OperatingSystem","Operating system","نظام التشغيل",{{QStringLiteral("Caption"),QStringLiteral("Windows — sample data")},{QStringLiteral("OSArchitecture"),QStringLiteral("64-bit")},{QStringLiteral("Version"),QStringLiteral("Preview")}});
    add("Win32_BaseBoard","Motherboard","اللوحة الأم",{{QStringLiteral("Manufacturer"),QStringLiteral("Sample manufacturer")},{QStringLiteral("Product"),QStringLiteral("Demo motherboard")}});
    add("Win32_BIOS","BIOS","بيوس",{{QStringLiteral("Manufacturer"),QStringLiteral("Sample firmware")},{QStringLiteral("Version"),QStringLiteral("1.0 — preview")}});
    add("Win32_Processor","Processor","المعالج",{{QStringLiteral("Name"),QStringLiteral("Sample processor")},{QStringLiteral("NumberOfCores"),QStringLiteral("8")}});
    add("Win32_VideoController","Video cards","بطاقات العرض",{{QStringLiteral("Name"),QStringLiteral("Sample graphics adapter")},{QStringLiteral("DriverVersion"),QStringLiteral("1.0.0 — preview")},{QStringLiteral("CurrentHorizontalResolution"),QStringLiteral("1920")},{QStringLiteral("CurrentVerticalResolution"),QStringLiteral("1080")}});
    add("Win32_DesktopMonitor","Monitors","الشاشات",{{QStringLiteral("Name"),QStringLiteral("Sample display")},{QStringLiteral("MonitorManufacturer"),QStringLiteral("Demo")}});
    add("Win32_SoundDevice","Sound devices","أجهزة الصوت",{{QStringLiteral("Name"),QStringLiteral("Sample audio device")},{QStringLiteral("Status"),QStringLiteral("Preview")}});
    add("Win32_NetworkAdapter","Network adapters","بطاقات الشبكة",{{QStringLiteral("Name"),QStringLiteral("Sample network adapter")},{QStringLiteral("Manufacturer"),QStringLiteral("Demo")}});
    QJsonObject data;data.insert(QStringLiteral("sections"),sections);return data;
}
} // namespace shellui
using namespace shellui;
#endif
