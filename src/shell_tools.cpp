// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the tools drawer actions, messages and reports.
#include "shell_common.h"

void DriverPackShell::tools()
{
    if (!m_tools || busy())
        return;
    m_tools->setGeometry(0, m_header->height(), width(), height() - m_header->height());
    m_tools->setActionAvailable(QStringLiteral("extract"), m_catalog->selectedDrivers() > 0,
                                t("Select local drivers first.", "حدد تعريفات محلية أولًا."));
    for (auto row : m_tools->findChildren<QToolButton *>())
        if (row->property("toolId").toString() == QStringLiteral("snapshot"))
            row->setText(t("Save device report…", "حفظ تقرير الجهاز…"));
    m_tools->toggle();
}
void DriverPackShell::logDialog(){ActivityLog::show(this,m_library,m_arabic,m_demo);}
void DriverPackShell::cleanupStorage(bool cache){
    if(m_capture||m_demo)return;
    bool running=busy();for(auto worker:findChildren<OnlineWorker*>())running=running||worker->isRunning();
    if(running){showMessage(t("Operation in progress","عملية جارية"),t("Wait for installation or downloads to finish before cleaning.","انتظر انتهاء التثبيت أو التنزيل قبل التنظيف."));return;}
    const QString title=cache?t("Clear download cache","تنظيف كاش التنزيل"):t("Clear logs","مسح السجلات");
    const QString message=cache?t("Remove cached catalog and saved download blocks? Those blocks will need downloading again to resume. Driver archives, indexes, program installers and settings are preserved.","هل تريد حذف الكتالوج المؤقت وكتل التنزيل المحفوظة؟ ستحتاج إعادة تنزيل هذه الكتل عند الاستكمال. ستبقى حزم التعريفات والفهارس ومثبتات البرامج والإعدادات."):
        t("Clear older session logs and reset this session's logs? The latest crash report is preserved. New activity will continue to be recorded.","هل تريد مسح سجلات الجلسات القديمة وتفريغ سجلات الجلسة الحالية؟ سيبقى آخر تقرير كراش محفوظًا، وسيستمر تسجيل الأحداث الجديدة.");
    if(!confirm(title,message))return;
    if(cache){const auto result=DownloadCacheCleanup::clear(m_library);showMessage(title,t("Removed %1 cached files (%2 MB). Files that could not be removed: %3.","حُذف %1 ملف مؤقت (%2 ميجابايت). ملفات تعذر حذفها: %3.").arg(result.files).arg(result.bytes/1048576.0,0,'f',1).arg(result.failed));}
    else{int removed=0;const bool ok=CrashDiagnostics::clearLogs(&removed);showMessage(title,(ok?t("Removed %1 older sessions and reset the current logs. The latest crash report is preserved.","حُذفت %1 جلسات قديمة وأُفرغت السجلات الحالية. آخر تقرير كراش محفوظ."):t("Removed %1 older sessions. Some open logs could not be reset; close other log viewers and try again.","حُذفت %1 جلسات قديمة. تعذر تفريغ بعض السجلات المفتوحة؛ أغلق عارض السجلات وأعد المحاولة.")).arg(removed));}
}
void DriverPackShell::showToolProgress(const QString &title, bool cancellable)
{
    closeToolProgress();
    auto dialog = new RoundedDialog(this);
    dialog->setObjectName(QStringLiteral("toolProgressDialog"));
    dialog->setLayoutDirection(UiLanguage::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    dialog->setModal(true);
    dialog->setFixedWidth(qMin(520, width() - 40));
    auto box = new QVBoxLayout(dialog);
    box->setContentsMargins(26, 24, 26, 24);
    box->setSpacing(16);
    box->addWidget(copy(title, dialog, "settingTitle"));
    auto bar = new RoundedActivityBar(dialog);
    bar->setRange(0, 0);
    box->addWidget(bar);
    m_toolBar = bar;
    m_toolText = copy(t("Windows is working. This can take a few minutes.",
                        "ويندوز يعمل الآن. قد يستغرق ذلك بضع دقائق."),
                      dialog, "caption");
    box->addWidget(m_toolText);
    if (cancellable)
    {
        auto stop = action(t("Stop", "إيقاف"), dialog);
        stop->setFixedHeight(44);
        connect(stop, &QPushButton::clicked, this,
                [this, stop]()
                {
                    stop->setEnabled(false);
                    if (m_toolText)
                        m_toolText->setText(t("Stopping…", "جارٍ الإيقاف…"));
                    m_engine->requestStopAfterCurrent();
                });
        box->addWidget(stop, 0, Qt::AlignTrailing);
    }
    // Escape or Alt+F4 must not hide an operation that is still running.
    connect(dialog, &QDialog::rejected, this,
            [this]()
            {
                if (m_toolDialog && m_engine->isBusy())
                    m_toolDialog->show();
            });
    m_toolDialog = dialog;
    dialog->show();
}
void DriverPackShell::closeToolProgress()
{
    if (!m_toolDialog)
        return;
    QDialog *dialog = m_toolDialog;
    m_toolDialog = 0;
    dialog->hide();
    dialog->deleteLater();
}
void DriverPackShell::restorePreviousDriver()
{
    if (m_capture || m_demo || busy())
        return;
    DriverHistory::Entry entry;
    if (!DriverHistory::choose(this, DriverHistory::restorableNow(), &entry))
        return;
    if (!confirm(t("Restore a previous driver", "الرجوع لتعريف سابق"),
                 t("Return %1 to version %2?\n\nA restore point is attempted first when it is on in Settings. "
                   "This change continues even if Windows cannot create one.",
                   "إرجاع %1 إلى الإصدار %2؟\n\nيُحاول البرنامج إنشاء نقطة استعادة أولًا إن كانت مفعلة في "
                   "الإعدادات، ويكمل حتى لو تعذر على ويندوز إنشاؤها.")
                     .arg(entry.name, entry.previousVersion)))
        return;
    if (!administratorReady(t("Then open this list again.", "ثم افتح هذه القائمة مرة أخرى.")))
        return;
    m_downloadOnly = m_resultDownloadOnly = m_setupStopped = m_cancelSoftware = false;
    m_restoreFailed = m_restoreSkipped = m_resultFailed = m_lastReboot = m_pendingSoftware = false;
    m_error.clear();
    m_activeSoftware.clear();
    m_resultStates.clear();
    m_resultRows.clear();
    m_resultRows.insert(entry.deviceId, 0);
    m_resultNames = QStringList() << entry.name + QStringLiteral(" · ") + entry.previousVersion;
    installationPage();
    sdiomodern::RestoreRequest request;
    request.deviceInstanceId = entry.deviceId.toStdWString();
    request.name = entry.name.toStdWString();
    request.inf = entry.previousInf.toStdWString();
    request.version = entry.previousVersion.toStdWString();
    request.hardwareId = entry.previousHardwareId.toStdWString();
    request.createRestorePoint =
        m_settings->value(QStringLiteral("installation/restorePointRequired"), true).toBool();
    applyOptions();
    m_installing = m_restoringPrevious = true;
    m_engine->requestPreviousDriver(request);
}
void DriverPackShell::toolAction(const QString &id)
{
    if(id==QStringLiteral("activity-log")){logDialog();return;}
    if (id == QStringLiteral("offline"))
    {
        expert(4);
        return;
    }
    if (id == QStringLiteral("settings"))
    {
        expert(5);
        return;
    }
    if (id == QStringLiteral("updates"))
    {
        downloads();
        return;
    }
    if (id == QStringLiteral("report-bug"))
    {
        reportDialog();
        return;
    }
    if (id == QStringLiteral("license"))
    {
        showMessage(t("License Agreement", "اتفاقية الترخيص"),
                    t("DriverPack Modern is GPL-3.0-or-later. DriverPack and the original publishers retain "
                      "their rights. See the included source notices.",
                      "درايفر باك مودرن مرخص وفق GPL-3.0-or-later. حقوق درايفر باك والناشرين الأصليين "
                      "محفوظة. راجع ملفات الحقوق بالمصدر."));
        return;
    }
    if (m_capture || m_demo || busy())
        return;
    if (id == QStringLiteral("restore"))
    {
        if (confirm(t("System restore", "استعادة النظام"),
                    t("Create a Windows restore point now? Administrator rights are required.",
                      "إنشاء نقطة استعادة لويندوز الآن؟ تحتاج صلاحيات المسؤول.")) &&
            administratorReady(t("Then choose the restore point again.", "ثم اختر نقطة الاستعادة مرة أخرى.")))
        {
            showToolProgress(t("Creating a restore point…", "جارٍ إنشاء نقطة استعادة…"), false);
            m_engine->requestRestorePoint();
        }
        return;
    }
    if (id == QStringLiteral("previous-driver"))
    {
        restorePreviousDriver();
        return;
    }
    if (id == QStringLiteral("backup"))
    {
#ifdef Q_OS_WIN
        if (QSysInfo::windowsVersion() < QSysInfo::WV_WINDOWS8_1)
        {
            showMessage(t("Driver backup", "النسخة الاحتياطية للتعريفات"),
                        t("Backing up installed drivers needs Windows 8.1 or later.",
                          "النسخ الاحتياطي للتعريفات المثبتة يتطلب ويندوز 8.1 أو أحدث."));
            return;
        }
#endif
        if (!administratorReady(t("Then choose the driver backup again.",
                                  "ثم اختر النسخة الاحتياطية للتعريفات مرة أخرى.")))
            return;
        const QString folder =
            QFileDialog::getExistingDirectory(this, t("Backup destination", "وجهة النسخة الاحتياطية"));
        if (!folder.isEmpty())
        {
            showToolProgress(t("Backing up installed drivers…", "جارٍ نسخ التعريفات المثبتة…"), true);
            m_engine->requestBackup(folder);
        }
        return;
    }
    if (id == QStringLiteral("extract"))
    {
        const QString folder =
            QFileDialog::getExistingDirectory(this, t("Extraction destination", "وجهة الاستخراج"));
        if (!folder.isEmpty())
        {
            showToolProgress(t("Extracting the selected drivers…", "جارٍ استخراج التعريفات المحددة…"), true);
            m_engine->requestExtraction(m_catalog->buildPlan(false, true, true), folder);
        }
        return;
    }
    if (id == QStringLiteral("snapshot"))
    {
        const QString file = QFileDialog::getSaveFileName(this, t("Save device report", "حفظ تقرير الجهاز"),
                                                          QStringLiteral("DriverPack-device-report.json"),
                                                          QStringLiteral("JSON (*.json)"));
        if (!file.isEmpty())
            m_engine->requestSnapshot(file);
        return;
    }
    if (id == QStringLiteral("automation") || id == QStringLiteral("report"))
    {
        QJsonObject document;
        try
        {
            document = id == QStringLiteral("automation")
                           ? automationPlan(
                                 *m_catalog,
                                 m_settings->value(QStringLiteral("installation/restorePointRequired"), true)
                                     .toBool())
                           : supportReport(*m_catalog, sdiomodern::InstallReport(), m_error);
        }
        catch (const std::exception &error)
        {
            showMessage(t("Export report", "تصدير تقرير"), QString::fromUtf8(error.what()));
            return;
        }
        const QString file = QFileDialog::getSaveFileName(
            this, t("Save JSON report", "حفظ تقرير JSON"),
            QStringLiteral("DriverPack-") + id + QStringLiteral(".json"), QStringLiteral("JSON (*.json)"));
        if (file.isEmpty())
            return;
        QSaveFile out(file);
        const QByteArray data = QJsonDocument(document).toJson();
        if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit())
            showMessage(t("Save failed", "فشل الحفظ"), out.errorString());
        return;
    }
    const QMap<QString, QStringList> commands = {
        {QStringLiteral("uninstall"), {QStringLiteral("control.exe"), QStringLiteral("appwiz.cpl")}},
        {QStringLiteral("device-manager"), {QStringLiteral("mmc.exe"), QStringLiteral("devmgmt.msc")}},
        {QStringLiteral("system-properties"), {QStringLiteral("control.exe"), QStringLiteral("sysdm.cpl")}},
        {QStringLiteral("display-settings"), {QStringLiteral("control.exe"), QStringLiteral("desk.cpl")}},
        {QStringLiteral("power-options"), {QStringLiteral("control.exe"), QStringLiteral("powercfg.cpl")}},
        {QStringLiteral("network-connections"), {QStringLiteral("control.exe"), QStringLiteral("ncpa.cpl")}},
        {QStringLiteral("computer-management"), {QStringLiteral("mmc.exe"), QStringLiteral("compmgmt.msc")}},
        {QStringLiteral("control-panel"), {QStringLiteral("control.exe")}},
        {QStringLiteral("disk-management"), {QStringLiteral("mmc.exe"), QStringLiteral("diskmgmt.msc")}},
        {QStringLiteral("task-manager"), {QStringLiteral("taskmgr.exe")}},
        {QStringLiteral("command-line"), {QStringLiteral("cmd.exe")}}};
    if (commands.contains(id))
    {
        auto command = commands.value(id);
        const QString app = command.takeFirst();
        windowsTool(app, command);
    }
}
bool DriverPackShell::confirm(const QString &title, const QString &message)
{
    if (m_capture)
        return false;
    return projectMessage(this, title, message, true, m_arabic);
}
void DriverPackShell::showMessage(const QString &title, const QString &message)
{
    if (m_capture)
    {
        m_error = message;
        return;
    }
    projectMessage(this, title, message, false, m_arabic);
}
void DriverPackShell::refreshChrome()
{
    if (auto bar = qobject_cast<TitleBar *>(m_header))
    {
        bar->setDark(m_dark);
        bar->setArabic(m_arabic);
        bar->setMaximized(isMaximized());
        if (auto button = bar->findChild<QToolButton *>(QStringLiteral("titleSidebarToggle")))
            button->setVisible(m_root && m_root->currentWidget() == m_expert);
    }
}
void DriverPackShell::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    fitSidebar();
    if (m_tools && m_header)
        m_tools->setGeometry(0, m_header->height(), width(), height() - m_header->height());
}
void DriverPackShell::languageDialog()
{
    if (busy())
        return;
    RoundedDialog dialog(this);
    dialog.setWindowTitle(t("Language", "اللغة"));
    auto box = new QVBoxLayout(&dialog);
    box->setContentsMargins(24, 22, 24, 22);
    box->addWidget(copy(t("Select application language", "اختر لغة البرنامج"), &dialog, "section"));
    for (int i = 0; i < 2; ++i)
    {
        auto choice = action(i ? QString::fromUtf8("العربية") : QStringLiteral("English"), &dialog);
        choice->setCheckable(true);
        choice->setChecked(m_arabic == (i == 1));
        box->addWidget(choice);
        connect(choice, &QPushButton::clicked, &dialog, [&dialog, i]() { dialog.done(100 + i); });
    }
    const int result = dialog.exec();
    if (result >= 100)
        setLanguage(result == 101);
}
void DriverPackShell::reportDialog()
{
    RoundedDialog dialog(this);
    dialog.setWindowTitle(t("Report an error", "الإبلاغ عن مشكلة"));
    dialog.setLayoutDirection(UiLanguage::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    dialog.resize(qMin(700, width() - 60), qMin(600, height() - 60));
    auto frame = new QVBoxLayout(&dialog);
    frame->setContentsMargins(0, 0, 0, 0);
    frame->setSpacing(0);
    frame->addWidget(
        new DialogHeader(t("Report an error", "الإبلاغ عن مشكلة"), QStringLiteral("bug"), &dialog, UiLanguage::isRtl()));
    auto content = new QWidget(&dialog);
    auto box = new QVBoxLayout(content);
    box->setContentsMargins(24, 18, 24, 22);
    box->setSpacing(12);
    frame->addWidget(content, 1);
    box->addWidget(copy(t("Describe what happened and how to reproduce it. Reports stay local until you "
                          "choose to share them.",
                          "صف ما حدث وخطوات تكرار المشكلة. يبقى التقرير محليًا حتى تختار مشاركته."),
                        &dialog, "caption"));
    auto description = new QPlainTextEdit(&dialog);
    description->setObjectName(QStringLiteral("bugDescription"));
    description->setPlaceholderText(
        t("Steps · Expected result · Actual result", "الخطوات · النتيجة المتوقعة · ما حدث فعليًا"));
    box->addWidget(description, 1);
    auto environment = new QPlainTextEdit(&dialog);
    environment->setObjectName(QStringLiteral("bugEnvironment"));
    environment->setReadOnly(true);
    environment->setMaximumHeight(130);
    environment->setPlainText(BugReport::environment(windowsName(),
                                                     QSysInfo::currentCpuArchitecture(), m_language, m_dark) +
                              QStringLiteral("\n") + m_error);
    if (UiLanguage::isRtl())
    {
        QTextOption side = environment->document()->defaultTextOption();
        side.setTextDirection(Qt::RightToLeft);
        side.setAlignment(Qt::AlignRight | Qt::AlignAbsolute);
        environment->document()->setDefaultTextOption(side);
        description->document()->setDefaultTextOption(side);
    }
    // The placeholder of a right-to-left box is painted shifted by this margin and loses its first letter.
    description->document()->setDocumentMargin(0);
    box->addWidget(environment);
    auto include = new QCheckBox(t("Include detailed component information (hardware IDs and serial numbers)",
                                   "تضمين تفاصيل المكونات (معرّفات الأجهزة والأرقام التسلسلية)"),
                                 &dialog);
    box->addWidget(include);
    auto commands = new QHBoxLayout;
    auto clip = action(t("Copy report", "نسخ التقرير"), &dialog);
    connect(clip, &QPushButton::clicked, &dialog,
            [description, environment]()
            {
                QApplication::clipboard()->setText(description->toPlainText() + QStringLiteral("\n\n") +
                                                   environment->toPlainText());
            });
    commands->addWidget(clip);
    auto save = action(t("Save report…", "حفظ التقرير…"), &dialog);
    connect(save, &QPushButton::clicked, &dialog,
            [this, description, environment, include]()
            {
                const QString file = QFileDialog::getSaveFileName(
                    this, t("Save bug report", "حفظ بلاغ المشكلة"),
                    QStringLiteral("DriverPack-bug-report.json"), QStringLiteral("JSON (*.json)"));
                if (file.isEmpty())
                    return;
                QJsonObject report;
                report.insert(QStringLiteral("format"), QStringLiteral("DriverPackModernBugReport"));
                report.insert(QStringLiteral("description"), description->toPlainText());
                report.insert(QStringLiteral("environment"), environment->toPlainText());
                report.insert(QStringLiteral("automaticUpload"), false);
                if (include->isChecked())
                    report.insert(QStringLiteral("hardware"), m_hardwareData);
                QSaveFile output(file);
                const QByteArray bytes = QJsonDocument(report).toJson();
                if (output.open(QIODevice::WriteOnly) && output.write(bytes) == bytes.size())
                    output.commit();
            });
    commands->addWidget(save);
    auto github=action(t("Open GitHub issue…","فتح بلاغ على GitHub…"),&dialog);
    connect(github,&QPushButton::clicked,&dialog,[this,description,environment](){if(m_capture||m_demo)return;QUrl url=BugReport::issueUrl(environment->toPlainText());QUrlQuery query(url);query.addQueryItem(QStringLiteral("steps"),description->toPlainText().left(4000));url.setQuery(query);QDesktopServices::openUrl(url);});commands->addWidget(github);
    commands->addStretch();
    auto close = action(t("Close", "إغلاق"), &dialog);
    connect(close, &QPushButton::clicked, &dialog, &QDialog::accept);
    commands->addWidget(close);
    box->addLayout(commands);
    dialog.exec();
}
