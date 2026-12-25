// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_SHELL_TRANSFER_H
#define DRIVERPACK_SHELL_TRANSFER_H
// The dialog that downloads driver packages.
#include "shell_common.h"
namespace shellui
{
class ChoiceTree : public ProjectTable
{
  public:
    explicit ChoiceTree(QWidget *p) : ProjectTable(p) { setSelectionMode(QAbstractItemView::NoSelection); }

  protected:
    void mousePressEvent(QMouseEvent *e) Q_DECL_OVERRIDE
    {
        auto item = itemAt(e->pos());
        if (e->button() == Qt::LeftButton && item && (item->flags() & Qt::ItemIsUserCheckable))
        {
            item->setCheckState(0, item->checkState(0) == Qt::Checked ? Qt::Unchecked : Qt::Checked);
            viewport()->update();
            e->accept();
            return;
        }
        QTreeWidget::mousePressEvent(e);
    }
};
// Gives a list the height of whole rows only, so its last visible row is never cut.
class WholeRows : public QWidget
{
    QTreeWidget *list;

  public:
    WholeRows(QTreeWidget *tree, QWidget *parent) : QWidget(parent), list(tree)
    {
        list->setParent(this);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        setMinimumHeight(150);
    }
    void fit()
    {
        list->setGeometry(rect());
        const int row = list->topLevelItemCount() ? list->visualItemRect(list->topLevelItem(0)).height() : 0;
        const int room = list->viewport()->height();
        if (row > 0 && room > row && list->topLevelItemCount() * row > room)
            list->resize(width(), height() - room % row);
    }

