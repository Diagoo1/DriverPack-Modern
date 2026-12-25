// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the installation and result pages.
#include "opening_scene.h"
#include "page_scroll.h"
#include "shell_fetch.h"

// The installation and its result share the large lit card of the start page.
static HomeTile *stageCard(QWidget *body, QVBoxLayout *box, LaptopArt **art)
{
    auto card = new HomeTile(body);
    card->setStyleSheet(Theme::stageSheet(Theme::isDark(body)));
    auto inside = new QVBoxLayout(card);
    inside->setContentsMargins(34, 22, 34, 24);
    inside->setSpacing(6);
    inside->addStretch(1);
    *art = new LaptopArt(card);
    inside->addWidget(*art, 8);
    inside->addSpacing(6);
    box->addWidget(card, 1);
    return card;
}
static QString stageText(int size, bool strong, bool dark)
{
    return QStringLiteral("color:%1;font-size:%2px;font-weight:%3;")
        .arg((strong ? Theme::stageInk(dark) : Theme::stageNote(dark)).name())
        .arg(size)
        .arg(strong ? 700 : 400);
}
static QLabel *stageLine(HomeTile *card, QLabel *label, int size, bool strong, bool dark)
{
    label->setAlignment(Qt::AlignCenter);
    label->setStyleSheet(stageText(size, strong, dark));
    static_cast<QVBoxLayout *>(card->layout())->addWidget(label);
    return label;
}
// In the middle of the card, narrower than it whenever there is room.
static void stageMiddle(HomeTile *card, QWidget *part)
{
    auto line = new QHBoxLayout;
    line->addStretch(1);
    line->addWidget(part, 1000);
    line->addStretch(1);
    static_cast<QVBoxLayout *>(card->layout())->addLayout(line);
}
// The card of a list ends with its last row; a long list scrolls with the page.
static void fitTable(ProjectTable *table, int rowHeight)
{
    int rows = 0;
    for (int i = 0; i < table->topLevelItemCount(); ++i)
        rows += 1 + table->topLevelItem(i)->childCount();
    table->setFixedHeight(table->header()->minimumHeight() + qMax(1, rows) * rowHeight + 24);
}

