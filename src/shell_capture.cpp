// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the automatic interface checks and screenshots.
#include "opening_scene.h"
#include "shell_facts.h"
#include "shell_transfer.h"
#include "accent_picker.h"

int DriverPackShell::capture(const QString &folder)
{
    if (!m_capture || qgetenv("DRIVERPACK_MODERN_TEST_SETTINGS").isEmpty())
        return 50;
    setAttribute(Qt::WA_DontShowOnScreen);
    show();
    if (qgetenv("DRIVERPACK_MODERN_TEST_PART") == "cleaning")
        return captureCleaning(folder);
    if(QCoreApplication::arguments().contains(QStringLiteral("--capture-storage-settings"))) {
        QDir().mkpath(folder);
        for(bool arabic:{false,true})for(bool dark:{false,true}) {
            m_arabic=arabic;m_language=arabic?QStringLiteral("arabic"):QStringLiteral("english");UiLanguage::setLanguage(m_language);setLayoutDirection(arabic?Qt::RightToLeft:Qt::LeftToRight);m_themeMode=dark?QStringLiteral("dark"):QStringLiteral("light");appearance();expert(5);events(80);
            auto logs=findChild<QPushButton*>(QStringLiteral("clearDiagnosticLogs"));auto cache=findChild<QPushButton*>(QStringLiteral("clearDownloadCache"));
            if(!logs||!cache||logs->height()<40||logs->height()!=cache->height()||logs->mapToGlobal(QPoint()).y()!=cache->mapToGlobal(QPoint()).y())return 182;
            // Capture shows the real enabled appearance; slots remain no-op in capture mode.
            logs->setEnabled(true);cache->setEnabled(true);for(auto area:m_pages->currentWidget()->findChildren<QScrollArea*>())area->ensureWidgetVisible(logs,0,20);events(20);
            grab().save(QDir(folder).filePath((arabic?QStringLiteral("ar"):QStringLiteral("en"))+(dark?QStringLiteral("-dark.png"):QStringLiteral("-light.png"))));
        }
        return 0;
    }
    if(QCoreApplication::arguments().contains(QStringLiteral("--capture-tooltip-regression"))) {
        QDir().mkpath(folder);int sent=0;
        for(bool arabic:{false,true})for(bool dark:{false,true}) {
            m_arabic=arabic;m_language=arabic?QStringLiteral("arabic"):QStringLiteral("english");UiLanguage::setLanguage(m_language);setLayoutDirection(arabic?Qt::RightToLeft:Qt::LeftToRight);m_themeMode=dark?QStringLiteral("dark"):QStringLiteral("light");appearance();
            ProjectTable table(this);table.setGeometry(10,80,650,220);table.setColumnCount(3);
            table.setHeaderLabels(QStringList()<<QStringLiteral("Driver")<<QStringLiteral("State")<<QStringLiteral("Time"));
            auto row=new QTreeWidgetItem(&table);row->setText(0,QStringLiteral("Fixture driver"));row->setText(1,QStringLiteral("Extracting"));row->setText(2,QString());row->setSizeHint(0,QSize(0,50));
            table.setRootIsDecorated(false);for(int i=0;i<3;++i)table.setColumnWidth(i,190);table.show();events(20);
            PillTabBar tabs(this);tabs.setGeometry(10,310,650,54);tabs.addTab(QStringLiteral("General"));tabs.addTab(QString());tabs.show();events(20);
            for(int repeat=0;repeat<250;++repeat) {
                for(int column=0;column<3;++column){const auto index=table.model()->index(0,column);const QPoint pos=table.visualRect(index).center();if(table.indexAt(pos)!=index)return 181;QHelpEvent help(QEvent::ToolTip,pos,table.viewport()->mapToGlobal(pos));QApplication::sendEvent(table.viewport(),&help);++sent;}
                const QPoint pos=tabs.tabArea(1).center();QHelpEvent help(QEvent::ToolTip,pos,tabs.mapToGlobal(pos));QApplication::sendEvent(&tabs,&help);++sent;
            }
        }
        QJsonObject result;result.insert(QStringLiteral("tooltipEvents"),sent);result.insert(QStringLiteral("emptyCellsAndTabs"),true);result.insert(QStringLiteral("installationRequested"),false);
        QFile output(QDir(folder).filePath(QStringLiteral("tooltip-regression.json")));if(!output.open(QIODevice::WriteOnly))return 180;output.write(QJsonDocument(result).toJson());return 0;
    }
    if(QCoreApplication::arguments().contains(QStringLiteral("--capture-result-states"))) {
        QDir().mkpath(folder);
        auto probe=new RoundedActivityBar(this);probe->setGeometry(20,70,300,20);probe->setRange(0,1000);probe->setValue(0);probe->show();events(40);
        probe->setValue(1000);if(probe->value()!=1000 || probe->visualProgress()>.1)return 162;
        events(180);const qreal first=probe->visualProgress();if(first<=0 || first>=1)return 163;
        events(180);const qreal second=probe->visualProgress();if(second<=first || second>=1)return 164;
        events(550);if(qAbs(probe->visualProgress()-1)>.001)return 165;
        probe->setValue(0);if(probe->visualProgress()!=0)return 166;
        probe->setValue(900);events(90);const qreal beforeRetarget=probe->visualProgress();probe->setValue(1000);if(probe->visualProgress()!=beforeRetarget)return 167;
        probe->hide();probe->setValue(400);if(qAbs(probe->visualProgress()-.4)>.001 || probe->remainingAnimationMs())return 168;
        probe->show();events(40);if(probe->remainingAnimationMs())return 169;
        qApp->setProperty("reduceMotion",true);probe->setValue(1000);if(probe->visualProgress()!=1 || probe->remainingAnimationMs())return 170;qApp->setProperty("reduceMotion",false);
        {
            const Motion::Environment idle = {false, false, false, false}, battery = {false, true, false, false},
                                      xp = {true, false, false, false};
            // A laptop on battery keeps its transitions; only Windows itself switches them off.
            const Motion::Environment first = {false, false, true, false}, second = {false, false, false, true};
            if (Motion::reduced(idle) || Motion::reduced(battery) || !Motion::reduced(xp) || !Motion::reduced(first) ||
                !Motion::reduced(second))
                return 178;
        }
        QJsonObject progressProof;progressProof.insert(QStringLiteral("realValueImmediately"),1000);progressProof.insert(QStringLiteral("firstVisualSample"),first);progressProof.insert(QStringLiteral("secondVisualSample"),second);progressProof.insert(QStringLiteral("retargetContinuous"),true);progressProof.insert(QStringLiteral("hiddenAndReducedMotionSnap"),true);QFile proof(QDir(folder).filePath(QStringLiteral("progress-animation-checks.json")));if(proof.open(QIODevice::WriteOnly))proof.write(QJsonDocument(progressProof).toJson());delete probe;
        for(const QString &locale:{QStringLiteral("english"),QStringLiteral("arabic")})for(bool dark:{false,true}) {
            applyLanguage(locale);m_themeMode=dark?QStringLiteral("dark"):QStringLiteral("light");appearance();m_restoreFailed=true;m_resultFailed=true;m_lastReboot=false;
            m_error=t("Preview: System Restore is disabled. No driver was installed. (Windows 1058)","معاينة: استعادة النظام معطّلة. لم يُثبّت أي تعريف. (ويندوز 1058)");
            m_resultRows.clear();m_resultNames.clear();m_resultStates.clear();
            m_resultRows.insert(QStringLiteral("preview"),0);m_resultNames.insert(0,t("Layout preview — no installation started","معاينة التنسيق — لم يبدأ التثبيت"));
            finalPage();events(100);
            {
                const QString prefix = locale + (dark ? QStringLiteral("-dark-") : QStringLiteral("-light-"));
                QVector<DriverHistory::Entry> sample(2);
                sample[0].name = QStringLiteral("Sample graphics adapter");
                sample[1].name = QStringLiteral("Sample network adapter");
                for (auto &e : sample)
                {
                    e.previousVersion = QStringLiteral("31.0.15.4601");
                    e.time = QDateTime(QDate(2026, 1, 2), QTime(3, 4));
                }
                DriverHistory::Entry none;
                DriverHistory::choose(this, sample, &none, QDir(folder).filePath(prefix + QStringLiteral("history.png")));
                DriverHistory::choose(this, QVector<DriverHistory::Entry>(), &none,
                                      QDir(folder).filePath(prefix + QStringLiteral("history-empty.png")));
                showToolProgress(t("Backing up installed drivers…", "جارٍ نسخ التعريفات المثبتة…"), true);
                m_toolBar->setRange(0, 60);
                m_toolBar->setValue(24);
                m_toolText->setText(t("%1 of %2", "%1 من %2").arg(24).arg(60));
                events(700);
                m_toolDialog->grab().save(QDir(folder).filePath(prefix + QStringLiteral("tool-progress.png")));
                closeToolProgress();
                if (m_toolDialog)
                    return 179;
            }
            QList<QPushButton*> buttons;for(auto b:m_final->findChildren<QPushButton*>())if(b->property("resultAction").toBool())buttons.append(b);
            // The commands and the progress bar stand in the middle of the lit card.
            {
                auto middle=[](QWidget *part){return part->parentWidget()->mapToGlobal(part->geometry().center()).x();};
                if(buttons.size()==2 && qAbs(middle(buttons[0])+middle(buttons[1])-2*middle(m_final->findChild<QWidget*>(QStringLiteral("resultHero"))))>4)return 249;
            }
            if(buttons.size()!=2 || buttons[0]->height()!=52 || buttons[1]->height()!=52 || qAbs(buttons[0]->width()-buttons[1]->width())>1)return 160;
            grab().save(QDir(folder).filePath(locale+(dark?QStringLiteral("-dark.png"):QStringLiteral("-light.png"))));
            if(confirmWithoutRestore(QDir(folder).filePath(locale+(dark?QStringLiteral("-warning-dark.png"):QStringLiteral("-warning-light.png")))))return 161;
            m_restoreFailed=false;m_restoreSkipped=false;installationPage();m_clock->stop();m_installing=true;
            sdiomodern::Event stage;stage.stage=sdiomodern::Stage::RestorePoint;stage.outcome=sdiomodern::Outcome::Success;nativeProgress(stage);
            stage.stage=sdiomodern::Stage::Install;stage.outcome=sdiomodern::Outcome::Running;stage.deviceId=L"preview";nativeProgress(stage);m_installing=false;
            m_installText->setText(t("Interface preview only. No installation was performed.","معاينة الواجهة فقط. لم يُنفّذ أي تثبيت."));m_elapsedText->setText(t("Elapsed: 00:15","الوقت المنقضي: 00:15"));events(800);
            grab().save(QDir(folder).filePath(locale+(dark?QStringLiteral("-installation-busy-dark.png"):QStringLiteral("-installation-busy-light.png"))));
            // Changing the look during the work colours the same page again.
            {
                const QString usual=m_themeMode;QLabel *same=m_installText;
                for(const QString &look:{QStringLiteral("modern"),QStringLiteral("light"),QStringLiteral("dark"),QStringLiteral("modern-dark")}) {
                    m_themeMode=look;appearance();events(60);
                    if(m_installText!=same || !same->styleSheet().contains(Theme::stageNote(m_dark).name()) || !m_install->findChild<QLabel*>(QStringLiteral("installationHeading"))->styleSheet().contains(Theme::stageInk(m_dark).name()))return 252;
                    grab().save(QDir(folder).filePath(locale+QStringLiteral("-look-while-installing-")+look+QStringLiteral(".png")));
                }
                m_themeMode=usual;appearance();events(60);
                auto step=dynamic_cast<StageStep*>(m_install->findChild<QWidget*>(QStringLiteral("restoreStage")));
                m_installing=true;sdiomodern::Event broken;broken.stage=sdiomodern::Stage::RestorePoint;broken.outcome=sdiomodern::Outcome::Failure;nativeProgress(broken);
                if(step && step->state()!=StageStep::Failed)return 253;
                grab().save(QDir(folder).filePath(locale+QStringLiteral("-restore-failed-")+usual+QStringLiteral(".png")));
                broken.outcome=sdiomodern::Outcome::Success;nativeProgress(broken);broken.stage=sdiomodern::Stage::Install;broken.outcome=sdiomodern::Outcome::Running;broken.deviceId=L"preview";nativeProgress(broken);m_installing=false;events(60);
            }
            {
                auto lit=m_install->findChild<QWidget*>(QStringLiteral("installationHero"));
                if(qAbs(m_installBar->geometry().center().x()-lit->rect().center().x())>2 || !lit->rect().contains(m_installBar->geometry()))return 249;
            }
            m_installBar->setRange(0,100);m_installBar->setValue(50);events(700);
            grab().save(QDir(folder).filePath(locale+(dark?QStringLiteral("-installation-progress-dark.png"):QStringLiteral("-installation-progress-light.png"))));
            // A long mixed list, wide and in a small window: nothing is cut at the sides and the page scrolls.
            {
                const auto rows=m_resultRows;const auto names=m_resultNames;const auto states=m_resultStates;const QSize full=size();
                m_resultRows.clear();m_resultNames.clear();m_resultStates.clear();
                for(int i=0;i<9;++i){const QString id=i<6?QStringLiteral("preview%1").arg(i):QStringLiteral("software:%1").arg(i);m_resultRows.insert(id,i);m_resultNames.insert(i,QStringLiteral("Sample item %1").arg(i+1));m_resultStates.insert(id,i%4==1?t("Failed","فشل"):t("Installed","تم التثبيت"));}
                const QString side=dark?QStringLiteral("-dark"):QStringLiteral("-light");
                for(int step=0;step<4;++step){
                    if(step%2)resize(640,440);else resize(full);
                    if(step<2){installationPage();m_clock->stop();}else{m_lastReboot=true;m_resultFailed=true;finalPage();m_lastReboot=false;}
                    events(150);
                    auto scroll=m_root->currentWidget()->findChild<QScrollArea*>(QStringLiteral("drpPageScroll"));
                    if(!scroll || scroll->widget()->minimumSizeHint().width()>scroll->viewport()->width())return 250;
                    grab().save(QDir(folder).filePath(locale+(step<2?QStringLiteral("-many-installing"):QStringLiteral("-many-result"))+(step%2?QStringLiteral("-small"):QString())+side+QStringLiteral(".png")));
                }
                resize(full);m_resultRows=rows;m_resultNames=names;m_resultStates=states;events(60);
            }

        }
        return 0;
    }
    const bool restartPreference =
        m_settings->value(QStringLiteral("installation/rebootAfter"), true).toBool();
    m_lastReboot = true;
    m_settings->setValue(QStringLiteral("installation/rebootAfter"), false);
    finalPage();
    if (m_final->findChild<QPushButton *>(QStringLiteral("resultRestartAction")) ||
        !m_final->findChild<QLabel *>(QStringLiteral("resultRestartNotice")))
        return 154;
    m_settings->setValue(QStringLiteral("installation/rebootAfter"), true);
    finalPage();
    if (!m_final->findChild<QPushButton *>(QStringLiteral("resultRestartAction")))
        return 155;
    m_lastReboot = false;
    finalPage();
    if (m_final->findChild<QPushButton *>(QStringLiteral("resultRestartAction")))
        return 156;
    m_settings->setValue(QStringLiteral("installation/rebootAfter"), restartPreference);
    int dragChecks = 0, cellChecks = 0, expansionChecks = 0;
    int nativeFrameChecks = 0;
#ifdef Q_OS_WIN
    for (int cycle = 0; cycle < 3; ++cycle)
    {
        showMaximized();
        events(40);
        showNormal();
        events(40);
        showMinimized();
        events(40);
        showNormal();
        events(40);
        HWND handle = reinterpret_cast<HWND>(winId());
        if (SendMessageW(handle, WM_NCACTIVATE, FALSE, 0) != TRUE ||
            SendMessageW(handle, WM_NCACTIVATE, TRUE, 0) != TRUE)
            return 126;
        SendMessageW(handle, WM_NCPAINT, 1, 0);
        RECT windowRect = {}, client = {};
        POINT origin = {};
        GetWindowRect(handle, &windowRect);
        GetClientRect(handle, &client);
        ClientToScreen(handle, &origin);
        if ((GetWindowLongW(handle, GWL_STYLE) & WS_CAPTION) != 0 || origin.x != windowRect.left ||
            origin.y != windowRect.top || client.right != windowRect.right - windowRect.left ||
            client.bottom != windowRect.bottom - windowRect.top)
            return 127;
        ++nativeFrameChecks;
    }
#endif
    int toggles = 0;
    bool opened = false;
    auto interaction = new ClickRow(this);
    interaction->resize(80, 40);
    interaction->clicked = [&toggles]() { toggles = 1 - toggles; };
    interaction->doubled = [&opened]() { opened = true; };
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(10, 10), Qt::LeftButton, Qt::NoButton,
                        Qt::NoModifier);
    QApplication::sendEvent(interaction, &release);
    if (toggles != 1)
        return 62;
    QMouseEvent doubleClick(QEvent::MouseButtonDblClick, QPointF(10, 10), Qt::LeftButton, Qt::LeftButton,
                            Qt::NoModifier);
    QApplication::sendEvent(interaction, &doubleClick);
    QApplication::sendEvent(interaction, &release);
    if (toggles != 0 || !opened)
        return 63;
    delete interaction;
    QDir().mkpath(folder);
    events(80);
    // Everything in the opening scene stands inside it, nothing on top of something else, no word cut.
    auto sceneFits = [this]()
    {
        QList<QWidget *> parts;
        for (QObject *child : m_stage->children())
            if (auto part = qobject_cast<QWidget *>(child))
                if (part->isVisible())
                    parts << part;
        for (auto part : parts)
        {
            // Everything stands in the middle, alone or as a row of buttons.
            if (!qobject_cast<QPushButton *>(part) && qAbs(part->geometry().center().x() - m_stage->rect().center().x()) > 2)
                return false;
            if (!m_stage->rect().contains(part->geometry()))
                return false;
            for (auto other : parts)
                if (other != part && other->geometry().intersects(part->geometry()))
                    return false;
            if (auto label = qobject_cast<QLabel *>(part))
                if (label->wordWrap() ? label->height() < label->heightForWidth(label->width()) : label->width() < label->sizeHint().width())
                    return false;
            if (auto button = qobject_cast<QPushButton *>(part))
                if (button->fontMetrics().width(button->text()) > button->width() - 40)
                    return false;
        }
        return true;
    };
    // The opening scene follows the look: only Modern Color fills it with its colour.
    {
        const QString usual = m_themeMode;
        QWidget *open = m_root->currentWidget();
        const QStringList clutter = m_clutter;
        for (const QString &look : {QStringLiteral("light"), QStringLiteral("dark"), QStringLiteral("modern-dark"), QStringLiteral("modern")})
        {
            setLook(look);
            m_root->setCurrentWidget(m_loading);
            refreshChrome();
            m_loadArt->run();
            openingWords(t("Getting to know your computer", "جارٍ التعرّف على جهازك"), t("Reading Windows devices…", "جارٍ قراءة أجهزة ويندوز…"));
            m_finds->clear();
            showFinds(QStringLiteral("Display\nNet\nMedia\nSystem\nHDC\nMouse"));
            m_loadArt->progress(.5);
            events(1200);
            const QImage face = grab().toImage();
            face.save(QDir(folder).filePath(QStringLiteral("opening-%1.png").arg(look)));
            const QColor middle(face.pixel(face.width() / 3, face.height() * 9 / 10));
            if ((middle.hslSaturationF() > .35 && middle.lightnessF() < .9) != Theme::modern() || (!Theme::modern() && m_dark != (middle.lightnessF() < .4)))
                return 248;
            if (m_finds->count() < 5 || !sceneFits())
                return 251;
            m_clutter = QStringList({QStringLiteral("DriverPack.exe"), QStringLiteral("Autorun.inf"), QStringLiteral("Read_Me_Important.txt"), QStringLiteral("bin/DriverPackSolution.html"), QStringLiteral("bin/Tools/aria2c.exe"), QStringLiteral("catalog/node.exe"), QStringLiteral("programs/downloader_browser.exe")});
            m_strangers = QStringList(QStringLiteral("my notes.txt"));
            m_clutterBytes = 251658240;
            const QSize full = size();
            for (int small = 0; small < 2; ++small)
            {
                resize(small ? minimumSize() : full);
                askClutter();
                events(80);
                if (!sceneFits())
                    return 252;
                grab().save(QDir(folder).filePath(QStringLiteral("original-%1%2.png").arg(look, QLatin1String(small ? "-small" : ""))));
            }
            resize(full);
            clutterDialog(QDir(folder).filePath(QStringLiteral("original-list-%1.png").arg(look)));
            m_askingClutter = false;
        }
        m_clutter = clutter;
        m_strangers.clear();
        recoveryButtons(QStringList());
        setLook(usual);
        m_root->setCurrentWidget(open);
    }
    m_root->setCurrentWidget(m_loading);events(80);
    grab().save(QDir(folder).filePath(QStringLiteral("library-reading.png")));
    const QString errorFixture = QStringLiteral("Read-only media diagnostic preview. No operation was performed.");
    QMetaObject::invokeMethod(m_engine,"engineError",Qt::DirectConnection,Q_ARG(QString,errorFixture));events(100);
    if (m_loadArt->isRunning() || m_loadDetail->toPlainText()!=errorFixture || !sceneFits()) return 157;
    grab().save(QDir(folder).filePath(QStringLiteral("library-error.png")));
    // Both answers of the library search, also in the smallest window.
    for (const QString &found : {QString(), QStringLiteral("D:/Programs/DriverPack Offline Library")})
    {
        const QSize usual = size();
        for (int small = 0; small < 2; ++small)
        {
            resize(small ? minimumSize() : usual);
            showMissingLibrary(found);
            events(60);
            const auto buttons = m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery"));
            // The prominent button must be the one that helps, and every word must fit.
            if (buttons.size() != 3 || !buttons.at(2)->isHidden() || buttons.at(0)->isHidden() || buttons.at(1)->isHidden() ||
                buttons.at(0)->property("purpose").toString() != (found.isEmpty() ? QStringLiteral("choose") : QStringLiteral("use")))
                return 232;
            if (!sceneFits())
                return 233;
            grab().save(QDir(folder).filePath((found.isEmpty() ? QStringLiteral("library-missing") : QStringLiteral("library-found")) +
                                              QLatin1String(small ? "-small.png" : ".png")));
        }
        resize(usual);
        events(60);
    }
    m_loading->setProperty("foundLibrary", QVariant());
    if(QCoreApplication::arguments().contains(QStringLiteral("--capture-library-states")))return 0;
    beginScan();
    for (int i = 0; i < 500 && m_engine->isBusy(); ++i)
        events(40);
    if (!m_catalog->nativeSnapshot().generation)
    {
        // Without a library the program searches for one; keep what it then offers.
        for (int i = 0; i < 150 && m_loading->property("foundLibrary").isNull(); ++i)
            events(40);
        grab().save(QDir(folder).filePath(QStringLiteral("library-search.png")));
        return 51;
    }
    m_catalog->selectAll(false);
    // Regression: Select recommended must also replace a prior manual remote
    // downgrade, rather than retaining it alongside newly recommended items.
    for (const auto &entry : m_catalog->entries())
    {
        bool seeded = false;
        for (int index = 1; index < entry.candidates.size(); ++index)
            if (entry.candidates[index].statusBits & 0x80u)
            {
                m_remote.insert(entry.device.instanceId);
                m_remoteChoices[entry.device.instanceId] = index;
                seeded = true;
                break;
            }
        if (seeded)
            break;
    }
    selectRecommended();
    for (const auto &entry : m_catalog->entries())
        if (entry.checked && entry.chosenCandidate > 0 &&
            !(entry.candidates[entry.chosenCandidate].statusBits & (0x10u | 0x20u)))
            return 128;
    for (const auto &entry : m_catalog->entries())
        if (m_remote.contains(entry.device.instanceId))
        {
            const int selected = m_remoteChoices.value(entry.device.instanceId, -1);
            if (selected < 1 || !(entry.candidates[selected].statusBits & (0x10u | 0x20u)))
                return 129;
        }
    m_remote.clear();
    m_remoteChoices.clear();
    m_catalog->selectAll(false);
    DriverEntry sameVersion;
    sameVersion.installedDriverPresent = true;
    sameVersion.device.driverVersion = QStringLiteral("1.2.3.4");
    sameVersion.candidates.resize(2);
    sameVersion.candidates[1].version = QStringLiteral("1.2.3.4");
    sameVersion.candidates[1].valid = sameVersion.candidates[1].local = true;
    if (reinstallCandidateIndex(sameVersion) != 1)
        return 130;
    sameVersion.candidates[1].version = QStringLiteral("1.2.3.3");
    if (isReinstallCandidate(sameVersion, 1))
        return 131;
    if (qgetenv("DRIVERPACK_MODERN_SELECTION_PROBE") == QByteArray("1"))
    {
        QJsonObject report;
        report.insert(QStringLiteral("automaticMissingUpgradeOnly"), true);
        report.insert(QStringLiteral("manualRemoteDowngradeReplaced"), true);
        report.insert(QStringLiteral("exactVersionReinstallVerified"), true);
        report.insert(QStringLiteral("installationRequested"), false);
        QFile proof(QDir(folder).filePath(QStringLiteral("selection-checks.json")));
        if (!proof.open(QIODevice::WriteOnly))
            return 134;
        proof.write(QJsonDocument(report).toJson());
        return 0;
    }
    for (int row = 0; row < m_catalog->size(); ++row)
        if (m_catalog->canQueue(row))
        {
            setDriver(row, true);
            if (m_catalog->selectedDrivers() != 1)
                return 55;
            auto plan = m_catalog->buildPlan(false, true, true);
            try
            {
                sdiomodern::validatePlan(m_catalog->nativeSnapshot(), plan);
            }
            catch (...)
            {
                return 56;
            }
            QElapsedTimer selectionClock;
            selectionClock.start();
            for (int n = 0; n < 30; ++n)
            {
                setDriver(row, false);
                setDriver(row, true);
            }
            const double selectionAverageMs = selectionClock.nsecsElapsed() / 60000000.0;
            expert(1);
            expert(0);
            const bool wasCompact = m_side->width() < 100;
            toggleSidebar();
            for(int wait=0;wait<100 && ((m_side->width()<100)==wasCompact);++wait)events(20);
            if ((m_side->width() < 100) == wasCompact) {
                QFile debug(QDir(folder).filePath(QStringLiteral("sidebar-failure.json")));if(debug.open(QIODevice::WriteOnly)){QJsonObject row;row.insert(QStringLiteral("width"),m_side->width());row.insert(QStringLiteral("minimum"),m_side->minimumWidth());row.insert(QStringLiteral("maximum"),m_side->maximumWidth());row.insert(QStringLiteral("wasCompact"),wasCompact);row.insert(QStringLiteral("windowWidth"),width());debug.write(QJsonDocument(row).toJson());}
                return 58;
            }
            toggleSidebar();
            for(int wait=0;wait<100 && ((m_side->width()<100)!=wasCompact);++wait)events(20);
            if ((m_side->width() < 100) != wasCompact || !m_nav.value(0)->isChecked())
                return 59;
            // The menu slides from one width to the other; the far side of the page keeps its place on every step.
            {
                // The Arabic part checks the menu on the right side.
                const bool arabicPart = qgetenv("DRIVERPACK_MODERN_TEST_PART").startsWith("ar-");
                if (arabicPart)
                {
                    applyLanguage(QStringLiteral("arabic"));
                    expert(0);
                    events(200);
                    if (layoutDirection() != Qt::RightToLeft || m_side->x() <= m_pages->x())
                        return 240;
                }
                while (m_expert->isMoving())
                    events(20);
                const bool closed = m_side->width() < 100;
                const bool rtl = layoutDirection() == Qt::RightToLeft;
                // The last button of the page header stands at the far side.
                QWidget *outermost = 0;
                for (auto button : m_pages->currentWidget()->findChild<QWidget *>(QStringLiteral("pageHero"))->findChildren<QPushButton *>())
                    if (!outermost || (button->x() > outermost->x()) != rtl)
                        outermost = button;
                const auto edge = [this, outermost, rtl]() { return outermost->mapTo(this, QPoint(rtl ? 0 : outermost->width(), 0)); };
                if (!outermost)
                    return 240;
                const QPoint fixed = edge();
                QJsonObject costs;
                for (int page : {1, 2, 3, 4, 5, 6, 0})
                {
                    // What one step costs on each page: the layout and everything it paints.
                    expert(page);
                    events(200);
                    QJsonArray steps;
                    const QRect whole = m_pages->geometry();
                    for (int step = 1; step <= 8; ++step)
                    {
                        QElapsedTimer cost;
                        cost.start();
                        const int less = step % 8 * 12;
                        m_pages->setGeometry(rtl ? whole.adjusted(0, 0, -less, 0) : whole.adjusted(less, 0, 0, 0));
                        for (int pass = 0; pass < 3; ++pass)
                            QCoreApplication::sendPostedEvents(0, QEvent::LayoutRequest);
                        const double laid = cost.nsecsElapsed() / 1e6;
                        m_expert->repaint();
                        steps << qRound(laid * 10) / 10. << qRound(cost.nsecsElapsed() / 1e5) / 10.;
                    }
                    costs.insert(QString::number(page), steps);
                }
                {
                    QFile file(QDir(folder).filePath(QStringLiteral("menu-costs.json")));
                    if (file.open(QIODevice::WriteOnly))
                        file.write(QJsonDocument(costs).toJson(QJsonDocument::Compact));
                }
                outermost = 0;
                for (auto button : m_pages->currentWidget()->findChild<QWidget *>(QStringLiteral("pageHero"))->findChildren<QPushButton *>())
                    if (!outermost || (button->x() > outermost->x()) != rtl)
                        outermost = button;
                toggleSidebar();
                int last = m_side->width(), steps = 0;
                for (int frame = 0; frame < 120 && m_expert->isMoving(); ++frame)
                {
                    events(12);
                    const int now = m_side->width();
                    if ((closed ? now < last : now > last) || m_pages->width() + now != m_expert->width() ||
                        outermost->mapTo(this, QPoint(rtl ? 0 : outermost->width(), 0)) != fixed)
                        return 240;
                    if (now != last && ++steps <= 9)
                        grab().save(QDir(folder).filePath(QStringLiteral("menu-moving-%1.png").arg(steps)));
                    last = now;
                }
                if (steps < 2 || m_expert->isMoving() || m_pages->width() + m_side->width() != m_expert->width())
                    return 240;
                grab().save(QDir(folder).filePath(QStringLiteral("menu-moved.png")));
                toggleSidebar();
                while (m_expert->isMoving())
                    events(20);
                if (arabicPart)
                {
                    applyLanguage(QStringLiteral("english"));
                    expert(0);
                    events(200);
                }
                // Another page fades in and leaves nothing above it.
                setProperty("pageMotion", true);
                expert(1);
                QPointer<QWidget> cover = m_expert->findChild<QWidget *>(QStringLiteral("curtain"));
                events(110);
                grab().save(QDir(folder).filePath(QStringLiteral("page-moving.png")));
                for (int wait = 0; wait < 60 && cover; ++wait)
                    events(20);
                const bool seen = steps && !cover && !m_expert->findChild<QWidget *>(QStringLiteral("curtain"));
                setProperty("pageMotion", false);
                if (!seen || m_pages->currentIndex() != 1)
                    return 242;
                expert(0);
                events(60);
                // Two changes of the header phrase at once, as after a busy moment, must not touch a deleted effect.
                auto phrases = findChild<TitleBar *>()->findChild<QTimer *>(QStringLiteral("headerPhraseTimer"));
                if (!phrases)
                    return 243;
                auto phrase = findChild<TitleBar *>()->findChild<QLabel *>(QStringLiteral("headerStatus"));
                for (int wait = 0; wait < 40 && phrase->graphicsEffect(); ++wait)
                    events(20);
                if (Motion::idleAllowed() && Motion::onScreen(phrase))
                {
                    QMetaObject::invokeMethod(phrases, "timeout");
                    QPointer<QObject> fading = phrase->graphicsEffect();
                    QMetaObject::invokeMethod(phrases, "timeout");
                    if (!fading)
                        return 243;
                    for (int wait = 0; wait < 60 && phrase->graphicsEffect(); ++wait)
                        events(20);
                    if (phrase->graphicsEffect())
                        return 243;
                }
                // Choosing a device type changes the list only: the page and its buttons stay, and what
                // both states share keeps every pixel on the way.
                setProperty("pageMotion", true);
                {
                    QPointer<QWidget> page = m_pages->currentWidget();
                    const auto kinds = page->findChildren<QAbstractButton *>(QStringLiteral("kindTile"));
                    auto hero = page->findChild<QWidget *>(QStringLiteral("pageHero"));
                    if (kinds.isEmpty() || !hero)
                        return 244;
                    QPointer<QAbstractButton> kind = kinds.first();
                    const QRect steady(hero->mapTo(this, QPoint()), hero->size());
                    for (int press = 0; press < 2; ++press)
                    {
                        const QImage still = grab(steady).toImage();
                        kind->click();
                        for (int frame = 0; frame < 30; ++frame)
                        {
                            events(12);
                            const QImage moving = grab(steady).toImage();
                            // Blending two equal pictures may round a colour by one step of 255; nobody can see that.
                            int apart = moving.size() == still.size() ? 0 : 255;
                            for (int y = 0; !apart && y < still.height(); ++y)
                                for (int x = 0; x < still.width(); ++x)
                                {
                                    const QRgb a = still.pixel(x, y), b = moving.pixel(x, y);
                                    if (qAbs(qRed(a) - qRed(b)) > 2 || qAbs(qGreen(a) - qGreen(b)) > 2 || qAbs(qBlue(a) - qBlue(b)) > 2)
                                        apart = 255;
                                }
                            if (apart)
                            {
                                // Both pictures stay behind, so the difference can be seen.
                                still.save(QDir(folder).filePath(QStringLiteral("steady-before.png")));
                                moving.save(QDir(folder).filePath(QStringLiteral("steady-%1-%2.png").arg(press).arg(frame)));
                                return 244;
                            }
                        }
                        if (!page || page != m_pages->currentWidget() || !kind || kind->isChecked() != (press == 0) ||
                            m_expert->findChild<QWidget *>(QStringLiteral("curtain")))
                            return 244;
                    }
                }
                // A drop-down opens, and a press on its field closes it without opening it again.
                expert(5);
                events(400);
                auto field = m_pages->currentWidget()->findChild<QComboBox *>(QStringLiteral("applicationLanguage"));
                auto popup = field ? field->findChild<QWidget *>(QStringLiteral("languagePopup")) : 0;
                if (!popup)
                    return 245;
                popup->setAttribute(Qt::WA_DontShowOnScreen);
                for (int round = 0; round < 2; ++round)
                {
                    field->showPopup();
                    // It must not be seen before it comes in.
                    if (popup->windowOpacity() > .5)
                        return 245;
                    events(60);
                    if (!popup->isVisible())
                        return 245;
                    const QPoint spot = field->mapToGlobal(field->rect().center());
                    QMouseEvent press(QEvent::MouseButtonPress, popup->mapFromGlobal(spot), spot, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(popup, &press);
                    if (popup->isVisible() || !popup->testAttribute(Qt::WA_NoMouseReplay))
                        return 245;
                    events(60);
                }
                // The palette leaves the page alone when nothing was chosen in it.
                QPointer<QWidget> page = m_pages->currentWidget();
                openPalette();
                events(80);
                auto palette = findChild<QWidget *>(QStringLiteral("accentPanel"));
                if (!palette || palette->size() != palette->sizeHint())
                    return 246;
                palette->close();
                events(300);
                if (!page || page != m_pages->currentWidget() || m_palette || m_expert->findChild<QWidget *>(QStringLiteral("curtain")))
                    return 246;
                // Another tab of the settings slides in and leaves the page at its own height.
                auto tabs = page->findChild<QTabWidget *>(QStringLiteral("settingsTabs"));
                tabs->setCurrentIndex(2);
                QPointer<QWidget> slide = page->findChild<QWidget *>(QStringLiteral("curtain"));
                if (!slide)
                    return 247;
                events(90);
                grab().save(QDir(folder).filePath(QStringLiteral("tab-moving.png")));
                for (int wait = 0; wait < 60 && slide; ++wait)
                    events(20);
                const int arrived = tabs->height();
                tabs->resize(tabs->width() - 1, arrived);
                events(60);
                if (slide || tabs->height() > arrived + 40 || tabs->currentIndex() != 2)
                    return 247;
                tabs->setCurrentIndex(0);
                setProperty("pageMotion", false);
                expert(0);
                events(60);
            }
            QFile timing(QDir(folder).filePath(QStringLiteral("interaction-check.json")));
            if (timing.open(QIODevice::WriteOnly))
            {
                QJsonObject report;
                report.insert(QStringLiteral("selectionAverageMs"), selectionAverageMs);
                report.insert(QStringLiteral("sidebarRoundTrip"), true);
                report.insert(QStringLiteral("installationRequested"), false);
                timing.write(QJsonDocument(report).toJson());
            }
            if (m_catalog->selectedDrivers() != 1)
                return 57;
            setDriver(row, false);
            break;
        }
    expert(0);
    beginScan();
    events(20);
    if (m_engine->isBusy())
    {
        auto overlay =
            m_pages->findChild<QWidget *>(QStringLiteral("contentLoader"), Qt::FindDirectChildrenOnly);
        if (!overlay)
            return 76;
        grab().save(QDir(folder).filePath(QStringLiteral("matching-loading.png")));
    }
    for (int n = 0; n < 500 && m_engine->isBusy(); ++n)
        events(40);
    if (m_engine->isBusy() || !m_catalog->nativeSnapshot().generation)
        return 77;
    if (UiLanguage::available(true).size() < 40)
        return 64;
    // Only finished languages are offered; the others keep working for whoever already uses one.
    if (UiLanguage::available().size() < 10)
        return 235;
    for (const auto &locale : UiLanguage::available())
        if (UiLanguage::label(locale.first).contains(QLatin1Char('%')) && locale.first != UiLanguage::language())
            return 236;
    QJsonArray localeChecks;
    expert(5);
    // The page shown before is gone after this, so only the new controls are found.
    events(60);
    QStringList offered;
    for (const auto &locale : UiLanguage::available())
        offered << locale.first;
    for (const auto &locale : UiLanguage::available(true))
    {
        const bool finished = offered.contains(locale.first);
        auto selector = findChild<QComboBox *>(QStringLiteral("applicationLanguage"));
        if (!selector)
            return 116;
        auto popup = selector->findChild<QWidget *>(QStringLiteral("languagePopup"));
        auto choices = selector->findChild<QListWidget *>(QStringLiteral("languageChoices"));
        if (!popup || !choices)
            return 117;
        popup->setAttribute(Qt::WA_DontShowOnScreen);
        selector->showPopup();
        if (!finished)
        {
            selector->hidePopup();
            applyLanguage(locale.first);
            events(60);
        }
        else
        {
        const int index = selector->findData(locale.first);
        if (index < 0 || index >= choices->count())
            return 118;
        choices->scrollToItem(choices->item(index));
        events(30);
        const QPoint point = choices->visualItemRect(choices->item(index)).center();
        QMouseEvent press(QEvent::MouseButtonPress, point, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(choices->viewport(), &press);
        QMouseEvent release(QEvent::MouseButtonRelease, point, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(choices->viewport(), &release);
        events(60);
        }
        if (m_language != locale.first || UiLanguage::language() != locale.first ||
            m_settings->value(QStringLiteral("language")).toString() != locale.first ||
            !UiFont::embeddedFontsAvailable() || QFontInfo(qApp->font()).family() != UiFont::family() ||
            layoutDirection() != (UiLanguage::isRtl() ? Qt::RightToLeft : Qt::LeftToRight))
            return 119;
        if (locale.first == QStringLiteral("arabic") &&
            (UiLanguage::text(QStringLiteral("Settings")) != QString::fromUtf8("الإعدادات") ||
             UiLanguage::text(QStringLiteral("Diagnostics")) != QString::fromUtf8("تشخيص الجهاز")))
            return 123;
        QJsonObject proof;
        proof.insert(QStringLiteral("locale"), locale.first);
        proof.insert(QStringLiteral("font"), QFontInfo(qApp->font()).family());
        proof.insert(QStringLiteral("settingsLabel"), UiLanguage::text(QStringLiteral("Settings")));
        proof.insert(QStringLiteral("popupMouseSelection"), true);
        localeChecks.append(proof);
    }
    QFile localeProof(QDir(folder).filePath(QStringLiteral("language-selection-checks.json")));
    if (!localeProof.open(QIODevice::WriteOnly))
        return 120;
    localeProof.write(QJsonDocument(localeChecks).toJson());
    // Picking a density rebuilds the page that holds the selector.
    for (const auto &pick : QList<QPair<QString, QString>>{{QStringLiteral("densitySelector"), QStringLiteral("compact")},
                                                           {QStringLiteral("densitySelector"), QStringLiteral("comfortable")}})
    {
        auto selector = findChild<QComboBox *>(pick.first);
        if (!selector || selector->findData(pick.second) < 0)
            return 201;
        const int index = selector->findData(pick.second);
        selector->setCurrentIndex(index);
        QMetaObject::invokeMethod(selector, "activated", Q_ARG(int, index));
        events(150);
        selector = findChild<QComboBox *>(pick.first);
        if (!selector || selector->currentData().toString() != pick.second || m_page != 5 ||
            compact() != (pick.second == QStringLiteral("compact")))
            return 202;
    }
    applyLanguage(QStringLiteral("english"));
    expert(5);
    events(60);
    // A colour applies while the panel is open and is saved; the first tile restores the original palette.
    const auto tabs = findChild<QTabWidget *>(QStringLiteral("settingsTabs"));
    if (!tabs)
        return 203;
    tabs->setCurrentIndex(3);
    events(250);
    for (const auto &pick : QList<QPair<QString, QString>>{{QStringLiteral("#8B5CF6"), QStringLiteral("#EC4899")},
                                                           {QStringLiteral("#F43F5E"), QString()},
                                                           {QString(), QString()}})
    {
        QPointer<AccentPicker> picker = findChild<AccentPicker *>();
        if (!picker)
            return 203;
        QPointer<QWidget> panel = picker->openPanel();
        const QList<QAbstractButton *> tiles = panel->findChildren<QAbstractButton *>(QStringLiteral("colorTile"));
        if (tiles.size() != 24)
            return 204;
        tiles[pick.first.isEmpty() ? 0 : pick.second.isEmpty() ? 18 : 4]->click();
        events(150);
        if (Theme::accentStart() != pick.first || Theme::accentEnd() != pick.second || !picker ||
            Theme::customColors() == pick.first.isEmpty() ||
            m_settings->value(QStringLiteral("theme/modernStart")).toString() != pick.first)
            return 205;
        const QString name = pick.first.isEmpty() ? QStringLiteral("original") : pick.second.isEmpty() ? QStringLiteral("rose") : QStringLiteral("blend");
        panel->grab().save(QDir(folder).filePath(QStringLiteral("accent-panel-%1.png").arg(name)));
        panel->close();
        events(200);
        if (panel || !findChild<AccentPicker *>() || m_page != 5)
            return 206;
        for (const QString &look : {QStringLiteral("dark"), QStringLiteral("light"), QStringLiteral("modern-dark"), QStringLiteral("modern")})
        {
            setLook(look);
            if (m_dark != look.endsWith(QStringLiteral("dark")) || (!Theme::modern() && Theme::accentStart() != Theme::calmAccent(false)))
                return 241;
            // Light and dark are the neutral ones in every colour; only Modern Color takes it.
            const QColor page = Theme::color("background", m_dark);
            if (Theme::modern() != look.startsWith(QStringLiteral("modern")) || (page.hsvSaturation() < 6) == Theme::modern())
                return 241;
            for (int page : {5, 0, 1})
            {
                expert(page);
                events(120);
                grab().save(QDir(folder).filePath(QStringLiteral("accent-%1-%2-%3.png").arg(name).arg(page).arg(look)));
            }
        }
        expert(5);
        events(120);
    }
    // Keyboard focus fills a control; its outline never changes.
    {
        int fields = 0;
        setAttribute(Qt::WA_KeyboardFocusChange, true);
        const auto shown = m_pages->currentWidget()->findChildren<QWidget *>();
        for (QWidget *control : shown)
        {
            if (!control->isVisible() || !control->isEnabled() || control->focusPolicy() == Qt::NoFocus ||
                !(qobject_cast<QComboBox *>(control) || qobject_cast<QAbstractButton *>(control)))
                continue;
            const auto edge = [control]() {
                const QImage image = control->grab().toImage();
                return image.pixel(image.width() / 2, 0);
            };
            setFocus();
            events(5);
            const QRgb before = edge();
            control->setFocus(Qt::TabFocusReason);
            events(5);
            const QRgb after = edge();
            ++fields;
            // A filled button changes its whole face, so only a line that differs from the face is a frame.
            const QImage face = control->grab().toImage();
            if (before != after && after != face.pixel(face.width() / 2, 3))
                return 207;
        }
        setAttribute(Qt::WA_KeyboardFocusChange, false);
        if (fields < 6)
            return 208;
    }
    // Rows keep their natural height, and a switch that is on shows the accent in both themes.
    for (const QString &mode : {QStringLiteral("dark"), QStringLiteral("light")})
    {
        setLook(mode);
        for (int tab = 0; tab < 4; ++tab)
        {
            findChild<QTabWidget *>(QStringLiteral("settingsTabs"))->setCurrentIndex(tab);
            events(250);
            for (QWidget *card : m_pages->currentWidget()->findChildren<QWidget *>())
            {
                if (!card->isVisible() || !card->property("settingRow").toBool())
                    continue;
                if (card->height() > qMax(68, card->layout()->heightForWidth(card->width())) + 2)
                    return 209;
                for (QCheckBox *toggle : card->findChildren<QCheckBox *>())
                {
                    const QImage image = toggle->grab().toImage();
                    const QColor track(image.pixel(toggle->layoutDirection() == Qt::RightToLeft ? image.width() - 40 : 12,
                                                   image.height() / 2));
                    if (toggle->isChecked() && (track.hslSaturationF() < .3 || track.lightnessF() < .15))
                        return 210;
                }
            }
        }
    }
    applyLanguage(QStringLiteral("german"));
    expert(5);
    events(120);
    auto languages = findChild<QComboBox *>(QStringLiteral("applicationLanguage"));
    if (!languages || languages->count() != UiLanguage::available().size() ||
        languages->currentData().toString() != QStringLiteral("german") ||
        m_settings->value(QStringLiteral("language")).toString() != QStringLiteral("german"))
        return 65;
    if (UiLanguage::text(QStringLiteral("Settings")) == QStringLiteral("Settings"))
        return 66;
    grab().save(QDir(folder).filePath(QStringLiteral("german-settings.png")));
    if (auto popup = languages->findChild<QWidget *>(QStringLiteral("languagePopup")))
    {
        popup->setAttribute(Qt::WA_DontShowOnScreen);
        languages->showPopup();
        events(100);
        popup->grab().save(QDir(folder).filePath(QStringLiteral("language-selector.png")));
        languages->hidePopup();
    }
    applyLanguage(QStringLiteral("farsi"));
    if (layoutDirection() != Qt::RightToLeft)
        return 67;
    applyLanguage(QStringLiteral("english"));
    int first = -1;
    for (int i = 0; i < m_catalog->size(); ++i)
        if (m_catalog->entryRef(i).candidates.size() > 1)
        {
            first = i;
            break;
        }
    // The four looks can run side by side: "en", "ar" or one look such as "ar-dark"; without a part all run here.
    const QByteArray part = qgetenv("DRIVERPACK_MODERN_TEST_PART");
    if (part.startsWith("layout-"))
        return captureLayout(folder, QString::fromLatin1(part.mid(7)));
    if (part == "opening")
        return captureOpening(folder);
    if (part.startsWith("pages"))
        return capturePages(folder, part);
    const int combinations = part.isEmpty() ? 8 : part.contains('-') ? 1 : 4;
    for (int locale = 0; locale < 2; ++locale)
    {
        if (!part.isEmpty() && !part.startsWith(locale ? "ar" : "en"))
            continue;
        setLanguage(locale == 1);
        for (const QString &look : {QStringLiteral("light"), QStringLiteral("dark"), QStringLiteral("modern"), QStringLiteral("modern-dark")})
        {
            if (part.contains('-') && part.mid(3) != look.toLatin1())
                continue;
            setLook(look);
            const QString root =
                QDir(folder).filePath((locale ? QStringLiteral("ar-") : QStringLiteral("en-")) + look);
            QDir().mkpath(root);
            m_root->setCurrentWidget(m_loading);
            refreshChrome();
            presentOpening();
            events(450);
            if (!grab().save(QDir(root).filePath(QStringLiteral("opening-result.png"))))
                return 52;
            auto signature = m_loading->findChild<QWidget *>(QStringLiteral("designerCapsule"));
            if (!signature || !signature->findChild<QWidget *>(QStringLiteral("signatureHeart")) ||
                AboutMotion::heartbeatScale(100) <= 1 || AboutMotion::heartbeatScale(400) <= 1 ||
                AboutMotion::heartbeatScale(1000) != 1)
                return 115;
            signature->grab().save(QDir(root).filePath(QStringLiteral("opening-signature.png")));

            const char *names[] = {"drivers", "software", "protection", "diagnostics",
                                   "offline", "settings", "about"};
            for (int page = 0; page < 7; ++page)
            {
                if (page == 0)
                    m_viewOptions = true;
                expert(page);
                if (page == 0)
                {
                    if (!findChildren<QWidget *>(QStringLiteral("referenceDriverPlaceholder")).isEmpty())
                        return 124;
                    for (const QString name :
                         {QStringLiteral("showInstalledToggle"), QStringLiteral("showAdditionalToggle")})
                    {
                        for (int direction = 0; direction < 2; ++direction)
                        {
                            auto toggle = dynamic_cast<DrpSwitch *>(
                                m_pages->currentWidget()->findChild<QCheckBox *>(name));
                            if (!toggle)
                                return 104;
                            if (toggle->isAnimating() || !toggle->findChild<ToggleSwitch *>())
                                return 140;
                            const bool before = toggle->isChecked();
                            QPointer<DrpSwitch> alive(toggle);
                            QElapsedTimer gestureClock;
                            gestureClock.start();
                            toggle->click();
                            if (toggle->isChecked() == before ||
                                (!qApp->property("reduceMotion").toBool() && !toggle->isAnimating()))
                                return 105;
                            events(60);
                            if (!alive && gestureClock.elapsed() < 175)
                                return 106;
                            events(240);
                        }
                    }
                    // The options stay out of the way until their button opens them.
                    auto panel = m_pages->currentWidget()->findChild<QWidget *>(QStringLiteral("viewOptionsPanel"));
                    auto opener = m_pages->currentWidget()->findChild<QPushButton *>(QStringLiteral("viewOptions"));
                    if (!panel || !opener || !panel->isVisible() || !opener->isVisible())
                        return 218;
                    grab().save(QDir(root).filePath(QStringLiteral("drivers-options.png")));
                    opener->click();
                    events(60);
                    if (panel->isVisible() || m_viewOptions)
                        return 219;
                }
                if (page == 5)
                {
                    auto tabs =
                        m_pages->currentWidget()->findChild<QTabWidget *>(QStringLiteral("settingsTabs"));
                    if (!tabs || tabs->count() != 4)
                        return 74;
                    for (auto button : m_pages->currentWidget()->findChildren<QPushButton *>())
                        if (button->parentWidget()->objectName() == QStringLiteral("pageHero"))
                        {
                            QEvent leave(QEvent::Leave);
                            QApplication::sendEvent(button, &leave);
                            events(180);
                            const QImage before = button->grab().toImage();
                            QEvent enter(QEvent::Enter);
                            QApplication::sendEvent(button, &enter);
                            events(180);
                            if (button->grab().toImage() == before)
                                return 107;
                            grab().save(QDir(root).filePath(QStringLiteral("settings-hero-hover.png")));
                            QApplication::sendEvent(button, &leave);
                            break;
                        }

                    events(100);
                    auto fullBar = static_cast<SettingsTabs *>(tabs)->navigation();
                    if (qAbs(fullBar->width() - tabs->width()) > 2 ||
                        !fullBar->rect().contains(fullBar->tabArea(0).united(fullBar->tabArea(tabs->count() - 1))))
                        return 92;
                    const QPoint tabPoint = fullBar->tabArea(1).center();
                    QMouseEvent tabPress(QEvent::MouseButtonPress, tabPoint, Qt::LeftButton, Qt::LeftButton,
                                         Qt::NoModifier);
                    QApplication::sendEvent(fullBar, &tabPress);
                    if (tabs->currentIndex() != 1 ||
                        (!qApp->property("reduceMotion").toBool() && !fullBar->isTransitioning()))
                        return 99;
                    QMouseEvent tabRelease(QEvent::MouseButtonRelease, tabPoint, Qt::LeftButton, Qt::NoButton,
                                           Qt::NoModifier);
                    QApplication::sendEvent(fullBar, &tabRelease);
                    events(240);
                    tabs->setCurrentIndex(0);
                    events(240);
                    for (int index = 0; index < tabs->count(); ++index)
                    {
                        tabs->setCurrentIndex(index);
                        if (index == 1)
                        {
                            events(60);
                            grab().save(QDir(root).filePath(QStringLiteral("settings-tab-transition.png")));
                        }
                        events(240);
                        grab().save(
                            QDir(root).filePath(QStringLiteral("settings-category-%1.png").arg(index)));
                    }
                    tabs->setCurrentIndex(0);
                }
                if (page == 1)
                {
                    auto group = m_pages->currentWidget()->findChild<QCheckBox *>(
                        QStringLiteral("softwareGroupToggle"));
                    if (!group || group->property("softwareIds").toStringList().isEmpty())
                        return 135;
                    // Of the antivirus programs one mark chooses the best, and choosing another lets go of it.
                    for (auto only : m_pages->currentWidget()->findChildren<QCheckBox *>(QStringLiteral("softwareGroupToggle")))
                    {
                        if (!only->isVisible())
                            return 255;
                        const auto choices = only->property("softwareIds").toStringList();
                        if (!only->property("oneOnly").toBool() || choices.isEmpty())
                            continue;
                        const auto chosen = [this, choices]()
                        {
                            int count = 0;
                            for (const auto &id : choices)
                                count += m_programSelection.contains(id);
                            return count;
                        };
                        only->click();
                        if (chosen() != 1 || only->checkState() != Qt::Checked)
                            return 255;
                        for (auto mark : m_pages->currentWidget()->findChildren<QCheckBox *>())
                            if (choices.contains(mark->property("softwareId").toString()) && !mark->isChecked())
                            {
                                mark->click();
                                if (chosen() != 1 || !mark->isChecked() || only->checkState() != Qt::Checked)
                                    return 255;
                                break;
                            }
                        only->click();
                        if (chosen())
                            return 255;
                    }
                    const auto ids = group->property("softwareIds").toStringList();
                    for (int cycle = 0; cycle < 3; ++cycle)
                    {
                        group->click();
                        for (const auto &id : ids)
                            if (!m_programSelection.contains(id))
                                return 136;
                        group->click();
                        for (const auto &id : ids)
                            if (m_programSelection.contains(id))
                                return 137;
                    }
                    // One edition per program and one antivirus at a time.
                    const auto kept = m_programSelection;
                    for (const auto &first : m_programs)
                        for (const auto &second : m_programs)
                            if (first.id != second.id &&
                                (first.name == second.name || (first.category == QStringLiteral("Antivirus") &&
                                                               second.category == QStringLiteral("Antivirus"))))
                            {
                                toggleSoftware(first.id, true);
                                toggleSoftware(second.id, true);
                                if (m_programSelection.contains(first.id) || !m_programSelection.contains(second.id))
                                    return 228;
                            }
                    m_programSelection = kept;
                    updateCounts();
                    for (auto tick : m_pages->currentWidget()->findChildren<QCheckBox *>())
                        if (!tick->property("softwareId").toString().isEmpty() && tick->isEnabled())
                        {
                            auto row = tick->parentWidget();
                            // The pointer may already rest on this row; the comparison starts without it.
                            row->setAttribute(Qt::WA_UnderMouse, false);
                            QHoverEvent away(QEvent::HoverLeave, QPointF(-1, -1), QPointF(20, 20));
                            QApplication::sendEvent(row, &away);
                            events(220);
                            const QImage before = row->grab().toImage();
                            row->setAttribute(Qt::WA_UnderMouse, true);
                            QHoverEvent hover(QEvent::HoverEnter, QPointF(20, 20), QPointF(-1, -1));
                            QApplication::sendEvent(row, &hover);
                            events(60);
                            if (row->grab().toImage() == before)
                                return 138;
                            grab().save(QDir(root).filePath(QStringLiteral("software-row-hover.png")));
                            row->setAttribute(Qt::WA_UnderMouse, false);
                            QHoverEvent leave(QEvent::HoverLeave, QPointF(-1, -1), QPointF(20, 20));
                            QApplication::sendEvent(row, &leave);
                            break;
                        }
                    const auto icons =
                        m_pages->currentWidget()->findChildren<QLabel *>(QStringLiteral("programIcon"));
                    if (icons.isEmpty())
                        return 132;
                    for (auto icon : icons)
                        if (!icon->pixmap() || icon->pixmap()->isNull())
                            return 133;
                    if (!m_softwarePrimary || !m_softwarePrimary->isEnabled())
                        return 80;
                    auto add =
                        m_pages->currentWidget()->findChild<QPushButton *>(QStringLiteral("addSoftware"));
                    if (!add)
                        return 81;
                    QTimer::singleShot(100, this,
                                       [root]()
                                       {
                                           for (auto popup : QApplication::topLevelWidgets())
                                               if (popup->objectName() == QStringLiteral("addProgramDialog"))
                                               {
                                                   popup->grab().save(QDir(root).filePath(
                                                       QStringLiteral("add-program.png")));
                                                   if (auto dialog = qobject_cast<QDialog *>(popup))
                                                       dialog->reject();
                                               }
                                       });
                    add->click();
                    QPushButton *editor = 0;
                    for (auto candidate : m_pages->currentWidget()->findChildren<QPushButton *>())
                        if (!candidate->property("editSoftwareId").toString().isEmpty())
                        {
                            editor = candidate;
                            break;
                        }
                    if (!editor)
                        return 149;
                    const QImage beforeEditor = editor->grab().toImage();
                    editor->setAttribute(Qt::WA_UnderMouse, true);
                    QEvent editorEnter(QEvent::Enter);
                    QApplication::sendEvent(editor, &editorEnter);
                    events(70);
                    if (editor->grab().toImage() == beforeEditor)
                        return 150;
                    grab().save(QDir(root).filePath(QStringLiteral("software-pencil-hover.png")));
                    editor->setAttribute(Qt::WA_UnderMouse, false);
                    QEvent editorLeave(QEvent::Leave);
                    QApplication::sendEvent(editor, &editorLeave);
                    // Armed right before the click: a timer that ran earlier would leave the dialog open.
                    QTimer::singleShot(
                        130, this,
                        [root]()
                        {
                            for (auto popup : QApplication::topLevelWidgets())
                                if (popup->objectName() == QStringLiteral("addProgramDialog"))
                                {
                                    auto name =
                                        popup->findChild<QLineEdit *>(QStringLiteral("customProgramName"));
                                    if (!name || name->text().isEmpty())
                                        qFatal("Editor did not populate existing software metadata");
                                    popup->grab().save(
                                        QDir(root).filePath(QStringLiteral("edit-program.png")));
                                    if (auto dialog = qobject_cast<QDialog *>(popup))
                                        dialog->reject();
                                }
                        });
                    editor->click();
                }
                if (page == 3)
                {
                    if (m_hardwareData.isEmpty() && !m_hardware->isRunning())
                        refreshHardware();
                    if (m_hardware->isRunning())
                    {
                        expert(3);
                        events(40);
                        if (m_pages->currentWidget()->findChild<QWidget *>(QStringLiteral("contentLoader")))
                            grab().save(QDir(root).filePath(QStringLiteral("diagnostics-loading.png")));
                    }
                    for (int i = 0; i < 230 && m_hardware->isRunning(); ++i)
                        events(100);
                    expert(3);
                    events(100);
                    auto navigation = m_pages->currentWidget()->findChild<SettingsTabs *>(
                        QStringLiteral("diagnosticNavigation"));
                    auto sections = navigation;
                    if (!navigation || !sections || navigation->count() != 6)
                        return 78;
                    if (qAbs(navigation->navigation()->width() - navigation->width()) > 2 ||
                        !navigation->navigation()->rect().contains(
                            navigation->navigation()->tabArea(0).united(navigation->navigation()->tabArea(5))))
                        return 93;
                    navigation->setCurrentIndex(0);
                    events(240);
                    auto scroller = m_pages->currentWidget()->findChild<QScrollArea *>();
                    if (scroller)
                    {
                        scroller->verticalScrollBar()->setValue(0);
                        events(100);
                        auto bar = scroller->verticalScrollBar();
                        const QRect thumb = bar->property("paintedThumb").toRect();
                        if (bar->maximum() > 0 && !thumb.isEmpty())
                        {
                            const int before = bar->value();
                            const QPoint start = thumb.center(), end = start + QPoint(0, 45);
                            QMouseEvent press(QEvent::MouseButtonPress, start, Qt::LeftButton, Qt::LeftButton,
                                              Qt::NoModifier);
                            QApplication::sendEvent(bar, &press);
                            QMouseEvent move(QEvent::MouseMove, end, Qt::NoButton, Qt::LeftButton,
                                             Qt::NoModifier);
                            QApplication::sendEvent(bar, &move);
                            QMouseEvent release(QEvent::MouseButtonRelease, end, Qt::LeftButton, Qt::NoButton,
                                                Qt::NoModifier);
                            QApplication::sendEvent(bar, &release);
                            if (bar->value() <= before)
                                return 79;
                            ++dragChecks;
                            bar->setValue(0);
                        }
                    }
                    for (int n = 0; n < navigation->count(); ++n)
                    {
                        navigation->setCurrentIndex(n);
                        events(240);
                        for (auto table : sections->currentWidget()->findChildren<QTreeWidget *>(QStringLiteral("diagnosticRecordTable")))
                        {
                            if (table->parentWidget()->height() > table->height() + 110)
                                return 222;
                            // A short table shows all its rows at once.
                            if (table->topLevelItemCount() <= 6 && table->verticalScrollBar()->maximum() > 0)
                                return 226;
                        }
                        if (!sections->currentWidget()->layout())
                            return 70;
                        for (auto columns : sections->currentWidget()->findChildren<QWidget *>(QStringLiteral("diagnosticCardGrid")))
                            if (!static_cast<CardColumns *>(columns)->isTidy())
                                return 68;
                        for (auto facts : sections->currentWidget()->findChildren<QWidget *>(QStringLiteral("factList")))
                            if (facts->height() < facts->heightForWidth(facts->width()))
                                return 69;
                        grab().save(QDir(root).filePath(QStringLiteral("diagnostics-section-%1.png").arg(n)));
                    }
                    navigation->setCurrentIndex(0);
                    events(240);
                    auto tabBar = navigation->navigation();
                    const QPoint point = tabBar->tabArea(2).center();
                    QHelpEvent help(QEvent::ToolTip, point, tabBar->mapToGlobal(point));
                    QApplication::sendEvent(tabBar, &help);
                    events(60);
                    bool customTip = false;
                    for (auto popup : QApplication::topLevelWidgets())
                        if (popup->objectName() == QStringLiteral("projectTooltip") && popup->isVisible())
                        {
                            customTip = true;
                            popup->grab().save(
                                QDir(root).filePath(QStringLiteral("diagnostics-tab-tooltip.png")));
                            popup->hide();
                        }
                    if (!customTip)
                        return 103;
                }
                if (page == 2 || page == 3)
                {
                    for (auto table : m_pages->currentWidget()->findChildren<QTreeWidget *>())
                        if (table->topLevelItemCount())
                        {
                            table->topLevelItem(0)->setSelected(true);
                            break;
                        }
                }
                if (page == 2)
                {
                    for (auto table : m_pages->currentWidget()->findChildren<QTreeWidget *>())
                        if (table->topLevelItemCount())
                        {
                            auto item = table->topLevelItem(0);
                            table->scrollToItem(item);
                            events(40);
                            const QPoint point(table->visualItemRect(item).left() + 40,
                                               table->visualItemRect(item).center().y());
                            const QString before = table->indexAt(point).data().toString();
                            QMouseEvent press(QEvent::MouseButtonPress, point, Qt::LeftButton, Qt::LeftButton,
                                              Qt::NoModifier);
                            QApplication::sendEvent(table->viewport(), &press);
                            QMouseEvent release(QEvent::MouseButtonRelease, point, Qt::LeftButton,
                                                Qt::NoButton, Qt::NoModifier);
                            QApplication::sendEvent(table->viewport(), &release);
                            QMouseEvent doubleClick(QEvent::MouseButtonDblClick, point, Qt::LeftButton,
                                                    Qt::LeftButton, Qt::NoModifier);
                            QApplication::sendEvent(table->viewport(), &doubleClick);
                            events(60);
                            for (auto editor : table->findChildren<QLineEdit *>())
                                if (editor->isVisible())
                                    return 82;
                            if (QApplication::clipboard()->text() != before)
                                return 83;
                            QKeyEvent copyEvent(QEvent::KeyPress, Qt::Key_C, Qt::ControlModifier);
                            QApplication::sendEvent(table, &copyEvent);
                            if (QApplication::clipboard()->text() != before)
                                return 88;
                            ++cellChecks;
                            break;
                        }
                }
                for (auto box : m_pages->currentWidget()->findChildren<QCheckBox *>())
                    if (auto toggle = dynamic_cast<DrpSwitch *>(box))
                    {
                        if (toggle->isAnimating())
                            return 101;
                    }
                events(340);
                if (!grab().save(
                        QDir(root).filePath(QString::fromLatin1(names[page]) + QStringLiteral(".png"))))
                    return 53;
            }
            if (auto bar = findChild<QWidget *>(QStringLiteral("customTitleBar")))
            {
                for (auto button : bar->findChildren<QToolButton *>())
                    if (button->isVisible() && !button->toolTip().isEmpty())
                    {
                        QHelpEvent help(QEvent::ToolTip, button->rect().center(),
                                        button->mapToGlobal(button->rect().center()));
                        QApplication::sendEvent(button, &help);
                        events(60);
                        for (auto popup : QApplication::topLevelWidgets())
                            if (popup->objectName() == QStringLiteral("projectTooltip"))
                            {
                                if (!frameGeometry().contains(popup->frameGeometry()))
                                    return 84;
                                popup->grab().save(QDir(root).filePath(QStringLiteral("tooltip.png")));
                                popup->hide();
                            }
                        break;
                    }
            }
            expert(3);
            events(80);
            m_additional = true;
            expert(0);
            events(80);
            if (auto picker =
                    m_pages->currentWidget()->findChild<QPushButton *>(QStringLiteral("driverFieldPicker")))
            {
                QTimer::singleShot(100, this,
                                   [root]()
                                   {
                                       for (auto popup : QApplication::topLevelWidgets())
                                           if (popup->objectName() == QStringLiteral("driverFieldPanel"))
                                           {
                                               popup->grab().save(
                                                   QDir(root).filePath(QStringLiteral("driver-fields.png")));
                                               if (auto dialog = qobject_cast<QDialog *>(popup))
                                                   dialog->reject();
                                           }
                                   });
                picker->click();
            }
            m_additional = false;
            QTimer::singleShot(
                100, this,
                [this, root]()
                {
                    for (QWidget *widget : QApplication::topLevelWidgets())
                        if (auto dialog = qobject_cast<QDialog *>(widget))
                            if (dialog->findChild<QPlainTextEdit *>(QStringLiteral("bugDescription")))
                            {
                                dialog->grab().save(QDir(root).filePath(QStringLiteral("bug-report.png")));
                                dialog->reject();
                            }
                });
            reportDialog();
            expert(0);
            tools();
            events(300);
            grab().save(QDir(root).filePath(QStringLiteral("tools.png")));
            for (auto tool : m_tools->findChildren<QToolButton *>())
                if (tool->objectName() == QStringLiteral("toolsDrawerRow") && tool->isEnabled())
                {
                    const QImage before = tool->grab().toImage();
                    tool->setAttribute(Qt::WA_UnderMouse, true);
                    QEvent enter(QEvent::Enter);
                    QApplication::sendEvent(tool, &enter);
                    events(80);
                    if (tool->grab().toImage() == before)
                        return 151;
                    grab().save(QDir(root).filePath(QStringLiteral("tools-hover.png")));
                    tool->setAttribute(Qt::WA_UnderMouse, false);
                    QEvent leave(QEvent::Leave);
                    QApplication::sendEvent(tool, &leave);
                    break;
                }
            m_tools->closeDrawer();
            events(300);
            if (findChild<QWidget *>(QStringLiteral("driverTree")) ||
                findChild<QWidget *>(QStringLiteral("driverWorkspace")))
                return 54;
            if (first >= 0)
            {
                auto detail = detailDialog(first);
                detail->setAttribute(Qt::WA_DontShowOnScreen);
                detail->show();
                events(80);
                detail->grab().save(QDir(root).filePath(QStringLiteral("driver-information.png")));
                // The information of a device never opens empty while its library version is known.
                const auto told = m_catalog->entry(first);
                const int offered = offeredCandidate(told);
                bool version = offered < 0 || told.candidates[offered].version.isEmpty();
                for (auto label : detail->findChildren<QLabel *>())
                    version = version || label->text().contains(told.candidates[offered].version);
                if (!version)
                    return 225;
                delete detail;
            }
            DrpTransferDialog transfers(m_library, neededPackages(), m_arabic, this);
            transfers.setAttribute(Qt::WA_DontShowOnScreen);
            transfers.show();
            events(80);
            transfers.grab().save(QDir(root).filePath(QStringLiteral("downloads.png")));
            auto check = transfers.findChild<QPushButton *>(QStringLiteral("checkTransferUpdates"));
            auto transferWorker = transfers.findChild<OnlineWorker *>();
            if (!check || !check->property("projectAction").toBool() || !transferWorker)
                return 94;
            check->click();
            events(80);
            if (check->isEnabled())
                return 95;
            transfers.grab().save(QDir(root).filePath(QStringLiteral("downloads-checking.png")));
            transferWorker->error = QStringLiteral("Preview network failure — no network request was made.");
            QMetaObject::invokeMethod(transferWorker, "finished", Qt::DirectConnection);
            events(80);
            if (!check->isEnabled())
                return 96;
            auto transferStatus = transfers.findChild<QLabel *>(QStringLiteral("transferStatus"));
            if (!transferStatus ||
                transferStatus->property("transferState").toString() != QStringLiteral("error"))
                return 97;
            transfers.grab().save(QDir(root).filePath(QStringLiteral("downloads-error-preview.png")));
            transferWorker->error.clear();
            QMetaObject::invokeMethod(transferWorker, "finished", Qt::DirectConnection);
            events(80);
            if (transferStatus->property("transferState").toString() != QStringLiteral("ready"))
                return 98;
            transfers.grab().save(QDir(root).filePath(QStringLiteral("downloads-ready.png")));
            if (auto records = transfers.findChild<QTreeWidget *>())
            {
                if (records->topLevelItemCount())
                {
                    auto row = records->topLevelItem(0);
                    const auto original = row->checkState(0);
                    for (int side = 0; side < 2; ++side)
                    {
                        const QPoint point(side ? 65 : records->viewport()->width() - 24,
                                           records->visualItemRect(row).center().y());
                        QMouseEvent press(QEvent::MouseButtonPress, point, Qt::LeftButton, Qt::LeftButton,
                                          Qt::NoModifier);
                        QApplication::sendEvent(records->viewport(), &press);
                        events(30);
                        if (row->checkState(0) !=
                            (side ? original : (original == Qt::Checked ? Qt::Unchecked : Qt::Checked)))
                            return 102;
                    }
                    records->viewport()->update();
                    events(30);
                    transfers.grab().save(QDir(root).filePath(QStringLiteral("downloads-full-row.png")));
                }
            }
            if (!transfers.previewPauseCycle(root))
                return 100;
            transfers.close();
            if (first >= 0)
            {
                m_showInstalled = true;
                m_expanded.insert(m_catalog->entryRef(first).device.instanceId);
                expert(0);
                events(100);
                auto group =
                    m_pages->currentWidget()->findChild<QCheckBox *>(QStringLiteral("driverGroupToggle"));
                if (!group || !group->isEnabled())
                    return 108;
                QWidget *originalPage = m_pages->currentWidget();
                int modelNotices = 0;
                const auto notice =
                    connect(m_catalog, &DriverCatalog::changed, this, [&modelNotices]() { ++modelNotices; });
                QElapsedTimer batchClock;
                batchClock.start();
                for (int cycle = 0; cycle < 12; ++cycle)
                {
                    group->click();
                    if (group->checkState() != Qt::Checked ||
                        m_catalog->selectedDrivers() + m_remote.size() == 0 ||
                        m_pages->currentWidget() != originalPage)
                        return 109;
                    group->click();
                    if (group->checkState() != Qt::Unchecked ||
                        m_catalog->selectedDrivers() + m_remote.size() != 0 ||
                        m_pages->currentWidget() != originalPage)
                        return 110;
                }
                disconnect(notice);
                if (modelNotices != 0)
                    return 111;
                int available = 0, firstAvailable = -1;
                for (const auto &value : group->property("groupRows").toList())
                    if (groupCandidate(m_catalog, value.toInt()) >= 0)
                    {
                        ++available;
                        if (firstAvailable < 0)
                            firstAvailable = value.toInt();
                    }
                if (available > 1)
                {
                    setDriver(firstAvailable, true);
                    if (group->checkState() != Qt::PartiallyChecked)
                        return 112;
                    group->click();
                    if (group->checkState() != Qt::Checked)
                        return 113;
                    group->click();
                    if (group->checkState() != Qt::Unchecked)
                        return 114;
                }
                QFile groupProof(QDir(root).filePath(QStringLiteral("group-selection-checks.json")));
                if (groupProof.open(QIODevice::WriteOnly))
                {
                    QJsonObject check;
                    check.insert(QStringLiteral("selectClearCycles"), 12);
                    check.insert(QStringLiteral("perRowModelNotifications"), modelNotices);
                    check.insert(QStringLiteral("pageRebuilt"), false);
                    check.insert(QStringLiteral("availableRows"), available);
                    check.insert(QStringLiteral("elapsedMs"), double(batchClock.elapsed()));
                    groupProof.write(QJsonDocument(check).toJson());
                }

                const QString key = m_catalog->entryRef(first).device.instanceId;
                for (auto button : m_pages->currentWidget()->findChildren<QAbstractButton *>(
                         QStringLiteral("driverChevron")))
                    if (button->property("driverKey").toString() == key)
                    {
                        button->click();
                        events(250);
                        if (m_expanded.contains(key))
                            return 85;
                        button->click();
                        auto panel = dynamic_cast<DriverAlternatives *>(
                            button->parentWidget()->parentWidget()->findChild<QWidget *>(
                                QStringLiteral("driverAlternatives")));
                        if (!panel)
                            return 121;
                        int previousHeight = panel->height();
                        const QPoint anchor = button->pos();
                        for (int frame = 0; frame < 12; ++frame)
                        {
                            events(20);
                            if (panel->height() < previousHeight || button->pos() != anchor)
                            {
                                QJsonObject failure;
                                failure.insert(QStringLiteral("frame"), frame);
                                failure.insert(QStringLiteral("height"), panel->height());
                                failure.insert(QStringLiteral("previousHeight"), previousHeight);
                                failure.insert(QStringLiteral("width"), panel->width());
                                failure.insert(QStringLiteral("headerMoved"), button->pos() != anchor);
                                failure.insert(QStringLiteral("beforeX"), anchor.x());
                                failure.insert(QStringLiteral("beforeY"), anchor.y());
                                failure.insert(QStringLiteral("afterX"), button->pos().x());
                                failure.insert(QStringLiteral("afterY"), button->pos().y());
                                QFile diagnostic(
                                    QDir(root).filePath(QStringLiteral("expansion-failure.json")));
                                if (diagnostic.open(QIODevice::WriteOnly))
                                    diagnostic.write(QJsonDocument(failure).toJson());
                                return 122;
                            }
                            previousHeight = panel->height();
                        }
                        grab().save(QDir(root).filePath(QStringLiteral("driver-expanding.png")));
                        auto stableRow = button->parentWidget();
                        const auto stableLabels = stableRow->findChildren<QLabel *>();
                        QVector<QRect> anchors;
                        for (auto label : stableLabels)
                            anchors << label->geometry();
                        const int stableHeight = stableRow->height();
                        button->click();
                        int closingHeight = panel->height();
                        for (int frame = 0; frame < 12; ++frame)
                        {
                            events(20);
                            if (panel->height() > closingHeight || stableRow->height() != stableHeight)
                                return 152;
                            for (int n = 0; n < stableLabels.size(); ++n)
                                if (stableLabels[n]->geometry() != anchors[n])
                                    return 153;
                            closingHeight = panel->height();
                        }
                        button->click();
                        events(250);
                        for (int reversal = 0; reversal < 6; ++reversal)
                        {
                            button->click();
                            events(35);
                        }
                        events(250);
                        if (!m_expanded.contains(key))
                            return 86;
                        ++expansionChecks;
                        break;
                    }
                QVector<QAbstractButton *> versions;
                for (auto tick : m_pages->currentWidget()->findChildren<QAbstractButton *>())
                    if (tick->property("driverRowIndex").isValid() &&
                        tick->property("driverRowIndex").toInt() == first &&
                        tick->property("driverCandidateIndex").toInt() > 0 && tick->isEnabled())
                        versions << tick;
                if (versions.size() > 1)
                {
                    versions[1]->setChecked(true);
                    versions[0]->setChecked(true);
                    for (auto tick : versions)
                        if (tick->parentWidget()->property("selectedDriver").toBool() != tick->isChecked())
                            return 91;
                    setDriver(first, false);
                }
                for (auto shownVersions : m_pages->currentWidget()->findChildren<QWidget *>(QStringLiteral("driverAlternatives")))
                    if (shownVersions->isVisible() && shownVersions->height() > 60)
                    {
                        m_pages->currentWidget()->findChild<QScrollArea *>()->ensureWidgetVisible(shownVersions, 0, 90);
                        events(60);
                        break;
                    }
                grab().save(QDir(root).filePath(QStringLiteral("driver-alternatives.png")));
                m_showInstalled = false;
                m_expanded.clear();
            }
            if (first >= 0)
            {
                // The bar under the list appears with the selection, and the review shows the same items.
                m_driverFilter = -1;
                expert(0);
                int pick = -1;
                for (int i = 0; i < m_catalog->size() && pick < 0; ++i)
                    if (groupCandidate(m_catalog, i) >= 0)
                        pick = i;
                setDriver(pick < 0 ? first : pick, true);
                events(80);
                auto bar = m_pages->currentWidget()->findChild<QWidget *>(QStringLiteral("selectionBar"));
                if (pick >= 0 && (m_catalog->selectedDrivers() + m_remote.size() == 0 || !bar || !bar->isVisible()))
                    return 211;
                if (auto all = m_pages->currentWidget()->findChild<QCheckBox *>(QStringLiteral("driverGroupToggle")))
                    for (auto tick : m_pages->currentWidget()->findChildren<QCheckBox *>())
                        if (tick->property("driverRowIndex").isValid() && tick->isVisible() &&
                            qAbs(tick->mapToGlobal(tick->rect().center()).x() - all->mapToGlobal(all->rect().center()).x()) > 2)
                            return 215;
                grab().save(QDir(root).filePath(QStringLiteral("drivers-selected.png")));
                QSet<QString> sample;
                if (!m_programs.isEmpty())
                    sample.insert(m_programs.first().id);
                reviewSelection(true, sample, true, QDir(root).filePath(QStringLiteral("install-review.png")));
                setDriver(pick < 0 ? first : pick, false);
                m_programSelection.clear();
                updateCounts();
                if (bar && bar->isVisible())
                    return 212;
                // One choice for the whole list and one for each state that has devices.
                auto stateChip = [this](int state) -> QAbstractButton *
                {
                    for (auto chip : m_pages->currentWidget()->findChildren<QAbstractButton *>(QStringLiteral("filterChip")))
                        if (chip->property("driverGroup").toInt() == state)
                            return chip;
                    return 0;
                };
                for (int state = -1; state < DriverGroups; ++state)
                    if ((stateChip(state) != 0) != (state < 0 || !driverGroups()[state].isEmpty()))
                        return 213;
                // Devices with nothing newer follow the updates under their own title.
                const bool installedShown = m_showInstalled;
                m_showInstalled = true;
                expert(0);
                events(120);
                QWidget *settled = 0;
                for (auto part : m_pages->currentWidget()->findChildren<QWidget *>(QStringLiteral("drpGroup")))
                    if (part->property("settledDrivers").toBool())
                        settled = part;
                const auto parts = driverGroups();
                if (!parts[CurrentGroup].isEmpty() && !(parts[UpdateGroup].isEmpty() && parts[MissingGroup].isEmpty() && parts[ProblemGroup].isEmpty()))
                {
                    if (!settled)
                        return 237;
                    for (auto pill : m_pages->currentWidget()->findChildren<QAbstractButton *>(QStringLiteral("driverGroupToggle")))
                        for (const QVariant &row : pill->property("groupRows").toList())
                            if (parts[CurrentGroup].contains(row.toInt()) !=
                                (pill->mapToGlobal(QPoint()).y() > settled->mapToGlobal(QPoint()).y()))
                                return 237;
                    auto list = m_pages->currentWidget()->findChild<QScrollArea *>();
                    list->verticalScrollBar()->setValue(settled->mapTo(list->widget(), QPoint()).y() - 90);
                    events(60);
                    grab().save(QDir(root).filePath(QStringLiteral("drivers-settled.png")));
                }
                // The whole table of programs opens inside the page and closes again.
                expert(2);
                events(120);
                if (auto toggle = m_pages->currentWidget()->findChild<QPushButton *>(QStringLiteral("allInstalledPrograms")))
                {
                    auto table = m_pages->currentWidget()->findChild<QTreeWidget *>(QStringLiteral("installedPrograms"));
                    const int few = table->height();
                    toggle->click();
                    events(60);
                    if (table->height() <= few || table->verticalScrollBar()->maximum() > 0)
                        return 238;
                    toggle->click();
                    events(60);
                    if (table->height() != few || table->verticalScrollBar()->maximum() > 0)
                        return 238;
                }
                m_showInstalled = installedShown;
                expert(0);
                events(60);
                if (stateChip(UpdateGroup))
                    stateChip(UpdateGroup)->click();
                events(120);
                if (m_driverFilter != (driverGroups()[UpdateGroup].isEmpty() ? -1 : UpdateGroup))
                    return 214;
                grab().save(QDir(root).filePath(QStringLiteral("drivers-filtered.png")));
                m_driverFilter = -1;
                expert(0);
                events(60);
                // Choosing a device type leaves only its card.
                const auto types = m_pages->currentWidget()->findChildren<QAbstractButton *>(QStringLiteral("kindTile"));
                if (types.size() < 2)
                    return 220;
                // They stand in one row. The pointed one opens and stays under the pointer while the one before it closes.
                auto inRow = [&types]()
                {
                    for (auto tile : types)
                        if (tile->y() || tile->width() < KindTile::Least || !tile->parentWidget()->rect().contains(tile->geometry()))
                            return false;
                    return true;
                };
                if (!inRow())
                    return 239;
                for (int at : {0, 1})
                {
                    const QPoint pointer = types[at]->geometry().center();
                    if (at)
                    {
                        QEvent leave(QEvent::Leave);
                        QApplication::sendEvent(types[at - 1], &leave);
                    }
                    QEvent enter(QEvent::Enter);
                    QApplication::sendEvent(types[at], &enter);
                    for (int frame = 0; frame < 30; ++frame)
                    {
                        events(12);
                        if (!inRow() || !types[at]->geometry().contains(pointer))
                            return 239;
                    }
                    if (!static_cast<KindTile *>(types[at])->isOpen() || static_cast<KindTile *>(types[at])->isCut() ||
                        (at && static_cast<KindTile *>(types[0])->isOpen()))
                        return 239;
                }
                m_pages->currentWidget()->findChild<QScrollArea *>()->verticalScrollBar()->setValue(0);
                events(60);
                grab().save(QDir(root).filePath(QStringLiteral("drivers-type-open.png")));
                types[1]->click();
                events(120);
                if (m_deviceFilter < 0 || m_pages->currentWidget()->findChildren<QWidget *>(QStringLiteral("groupCard")).size() != 1)
                    return 221;
                grab().save(QDir(root).filePath(QStringLiteral("drivers-one-type.png")));
                // The same tile brings the whole list back.
                for (auto tile : m_pages->currentWidget()->findChildren<QAbstractButton *>(QStringLiteral("kindTile")))
                    if (tile->isChecked())
                    {
                        tile->click();
                        break;
                    }
                events(120);
                if (m_deviceFilter >= 0)
                    return 239;
                m_deviceFilter = -1;
                // The smallest window still shows every device name.
                const QSize full = size();
                resize(minimumSize());
                expert(0);
                events(200);
                for (auto label : m_pages->currentWidget()->findChildren<QLabel *>(QStringLiteral("body")))
                    if (label->isVisible() && label->width() < 60 && label->parentWidget()->objectName() == QStringLiteral("driverChoiceRow"))
                        return 216;
                grab().save(QDir(root).filePath(QStringLiteral("drivers-smallest.png")));
                for (int page : {0, 1, 2, 4, 5})
                {
                    expert(page);
                    events(120);
                    auto area = m_pages->currentWidget()->findChild<QScrollArea *>();
                    if (area && area->horizontalScrollBar()->maximum() > 0)
                    {
                        // Names the widest parts, so the cause is known without another run.
                        QStringList wide;
                        for (auto part : area->widget()->findChildren<QWidget *>())
                            if (part->isVisible() && part->minimumSizeHint().width() > 420)
                                wide << part->objectName() + QLatin1Char(' ') + QString::number(part->minimumSizeHint().width());
                        QFile report(QDir(root).filePath(QStringLiteral("overflow.txt")));
                        if (report.open(QIODevice::WriteOnly))
                            report.write(QStringLiteral("page %1 viewport %2 body %3\n%4")
                                             .arg(page).arg(area->viewport()->width()).arg(area->widget()->width())
                                             .arg(wide.join(QLatin1Char('\n'))).toUtf8());
                        grab().save(QDir(root).filePath(QStringLiteral("overflow.png")));
                        return 217;
                    }
                    // A card starts right under its title and never floats in spare room.
                    if (area)
                        for (auto card : area->widget()->findChildren<QWidget *>(QStringLiteral("groupCard")))
                        {
                            int above = -1;
                            for (auto part : card->parentWidget()->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
                                if (part != card && part->isVisible() && part->geometry().bottom() < card->y())
                                    above = qMax(above, part->geometry().bottom());
                            if (above >= 0 && card->y() - above > 30)
                                return 223;
                        }
                }
                expert(2);
                events(120);
                for (auto table : m_pages->currentWidget()->findChildren<QTreeWidget *>())
                    if (!table->selectedItems().isEmpty())
                        return 227;
                // Nothing stays in place: the header and the tabs leave with the rest of the page.
                for (int page = 0; page < 7; ++page)
                {
                    expert(page);
                    events(200);
                    const auto areas = m_pages->currentWidget()->findChildren<QScrollArea *>();
                    auto hero = m_pages->currentWidget()->findChild<QWidget *>(QStringLiteral("pageHero"));
                    if (page == 6)
                        hero = m_pages->currentWidget()->findChild<QWidget *>(QStringLiteral("developerSignature"));
                    if (areas.size() != 1 || !hero || !areas[0]->widget()->isAncestorOf(hero))
                        return 224;
                    auto bar = areas[0]->verticalScrollBar();
                    const int before = hero->mapTo(areas[0]->viewport(), QPoint(0, hero->height())).y();
                    bar->setValue(bar->maximum());
                    events(60);
                    const int bottom = hero->mapTo(areas[0]->viewport(), QPoint(0, hero->height())).y();
                    if (bottom > qMax(0, before - bar->maximum()))
                        return 224;
                    grab().save(QDir(root).filePath(QStringLiteral("scrolled-%1.png").arg(page)));
                    bar->setValue(0);
                }
                expert(1);
                events(120);
                grab().save(QDir(root).filePath(QStringLiteral("software-smallest.png")));
                m_root->setCurrentWidget(m_loading);
                events(120);
                grab().save(QDir(root).filePath(QStringLiteral("opening-smallest.png")));
                resize(full);
                expert(0);
                events(120);
            }
            m_resultNames = QStringList()
                            << t("Layout preview — no installation started", "معاينة الشكل — لم يبدأ تثبيت");
            m_resultRows.clear();
            m_resultRows.insert(QStringLiteral("preview"), 0);
            m_resultStates.clear();
            installationPage();
            m_clock->stop();
            m_installBar->setRange(0, 100);
            m_installBar->setValue(0);
            m_installText->setText(t("Interface preview only. No installation was performed.",
                                     "معاينة الواجهة فقط. لم يُنفّذ أي تثبيت."));
            events(80);
            grab().save(QDir(root).filePath(QStringLiteral("installation-preview.png")));
            m_resultFailed = false;
            m_error.clear();
            finalPage();
            events(80);
            grab().save(QDir(root).filePath(QStringLiteral("result-preview.png")));
            m_restoreFailed=true;m_resultFailed=true;
            m_error=t("Preview: Windows could not create the required restore point. No driver was installed. (Windows 1058)","معاينة: تعذّر إنشاء نقطة الاستعادة المطلوبة. لم يُثبّت أي تعريف. (ويندوز 1058)");
            finalPage();events(80);
            QList<QPushButton*> resultButtons;for(auto b:m_final->findChildren<QPushButton*>())if(b->property("resultAction").toBool())resultButtons.append(b);
            if(resultButtons.size()!=2 || resultButtons[0]->height()!=52 || resultButtons[1]->height()!=52 || qAbs(resultButtons[0]->width()-resultButtons[1]->width())>1)return 160;
            grab().save(QDir(root).filePath(QStringLiteral("result-restore-failure-preview.png")));
            m_restoreFailed=false;m_resultFailed=false;m_error.clear();
        }
    }
    if (dragChecks < combinations || cellChecks < combinations || expansionChecks < combinations)
        return 89;
    QFile proof(QDir(folder).filePath(QStringLiteral("ui-behavior-checks.json")));
    if (proof.open(QIODevice::WriteOnly))
    {
        QJsonObject report;
        report.insert(QStringLiteral("nativeThumbDrags"), dragChecks);
        report.insert(QStringLiteral("copiedCellValues"), cellChecks);
        report.insert(QStringLiteral("driverExpansionCycles"), expansionChecks);
        report.insert(QStringLiteral("nativeFrameRoundTrips"), nativeFrameChecks);
        report.insert(QStringLiteral("referenceOnlyRows"),
                      findChildren<QWidget *>(QStringLiteral("referenceDriverPlaceholder")).size());
        report.insert(QStringLiteral("popupLanguagesChecked"), localeChecks.size());
        report.insert(QStringLiteral("installationRequested"), false);
        proof.write(QJsonDocument(report).toJson());
    }
    return 0;
}

// A copy of an original library from the first question to the page of the drivers, by the real buttons.
int DriverPackShell::captureCleaning(const QString &folder)
{
    QDir().mkpath(folder);
    if (!QFileInfo(QDir(m_library).filePath(QStringLiteral("cleaning-test-copy.txt"))).exists())
        return 270; // Never on a library that was not made for this test.
    auto until = [](std::function<bool()> reached, int milliseconds)
    {
        QElapsedTimer clock;
        clock.start();
        while (!reached() && clock.elapsed() < milliseconds)
            QApplication::processEvents(QEventLoop::AllEvents, 10);
        return reached();
    };
    setProperty("pageMotion", true);
    QElapsedTimer clock;
    clock.start();
    QByteArray times;
    beginScan();
    if (!until([this]() { return m_askingClutter; }, 30000))
        return 271;
    times += "question " + QByteArray::number(clock.restart()) + " ms, files " + QByteArray::number(m_clutter.size()) + ", kept strangers " +
             m_strangers.join(QStringLiteral("; ")).toUtf8() + "\n";
    until([]() { return false; }, 100);
    grab().save(QDir(folder).filePath(QStringLiteral("question.png")));
    clutterDialog(QDir(folder).filePath(QStringLiteral("list.png")));
    clock.restart();
    m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery")).at(0)->click();
    until([]() { return false; }, 300);
    grab().save(QDir(folder).filePath(QStringLiteral("cleaning.png")));
    if (!until([this]() { return !m_cleaning; }, 90000))
        return 272;
    times += "cleaning " + QByteArray::number(clock.restart()) + " ms\n";
    if (!until([this]() { return m_root->currentWidget() == m_expert && !findChild<QWidget *>(QStringLiteral("openingMove")); }, 60000))
    {
        grab().save(QDir(folder).filePath(QStringLiteral("stopped.png")));
        return 273;
    }
    times += "scan and opening " + QByteArray::number(clock.restart()) + " ms\n";
    grab().save(QDir(folder).filePath(QStringLiteral("after.png")));
    QFile report(QDir(folder).filePath(QStringLiteral("cleaning.txt")));
    if (report.open(QIODevice::WriteOnly))
        report.write(times);
    return 0;
}
// The way from the opening scene into the program, step by step and also once at its own speed.
int DriverPackShell::captureOpening(const QString &folder)
{
    auto wait = [](int milliseconds)
    {
        QElapsedTimer clock;
        clock.start();
        while (clock.elapsed() < milliseconds)
            QApplication::processEvents(QEventLoop::AllEvents, 10);
    };
    setProperty("pageMotion", true);
    for (const QString &language : {QStringLiteral("arabic"), QStringLiteral("english")})
    {
        applyLanguage(language);
        for (const QString &look : {QStringLiteral("light"), QStringLiteral("dark"), QStringLiteral("modern"), QStringLiteral("modern-dark")})
        {
            m_themeMode = look;
            appearance();
            m_page = 0;
            m_root->setCurrentWidget(m_loading);
            refreshChrome();
            presentOpening();
            wait(450);
            const QString name = QDir(folder).filePath(language.left(2) + QLatin1Char('-') + look + QStringLiteral("-%1.png"));
            grab().save(name.arg(0));
            int ready = 0;
            const auto counting = connect(this, &DriverPackShell::workspaceReady, this, [&ready]() { ++ready; });
            enterWorkspace();
            auto move = static_cast<OpeningMove *>(findChild<QWidget *>(QStringLiteral("openingMove")));
            if (!move)
                return 260;
            for (int i = 0; i < 100 && move->movement()->state() != QAbstractAnimation::Running; ++i)
                wait(5);
            move->movement()->pause();
            int step = 0;
            for (int at : {0, 120, 240, 360, 470})
            {
                move->movement()->setCurrentTime(at);
                move->grab().save(name.arg(++step));
            }
            QPointer<QWidget> alive(move);
            move->movement()->resume();
            wait(400);
            // What the movement ends with is the page itself.
            if (alive || ready != 1 || m_root->currentWidget() != m_expert)
                return 261;
            disconnect(counting);
            grab().save(name.arg(9));
        }
    }
    // The whole opening as somebody sees it, with its own times.
    m_root->setCurrentWidget(m_loading);
    m_openingClock.start();
    bool arrived = false;
    connect(this, &DriverPackShell::workspaceReady, this, [&arrived]() { arrived = true; });
    finishOpening();
    QElapsedTimer clock;
    clock.start();
    while (!arrived && clock.elapsed() < 6000)
        wait(5);
    if (!arrived || m_root->currentWidget() != m_expert)
        return 262;
    QFile report(QDir(folder).filePath(QStringLiteral("opening.txt")));
    if (report.open(QIODevice::WriteOnly))
        report.write(QByteArray("result and movement: ") + QByteArray::number(clock.elapsed()) + " ms\n");
    return 0;
}
int DriverPackShell::gallery(const QString &folder) {
    if(!m_demo||!m_capture||qgetenv("DRIVERPACK_MODERN_TEST_SETTINGS").isEmpty())return 50;
    setAttribute(Qt::WA_DontShowOnScreen);resize(1360,850);show();m_initial=false;m_model=QStringLiteral("Demo workstation");m_hardwareData=galleryHardware();
    sdiomodern::Snapshot demo;demo.generation=1;demo.sourceRevision=L"UI demonstration only";demo.capabilities.nativeCore=true;demo.capabilities.matching=true;demo.capabilities.localInstall=true;
    for(int n=0;n<3;++n){sdiomodern::Device device;device.instanceId=(QStringLiteral("DEMO\\DEVICE_%1").arg(n)).toStdWString();device.name=(n==0?QStringLiteral("Sample graphics adapter"):n==1?QStringLiteral("Sample network adapter"):QStringLiteral("Sample audio device")).toStdWString();device.manufacturer=L"Sample hardware vendor";device.category=n==0?L"Display":n==1?L"Net":L"Media";device.hasInstalledDriver=true;device.installed.version=L"1.0.0";device.installed.provider=L"Sample vendor";device.hardwareIds.push_back(device.instanceId);sdiomodern::Candidate candidate;candidate.token=100+n;candidate.version=L"2.0.0";candidate.date=L"2026-01-01";candidate.provider=L"Sample vendor";candidate.hardwareId=device.instanceId;candidate.packageName=L"Sample-package.7z";candidate.packagePath=L"Sample-package.7z";candidate.inf=L"sample.inf";candidate.section=L"DemoInstall.NT";candidate.valid=true;candidate.local=true;candidate.recommended=true;candidate.statusBits=0x30;candidate.originalOrder=0;device.candidates.push_back(candidate);demo.devices.push_back(device);}
    m_catalog->replaceNative(demo);m_catalog->setSelected(0,true);loadSoftware();
    auto snap=[&](const QString &path){static_cast<TitleBar *>(m_header)->setStatus(QStringLiteral("DEMO"));events(180);return grab().save(path);};
    const QList<QPair<QString,QString>> looks{{QStringLiteral("english"),QStringLiteral("modern")},{QStringLiteral("arabic"),QStringLiteral("modern-dark")},{QStringLiteral("english"),QStringLiteral("light")},{QStringLiteral("arabic"),QStringLiteral("dark")}};
    for(const auto &look:looks) {
        const QString lang=look.first,mode=look.second;applyLanguage(lang);m_themeMode=mode;appearance();m_model=QStringLiteral("Demo workstation");
        const QString root=QDir(folder).filePath((lang==QStringLiteral("arabic")?QStringLiteral("ar-"):QStringLiteral("en-"))+mode);QDir().mkpath(root);
        m_root->setCurrentWidget(m_loading);refreshChrome();presentOpening();events(450);snap(QDir(root).filePath(QStringLiteral("01-start.png")));
        const QStringList names={QStringLiteral("02-drivers.png"),QStringLiteral("03-software.png"),QStringLiteral("04-security.png"),QStringLiteral("05-diagnostics.png"),QStringLiteral("06-offline.png"),QStringLiteral("07-settings.png"),QStringLiteral("08-about.png")};
        for(int page=0;page<7;++page){expert(page);events(400);snap(QDir(root).filePath(names[page]));}
        expert(0);tools();events(300);snap(QDir(root).filePath(QStringLiteral("09-tools.png")));m_tools->closeDrawer();events(300);
        QTimer::singleShot(400,this,[root](){for(auto widget:QApplication::topLevelWidgets())if(widget->objectName()==QStringLiteral("activityLogDialog")){widget->grab().save(QDir(root).filePath(QStringLiteral("10-activity-log.png")));if(auto dialog=qobject_cast<QDialog *>(widget))dialog->reject();}});logDialog();
        DrpTransferDialog transfer(m_library,neededPackages(),m_arabic,this);transfer.show();events(250);transfer.grab().save(QDir(root).filePath(QStringLiteral("11-downloads.png")));transfer.reject();
        m_resultNames=QStringList()<<t("Sample network driver — preview","تعريف شبكة توضيحي — معاينة");m_resultRows.clear();m_resultRows.insert(QStringLiteral("sample"),0);m_resultStates.clear();installationPage();m_clock->stop();m_installBar->setRange(0,100);m_installBar->setValue(45);events(1000);m_installText->setText(t("Interface preview only. No installation was performed.","معاينة الواجهة فقط. لم يُنفّذ أي تثبيت."));snap(QDir(root).filePath(QStringLiteral("12-installation-preview.png")));
    }
    return 0;
}
// Every page with its real content: no empty scrolling after its end, and a light step for the moving menu.
int DriverPackShell::capturePages(const QString &folder, const QByteArray &part)
{
    // One window size for each part, so the four run side by side.
    const bool more = part.endsWith("more"), least = part.endsWith("least");
    auto wait = [](int milliseconds)
    {
        QEventLoop loop;
        QTimer::singleShot(milliseconds, &loop, SLOT(quit()));
        loop.exec();
    };
    QStringList problems;
    QJsonObject costs;
    // The space between the last thing on a page and its end.
    auto tail = [this]()
    {
        auto area = m_pages->currentWidget()->findChild<QScrollArea *>(QStringLiteral("drpPageScroll"));
        if (!area || area->verticalScrollBar()->maximum() <= 0)
            return 0;
        int last = 0;
        for (auto part : area->widget()->findChildren<QWidget *>())
            if (part->isVisible() && !part->layout() && part->objectName() != QStringLiteral("qt_tabwidget_stackedwidget") &&
                !qobject_cast<QTabWidget *>(part) && !qobject_cast<QStackedWidget *>(part) && part->height() > 0)
                last = qMax(last, part->mapTo(area->widget(), QPoint(0, part->height())).y());
        return area->widget()->height() - last;
    };
    const QSize usual = size();
    refreshHardware();
    expert(3);
    wait(80);
    if (!m_pages->currentWidget()->findChild<QWidget *>(QStringLiteral("contentLoader")))
        problems << QStringLiteral("no sign that the hardware is being read");
    grab().save(QDir(folder).filePath(QStringLiteral("loading.png")));
    const QVector<QSize> extents{more ? QSize(1800, 960) : least ? minimumSize() : part.endsWith("middle") ? QSize(1120, 640) : QSize(1360, 720)};
    if (more || least)
        applyLanguage(QStringLiteral("arabic"));
    for (const QSize &extent : extents)
    {
        resize(extent);
        for (int page = 1; page < 7; ++page)
        {
            QElapsedTimer build;
            build.start();
            expert(page);
            const double built = build.nsecsElapsed() / 1e6;
            wait(120);
            for (int i = 0; page == 3 && i < 100 && m_hardware->isRunning(); ++i)
                wait(200);
            if (page == 3)
            {
                build.start();
                expert(page);
                costs.insert(QStringLiteral("%1 build filled").arg(extent.width()), qRound(build.nsecsElapsed() / 1e5) / 10.);
                wait(150);
            }
            auto tabs = m_pages->currentWidget()->findChild<QTabWidget *>();
            if (page == 3 && !tabs)
                problems << QStringLiteral("%1-3 has no content").arg(extent.width());
            for (int tab = 0; tab < (tabs ? tabs->count() : 1); ++tab)
            {
                if (tabs)
                    tabs->setCurrentIndex(tab);
                wait(120);
                const QString place = QStringLiteral("%1-%2-%3").arg(extent.width()).arg(page).arg(tab);
                const auto judge = [&](const char *when)
                {
                    const int empty = tail();
                    if (empty > 90)
                        problems << place + QStringLiteral(" %1: %2 px of empty scrolling").arg(QLatin1String(when)).arg(empty);
                };
                judge("open");
                QJsonArray steps;
                steps << qRound(built * 10) / 10.;
                const QRect whole = m_pages->geometry();
                for (int step = 1; step <= 8; ++step)
                {
                    QElapsedTimer cost;
                    cost.start();
                    m_pages->setGeometry(whole.adjusted(step % 8 * 20, 0, 0, 0));
                    for (int pass = 0; pass < 3; ++pass)
                        QCoreApplication::sendPostedEvents(0, QEvent::LayoutRequest);
                    const double laid = cost.nsecsElapsed() / 1e6;
                    m_expert->repaint();
                    const double all = cost.nsecsElapsed() / 1e6;
                    steps << qRound(laid * 10) / 10. << qRound(all * 10) / 10.;
                }
                costs.insert(place, steps);
                wait(60);
                judge("after the menu moved");
                // Counted in processor time, so other programs do not disturb it.
                const auto spent = []()
                {
                    FILETIME made, ended, kernel, user;
                    GetThreadTimes(GetCurrentThread(), &made, &ended, &kernel, &user);
                    return (kernel.dwLowDateTime + quint64(kernel.dwHighDateTime) * 4294967296ULL + user.dwLowDateTime +
                            quint64(user.dwHighDateTime) * 4294967296ULL) / 10000.;
                };
                const double before = spent();
                enum { Rounds = 40 };
                for (int step = 1; step <= Rounds; ++step)
                {
                    m_pages->setGeometry(whole.adjusted(step % Rounds * 4, 0, 0, 0));
                    for (int pass = 0; pass < 3; ++pass)
                        QCoreApplication::sendPostedEvents(0, QEvent::LayoutRequest);
                }
                const double average = (spent() - before) / Rounds;
                costs.insert(place + QStringLiteral(" average"), qRound(average * 10) / 10.);
                if (average > 14)
                    problems << place + QStringLiteral(": a step of the menu lays the page out in %1 ms").arg(average, 0, 'f', 1);
                wait(160);
                // At every width a page without tabs comes to rest; the bar must not go on and off for ever.
                for (int step = 1; !tabs && step <= Rounds; ++step)
                {
                    m_pages->setGeometry(whole.adjusted(step % Rounds * 4, 0, 0, 0));
                    wait(8);
                    auto area = m_pages->currentWidget()->findChild<QScrollArea *>(QStringLiteral("drpPageScroll"));
                    if (!area || !area->widget())
                        break;
                    // It may need a moment, but not for ever.
                    QSize rest;
                    int looks = 0;
                    for (int calm = 0; calm < 3 && looks < 30; ++looks)
                    {
                        calm = area->widget()->size() == rest ? calm + 1 : 0;
                        rest = area->widget()->size();
                        wait(4);
                    }
                    if (looks >= 30)
                        problems << place + QStringLiteral(": the page does not come to rest at %1 px").arg(m_pages->width());
                }
                for (auto columns : m_pages->currentWidget()->findChildren<QWidget *>(QStringLiteral("diagnosticCardGrid")))
                    if (columns->isVisible() && !static_cast<CardColumns *>(columns)->isTidy())
                        problems << place + QStringLiteral(": untidy cards");
                for (auto facts : m_pages->currentWidget()->findChildren<QWidget *>(QStringLiteral("factList")))
                    if (facts->isVisible() && facts->height() < facts->heightForWidth(facts->width()))
                        problems << place + QStringLiteral(": cut facts");
                if (auto area = m_pages->currentWidget()->findChild<QScrollArea *>(QStringLiteral("drpPageScroll")))
                {
                    grab().save(QDir(folder).filePath(place + QStringLiteral(".png")));
                    if (area->verticalScrollBar()->maximum() > 0)
                    {
                        area->verticalScrollBar()->setValue(area->verticalScrollBar()->maximum());
                        wait(40);
                        judge("at the end");
                        grab().save(QDir(folder).filePath(place + QStringLiteral("-end.png")));
                        area->verticalScrollBar()->setValue(0);
                    }
                }
            }
        }
    }
    // The menu goes step by step: rows glide, none of them jumps.
    setProperty("pageMotion", true);
    for (int page = 0; page < 7; ++page)
    {
        expert(page);
        wait(350);
        auto tabs = m_pages->currentWidget()->findChild<QTabWidget *>();
        int wide = 0;
        for (int tab = 0; tab < (tabs ? tabs->count() : 1); ++tab)
        {
            if (tabs)
                tabs->setCurrentIndex(tab);
            wait(350);
            const QString place = QStringLiteral("%1-%2-%3").arg(width()).arg(page).arg(tab);
            if (tabs && tab && tabs->width() != wide)
                problems << place + QStringLiteral(": the tab is %1 px wide after one of %2").arg(tabs->width()).arg(wide);
            wide = tabs ? tabs->width() : 0;
            for (int way = 0; way < 2; ++way)
            {
                QVector<QPointer<QLabel>> labels;
                QVector<int> at;
                for (auto label : m_pages->currentWidget()->findChildren<QLabel *>())
                    if (label->isVisible() && !label->text().isEmpty())
                    {
                        labels << label;
                        at << label->mapTo(m_pages, QPoint()).y();
                    }
                const QVector<int> first = at;
                toggleSidebar();
                auto move = m_expert->movement();
                if (move->state() != QAbstractAnimation::Running)
                {
                    problems << place + QStringLiteral(": the menu does not move");
                    break;
                }
                move->pause();
                int worst = 0;
                QString who;
                for (int time = 0; time <= move->duration(); time += 10)
                {
                    move->setCurrentTime(qMin(time, move->duration() - 1));
                    for (int i = 0; i < labels.size(); ++i)
                    {
                        if (!labels[i])
                            continue;
                        const int y = labels[i]->mapTo(m_pages, QPoint()).y();
                        if (qAbs(y - at[i]) > worst)
                        {
                            worst = qAbs(y - at[i]);
                            who = labels[i]->text().left(30) + QStringLiteral(" at %1 ms").arg(time);
                        }
                        at[i] = y;
                    }
                    if (page == 5 && tab == 3 && time % 60 == 0)
                        grab().save(QDir(folder).filePath(place + QStringLiteral("-menu%1-%2.png").arg(way).arg(time, 3, 10, QLatin1Char('0'))));
                }
                move->resume();
                for (int i = 0; i < 100 && m_expert->isMoving(); ++i)
                    wait(10);
                int whole = 0, left = 0;
                for (int i = 0; i < labels.size(); ++i)
                    if (labels[i])
                    {
                        const int y = labels[i]->mapTo(m_pages, QPoint()).y();
                        whole = qMax(whole, qAbs(y - first[i]));
                        left = qMax(left, qAbs(y - at[i]));
                    }
                costs.insert(place + QStringLiteral(" way %1 rows").arg(way), QStringLiteral("step %1, end %2, all %3, %4").arg(worst).arg(left).arg(whole).arg(who));
                if (worst > qMax(8, whole / 5) || left > 2)
                    problems << place + QStringLiteral(" way %1: rows jump %2 px in a step and %3 px at the end of %4 (%5)").arg(way).arg(worst).arg(left).arg(whole).arg(who);
            }
        }
    }
    setProperty("pageMotion", false);
    resize(usual);
    QFile numbers(QDir(folder).filePath(QStringLiteral("costs.json")));
    if (numbers.open(QIODevice::WriteOnly))
        numbers.write(QJsonDocument(costs).toJson(QJsonDocument::Compact));
    QFile list(QDir(folder).filePath(QStringLiteral("pages.txt")));
    if (list.open(QIODevice::WriteOnly))
        list.write(problems.join(QLatin1Char('\n')).toUtf8());
    return problems.isEmpty() ? 0 : 254;
}
// Opens every page in one language at the usual and the smallest size and names every text that does not fit.
int DriverPackShell::captureLayout(const QString &folder, const QString &locale)
{
    auto wait = [](int milliseconds)
    {
        QEventLoop loop;
        QTimer::singleShot(milliseconds, &loop, SLOT(quit()));
        loop.exec();
    };
    applyLanguage(locale);
    if (m_language != locale)
        return 230;
    // A message that carries another one inside is Arabic to its end.
    if (m_arabic && UiLanguage::message(QStringLiteral("Cannot connect to GitHub (the server did not answer in time). Check "
                                                       "the Internet connection.\nCannot read selected archive."))
                        .contains(QRegularExpression(QStringLiteral("server|Check|archive|Internet"))))
        return 231;
    QStringList problems;
    auto inspect = [&problems](QWidget *shown, const QString &place)
    {
        auto note = [&](const char *what, const QString &text)
        { problems << place + QLatin1Char(' ') + QString::fromLatin1(what) + QStringLiteral(": ") + text; };
        for (auto area : shown->findChildren<QScrollArea *>())
            if (area->isVisible() && area->horizontalScrollBar()->maximum() > 0)
                note("sideways scrolling", area->objectName());
        for (auto label : shown->findChildren<QLabel *>())
        {
            if (!label->isVisible() || label->text().isEmpty() || dynamic_cast<OneLineLabel *>(label))
                continue;
            if (label->wordWrap() ? label->heightForWidth(label->width()) > label->height() + 2
                                  : label->sizeHint().width() > label->width() + 2)
                note("cut text", label->text());
        }
        for (auto button : shown->findChildren<QAbstractButton *>())
            if (auto tile = dynamic_cast<StatTile *>(button))
                if (tile->isVisible() && tile->isCut())
                    note("cut tile", tile->text());
        for (auto button : shown->findChildren<QAbstractButton *>(QStringLiteral("kindTile")))
            if (static_cast<KindTile *>(button)->isCut())
                note("cut tile", button->text());
        for (auto bar : shown->findChildren<QTabBar *>())
            if (auto pills = dynamic_cast<PillTabBar *>(bar))
                if (pills->isVisible() && pills->squeeze() == 3)
                    note("cut tab", pills->tabText(0));
        for (auto button : shown->findChildren<QPushButton *>())
            if (button->isVisible() && !button->text().isEmpty() && button->sizeHint().width() > button->width() + 2)
                note("cut button", button->text());
    };
    const QSize usual = size();
    for (int small = 0; small < 2; ++small)
    {
        resize(small ? minimumSize() : usual);
        for (int page = -1; page < 7; ++page)
        {
            if (page < 0)
            {
                m_root->setCurrentWidget(m_loading);
                refreshChrome();
                presentOpening();
            }
            else
                expert(page);
            wait(260);
            // The diagnostics page is judged with its content, not while it is still reading.
            for (int i = 0; page == 3 && i < 300 && m_hardware->isRunning(); ++i)
                wait(200);
            if (page == 3)
                wait(500);
            QWidget *shown = page < 0 ? m_loading : m_pages->currentWidget();
            auto tabs = shown->findChild<QTabWidget *>();
            for (int tab = 0; tab < (tabs ? tabs->count() : 1); ++tab)
            {
                if (tabs)
                {
                    tabs->setCurrentIndex(tab);
                    wait(260);
                }
                const QString place = QStringLiteral("%1-%2-%3").arg(QLatin1String(small ? "small" : "usual")).arg(page).arg(tab);
                inspect(shown, place);
                grab().save(QDir(folder).filePath(place + QStringLiteral(".png")));
            }
        }
    }
    resize(usual);
    expert(0);
    wait(200);
    // Every dialog is opened, looked at and dismissed; nothing in it is pressed.
    auto look = [&](const char *name, const std::function<void()> &open)
    {
        const QString place = QStringLiteral("dialog-") + QString::fromLatin1(name);
        bool seen = false;
        QTimer watch;
        connect(&watch, &QTimer::timeout, this,
                [&]()
                {
                    auto dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
                    if (!dialog || !dialog->isVisible())
                        return;
                    watch.stop();
                    seen = true;
                    inspect(dialog, place);
                    dialog->grab().save(QDir(folder).filePath(place + QStringLiteral(".png")));
                    dialog->reject();
                });
        watch.start(350);
        open();
        if (!seen)
            problems << place + QStringLiteral(" did not open");
    };
    look("report", [this]() { reportDialog(); });
    look("activity", [this]() { logDialog(); });
    look("program", [this]() { addProgramDialog(); });
    look("downloads", [this]() { downloads(true); });
    look("portable", [this]()
         { openPortableLibrary(this, QDir(m_library).filePath(QStringLiteral("drivers")),
                               QDir(m_library).filePath(QStringLiteral("index")), neededPackages(), m_arabic); });
    look("history", [this]()
         {
             QVector<DriverHistory::Entry> sample(1);
             sample[0].name = QStringLiteral("Sample graphics adapter");
             sample[0].previousVersion = QStringLiteral("31.0.15.4601");
             sample[0].time = QDateTime(QDate(2026, 1, 2), QTime(3, 4));
             DriverHistory::Entry none;
             DriverHistory::choose(this, sample, &none);
         });
    look("norestore", [this]() { confirmWithoutRestore(); });
    look("question", [this]()
         {
             projectMessage(this, t("Restore defaults", "استعادة الإعدادات الافتراضية"),
                            t("Restore application preferences? Your library, drivers and programs will not be deleted.",
                              "استعادة إعدادات البرنامج؟ لن تُحذف المكتبة أو التعريفات أو البرامج."),
                            true, m_arabic);
         });
    for (int i = 0; i < m_catalog->size(); ++i)
        if (offeredCandidate(m_catalog->entry(i)) > 0)
        {
            QScopedPointer<QDialog> detail(detailDialog(i));
            detail->show();
            wait(200);
            inspect(detail.data(), QStringLiteral("dialog-driver"));
            detail->grab().save(QDir(folder).filePath(QStringLiteral("dialog-driver.png")));
            break;
        }
    tools();
    wait(500);
    inspect(m_tools, QStringLiteral("dialog-tools"));
    grab().save(QDir(folder).filePath(QStringLiteral("dialog-tools.png")));
    tools();
    wait(400);
    QFile report(QDir(folder).filePath(QStringLiteral("layout.txt")));
    if (report.open(QIODevice::WriteOnly))
        report.write(problems.join(QLatin1Char('\n')).toUtf8());
    return problems.isEmpty() ? 0 : 229;
}