  protected:
    void resizeEvent(QResizeEvent *) Q_DECL_OVERRIDE { fit(); }
    void showEvent(QShowEvent *) Q_DECL_OVERRIDE { fit(); }
};
} // namespace shellui
class TransferProgress : public RoundedActivityBar {
public:explicit TransferProgress(QWidget *parent):RoundedActivityBar(parent){setRange(0,1000);setTextVisible(true);setFixedHeight(28);}
};
class DrpTransferDialog : public RoundedDialog
{
    OnlineWorker *worker;
    ChoiceTree *tree;
    QProgressBar *progress;
    WholeRows *rows;
    QWidget *metricRow;
    QLabel *status, *summary, *downRate, *upRate, *receivedValue, *peerValue;
    QPushButton *download, *check, *import, *pause;
    bool pauseRequested = false, paused = false;
    QVector<QPushButton *> selectionButtons;
    OnlinePackages::Catalog catalog;
    QStringList needed;
    bool ar, builder = false, closing = false;
    QString tr(const char *en, const char *arabic) const
    {
        return UiLanguage::text(QString::fromUtf8(en), QString::fromUtf8(arabic));
    }
    void summarize()
    {
        QVector<int> selected;
        for (int i = 0; i < tree->topLevelItemCount(); ++i)
            if (tree->topLevelItem(i)->checkState(0) == Qt::Checked)
                selected << tree->topLevelItem(i)->data(0, Qt::UserRole).toInt();
        summary->setText(tr("Selected: %1 · Download size: %2", "المحدد: %1 · حجم التنزيل: %2")
                             .arg(selected.size())
                             .arg(bytes(OnlinePackages::requiredBytes(catalog, selected))));
        QScopedPointer<QSettings> prefs(createAppSettings(QString(), 0, false));
        download->setEnabled(!worker->isRunning() && !paused &&
                             (!selected.isEmpty() ||
                              (builder && prefs->value(QStringLiteral("offline/category0"), true).toBool())));
    }
    // The chosen packages come first, so the total below the list is explained by what is visible.
    void raiseSelected()
    {
        const QSignalBlocker quiet(tree);
        QList<QTreeWidgetItem *> chosen, others;
        while (auto item = tree->takeTopLevelItem(0))
            (item->checkState(0) == Qt::Checked ? chosen : others) << item;
        tree->addTopLevelItems(chosen + others);
        tree->scrollToTop();
        rows->fit();
    }
    // Speeds and progress take room only while there is something to measure.
    void showTransfer(bool bar, bool values)
    {
        progress->setVisible(bar);
        metricRow->setVisible(values);
        // The list gets its new height at once, not after the next paint.
        for (QWidget *part = metricRow->parentWidget(); part; part = part == this ? 0 : part->parentWidget())
            if (part->layout())
                part->layout()->activate();
        rows->fit();
    }
    void loaded()
    {
        catalog = worker->catalog;
        const QSignalBlocker blockRows(tree);
        tree->clear();
        const auto available =
            OnlinePackages::availability(catalog, worker->drivers, worker->indexes, needed);
        QScopedPointer<QSettings> preferences(createAppSettings(QString(), 0, false));
        for (int i = 0; i < catalog.files.size(); ++i)
        {
            const auto f = catalog.files[i];
            if (f.kind == OnlinePackages::Other)
                continue;
            auto row = new QTreeWidgetItem(tree);
            row->setData(0, Qt::UserRole, i);
            row->setText(0, f.targetName);
            row->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
            // A package that is already here and current is never downloaded again unless the user ticks it.
            row->setCheckState(0, available[i].update &&
                                          (builder ? offlineCategoryEnabled(
                                                         *preferences, OnlinePackages::packageCategory(f.targetName))
                                                   : available[i].needed)
                                      ? Qt::Checked
                                      : Qt::Unchecked);
            row->setText(1, bytes(f.size));
            row->setText(2, QStringLiteral("0%"));
            row->setText(3, available[i].needed ? tr("Yes", "نعم") : QStringLiteral("—"));
            row->setText(4, available[i].missing  ? tr("Not downloaded", "غير محمّل")
                            : available[i].update ? tr("Update", "تحديث")
                                                  : tr("Current", "محدّث"));
        }
        status->setText(OnlinePackages::containsDatabase(catalog)
                            ? tr("Catalog ready: %1 packages and indexes. Choose what to download.",
                                 "الكتالوج جاهز: %1 حزمة وفهرس. اختر ما تريد تنزيله.")
                                  .arg(tree->topLevelItemCount())
                            : tr("This torrent has no standalone SQLite index. Archives alone do not refresh "
                                 "matching results.",
                                 "هذا التورنت لا يحتوي فهرس SQLite مستقلًا. تنزيل الأرشيفات وحده لا يحدّث "
                                 "نتائج المطابقة."));
        if (!parentWidget()->property("readOnlyPreview").toBool() && !catalog.metadata.isEmpty())
        {
            QDir().mkpath(worker->cache);
            QSaveFile out(QDir(worker->cache).filePath(QStringLiteral("catalog.torrent")));
            if (out.open(QIODevice::WriteOnly) && out.write(catalog.metadata) == catalog.metadata.size())
                out.commit();
        }
        raiseSelected();
        summarize();
    }
    void start(bool metadata)
    {
        if (worker->isRunning())
            return;
        worker->checking = metadata;
        showTransfer(true, !metadata);
        pauseRequested = false;
        paused = false;
        pause->setEnabled(!metadata);
        pause->setText(tr("Pause", "إيقاف مؤقت"));
        pause->setIcon(VectorIcons::icon(QStringLiteral("pause"), Theme::tint(QColor("#00aaa9")), 18));
        pause->setToolTip(pause->text());
        for (auto button : selectionButtons)
            button->setEnabled(false);
        worker->error.clear();
        worker->stop.store(false);
        worker->catalog = catalog;
        if (!metadata)
        {
            worker->selected.clear();
            for (int i = 0; i < tree->topLevelItemCount(); ++i)
                if (tree->topLevelItem(i)->checkState(0) == Qt::Checked)
                    worker->selected << tree->topLevelItem(i)->data(0, Qt::UserRole).toInt();
            if (worker->selected.isEmpty())
            {
                QScopedPointer<QSettings> prefs(createAppSettings(QString(), 0, false));
                if (builder && prefs->value(QStringLiteral("offline/category0"), true).toBool())
                {
                    transferCompleted = true;
                    QDialog::accept();
                }
                return;
            }
        }
        progress->setRange(0, 0);
        status->setText(metadata ? tr("Checking the official catalog…", "جارٍ فحص الكتالوج الرسمي…")
                                 : tr("Starting the selected downloads…", "جارٍ بدء تنزيل الملفات المحددة…"));
        status->setProperty("transferState", QStringLiteral("checking"));
        status->style()->unpolish(status);
        status->style()->polish(status);
        check->setEnabled(false);
        import->setEnabled(false);
        download->setEnabled(false);
        tree->setEnabled(false);
        if (!parentWidget()->property("readOnlyPreview").toBool())
            worker->start();
    }