void DriverPackShell::installationPage()
{
    if (m_install->layout())
    {
        qDeleteAll(m_install->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly));
        delete m_install->layout();
    }
    m_install->setObjectName(QStringLiteral("installationWorkspace"));
    m_install->setAttribute(Qt::WA_StyledBackground, true);
    m_install->setStyleSheet(QStringLiteral("QWidget#installationWorkspace{background:%1;}").arg(Theme::color("background", m_dark).name()));
    m_install->setProperty("currentStage", -1);
    QVBoxLayout *box;
    auto body = pageBody(m_install, &box);
    box->setContentsMargins(28, 6, 28, 22);
    box->setSpacing(12);
    LaptopArt *art;
    auto hero = stageCard(body, box, &art);
    hero->setObjectName(QStringLiteral("installationHero"));
    auto inside = static_cast<QVBoxLayout *>(hero->layout());
    // The ring only shows that work goes on; the bar below it carries the real progress.
    art->run();
    stageLine(hero, copy(t("Configuring your computer", "جارٍ إعداد الكمبيوتر"), hero), 28, true, m_dark)
        ->setObjectName(QStringLiteral("installationHeading"));
    m_installText = stageLine(hero, copy(t("Preparing the selected items…", "جارٍ تجهيز العناصر المحددة…"), hero), 15, false, m_dark);
    inside->addSpacing(8);
    m_installBar = new RoundedActivityBar(hero);
    m_installBar->setObjectName(QStringLiteral("installationProgress"));
    m_installBar->setProperty("heroProgress", true);
    m_installBar->setTextVisible(true);
    m_installBar->setFixedHeight(28);
    m_installBar->setMaximumWidth(620);
    m_installBar->setRange(0, 0);
    stageMiddle(hero, m_installBar);
    m_elapsedText = stageLine(hero, copy(t("Elapsed: %1:%2", "الوقت: %1:%2").arg(QStringLiteral("00"), QStringLiteral("00")), hero), 13, false, m_dark);
    inside->addSpacing(8);
    auto cancel = new HeroButton(t("Stop the remaining queue", "إيقاف باقي القائمة"), hero);
    cancel->setObjectName(QStringLiteral("installationStop"));
    inside->addWidget(cancel, 0, Qt::AlignHCenter);
    inside->addStretch(1);
    bool withDrivers=false;for(const QString &key:m_resultRows.keys())withDrivers=withDrivers || !key.startsWith(QStringLiteral("software:"));
    if(withDrivers) {
        auto stages=new QHBoxLayout;stages->setSpacing(12);
        const bool restoring=!m_downloadOnly && m_settings->value(QStringLiteral("installation/restorePointRequired"),true).toBool();
        const char *names[]={"restoreStage","extractStage","installStage"};
        const QString texts[]={t("Restore point","نقطة الاستعادة"),t("Extract and verify","فك الضغط والتحقق"),t("Install drivers","تثبيت التعريفات")};
        const QStringList states=QStringList()<<t("Waiting","بانتظار الدور")<<t("Working…","جارٍ العمل…")<<t("Done","تم")<<t("Skipped","تم التخطي")<<t("Failed","فشل");
        int number=0;
        for(int i=restoring?0:1;i<3;++i){auto step=new StageStep(++number,texts[i],states,m_install);step->setObjectName(QString::fromLatin1(names[i]));stages->addWidget(step,1);}
        box->addLayout(stages);
    }
    auto restoreNotice=copy(t("System Restore is disabled. Continuing without a restore point after your confirmation.","استعادة النظام معطّلة. تجري المتابعة بدون نقطة استعادة بعد موافقتك."),m_install);
    restoreNotice->setObjectName(QStringLiteral("restoreBypassNotice"));restoreNotice->hide();box->addWidget(restoreNotice);
    m_installItems = new ProjectTable(m_install);
    m_installItems->setRootIsDecorated(false);
    m_installItems->setHeaderLabels(QStringList() << t("Driver / software", "التعريف / البرنامج")
                                                  << t("Status", "الحالة") << t("Time", "الوقت"));
    m_installItems->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_installItems->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_installItems->setColumnWidth(2, 100);
    m_installItems->setHeaderHidden(false);
    m_installItems->setObjectName(QStringLiteral("installationItems"));
    m_installItems->setIndentation(0);
    m_installItems->setIconSize(QSize(20, 20));
    m_installItemMap.clear();
    m_itemStarted.clear();
    m_activeItem.clear();
    QTreeWidgetItem *drivers = 0, *programs = 0;
    bool withPrograms = false;
    for (const QString &key : m_resultRows.keys())
        withPrograms = withPrograms || key.startsWith(QStringLiteral("software:"));
    for (auto it = m_resultRows.begin(); it != m_resultRows.end(); ++it)
    {
        const bool software = it.key().startsWith(QStringLiteral("software:"));
        QTreeWidgetItem *&group = software ? programs : drivers;
        // One kind of items needs no title of its own.
        if (!group && withDrivers && withPrograms)
        {
            group = new QTreeWidgetItem(m_installItems);
            group->setText(0, software ? t("Software", "البرامج") : t("Drivers", "التعريفات"));
            QFont face = font();
            face.setPixelSize(15);face.setWeight(QFont::Bold);
            group->setFont(0, face);
            group->setSizeHint(0, QSize(0, 54));
            group->setData(0, Qt::UserRole, QStringLiteral("title"));
            group->setExpanded(true);
        }
        auto item = group ? new QTreeWidgetItem(group) : new QTreeWidgetItem(m_installItems);
        item->setText(0, m_resultNames.value(it.value()));
        item->setText(1, t("Waiting", "بانتظار الدور"));
        item->setSizeHint(0, QSize(0, 54));
        QString symbol = software ? QStringLiteral("apps") : QStringLiteral("chip");
        for (const auto &e : m_catalog->entries())
            if (e.device.instanceId == it.key())
                symbol = deviceIcon(e.device.deviceClass);
        item->setData(0, Qt::UserRole, symbol);
        m_installItemMap.insert(it.key(), item);
    }
    fitTable(static_cast<ProjectTable *>(m_installItems), 54);
    box->addWidget(m_installItems);
    cancel->setFixedHeight(46);
    cancel->setMinimumWidth(240);
    connect(cancel, &QPushButton::clicked, this,
            [this]()
            {
                if (m_fetch && m_fetch->isRunning())
                    m_fetch->stop.store(true);
                m_pendingSoftware = false;
                m_cancelSoftware = true;
                if (m_softwareActive && m_setup)
                    m_softwareQueue.resize(qMin(m_softwareQueue.size(), m_softwarePosition + 1));
                else if (!m_fetch)
                    m_softwareQueue.clear();
                if (m_engine->isBusy())
                    m_engine->requestStopAfterCurrent();
                else if (m_softwareActive)
                {
                    if (m_fetch)
                        // The transfer's finished handler closes the queue. Showing the
                        // result now would let it reopen this page a second time.
                        m_installText->setText(t("Stopping the download…", "جارٍ إيقاف التنزيل…"));
                    else if (m_setup)
                        showMessage(t("Setup is still open", "المثبت ما زال مفتوحًا"),
                                    t("Close or cancel its own wizard. No remaining setup will be started.",
                                      "أكمل معالج المثبت المفتوح أو ألغِه. لن يبدأ أي مثبت آخر."));
                    else
                        nextSoftware();
                }
            });
    styleInstallation();
    m_root->setCurrentWidget(m_install);
    m_resultSeconds = -1;
    m_elapsed.restart();
    m_clock->start();
}
// The look may change while an installation runs. Its page is never rebuilt then, only coloured again.
void DriverPackShell::styleInstallation()
{
    auto heading = m_install && m_installItems ? m_install->findChild<QLabel *>(QStringLiteral("installationHeading")) : 0;
    if (!heading)
        return;
    m_install->setStyleSheet(QStringLiteral("QWidget#installationWorkspace{background:%1;}").arg(Theme::color("background", m_dark).name()));
    heading->setStyleSheet(stageText(28, true, m_dark));
    m_installText->setStyleSheet(stageText(15, false, m_dark));
    m_elapsedText->setStyleSheet(stageText(13, false, m_dark));
    m_install->findChild<QPushButton *>(QStringLiteral("installationStop"))
        ->setIcon(VectorIcons::icon(QStringLiteral("close"), Theme::modern() ? Theme::stageInk(m_dark) : Theme::color("link", m_dark), 20));
    m_install->findChild<QLabel *>(QStringLiteral("restoreBypassNotice"))
        ->setStyleSheet(QStringLiteral("background:%1;color:%2;border:1px solid transparent;border-radius:12px;padding:14px;font-size:14px;")
                            .arg(m_dark ? QStringLiteral("#403924") : QStringLiteral("#fff4d8"), m_dark ? QStringLiteral("#ffe2a1") : QStringLiteral("#79541a")));
    for (QTreeWidgetItemIterator it(m_installItems); *it; ++it)
    {
        auto row = *it;
        const QString symbol = row->data(0, Qt::UserRole).toString();
        if (symbol == QStringLiteral("title"))
        {
            row->setForeground(0, QBrush(Theme::color("link", m_dark)));
            continue;
        }
        row->setIcon(0, VectorIcons::icon(symbol, Tone::ink(Tone::update(), m_dark), 20));
        if (resultMark(row->text(1)))
            markItem(row, row->text(1));
        else if (row->foreground(1).style() != Qt::NoBrush)
            row->setForeground(1, QBrush(Theme::color("link", m_dark)));
    }
}
void DriverPackShell::savePendingReview()
{
    QStringList ids;
    QVariantMap versions;
    for (const auto &e : m_catalog->entries())
    {
        if (!e.checked)
            continue;
        ids << e.device.instanceId;
        if (e.chosenCandidate > 0 && e.chosenCandidate < e.candidates.size())
            versions.insert(e.device.instanceId, candidateKey(e.candidates.at(e.chosenCandidate)));
    }
    m_settings->setValue(QStringLiteral("driverpack/pendingReview"), ids);
    m_settings->setValue(QStringLiteral("driverpack/pendingVersions"), versions);
    m_settings->setValue(QStringLiteral("driverpack/pendingSoftwareReview"),
                         QStringList(m_programSelection.toList()));
    m_settings->sync();
}
void DriverPackShell::clearPendingReview()
{
    m_settings->remove(QStringLiteral("driverpack/pendingReview"));
    m_settings->remove(QStringLiteral("driverpack/pendingVersions"));
    m_settings->remove(QStringLiteral("driverpack/pendingSoftwareReview"));
    m_settings->sync();
}
bool DriverPackShell::administratorReady(const QString &note)
{
    if (UiScale::administrator())
        return true;
    if (!confirm(t("Administrator access", "صلاحيات المسؤول"),
                 t("Reopen as Administrator?", "إعادة الفتح كمسؤول؟") + QLatin1Char(' ') + note))
        return false;
    const quint32 error = UiScale::restartElevated(m_library);
    if (!error)
    {
        m_restartingElevated = true;
        QCoreApplication::quit();
    }
    else if (SoftwareSetupStatus::cancelled(error))
        showMessage(t("Administrator access", "صلاحيات المسؤول"),
                    t("Windows permission was not given. Nothing was changed, and your selection is still "
                      "here.",
                      "لم يُمنح إذن ويندوز. لم يتغير شيء، وما زالت العناصر المحددة كما هي."));
    else
        showMessage(t("Administrator access", "صلاحيات المسؤول"),
                    t("Windows could not reopen the program as Administrator. Windows error: %1",
                      "تعذر على ويندوز إعادة فتح البرنامج كمسؤول. خطأ ويندوز: %1")
                        .arg(error));
    return false;
}
bool DriverPackShell::reviewSelection(bool drivers, const QSet<QString> &software, bool restore,
                                      const QString &captureFile)
{
    RoundedDialog dialog(this);
    dialog.setObjectName(QStringLiteral("installReview"));
    dialog.setWindowTitle(t("Review before installation", "مراجعة قبل التثبيت"));
    dialog.setLayoutDirection(UiLanguage::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    const int items = (drivers ? m_catalog->selectedDrivers() : 0) + software.size();
    dialog.resize(qMin(760, width() - 48), qMin(qMin(680, (drivers ? 264 : 184) + items * 77), height() - 48));
    auto frame = new QVBoxLayout(&dialog);
    frame->setContentsMargins(0, 0, 0, 0);
    frame->setSpacing(0);
    frame->addWidget(new DialogHeader(t("Review before installation", "مراجعة قبل التثبيت"),
                                      QStringLiteral("install"), &dialog, UiLanguage::isRtl()));
    auto content = new QWidget(&dialog);
    auto box = new QVBoxLayout(content);
    box->setContentsMargins(22, 18, 22, 22);
    box->setSpacing(14);
    frame->addWidget(content, 1);
    auto scroll = new PageScroll(content);
    scroll->setObjectName(QStringLiteral("driverDetailScroll"));
    scroll->viewport()->setObjectName(QStringLiteral("driverDetailViewport"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto data = new QWidget;
    data->setObjectName(QStringLiteral("driverDetailCanvas"));
    auto list = new QVBoxLayout(data);
    list->setContentsMargins(0, 0, 0, 0);
    list->setSpacing(10);
    auto add = [&](const QString &icon, const QColor &tone, const QString &name, const QString &note,
                   const QString &state, const QColor &stateTone)
    {
        auto card = new SurfaceCard(data);
        auto line = new QHBoxLayout(card);
        line->setContentsMargins(14, 12, 16, 12);
        line->setSpacing(14);
        line->addWidget(new IconTile(icon, tone, card, 42));
        auto words = new QVBoxLayout;
        words->setSpacing(3);
        auto title = new OneLineLabel(UiLanguage::isRtl() && !name.isRightToLeft() ? ltr(name) : name, card, "body");
        title->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;"));
        title->setToolTip(name);
        words->addWidget(title);
        words->addWidget(new OneLineLabel(note, card, "caption"));
        line->addLayout(words, 1);
        line->addWidget(new StatePill(state, stateTone, card), 0, Qt::AlignVCenter);
        list->addWidget(card);
    };
    if (drivers)
        for (const auto &entry : m_catalog->entries())
        {
            if (!entry.checked || entry.chosenCandidate <= 0 || entry.chosenCandidate >= entry.candidates.size())
                continue;
            const auto &candidate = entry.candidates[entry.chosenCandidate];
            const bool older = candidate.statusBits & 0x80u, again = isReinstallCandidate(entry, entry.chosenCandidate);
            const QString symbol = deviceIcon(entry.device.deviceClass);
            add(symbol, Tone::update(), entry.device.name,
                entry.installedDriverPresent && !entry.device.driverVersion.isEmpty()
                    ? t("%1 → %2", "%1 ← %2").arg(ltr(entry.device.driverVersion), ltr(candidate.version))
                    : ltr(candidate.version),
                candidate.unsignedDriver        ? t("Unsigned", "بدون توقيع")
                : candidate.ownInstaller        ? t("Own installer", "مثبّت خاص")
                : older                         ? t("Downgrade", "إصدار أقدم")
                : again                         ? t("Reinstall", "إعادة تثبيت")
                : !entry.installedDriverPresent ? t("Installation", "تثبيت")
                                                : t("Update", "تحديث"),
                candidate.unsignedDriver ? Tone::bad() : older || candidate.ownInstaller ? Tone::warning() : again ? Tone::quiet() : Tone::update());
        }
    for (const auto &p : m_programs)
        if (software.contains(p.id))
            add(QStringLiteral("apps"), Tone::update(), p.name,
                t("Opens its own setup window for you to complete.", "يفتح نافذة التثبيت الخاصة به لتكملها بنفسك."),
                t("Program", "برنامج"), Tone::quiet());
    list->addStretch(1);
    scroll->setWidget(data);
    box->addWidget(scroll, 1);
    if (drivers)
    {
        auto safety = new SurfaceCard(content);
        auto line = new QHBoxLayout(safety);
        line->setContentsMargins(14, 12, 16, 12);
        line->setSpacing(14);
        line->addWidget(new IconTile(QStringLiteral("shield"), restore ? Tone::good() : Tone::warning(), safety, 42));
        line->addWidget(copy(restore ? t("A restore point is created first. If Windows cannot create it, installation stops.",
                                         "تُنشأ نقطة استعادة أولًا. إذا تعذّر على ويندوز إنشاؤها يتوقف التثبيت.")
                                     : t("The restore point is off in Settings, so no restore point will be created.",
                                         "نقطة الاستعادة معطّلة من الإعدادات، فلن تُنشأ نقطة استعادة."),
                             safety),
                        1);
        box->addWidget(safety);
    }
    auto buttons = new QHBoxLayout;
    buttons->setSpacing(12);
    auto cancel = action(t("Cancel", "إلغاء"), content);
    auto start = action(t("Start installation", "بدء التثبيت"), content, true);
    start->setIcon(VectorIcons::icon(QStringLiteral("install"), Theme::fillInk(m_dark), 20));
    for (auto b : {cancel, start})
    {
        b->setFixedHeight(50);
        b->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;"));
        buttons->addWidget(b, 1);
    }
    cancel->setDefault(true);
    start->setAutoDefault(false);
    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(start, &QPushButton::clicked, &dialog, &QDialog::accept);
    box->addLayout(buttons);
    if (m_capture)
        QTimer::singleShot(120, &dialog,
                           [&dialog, captureFile]()
                           {
                               if (!captureFile.isEmpty())
                                   dialog.grab().save(captureFile);
                               dialog.reject();
                           });
    return dialog.exec() == QDialog::Accepted;
}
void DriverPackShell::startInstall()
{
    CrashDiagnostics::checkpoint(QStringLiteral("ui-install-click"));
    if (busy() || m_capture || m_demo)
        return;
    const bool drivers = !m_softwareOnly && m_singleSoftware.isEmpty() && m_catalog->selectedDrivers() > 0;
    const QSet<QString> software =
        m_singleSoftware.isEmpty() ? m_programSelection : (QSet<QString>() << m_singleSoftware);
    if (!m_softwareOnly && m_singleSoftware.isEmpty() && !m_remote.isEmpty())
    {
        showMessage(
            t("Download required packages", "تنزيل الحزم المطلوبة"),
            t("Some selected drivers are not downloaded. Download their packages first, then review the "
              "refreshed matches before installation.",
              "بعض التعريفات المحددة غير محمّلة. نزّل حزمها أولًا ثم راجع المطابقة المحدثة قبل التثبيت."));
        downloads();
        return;
    }
    if (!drivers && software.isEmpty())
    {
        beginScan();
        return;
    }
    QStringList names = drivers ? m_catalog->selectedNames() : QStringList();
    for (const auto &p : m_programs)
        if (software.contains(p.id))
            names << p.name;
    const bool restore =
        m_settings->value(QStringLiteral("installation/restorePointRequired"), true).toBool();
    if (!reviewSelection(drivers, software, restore))
        return;
    QStringList withoutSignature;
    if (drivers)
        for (const auto &entry : m_catalog->entries())
            if (entry.checked && entry.chosenCandidate > 0 &&
                entry.candidates[entry.chosenCandidate].unsignedDriver)
                withoutSignature << entry.device.name + QStringLiteral(" · ") +
                                        entry.candidates[entry.chosenCandidate].version;
    if (!withoutSignature.isEmpty() &&
        !confirm(t("Unsigned drivers", "تعريفات بدون توقيع"),
                 t("These drivers have no digital signature, so Windows cannot confirm who made them or that "
                   "they were not changed. A faulty one can stop Windows from starting.\n\n%1\n\nWindows will "
                   "ask again for each one. Continue?",
                   "هذه التعريفات بدون توقيع رقمي، فلا يستطيع ويندوز التأكد من مصدرها أو أنها لم تتغير. وقد يمنع "
                   "التعريف المعيب ويندوز من بدء التشغيل.\n\n%1\n\nسيسألك ويندوز مرة أخرى عن كل تعريف. هل تريد "
                   "المتابعة؟")
                     .arg(withoutSignature.join(QLatin1Char('\n')))))
        return;
    QStringList withInstaller;
    if (drivers)
        for (const auto &entry : m_catalog->entries())
            if (entry.checked && entry.chosenCandidate > 0 &&
                entry.candidates[entry.chosenCandidate].ownInstaller)
                withInstaller << entry.device.name + QStringLiteral(" · ") +
                                     entry.candidates[entry.chosenCandidate].version;
    if (!withInstaller.isEmpty() &&
        !confirm(t("Drivers with their own installer", "تعريفات لها برنامج تثبيت خاص"),
                 t("These drivers come as a program that installs itself, prepared by DriverPack. It works "
                   "without showing a window and may change more than the selected device.\n\n%1\n\nIts digital "
                   "signature is checked first; without a valid one it does not start. Continue?",
                   "هذه التعريفات عبارة عن برنامج يثبّت نفسه، من تجهيز درايفر باك. يعمل بدون نافذة وقد يغيّر أكثر من "
                   "الجهاز المحدد.\n\n%1\n\nيُفحص توقيعه الرقمي أولًا، ولا يبدأ إذا لم يكن صالحًا. هل تريد المتابعة؟")
                     .arg(withInstaller.join(QLatin1Char('\n')))))
        return;
    if (drivers && !UiScale::administrator())
    {
        savePendingReview();
        if (!administratorReady(t("The selected items will be reviewed again; installation will not start "
                                  "automatically.",
                                  "ستتم مراجعة العناصر مجددًا ولن يبدأ التثبيت تلقائيًا.")))
        {
            // Still here: the request was declined, so nothing may resume next time.
            if (!m_restartingElevated)
                clearPendingReview();
        }
        return;
    }
    if (m_settings->value(QStringLiteral("driverpack/systemCheck"), true).toBool())
    {
        QStorageInfo temp(QDir::tempPath());
        if (temp.isValid() && temp.bytesAvailable() < 64 * 1024 * 1024)
        {
            showMessage(
                t("System check", "فحص النظام"),
                t("The Windows temporary drive has less than 64 MB free. Free space before starting.",
                  "المساحة المتاحة بقرص الملفات المؤقتة لويندوز أقل من 64 ميجابايت. وفّر مساحة قبل البدء."));
            return;
        }
    }
    m_downloadOnly = false;
    m_resultDownloadOnly = false;
    m_setupStopped = false;
    m_cancelSoftware = false;
    m_restoreFailed = false;
    m_restoreSkipped = false;
    m_error.clear();
    m_resultNames = names;
    m_resultStates.clear();
    m_resultRows.clear();
    m_resultFailed = false;
    m_lastReboot = false;
    int row = 0;
    for (const auto &e : m_catalog->entries())
        if (drivers && e.checked)
            m_resultRows.insert(e.device.instanceId, row++);
    for (const auto &p : m_programs)
        if (software.contains(p.id))
            m_resultRows.insert(QStringLiteral("software:") + p.id, row++);
    m_activeSoftware = software;
    m_pendingSoftware = !software.isEmpty();
    installationPage();
    if (drivers)
    {
        auto plan = m_catalog->buildPlan(restore, true, true);
        plan.allowUnsigned = !withoutSignature.isEmpty();
        plan.allowInstallers = !withInstaller.isEmpty();
        try
        {
            sdiomodern::validatePlan(m_catalog->nativeSnapshot(), plan);
        }
        catch (const std::exception &e)
        {
            m_error = QString::fromUtf8(e.what());
            m_resultFailed = true;
            finalPage();
            return;
        }
        applyOptions();
        QVector<DriverHistory::Entry> history;
        for (const auto &e : m_catalog->entries())
            if (e.checked && e.chosenCandidate > 0 && e.installedDriverPresent && !e.candidates.isEmpty())
            {
                const auto &before = e.candidates.first();
                DriverHistory::Entry entry;
                entry.deviceId = e.device.instanceId;
                entry.name = e.device.name;
                entry.previousInf = before.inf;
                entry.previousVersion = before.version;
                entry.previousHardwareId = before.hardwareId;
                entry.previousProvider = before.provider;
                entry.newVersion = e.candidates.at(e.chosenCandidate).version;
                history << entry;
            }
        if (!history.isEmpty() && !DriverHistory::begin(DriverHistory::defaultFile(), history))
            CrashDiagnostics::checkpoint(QStringLiteral("driver-history-write-failed"));
        m_activeInstallPlan=plan;
        m_installing = true;
        if (!m_engine->requestInstallation(plan))
        {
            m_installing = false;
            m_resultFailed = true;
            finalPage();
        }
    }
    else
        beginSoftware();
}
void DriverPackShell::nativeProgress(const sdiomodern::Event &e)
{
    if (!m_installing && m_toolDialog)
    {
        if (e.total && m_toolBar && m_toolText)
        {
            m_toolBar->setRange(0, int(e.total));
            m_toolBar->setValue(int(e.done));
            m_toolText->setText(t("%1 of %2", "%1 من %2").arg(e.done).arg(e.total));
        }
        return;
    }
    if (!m_installing)
    {
        if (!e.label.empty())
            showFinds(QString::fromStdWString(e.label));
        if (e.stage == sdiomodern::Stage::Match && e.total)
            m_loadArt->progress(qreal(e.done) / e.total);
        m_loadText->setText(e.stage == sdiomodern::Stage::Scan
                                ? t("Reading Windows devices…", "جارٍ قراءة أجهزة ويندوز…")
                            : e.stage == sdiomodern::Stage::Indexes
                                ? t("Reading the DriverPack index…", "جارٍ قراءة فهرس درايفر باك…")
                                : t("Matching driver packages…", "جارٍ مطابقة حزم التعريفات…"));
        return;
    }
    m_installText->setText((e.stage == sdiomodern::Stage::RestorePoint
                                ? t("Creating a restore point…", "جارٍ إنشاء نقطة استعادة…")
                            : e.stage == sdiomodern::Stage::Extract
                                ? t("Extracting driver files…", "جارٍ استخراج ملفات التعريف…")
                            : e.stage == sdiomodern::Stage::Install
                                ? t("Installing the selected driver…", "جارٍ تثبيت التعريف المحدد…")
                                : t("Preparing the selected items…", "جارٍ تجهيز العناصر المحددة…")) +
                           QStringLiteral("  ") + UiLanguage::message(QString::fromStdWString(e.label)));
    if(e.percent>=0){m_installBar->setRange(0,100);m_installBar->setValue(e.percent);}
    else if(e.outcome==sdiomodern::Outcome::Running){m_installBar->setRange(0,0);}
    else if(e.total){m_installBar->setRange(0,1000);m_installBar->setValue(e.done*1000/e.total);}
    const int stage=e.stage==sdiomodern::Stage::RestorePoint?0:e.stage==sdiomodern::Stage::Extract?1:e.stage==sdiomodern::Stage::Install?2:-1;
    if(e.stage==sdiomodern::Stage::RestorePoint && e.outcome==sdiomodern::Outcome::Skipped)m_restoreSkipped=true;
    if(stage>=0){
        m_install->setProperty("currentStage",stage);
        const char *names[]={"restoreStage","extractStage","installStage"};
        for(int i=0;i<3;++i)if(auto step=dynamic_cast<StageStep*>(m_install->findChild<QWidget*>(QString::fromLatin1(names[i]))))
            step->setState(i==0 && stage==0 && e.outcome==sdiomodern::Outcome::Failure?StageStep::Failed:i==0 && m_restoreSkipped?StageStep::Skipped:i<stage || (i==stage && i==0 && e.outcome==sdiomodern::Outcome::Success)?StageStep::Done:i==stage?StageStep::Active:StageStep::Waiting);
    }
    if(e.stage==sdiomodern::Stage::RestorePoint && e.outcome==sdiomodern::Outcome::Skipped){m_restoreSkipped=true;if(auto notice=m_install->findChild<QLabel*>(QStringLiteral("restoreBypassNotice")))notice->show();}
    const QString id = QString::fromStdWString(e.deviceId);
    if (!id.isEmpty() && m_installItemMap.contains(id))
    {
        if (!m_itemStarted.contains(id))
            m_itemStarted[id] = m_elapsed.elapsed();
        m_activeItem = id;
    }
    if (m_resultRows.contains(id))
    {
        auto row = m_installItemMap.value(id);
        row->setText(1, e.outcome == sdiomodern::Outcome::Success   ? t("Installed", "تم التثبيت")
                        : e.outcome == sdiomodern::Outcome::Failure ? t("Failed", "فشل")
                                                                    : t("Working…", "جارٍ العمل…"));
        const QColor tone=e.outcome==sdiomodern::Outcome::Success?Theme::tint(QColor("#00a88e")):e.outcome==sdiomodern::Outcome::Failure?QColor("#df6579"):Theme::color("link",m_dark);row->setForeground(1,QBrush(tone));QFont stateFont=font();stateFont.setWeight(QFont::Bold);row->setFont(1,stateFont);
        if (resultMark(row->text(1)))
            markItem(row, row->text(1));
        row->setText(2, t("%1 s", "%1 ث").arg(
                            (m_elapsed.elapsed() - m_itemStarted.value(id, m_elapsed.elapsed())) / 1000));
    }
}
bool DriverPackShell::confirmWithoutRestore(const QString &captureFile)
{
    CrashDiagnostics::checkpoint(QStringLiteral("restore-choice-open"));
    RoundedDialog dialog(this);dialog.setObjectName(QStringLiteral("disabledRestoreConfirmation"));
    dialog.resize(qMin(620,width()-40),330);
    auto frame=new QVBoxLayout(&dialog);frame->setContentsMargins(0,0,0,0);frame->setSpacing(0);
    frame->addWidget(new DialogHeader(t("Restore point unavailable","نقطة الاستعادة غير متاحة"),QStringLiteral("shield"),&dialog,UiLanguage::isRtl()));
    auto content=new QWidget(&dialog);auto box=new QVBoxLayout(content);box->setContentsMargins(22,20,22,22);box->setSpacing(18);frame->addWidget(content);
    auto notice=copy(t("System Restore is disabled in Windows. A restore point could not be created. No driver has been installed yet.\n\nContinue installing the selected drivers without a restore point? You can cancel and enable System Protection first.","استعادة النظام معطّلة في إعدادات ويندوز، لذلك لم تُنشأ نقطة استعادة. لم يبدأ تثبيت أي تعريف بعد.\n\nهل تريد متابعة تثبيت التعريفات المحددة بدون نقطة استعادة؟ يمكنك الإلغاء وتفعيل حماية النظام أولًا."),content);
    notice->setObjectName(QStringLiteral("restoreWarningNotice"));notice->setStyleSheet(Theme::tinted(QStringLiteral("background:%1;color:%2;border:1px solid transparent;border-radius:12px;padding:16px;font-size:14px;").arg(m_dark?QStringLiteral("#403924"):QStringLiteral("#fff7e4"),m_dark?QStringLiteral("#ffe2a1"):QStringLiteral("#775117"))));box->addWidget(notice);
    auto buttons=new QHBoxLayout;buttons->setSpacing(12);
    auto cancel=action(t("Cancel","إلغاء"),content);auto proceed=action(t("Continue without restore point","المتابعة بدون نقطة استعادة"),content,true);
    for(auto b:{cancel,proceed}){b->setFixedHeight(48);b->setStyleSheet(Theme::tinted(QStringLiteral("font-size:14px;font-weight:700;padding:0 12px;border-radius:12px;")));buttons->addWidget(b,1);}
    cancel->setDefault(true);proceed->setAutoDefault(false);
    connect(cancel,&QPushButton::clicked,&dialog,&QDialog::reject);connect(proceed,&QPushButton::clicked,&dialog,&QDialog::accept);box->addLayout(buttons);
    if(m_capture && !captureFile.isEmpty())QTimer::singleShot(80,&dialog,[&dialog,captureFile](){dialog.grab().save(captureFile);dialog.reject();});
    const bool accepted=dialog.exec()==QDialog::Accepted;
    CrashDiagnostics::checkpoint(accepted?QStringLiteral("restore-choice-continue"):QStringLiteral("restore-choice-cancel"));
    return accepted;
}
void DriverPackShell::nativeFinished(const sdiomodern::InstallReport &r)
{
    m_installing = false;
    m_activeItem.clear();
    if(DriverPackWorkflow::offerDisabledRestoreChoice(r) && !m_activeInstallPlan.continueOnRestoreFailure && !m_capture && !m_demo) {
        if(confirmWithoutRestore()) {
            m_activeInstallPlan.continueOnRestoreFailure=true;m_restoreFailed=false;m_error.clear();m_installing=true;
            // Leave both the finished signal and the modal dialog's nested event
            // loop before restarting the worker. No report references cross it.
            QTimer::singleShot(0,this,[this](){
                CrashDiagnostics::checkpoint(QStringLiteral("restore-choice-retry-dispatched"));
                if(!m_engine->requestInstallation(m_activeInstallPlan)) {
                    m_installing=false;m_pendingSoftware=false;m_resultFailed=true;
                    m_error=t("Could not resume the selected installation.","تعذرت متابعة التثبيت المحدد.");
                    m_clock->stop();presentInstallationResult();
                }
            });
            return;
        }
    }
    const bool restoring = m_restoringPrevious;
    m_restoringPrevious = false;
    if (!restoring)
    {
        QMap<QString, QString> states;
        for (const auto &e : DriverHistory::load(DriverHistory::defaultFile()))
            if (m_resultRows.contains(e.deviceId))
                states.insert(e.deviceId, QStringLiteral("skipped"));
        for (const auto &item : r.items)
            states.insert(QString::fromStdWString(item.deviceId),
                          item.outcome == sdiomodern::Outcome::Success   ? QStringLiteral("installed")
                          : item.outcome == sdiomodern::Outcome::Failure ? QStringLiteral("failed")
                                                                         : QStringLiteral("skipped"));
        DriverHistory::finish(DriverHistory::defaultFile(), states);
    }
    m_restoreSkipped=r.restoreSkipped;
    m_lastReboot = r.rebootRequired;
    m_restoreFailed = r.restoreFailed;
    m_error = QString::fromStdWString(r.restoreSkipped?r.warning:r.error);
    m_resultFailed = !DriverPackWorkflow::allowSoftwareAfterDrivers(r);
    for (const auto &item : r.items)
    {
        const QString id = QString::fromStdWString(item.deviceId);
        const QString state = item.outcome == sdiomodern::Outcome::Success
                                  ? (restoring ? t("Previous driver restored", "تم الرجوع للتعريف السابق")
                                               : t("Installed", "تم التثبيت"))
                              : item.outcome == sdiomodern::Outcome::Failure ? t("Failed", "فشل")
                                                                             : t("Not installed", "لم يُثبَّت");
        m_resultStates.insert(id, state);
        if (m_resultRows.contains(id))
            m_installItemMap.value(id)->setText(1, state);
    }
    bool continueSoftware = !m_resultFailed && m_pendingSoftware;
    if (!continueSoftware && m_pendingSoftware && !m_cancelSoftware && !m_capture && !m_demo &&
        !r.restoreFailed && !r.cancelled && r.error.empty() && !r.items.empty())
        continueSoftware = confirm(t("Some drivers were not installed", "لم تُثبّت بعض التعريفات"),
                                   t("Continue with the selected software setups? The driver results will "
                                     "still be listed at the end.",
                                     "هل تريد متابعة تثبيت البرامج المحددة؟ ستظهر نتيجة التعريفات في النهاية."));
    if (continueSoftware)
    {
        QTimer::singleShot(0, this,
                           [this]()
                           {
                               if (!m_cancelSoftware)
                               {
                                   beginSoftware();
                                   return;
                               }
                               m_clock->stop();
                               m_catalog->invalidateNative();
                               presentInstallationResult();
                           });
        return;
    }
    m_pendingSoftware = false;
    m_clock->stop();
    m_catalog->invalidateNative();
    presentInstallationResult();
}
int DriverPackShell::resultMark(const QString &state) const
{
    if (state == t("Installed", "تم التثبيت") || state == t("Created", "تم الإنشاء") || state == t("Previous driver restored", "تم الرجوع للتعريف السابق") ||
        state == t("Available offline", "متاح أوفلاين") || state == t("Setup finished", "انتهى المثبت") ||
        state == t("Another version is already installed", "نسخة أخرى مثبتة بالفعل"))
        return 1;
    const QString code = t("Setup stopped (code %1)", "توقف المثبت (رمز %1)");
    if (state == t("Failed", "فشل") || state == t("Could not start", "تعذر التشغيل") ||
        (!state.isEmpty() && state.startsWith(code.left(code.indexOf(QLatin1Char('%'))))))
        return -1;
    return 0;
}
void DriverPackShell::markItem(QTreeWidgetItem *item, const QString &state)
{
    const int mark = resultMark(state);
    const QColor tone = mark > 0 ? Tone::good() : mark < 0 ? Tone::bad() : Tone::quiet();
    item->setIcon(1, VectorIcons::icon(mark > 0   ? QStringLiteral("check")
                                       : mark < 0 ? QStringLiteral("alert")
                                                  : QStringLiteral("minimize"),
                                       Tone::ink(tone, m_dark), 20));
    item->setForeground(1, QBrush(Tone::ink(tone, m_dark)));
}
void DriverPackShell::presentInstallationResult()
{
    // The work is over: stopping it now would only give the result a wrong title.
    if (auto stop = m_install->findChild<QPushButton *>(QStringLiteral("installationStop")))
        stop->setEnabled(false);
    if(!m_capture && !m_resultFailed && !m_cancelSoftware && m_root->currentWidget()==m_install) {
        m_installBar->setRange(0,1000);m_installBar->setValue(1000);
        if(auto bar=qobject_cast<RoundedActivityBar*>(m_installBar)) {
            const int remaining=bar->remainingAnimationMs();
            if(auto art=dynamic_cast<LaptopArt*>(m_install->findChild<QWidget*>(QStringLiteral("laptopArt"))))if(art->isRunning())art->finish(0,true);
            if(remaining>0){m_installText->setText(t("Completed. Preparing the results…","اكتملت العملية. جارٍ عرض النتائج…"));QTimer::singleShot(qMin(850,remaining+30),this,[this](){finalPage();});return;}
        }
    }
    finalPage();
}
void DriverPackShell::finalPage()
{
    CrashDiagnostics::checkpoint(QStringLiteral("ui-result failed=%1 error=%2").arg(m_resultFailed).arg(m_error));
    m_clock->stop();
    if (m_final->layout())
    {
        qDeleteAll(m_final->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly));
        delete m_final->layout();
    }
    m_final->setObjectName(QStringLiteral("operationResultPage"));
    m_final->setAttribute(Qt::WA_StyledBackground,true);
    m_final->setStyleSheet(QStringLiteral("QWidget#operationResultPage{background:%1;}").arg(Theme::color("background", m_dark).name()));
    QVBoxLayout *box;
    auto page = pageBody(m_final, &box);
    box->setContentsMargins(28, 6, 28, 22);
    box->setSpacing(12);
    LaptopArt *art;
    auto hero = stageCard(page, box, &art);
    hero->setObjectName(QStringLiteral("resultHero"));
    const bool stopped = m_setupStopped || m_cancelSoftware;
    art->finish(0, false);
    if (m_restoreFailed)
        art->mark(QStringLiteral("shield"), QColor("#f2b04c"));
    else if (m_resultFailed || stopped)
        art->mark(QStringLiteral("alert"), QColor(m_resultFailed ? "#ff7d92" : "#f2b04c"));
    const QString heading=m_capture?t("Result screen preview — no installation performed","معاينة النتائج — لم يُنفّذ تثبيت"):
        m_restoreFailed?t("Installation paused: restore point unavailable","التثبيت متوقف: تعذّر إنشاء نقطة الاستعادة"):
        m_cancelSoftware?t("Operation cancelled","أُلغيت العملية"):
        m_setupStopped?t("Software installation stopped","توقف تثبيت البرامج"):
        m_resultFailed?t("Operation completed with errors","انتهت العملية مع أخطاء"):m_restoreSkipped?t("Completed without a restore point","اكتمل بدون نقطة استعادة"):t("Operation completed","اكتملت العملية");
    stageLine(hero, copy(heading, hero), 28, true, m_dark);
    stageLine(hero, copy(m_restoreFailed ? t("No driver was installed. Review the details below before trying again.","لم يُثبّت أي تعريف. راجع التفاصيل أدناه قبل إعادة المحاولة.")
        : m_resultDownloadOnly ? t("Packages were saved for offline use. No installer was started.","حُفظت الحزم للاستخدام الأوفلاين. لم يتم تشغيل أي مثبت.")
        : m_restoreSkipped ? t("You confirmed installation without a restore point. Refresh to read the actual device state.","وافقت على التثبيت بدون نقطة استعادة. حدّث القائمة لقراءة الحالة الفعلية للأجهزة.")
        : t("Refresh to read the actual device and software state from Windows.","حدّث القائمة لقراءة الحالة الفعلية للأجهزة والبرامج من ويندوز."), hero), 15, false, m_dark);
    int finished=0,failed=0;
    for(const QString &key:m_resultRows.keys()){const int mark=resultMark(m_resultStates.value(key));finished+=mark>0;failed+=mark<0;}
    const int left=m_resultRows.size()-finished-failed;
    auto tiles=new QHBoxLayout;tiles->setSpacing(12);
    // Measured once: the page is built again when the look changes.
    if (m_resultSeconds < 0)
        m_resultSeconds = m_elapsed.isValid() ? m_elapsed.elapsed() / 1000 : 0;
    const qint64 seconds = m_resultSeconds;
    // Only the numbers that say something: no tile for zero failures.
    tiles->addWidget(new StatTile(QStringLiteral("check"),QString::number(finished),t("Completed","اكتمل"),Tone::good(),page,false),1);
    if(failed)tiles->addWidget(new StatTile(QStringLiteral("alert"),QString::number(failed),t("Failed","فشل"),Tone::bad(),page,false),1);
    if(left)tiles->addWidget(new StatTile(QStringLiteral("minimize"),QString::number(left),t("Not completed","لم يكتمل"),Tone::quiet(),page,false),1);
    tiles->addWidget(new StatTile(QStringLiteral("clock"),ltr(QStringLiteral("%1:%2").arg(seconds/60,2,10,QLatin1Char('0')).arg(seconds%60,2,10,QLatin1Char('0'))),t("Time","الوقت"),Tone::update(),page,false),1);
    box->addLayout(tiles);
    if(!m_error.isEmpty()) {
        auto notice=new SurfaceCard(m_final);auto textBox=new QVBoxLayout(notice);textBox->setContentsMargins(18,14,18,14);
        auto details=copy(UiLanguage::message(m_error),notice);details->setTextInteractionFlags(Qt::TextSelectableByMouse);
        details->setStyleSheet(Theme::tinted(QStringLiteral("font-size:14px;")));textBox->addWidget(details);box->addWidget(notice);
    }
    if (m_lastReboot)
    {
        auto notice = new SurfaceCard(m_final);
        auto textBox = new QVBoxLayout(notice);
        textBox->setContentsMargins(18, 14, 18, 14);
        auto details = copy(t("Windows needs a restart to finish these changes.",
                              "يحتاج ويندوز إلى إعادة التشغيل لإكمال هذه التغييرات."),
                            notice);
        details->setObjectName(QStringLiteral("resultRestartNotice"));
        details->setStyleSheet(Theme::tinted(QStringLiteral("font-size:14px;font-weight:700;")));
        textBox->addWidget(details);
        box->addWidget(notice);
    }
    auto results = new ProjectTable(m_final);
    results->setObjectName(QStringLiteral("operationResults"));
    results->setRootIsDecorated(false);
    results->setHeaderLabels(QStringList() << t("Item", "العنصر") << t("Result", "النتيجة"));
    results->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (auto it = m_resultRows.begin(); it != m_resultRows.end(); ++it)
    {
        auto row = new QTreeWidgetItem(results);
        row->setText(0, m_resultNames.value(it.value()));
        row->setText(1, m_resultStates.value(it.key(), t("Not started", "لم يبدأ")));
        markItem(row, m_resultStates.value(it.key()));
        row->setSizeHint(0, QSize(0, 52));
    }
    results->setIconSize(QSize(20, 20));
    fitTable(results, 52);
    box->addWidget(results);
    // The next step stands on the lit card, right under the outcome.
    auto bar = new QWidget(hero);
    auto commands = new QHBoxLayout(bar);
    commands->setContentsMargins(0, 0, 0, 0);
    auto side = [&](const QString &text) {
        return static_cast<QPushButton *>(new HeroButton(text, bar));
    };
    auto back = action(m_resultDownloadOnly ? t("Return to offline packages", "العودة لحزم الأوفلاين")
                                            : t("Refresh and return to drivers", "تحديث والعودة للتعريفات"),
                       bar, true);
    connect(back, &QPushButton::clicked, this,
            [this]()
            {
                if (m_resultDownloadOnly)
                {
                    expert(4);
                    return;
                }
                m_page = 0;
                beginScan();
            });
    back->setIcon(VectorIcons::icon(QStringLiteral("refresh"), Theme::modern() ? Theme::glowInk() : Theme::fillInk(m_dark), 20));
    commands->addWidget(back);
    if (m_restoreFailed)
    {
        auto protection = side(t("System Protection", "حماية النظام"));
        connect(protection, &QPushButton::clicked, this,
                [this]() { windowsTool(QStringLiteral("SystemPropertiesProtection.exe")); });
        protection->setIcon(VectorIcons::icon(QStringLiteral("shield"), Theme::modern() ? Theme::stageInk(m_dark) : Theme::color("link", m_dark), 20));
        commands->addWidget(protection);
    }
    if (!m_capture && !m_demo && !m_resultDownloadOnly && !DriverHistory::restorableNow().isEmpty())
    {
        auto undo = side(t("Restore a previous driver…", "الرجوع لتعريف سابق…"));
        connect(undo, &QPushButton::clicked, this, [this]() { restorePreviousDriver(); });
        commands->addWidget(undo);
    }
    if (m_lastReboot && m_settings->value(QStringLiteral("installation/rebootAfter"), true).toBool())
    {
        auto restart = side(t("Restart computer…", "إعادة تشغيل الكمبيوتر…"));
        restart->setObjectName(QStringLiteral("resultRestartAction"));
        connect(restart, &QPushButton::clicked, this,
                [this]()
                {
                    if (confirm(t("Restart Windows", "إعادة تشغيل ويندوز"),
                                t("Save your work, then restart this computer now?",
                                  "احفظ عملك ثم أعد تشغيل الكمبيوتر الآن؟")))
                        windowsTool(QStringLiteral("shutdown.exe"), QStringList() << QStringLiteral("/r")
                                                                                  << QStringLiteral("/t")
                                                                                  << QStringLiteral("0"));
                });
        commands->addWidget(restart);
    }
    commands->setSpacing(12);
    for (int i = 0; i < commands->count(); ++i)
        if (auto button = qobject_cast<QPushButton *>(commands->itemAt(i)->widget()))
        {
            button->setFixedHeight(52);
            button->setMinimumWidth(0);
            button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
            button->setStyleSheet(QStringLiteral("QPushButton{font-size:15px;font-weight:700;padding:0 16px;border-radius:12px;%1}")
                                      .arg(button == back && Theme::modern() ? QStringLiteral("background:%1;color:%2;").arg(Theme::glow().name(), Theme::glowInk().name())
                                                                             : QString()));
            button->setIconSize(QSize(20, 20));
            button->setProperty("resultAction", true);
            commands->setStretch(i, 1);
        }
    bar->setMaximumWidth(commands->count() * 312 - 12);
    auto inside = static_cast<QVBoxLayout *>(hero->layout());
    inside->addSpacing(12);
    stageMiddle(hero, bar);
    inside->addStretch(1);
    m_root->setCurrentWidget(m_final);
}
