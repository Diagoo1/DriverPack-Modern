// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the installation and result pages.
#include "shell_fetch.h"

void DriverPackShell::installationPage()
{
    if (m_install->layout())
    {
        qDeleteAll(m_install->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly));
        delete m_install->layout();
    }
    m_install->setObjectName(QStringLiteral("installationWorkspace"));m_install->setAttribute(Qt::WA_StyledBackground,true);
    m_install->setStyleSheet(Theme::tinted(QStringLiteral("QWidget#installationWorkspace{background:%1;}").arg(Theme::color("background",m_dark).name())));
    m_install->setProperty("currentStage",-1);
    auto box=new QVBoxLayout(m_install);box->setContentsMargins(28,24,28,24);box->setSpacing(16);
    auto hero=new AccentCard(m_install);hero->setObjectName(QStringLiteral("installationHero"));
    hero->setStyleSheet(Theme::tinted(QStringLiteral("QLabel{color:white;background:transparent;} QLabel#caption{color:#c4ebec;}")));
    auto heroBox=new QVBoxLayout(hero);heroBox->setContentsMargins(24,20,24,20);heroBox->setSpacing(14);
    auto titleLine=new QHBoxLayout;
    auto symbol=new QLabel(hero);symbol->setPixmap(VectorIcons::pixmap(QStringLiteral("install"),Theme::tint(QColor("#c8fff2")),32));titleLine->addWidget(symbol);
    auto headings=new QVBoxLayout;headings->setSpacing(6);
    headings->addWidget(copy(t("Configuring your computer","جارٍ إعداد الكمبيوتر"),hero,"title"));
    m_installText=copy(t("Preparing the selected items…","جارٍ تجهيز العناصر المحددة…"),hero,"caption");headings->addWidget(m_installText);titleLine->addLayout(headings,1);
    auto count=copy(t("Selected items: %1","العناصر المحددة: %1").arg(m_resultRows.size()),hero);count->setStyleSheet(Theme::tinted(QStringLiteral("color:white;background:rgba(255,255,255,36);border:0;border-radius:12px;padding:9px 14px;font-size:13px;")));titleLine->addWidget(count,0,Qt::AlignVCenter);heroBox->addLayout(titleLine);
    m_installBar=new RoundedActivityBar(hero);m_installBar->setObjectName(QStringLiteral("installationProgress"));m_installBar->setProperty("heroProgress",true);m_installBar->setTextVisible(true);m_installBar->setFixedHeight(28);m_installBar->setRange(0,0);heroBox->addWidget(m_installBar);
    m_elapsedText=copy(t("Elapsed: %1:%2","الوقت: %1:%2").arg(QStringLiteral("00"),QStringLiteral("00")),hero,"caption");heroBox->addWidget(m_elapsedText);box->addWidget(hero);
    auto stages=new QHBoxLayout;stages->setSpacing(12);
    const char *names[]={"restoreStage","extractStage","installStage"};
    const QString texts[]={t("01  Restore point","01  نقطة الاستعادة"),t("02  Extract and verify","02  فك الضغط والتحقق"),t("03  Install drivers","03  تثبيت التعريفات")};
    for(int i=0;i<3;++i){auto tag=copy(texts[i],m_install);tag->setObjectName(QString::fromLatin1(names[i]));tag->setAlignment(Qt::AlignCenter);tag->setStyleSheet(Theme::tinted(QStringLiteral("background:%1;color:%2;border:0;border-radius:12px;padding:13px;font-size:14px;font-weight:600;").arg(m_dark?QStringLiteral("#1d3646"):QStringLiteral("#e3eef0"),Theme::color("text",m_dark).name())));stages->addWidget(tag,1);}box->addLayout(stages);
    auto restoreNotice=copy(t("System Restore is disabled. Continuing without a restore point after your confirmation.","استعادة النظام معطّلة. تجري المتابعة بدون نقطة استعادة بعد موافقتك."),m_install);
    restoreNotice->setObjectName(QStringLiteral("restoreBypassNotice"));restoreNotice->setStyleSheet(Theme::tinted(QStringLiteral("background:%1;color:%2;border:1px solid #d8ac4f;border-radius:12px;padding:14px;font-size:14px;").arg(m_dark?QStringLiteral("#403924"):QStringLiteral("#fff4d8"),m_dark?QStringLiteral("#ffe2a1"):QStringLiteral("#79541a"))));restoreNotice->hide();box->addWidget(restoreNotice);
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
    m_installItemMap.clear();
    m_itemStarted.clear();
    m_activeItem.clear();
    QTreeWidgetItem *drivers = 0, *programs = 0;
    if (!m_downloadOnly &&
        m_settings->value(QStringLiteral("installation/restorePointRequired"), true).toBool())
    {
        auto restore = new QTreeWidgetItem(m_installItems);
        restore->setText(0, t("System restore point", "نقطة استعادة النظام"));
        restore->setText(1, t("Waiting", "بانتظار الدور"));
        m_installItemMap.insert(QStringLiteral("restore"), restore);
    }
    for (auto it = m_resultRows.begin(); it != m_resultRows.end(); ++it)
    {
        const bool software = it.key().startsWith(QStringLiteral("software:"));
        QTreeWidgetItem *&group = software ? programs : drivers;
        if (!group)
        {
            group = new QTreeWidgetItem(m_installItems);
            group->setText(0, software ? t("Software", "البرامج") : t("Drivers", "التعريفات"));
            QFont face = font();
            face.setPixelSize(15);face.setWeight(QFont::DemiBold);
            group->setFont(0, face);
            group->setSizeHint(0, QSize(0, 42));
            group->setForeground(0,QBrush(Theme::color("link",m_dark)));
            group->setExpanded(true);
        }
        auto item = new QTreeWidgetItem(group);
        item->setText(0, m_resultNames.value(it.value()));
        item->setText(1, t("Waiting", "بانتظار الدور"));
        item->setSizeHint(0, QSize(0, 60));
        m_installItemMap.insert(it.key(), item);
    }
    box->addWidget(m_installItems, 1);
    auto cancel = action(t("Stop the remaining queue", "إيقاف باقي القائمة"), m_install);
    cancel->setIcon(VectorIcons::icon(QStringLiteral("close"),Theme::color("link",m_dark),20));cancel->setFixedHeight(46);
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
    box->addWidget(cancel, 0, Qt::AlignTrailing);
    m_root->setCurrentWidget(m_install);
    m_elapsed.restart();
    m_clock->start();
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
    QString review =
        t("Review the items below before changing this computer.\n\n%1\n\nRestore point: %2\nSoftware setups "
          "are interactive; original advertising and browser-default switches are not supplied.",
          "راجع العناصر التالية قبل تغيير هذا الكمبيوتر.\n\n%1\n\nنقطة الاستعادة: %2\nمثبتات البرامج تفاعلية "
          "ولا تُمرر مفاتيح الإعلانات أو تغيير المتصفح الأصلية.")
            .arg(names.join(QLatin1Char('\n')), restore ? t("On", "مفعلة") : t("Off", "معطلة"));
    if (drivers)
        for (const auto &entry : m_catalog->entries())
            if (entry.checked && entry.chosenCandidate > 0)
            {
                const auto &candidate = entry.candidates[entry.chosenCandidate];
                if (candidate.statusBits & 0x80u)
                    review += QLatin1Char('\n') +
                              t("Downgrade: %1 · %2 → %3", "إصدار أقدم: %1 · %2 ← %3")
                                  .arg(entry.device.name, entry.device.driverVersion, candidate.version);
                else if (isReinstallCandidate(entry, entry.chosenCandidate))
                    review += QLatin1Char('\n') + t("Reinstall: %1 · %2", "إعادة تثبيت: %1 · %2")
                                                      .arg(entry.device.name, candidate.version);
            }
    if (!confirm(t("Confirm computer configuring", "تأكيد إعداد الكمبيوتر"), review))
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
                           QStringLiteral("  ") + QString::fromStdWString(e.label));
    if(e.percent>=0){m_installBar->setRange(0,100);m_installBar->setValue(e.percent);}
    else if(e.outcome==sdiomodern::Outcome::Running){m_installBar->setRange(0,0);}
    else if(e.total){m_installBar->setRange(0,1000);m_installBar->setValue(e.done*1000/e.total);}
    const int stage=e.stage==sdiomodern::Stage::RestorePoint?0:e.stage==sdiomodern::Stage::Extract?1:e.stage==sdiomodern::Stage::Install?2:-1;
    if(stage>=0 && m_install->property("currentStage").toInt()!=stage){
        m_install->setProperty("currentStage",stage);
        const char *names[]={"restoreStage","extractStage","installStage"};
        for(int i=0;i<3;++i)if(auto tag=m_install->findChild<QLabel*>(QString::fromLatin1(names[i])))tag->setStyleSheet(Theme::tinted(QStringLiteral("background:%1;color:%2;border:1px solid %3;border-radius:12px;padding:13px;font-size:14px;font-weight:600;").arg(i==stage?(m_dark?QStringLiteral("#175c72"):QStringLiteral("#d7f1ec")):Theme::color("surface",m_dark).name(),i==stage?Theme::color("accent",m_dark).name():Theme::color("text",m_dark).name(),i==stage?QStringLiteral("#16b7ab"):Theme::color("border",m_dark).name())));
    }
    if(e.stage==sdiomodern::Stage::RestorePoint && e.outcome==sdiomodern::Outcome::Skipped){m_restoreSkipped=true;if(auto notice=m_install->findChild<QLabel*>(QStringLiteral("restoreBypassNotice")))notice->show();}
    const QString id = QString::fromStdWString(e.deviceId);
    if (e.stage == sdiomodern::Stage::RestorePoint && m_installItemMap.contains(QStringLiteral("restore")))
        m_installItemMap.value(QStringLiteral("restore"))->setText(1,e.outcome==sdiomodern::Outcome::Success?t("Created","تم الإنشاء"):e.outcome==sdiomodern::Outcome::Skipped?t("Skipped after confirmation","تم التخطي بعد الموافقة"):e.outcome==sdiomodern::Outcome::Failure?t("Failed","فشل"):t("Creating…","جارٍ الإنشاء…"));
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
        const QColor tone=e.outcome==sdiomodern::Outcome::Success?Theme::tint(QColor("#00a88e")):e.outcome==sdiomodern::Outcome::Failure?QColor("#df6579"):Theme::color("accent",m_dark);row->setForeground(1,QBrush(tone));QFont stateFont=font();stateFont.setWeight(QFont::DemiBold);row->setFont(1,stateFont);
        row->setText(2, QStringLiteral("%1 s").arg(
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
    notice->setObjectName(QStringLiteral("restoreWarningNotice"));notice->setStyleSheet(Theme::tinted(QStringLiteral("background:%1;color:%2;border:1px solid #d8ac4f;border-radius:12px;padding:16px;font-size:14px;").arg(m_dark?QStringLiteral("#403924"):QStringLiteral("#fff7e4"),m_dark?QStringLiteral("#ffe2a1"):QStringLiteral("#775117"))));box->addWidget(notice);
    auto buttons=new QHBoxLayout;buttons->setSpacing(12);
    auto cancel=action(t("Cancel","إلغاء"),content);auto proceed=action(t("Continue without restore point","المتابعة بدون نقطة استعادة"),content,true);
    for(auto b:{cancel,proceed}){b->setFixedHeight(48);b->setStyleSheet(Theme::tinted(QStringLiteral("font-size:14px;font-weight:600;padding:0 12px;border-radius:12px;")));buttons->addWidget(b,1);}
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
    if (m_installItemMap.contains(QStringLiteral("restore")))
        m_installItemMap.value(QStringLiteral("restore"))
            ->setText(1, r.restoreCreated  ? t("Created", "تم الإنشاء")
                         : r.restoreSkipped ? t("Skipped after confirmation","تم التخطي بعد الموافقة")
                         : r.restoreFailed ? t("Failed", "فشل")
                                           : t("Not created", "لم تُنشأ"));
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
void DriverPackShell::presentInstallationResult()
{
    if(!m_capture && !m_resultFailed && !m_cancelSoftware && m_root->currentWidget()==m_install) {
        m_installBar->setRange(0,1000);m_installBar->setValue(1000);
        if(auto bar=qobject_cast<RoundedActivityBar*>(m_installBar)) {
            const int remaining=bar->remainingAnimationMs();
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
    m_final->setStyleSheet(Theme::tinted(QStringLiteral("QWidget#operationResultPage{background:%1;}").arg(Theme::color("background",m_dark).name())));
    auto box = new QVBoxLayout(m_final);
    box->setContentsMargins(28,24,28,24);
    box->setSpacing(16);
    auto hero=new AccentCard(m_final);
    hero->setStyleSheet(Theme::tinted(QStringLiteral("QLabel{color:white;background:transparent;} QLabel#caption{color:#c4ebec;}")));
    auto summary=new QHBoxLayout(hero);summary->setContentsMargins(24,22,24,22);summary->setSpacing(18);
    auto symbol=new QLabel(hero);symbol->setPixmap(VectorIcons::pixmap(m_restoreFailed?QStringLiteral("shield"):(m_resultFailed||m_setupStopped||m_cancelSoftware)?QStringLiteral("alert"):QStringLiteral("check"),Theme::tint(QColor("#d2faf4")),40));
    symbol->setFixedSize(48,48);symbol->setAlignment(Qt::AlignCenter);summary->addWidget(symbol);
    auto labels=new QVBoxLayout;labels->setSpacing(7);
    const QString heading=m_capture?t("Result screen preview — no installation performed","معاينة النتائج — لم يُنفّذ تثبيت"):
        m_restoreFailed?t("Installation paused: restore point unavailable","التثبيت متوقف: تعذّر إنشاء نقطة الاستعادة"):
        m_cancelSoftware?t("Operation cancelled","أُلغيت العملية"):
        m_setupStopped?t("Software installation stopped","توقف تثبيت البرامج"):
        m_resultFailed?t("Operation completed with errors","انتهت العملية مع أخطاء"):m_restoreSkipped?t("Completed without a restore point","اكتمل بدون نقطة استعادة"):t("Operation completed","اكتملت العملية");
    auto title=copy(heading,hero,"title");title->setStyleSheet(Theme::tinted(QStringLiteral("font-size:24px;font-weight:600;color:white;")));labels->addWidget(title);
    labels->addWidget(copy(m_restoreFailed?t("No driver was installed. Review the details below before trying again.","لم يُثبّت أي تعريف. راجع التفاصيل أدناه قبل إعادة المحاولة."):
        m_resultDownloadOnly?t("Selected packages saved for offline use.","حُفظت الحزم المحددة للاستخدام الأوفلاين."):
        t("Review each item and refresh the device list.","راجع نتيجة كل عنصر وحدّث قائمة الأجهزة."),hero,"caption"));
    summary->addLayout(labels,1);box->addWidget(hero);
    if(!m_error.isEmpty()) {
        auto notice=new SurfaceCard(m_final);auto textBox=new QVBoxLayout(notice);textBox->setContentsMargins(18,14,18,14);
        auto details=copy(m_error,notice);details->setTextInteractionFlags(Qt::TextSelectableByMouse);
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
        details->setStyleSheet(Theme::tinted(QStringLiteral("font-size:14px;font-weight:600;")));
        textBox->addWidget(details);
        box->addWidget(notice);
    }
    auto results = new ProjectTable(m_final);
    results->setObjectName(QStringLiteral("operationResults"));
    results->setMinimumHeight(160);
    results->setRootIsDecorated(false);
    results->setHeaderLabels(QStringList() << t("Item", "العنصر") << t("Result", "النتيجة"));
    results->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (auto it = m_resultRows.begin(); it != m_resultRows.end(); ++it)
    {
        auto row = new QTreeWidgetItem(results);
        row->setText(0, m_resultNames.value(it.value()));
        row->setText(1, m_resultStates.value(it.key(), t("Not started", "لم يبدأ")));
    }
    results->setMaximumHeight(qBound(160,(m_resultRows.size()+1)*48+24,360));
    box->addWidget(results, 1);
    box->addStretch(1);
    box->addWidget(
        copy(m_restoreFailed ? t("The queue stopped before installation. Restore point settings have not been changed.","توقفت قائمة التثبيت قبل البدء. لم تُغيّر إعدادات نقطة الاستعادة.") : m_resultDownloadOnly
                 ? t("Packages were saved for offline use. No installer was started.",
                     "حُفظت الحزم للاستخدام الأوفلاين. لم يتم تشغيل أي مثبت.")
                 : m_restoreSkipped?t("You confirmed installation without a restore point. Refresh to read the actual device state.","وافقت على التثبيت بدون نقطة استعادة. حدّث القائمة لقراءة الحالة الفعلية للأجهزة.")
                 : t("Refresh to read the actual device and software state from Windows.","حدّث القائمة لقراءة الحالة الفعلية للأجهزة والبرامج من ويندوز."),
             m_final, "caption"));
    auto commands = new QHBoxLayout;
    auto back = action(m_resultDownloadOnly ? t("Return to offline packages", "العودة لحزم الأوفلاين")
                                            : t("Refresh and return to drivers", "تحديث والعودة للتعريفات"),
                       m_final, true);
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
    back->setIcon(VectorIcons::icon(QStringLiteral("refresh"),Qt::white,20));
    commands->addWidget(back);
    if (m_restoreFailed)
    {
        auto protection = action(t("System Protection", "حماية النظام"), m_final);
        connect(protection, &QPushButton::clicked, this,
                [this]() { windowsTool(QStringLiteral("SystemPropertiesProtection.exe")); });
        protection->setIcon(VectorIcons::icon(QStringLiteral("shield"),Theme::tint(QColor("#00aaa9")),20));
        commands->addWidget(protection);
    }
    if (!m_capture && !m_demo && !m_resultDownloadOnly && !DriverHistory::restorableNow().isEmpty())
    {
        auto undo = action(t("Restore a previous driver…", "الرجوع لتعريف سابق…"), m_final);
        connect(undo, &QPushButton::clicked, this, [this]() { restorePreviousDriver(); });
        commands->addWidget(undo);
    }
    if (m_lastReboot && m_settings->value(QStringLiteral("installation/rebootAfter"), true).toBool())
    {
        auto restart = action(t("Restart computer…", "إعادة تشغيل الكمبيوتر…"), m_final);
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
    for(int i=0;i<commands->count();++i)if(auto button=qobject_cast<QPushButton*>(commands->itemAt(i)->widget())) {
        button->setFixedHeight(52);button->setMinimumWidth(0);button->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        QFont f=button->font();f.setPixelSize(15);f.setWeight(QFont::DemiBold);button->setFont(f);
        button->setStyleSheet(Theme::tinted(QStringLiteral("font-size:15px;font-weight:600;padding:0 16px;border-radius:12px;")));
        button->setIconSize(QSize(20,20));button->setProperty("resultAction",true);
        commands->setStretch(i,1);
    }
    box->addLayout(commands);
    m_root->setCurrentWidget(m_final);
}