  public:
    bool changed = false, transferCompleted = false;
    DrpTransferDialog(const QString &library, const QStringList &packages, bool arabic, QWidget *parent,
                      bool configure = false)
        : RoundedDialog(parent), needed(packages), ar(arabic), builder(configure)
    {
        setWindowTitle(tr("Download DriverPack Offline", "تنزيل درايفر باك أوفلاين"));
        setLayoutDirection(ar ? Qt::RightToLeft : Qt::LeftToRight);
        resize(qMin(1080, parent->width() - 40), qMin(740, parent->height() - 40));
        worker = new OnlineWorker(this);
        worker->drivers = QDir(library).filePath(QStringLiteral("drivers"));
        worker->indexes = QDir(library).filePath(QStringLiteral("index"));
        worker->cache = QDir(worker->drivers).filePath(QStringLiteral(".driverpack-modern-downloads"));
        worker->metadataUrl = OnlinePackages::officialMetadataUrl(QStringLiteral("DriverPack"));
        auto frame = new QVBoxLayout(this);
        frame->setContentsMargins(0, 0, 0, 0);
        frame->setSpacing(0);
        frame->addWidget(new DialogHeader(windowTitle(), QStringLiteral("download"), this, ar));
        auto content = new QWidget(this);
        auto box = new QVBoxLayout(content);
        box->setContentsMargins(24, 18, 24, 22);
        frame->addWidget(content, 1);
        box->setSpacing(12);
        auto button = [this](const QString &label, const QString &icon)
        {
            auto result = new IconTextButton(label, this);
            result->setProperty("projectAction", true);
            result->setObjectName(QStringLiteral("drpAction"));
            result->setMinimumHeight(40);
            result->setCursor(Qt::PointingHandCursor);
            result->setToolTip(label);
            result->setIcon(VectorIcons::icon(icon, Theme::tint(QColor("#00aaa9")), 18));
            result->setIconSize(QSize(18, 18));
            return result;
        };
        auto commands = new QHBoxLayout;
        check = button(tr("Check for updates", "البحث عن تحديثات"), QStringLiteral("refresh"));
        check->setObjectName(QStringLiteral("checkTransferUpdates"));
        import = button(tr("Open torrent catalog…", "فتح كتالوج تورنت…"), QStringLiteral("folder"));
        commands->addWidget(check);
        commands->addWidget(import);
        commands->addStretch();
        box->addLayout(commands);
        tree = new ChoiceTree(this);
        tree->setHeaderLabels(QStringList()
                              << tr("Package", "الحزمة") << tr("Size", "الحجم") << tr("Progress", "التقدم")
                              << tr("For this PC", "لهذا الجهاز") << tr("Status", "الحالة"));
        tree->setRootIsDecorated(false);
        tree->header()->setSectionResizeMode(QHeaderView::Interactive);
        tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        tree->setColumnWidth(1, 115);
        tree->setColumnWidth(2, 145);
        tree->setColumnWidth(3, 115);
        tree->setColumnWidth(4, 150);
        tree->setObjectName(QStringLiteral("transferRecords"));
        rows = new WholeRows(tree, this);
        box->addWidget(rows, 1);
        auto selectors = new QHBoxLayout;
        const char *en[] = {"Select all", "This PC only", "Network only", "Clear selection"};
        const char *arab[] = {"تحديد الكل", "لهذا الجهاز فقط", "الشبكة فقط", "إلغاء التحديد"};
        for (int k = 0; k < 4; ++k)
        {
            const char *symbols[] = {"check", "computer", "network", "close"};
            auto b = button(tr(en[k], arab[k]), QString::fromLatin1(symbols[k]));
            selectors->addWidget(b);
            selectionButtons << b;
            connect(b, &QPushButton::clicked, this,
                    [this, k]()
                    {
                        for (int i = 0; i < tree->topLevelItemCount(); ++i)
                        {
                            auto item = tree->topLevelItem(i);
                            const auto f = catalog.files[item->data(0, Qt::UserRole).toInt()];
                            const QString type = OnlinePackages::packageCategory(f.targetName);
                            item->setCheckState(
                                0, k == 0 || (k == 1 && needed.contains(f.targetName)) ||
                                           (k == 2 && (type == QStringLiteral("network") ||
                                                       f.targetName.contains(QStringLiteral("LAN_")) ||
                                                       f.targetName.contains(QStringLiteral("WLAN"))))
                                       ? Qt::Checked
                                       : Qt::Unchecked);
                        }
                        raiseSelected();
                    });
        }
        box->addLayout(selectors);
        summary = new QLabel(this);
        summary->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;"));
        auto transferCard = new SurfaceCard(content);
        auto transferLayout = new QVBoxLayout(transferCard);
        transferLayout->setContentsMargins(18, 14, 18, 18);
        transferLayout->setSpacing(10);
        box->addWidget(transferCard);
        progress = new TransferProgress(transferCard);
        progress->setRange(0, 1000);
        progress->setValue(0);
        transferLayout->addWidget(progress);
        metricRow = new QWidget(transferCard);
        auto metrics = new QHBoxLayout(metricRow);
        metrics->setContentsMargins(0, 0, 0, 0);
        metrics->setSpacing(10);
        const QString titles[] = {tr("Download speed", "سرعة التنزيل"), tr("Upload speed", "سرعة الرفع"),
                                  tr("Received", "المستلم"), tr("Peers", "النظراء")};
        const QString icons[] = {QStringLiteral("download"), QStringLiteral("upload"),
                                 QStringLiteral("layers"), QStringLiteral("network")};
        QLabel **values[] = {&downRate, &upRate, &receivedValue, &peerValue};
        for (int i = 0; i < 4; ++i)
        {
            auto card = new SurfaceCard(transferCard);
            auto layout = new QVBoxLayout(card);
            layout->setContentsMargins(13, 10, 13, 12);
            layout->setSpacing(5);
            auto title = new QLabel(titles[i], card);
            title->setStyleSheet(Theme::tinted(QStringLiteral("font-size:13px;color:%1;")
                                     .arg(Theme::color("muted", Theme::isDark(this)).name())));
            auto heading = new QHBoxLayout;
            auto icon = new QLabel(card);
            icon->setPixmap(VectorIcons::icon(icons[i], Theme::tint(QColor("#00aaa9")), 18).pixmap(18, 18));
            heading->addWidget(icon);
            heading->addWidget(title, 1);
            layout->addLayout(heading);
            *values[i] = new QLabel(QString::fromUtf8("—"), card);
            (*values[i])->setStyleSheet(Theme::tinted(QStringLiteral("font-size:18px;font-weight:700;")));
            layout->addWidget(*values[i]);
            metrics->addWidget(card, 1);
        }
        transferLayout->insertWidget(0, metricRow);
        progress->hide();
        metricRow->hide();
        status = new QLabel(tr("Check the official catalog or open a local torrent file.",
                               "افحص الكتالوج الرسمي أو افتح ملف تورنت محليًا."),
                            this);
        status->setWordWrap(true);
        status->setObjectName(QStringLiteral("transferStatus"));
        status->setMinimumHeight(42);
        status->setMaximumHeight(96);
        status->setTextInteractionFlags(Qt::TextSelectableByMouse);
        transferLayout->addWidget(status);
        status->setStyleSheet(Theme::tinted(
            QStringLiteral(
                "QLabel#transferStatus{padding:9px 12px;border-radius:10px;} "
                "QLabel#transferStatus[transferState=error]{color:%1;background:%2;border:1px solid %3;}")
                .arg(Theme::isDark(this) ? QStringLiteral("#ffd6d6") : QStringLiteral("#a72a39"),
                     Theme::isDark(this) ? QStringLiteral("#432e3a") : QStringLiteral("#fff0f2"),
                     Theme::isDark(this) ? QStringLiteral("#89515e") : QStringLiteral("#efbcc4"))));
        auto footer = new QHBoxLayout;
        footer->setSpacing(10);
        footer->addWidget(summary, 1);
        pause = button(tr("Pause", "إيقاف مؤقت"), QStringLiteral("pause"));
        pause->setObjectName(QStringLiteral("pauseTransfer"));
        pause->setMinimumWidth(160);
        pause->setEnabled(false);
        download = new QPushButton(tr("Download selected", "تنزيل المحدد"), this);
        download->setObjectName(QStringLiteral("drpPrimary"));
        download->setMinimumHeight(44);
        download->setCursor(Qt::PointingHandCursor);
        footer->addWidget(pause);
        footer->addWidget(download);
        box->addLayout(footer);
        download->setEnabled(false);
        connect(pause, &QPushButton::clicked, this,
                [this]()
                {
                    if (paused)
                    {
                        start(false);
                        return;
                    }
                    if (worker->isRunning() && !worker->checking)
                    {
                        pauseRequested = true;
                        worker->stop.store(true);
                        pause->setEnabled(false);
                        pause->setText(tr("Pausing…", "جارٍ الإيقاف…"));
                        status->setText(
                            tr("Finishing the current block safely…", "جارٍ إنهاء الجزء الحالي بأمان…"));
                    }
                });
        connect(check, &QPushButton::clicked, this,
                [this]()
                {
                    worker->imported.clear();
                    start(true);
                });
        connect(import, &QPushButton::clicked, this,
                [this]()
                {
                    QString f = QFileDialog::getOpenFileName(
                        this, tr("Open DriverPack torrent", "فتح تورنت درايفر باك"), QString(),
                        QStringLiteral("Torrent (*.torrent)"));
                    if (f.isEmpty())
                        return;
                    QFile input(f);
                    if (input.open(QIODevice::ReadOnly) && input.size() < 8 * 1024 * 1024)
                    {
                        worker->imported = input.readAll();
                        start(true);
                    }
                });
        connect(download, &QPushButton::clicked, this, [this]() { start(false); });
        tree->setProperty("emptyText", tr("No packages yet. Check for updates to load the list.",
                                          "لا توجد حزم بعد. ابحث عن تحديثات لتحميل القائمة."));
        connect(tree, &QTreeWidget::itemChanged, this, [this]() { summarize(); });
        connect(worker, &OnlineWorker::activity, this,
                [this](const QString &s, qint64 done, qint64 total, int published)
                {
                    status->setText(s);status->setToolTip(s);
                    if (published)
                        changed = true;
                    if (total)
                    {
                        progress->setRange(0, 1000);
                        progress->setValue(done * 1000 / total);
                    }
                });
        connect(worker, &OnlineWorker::transferStats, this,
                [this](qint64 received, qint64 rate, qint64 upload, int peers)
                {
                    downRate->setText(bytes(qMax<qint64>(0, rate), QStringLiteral("/s")));
                    upRate->setText(bytes(qMax<qint64>(0, upload), QStringLiteral("/s")));
                    receivedValue->setText(bytes(received));
                    peerValue->setText(QString::number(peers));
                });
        connect(worker, &OnlineWorker::fileProgress, this,
                [this](int index, qint64 done, qint64 total)
                {
                    for (int i = 0; i < tree->topLevelItemCount(); ++i)
                    {
                        auto item = tree->topLevelItem(i);
                        if (item->data(0, Qt::UserRole).toInt() == index)
                            item->setText(2, QStringLiteral("%1%").arg(total ? done * 100 / total : 0));
                    }
                });
        connect(
            worker, &QThread::finished, this,
            [this]()
            {
                check->setEnabled(true);
                import->setEnabled(true);
                tree->setEnabled(true);
                progress->setRange(0, 1000);
                paused = pauseRequested && !worker->error.isEmpty() && !worker->checking;
                pauseRequested = false;
                pause->setEnabled(paused);
                showTransfer(!worker->checking, !worker->checking);
                pause->setText(paused ? tr("Resume", "استكمال") : tr("Pause", "إيقاف مؤقت"));
                pause->setIcon(VectorIcons::icon(paused ? QStringLiteral("play") : QStringLiteral("pause"),
                                                 Theme::tint(QColor("#00aaa9")), 18));
                pause->setToolTip(pause->text());
                for (auto button : selectionButtons)
                    button->setEnabled(!paused);
                check->setEnabled(!paused);
                import->setEnabled(!paused);
                tree->setEnabled(!paused);
                if (paused)
                    status->setText(tr("Download paused. Resume continues from verified blocks.",
                                       "التنزيل متوقف مؤقتًا. الاستكمال يستخدم الأجزاء المتحقق منها."));
                else if (worker->error.isEmpty())
                {
                    if (worker->checking)
                        loaded();
                    else
                    {
                        changed = !worker->published.isEmpty();
                        transferCompleted = true;
                        status->setText(tr("Transfer finished. Rescan after closing this window.",
                                           "انتهى النقل. أعد الفحص بعد إغلاق النافذة."));
                    }
                }
                else
                {
                    status->setText(
                        worker->checking
                            ? tr("The catalog could not be checked. %1\nTry again or open a local torrent "
                                 "catalog.",
                                 "تعذر فحص الكتالوج. %1\nأعد المحاولة أو افتح كتالوج تورنت محليًا.")
                                  .arg(UiLanguage::message(worker->error))
                            : tr("The download could not be completed. %1\nVerified blocks were kept for "
                                 "retrying.",
                                 "تعذر إكمال التنزيل. %1\nتم الاحتفاظ بالأجزاء المتحقق منها لإعادة المحاولة.")
                                  .arg(UiLanguage::message(worker->error)));
                }
                status->setToolTip(status->text());
                status->setProperty("transferState", paused                    ? QStringLiteral("paused")
                                                     : worker->error.isEmpty() ? QStringLiteral("ready")
                                                                               : QStringLiteral("error"));
                status->style()->unpolish(status);
                status->style()->polish(status);
                summarize();
                if (closing)
                    QDialog::accept();
            });
        QString fixture = QString::fromUtf8(qgetenv("DRIVERPACK_PREVIEW_CATALOG"));
        if (fixture.isEmpty())
            fixture = QDir(worker->cache).filePath(QStringLiteral("catalog.torrent"));
        if (!fixture.isEmpty())
        {
            QFile f(fixture);
            if (f.open(QIODevice::ReadOnly))
            {
                try
                {
                    worker->catalog = OnlinePackages::parse(f.readAll());
                    loaded();
                }
                catch (...)
                {
                }
            }
        }
    }
    bool previewPauseCycle(const QString &folder)
    {
        if (!parentWidget()->property("readOnlyPreview").toBool())
            return false;
        worker->checking = false;
        pauseRequested = true;
        worker->stop.store(true);
        worker->error = QStringLiteral("Preview pause; no transfer was started.");
        QMetaObject::invokeMethod(worker, "finished", Qt::DirectConnection);
        if (!paused || !pause->isEnabled())
            return false;
        grab().save(QDir(folder).filePath(QStringLiteral("downloads-paused-preview.png")));
        pause->click();
        if (paused || worker->stop.load() || !pause->isEnabled())
            return false;
        grab().save(QDir(folder).filePath(QStringLiteral("downloads-resume-preview.png")));
        worker->error.clear();
        QMetaObject::invokeMethod(worker, "finished", Qt::DirectConnection);
        return true;
    }
    ~DrpTransferDialog()
    {
        worker->stop.store(true);
        worker->wait();
    }

    void reject() Q_DECL_OVERRIDE
    {
        if (worker->isRunning())
        {
            closing = true;
            worker->stop.store(true);
            status->setText(tr("Stopping the transfer…", "جارٍ إيقاف النقل…"));
            return;
        }
        QDialog::reject();
    }

  protected:
    void closeEvent(QCloseEvent *e) Q_DECL_OVERRIDE
    {
        if (worker->isRunning())
        {
            closing = true;
            worker->stop.store(true);
            status->setText(tr("Stopping the transfer…", "جارٍ إيقاف النقل…"));
            e->ignore();
            return;
        }
        e->accept();
    }
};
#endif
