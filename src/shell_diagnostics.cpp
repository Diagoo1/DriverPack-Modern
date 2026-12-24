// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the Security and Diagnostics pages.
#include "shell_common.h"

void DriverPackShell::buildProtection(QWidget *page)
{
    QVBoxLayout *box;
    auto body = pageBody(page, &box);
    auto hero = new AccentCard(body);
    auto heroBox = new QVBoxLayout(hero);
    heroBox->setContentsMargins(26, 24, 26, 24);
    heroBox->setSpacing(14);
    hero->setStyleSheet(Theme::tinted(QStringLiteral("QLabel{color:white;} QLabel#caption{color:#c8ecec;}")));
    heroBox->addWidget(
        copy(t("Protection and cleanup of your computer", "حماية الكمبيوتر وتنظيفه"), hero, "title"));
    heroBox->addWidget(copy(t("Review installed software and use the protection tools available in Windows.",
                              "راجع البرامج المثبتة واستخدم أدوات الحماية المتاحة في ويندوز."),
                            hero, "caption"));
    box->addWidget(hero);
    auto commands = new QHBoxLayout;
    auto security = action(t("Protect and clean the computer", "حماية الكمبيوتر وتنظيفه"), body, true);
    commands->addWidget(security);
    connect(security, &QPushButton::clicked, this,
            [this]()
            {
#ifdef Q_OS_WIN
                if (QSysInfo::windowsVersion() >= QSysInfo::WV_WINDOWS10)
                    QDesktopServices::openUrl(QUrl(QStringLiteral("windowsdefender:")));
                else
                    windowsTool(QStringLiteral("control.exe"), QStringList() << QStringLiteral("wscui.cpl"));
#endif
            });
    auto clean = action(t("Disk Cleanup", "تنظيف القرص"), body);
    commands->addWidget(clean);
    connect(clean, &QPushButton::clicked, this, [this]() { windowsTool(QStringLiteral("cleanmgr.exe")); });
    auto remove = action(t("Uninstall programs", "إزالة البرامج"), body);
    commands->addWidget(remove);
    connect(remove, &QPushButton::clicked, this, [this]()
            { windowsTool(QStringLiteral("control.exe"), QStringList() << QStringLiteral("appwiz.cpl")); });
    for (auto button : {security, clean, remove})
    {
        button->setMinimumHeight(76);
        button->setIconSize(QSize(26, 26));
    }
    security->setText(t("Windows Security", "أمان ويندوز"));
    security->setIcon(VectorIcons::icon(QStringLiteral("shield"), Qt::white, 26));
    clean->setIcon(VectorIcons::icon(QStringLiteral("spark"), Theme::tint(QColor(QStringLiteral("#00a7b5"))), 26));
    remove->setIcon(VectorIcons::icon(QStringLiteral("apps"), Theme::tint(QColor(QStringLiteral("#00a7b5"))), 26));
    box->addLayout(commands);
    box->addWidget(
        copy(t("Software installed on the computer", "البرامج المثبتة على الكمبيوتر"), body, "section"));
    const auto installed = m_demo?QVector<DriverPackSoftware::Installed>{{QStringLiteral("7-Zip — sample"),QStringLiteral("Igor Pavlov"),QStringLiteral("Preview")}}:DriverPackSoftware::installedPrograms();
    auto tree = new ProjectTable(body);
    tree->setHeaderLabels(QStringList() << t("Program", "البرنامج") << t("Version", "الإصدار")
                                        << t("Publisher", "المطور"));
    tree->setRootIsDecorated(false);
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree->setMinimumHeight(350);
    for (const auto &p : installed)
    {
        auto item = new QTreeWidgetItem(tree);
        item->setText(0, p.name);
        item->setText(1, p.version);
        item->setText(2, p.publisher);
    }
    box->addWidget(tree);
    auto addSecurity = action(t("Add security software…", "إضافة برنامج حماية…"), body);
    addSecurity->setObjectName(QStringLiteral("addSecuritySoftware"));
    connect(addSecurity, &QPushButton::clicked, this, [this]() { addProgramDialog(true); });
    box->addWidget(addSecurity, 0, Qt::AlignTrailing);
    section(box, t("Important security software", "برامج الحماية المتاحة"));
    for (int i = 0; i < m_programs.size(); ++i)
        if (!m_programs[i].excluded && m_programs[i].category == QStringLiteral("Antivirus"))
            programRow(box, i);
    box->addStretch();
}
void DriverPackShell::refreshHardware()
{
    if(m_demo){m_hardwareData=galleryHardware();return;}
    if (m_hardware->isRunning())
        return;
    m_hardwareData = QJsonObject();
    m_hardware->stop.store(false);
    m_hardware->start(QThread::LowPriority);
}
void DriverPackShell::buildDiagnostics(QWidget *page)
{
    page->setObjectName(QStringLiteral("diagnosticsPage"));
    page->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *box = new QVBoxLayout(page);
    box->setContentsMargins(28, 22, 28, 22);
    box->setSpacing(18);
    QWidget *body = page;
    auto hero = new AccentCard(page);
    hero->setStyleSheet(Theme::tinted(
        QStringLiteral("QLabel{color:white;} QPushButton{padding:0;border:0;background:transparent;}")));
    auto heroBox = new QHBoxLayout(hero);
    auto labels = new QVBoxLayout;
    labels->setSpacing(6);
    labels->addWidget(copy(t("Computer diagnostics", "تشخيص الكمبيوتر"), hero, "title"));
    labels->addWidget(copy(t("Explore your hardware, system records and Windows information.",
                             "استعرض مكونات جهازك وسجلات النظام ومعلومات ويندوز."),
                           hero, "caption"));
    heroBox->addLayout(labels, 1);
    heroBox->setContentsMargins(22, 18, 22, 20);
    auto title = new QHBoxLayout;

    auto refresh = action(t("Refresh", "تحديث"), hero);
    refresh->setEnabled(!m_hardware->isRunning());
    connect(refresh, &QPushButton::clicked, this,
            [this]()
            {
                refreshHardware();
                expert(3);
            });
    title->addWidget(refresh, 0, Qt::AlignVCenter);
    auto save = action(t("Save report…", "حفظ تقرير…"), hero);
    connect(save, &QPushButton::clicked, this,
            [this]()
            {
                const QString f = QFileDialog::getSaveFileName(
                    this, t("Save hardware report", "حفظ تقرير المكونات"),
                    QStringLiteral("DriverPack-hardware.json"), QStringLiteral("JSON (*.json)"));
                if (f.isEmpty())
                    return;
                QSaveFile out(f);
                const QByteArray data = QJsonDocument(m_hardwareData).toJson();
                if (out.open(QIODevice::WriteOnly) && out.write(data) == data.size())
                    out.commit();
            });
    title->addWidget(save, 0, Qt::AlignVCenter);
    heroBox->addLayout(title);
    heroBox->setAlignment(title, Qt::AlignVCenter);
    box->addWidget(hero);
    if (m_hardwareData.isEmpty())
    {
        box->addWidget(copy(m_hardware->isRunning()
                                ? t("Reading system information…", "جارٍ قراءة معلومات النظام…")
                                : t("Read the component information reported by Windows.",
                                    "قراءة بيانات مكونات الجهاز كما يبلغ عنها ويندوز."),
                            body, "largeCaption"));
        if (!m_hardware->error.isEmpty())
            box->addWidget(copy(m_hardware->error, body, "caption"));
        else if (!m_hardware->isRunning() &&
                 m_settings->value(QStringLiteral("driverpack/enableDiagnostics"), true).toBool())
            QTimer::singleShot(0, this, [this]() { refreshHardware(); });
        box->addStretch();
        if (m_hardware->isRunning() ||
            (m_hardware->error.isEmpty() &&
             m_settings->value(QStringLiteral("driverpack/enableDiagnostics"), true).toBool()))
            new ContentLoader(
                page, t("Please wait", "يرجى الانتظار"),
                t("Reading your computer's hardware information…", "جارٍ قراءة معلومات مكونات جهازك…"));
        return;
    }
    auto propertyCaption = [this](const QString &field)
    {
        QString label = hardwarePropertyLabel(field, m_arabic);
        if (!m_arabic)
        {
            label.replace(QRegularExpression(QStringLiteral("([A-Z]+)([A-Z][a-z])")),
                          QStringLiteral("\\1 \\2"));
            label.replace(QRegularExpression(QStringLiteral("([a-z])([A-Z])")), QStringLiteral("\\1 \\2"));
            label = UiLanguage::text(label);
        }
        return label;
    };
    auto navigation = new SettingsTabs(page);
    navigation->setObjectName(QStringLiteral("diagnosticNavigation"));
    box->addWidget(navigation, 1);
    const char *en[] = {"Computer", "Processes and events", "Display", "Multimedia", "Software", "Security"};
    const char *ar[] = {"الكمبيوتر", "العمليات والأحداث", "العرض", "الوسائط المتعددة", "البرامج", "الحماية"};
    auto blockFor = [](const QString &klass)
    {
        if (klass == QStringLiteral("Win32_Process") || klass == QStringLiteral("Win32_Service"))
            return 1;
        if (klass == QStringLiteral("Win32_VideoController") ||
            klass == QStringLiteral("Win32_DesktopMonitor"))
            return 2;
        if (klass == QStringLiteral("Win32_SoundDevice"))
            return 3;
        return 0;
    };
    auto sections = m_hardwareData.value(QStringLiteral("sections")).toArray();
    QVector<QJsonValue> ordered;
    const QStringList priority = {QStringLiteral("Win32_ComputerSystem"),
                                  QStringLiteral("Win32_OperatingSystem"), QStringLiteral("Win32_BaseBoard"),
                                  QStringLiteral("Win32_BIOS"), QStringLiteral("Win32_Processor")};
    for (const auto &name : priority)
        for (const auto &section : sections)
            if (section.toObject().value(QStringLiteral("class")).toString() == name)
                ordered << section;
    for (const auto &section : sections)
        if (!priority.contains(section.toObject().value(QStringLiteral("class")).toString()))
            ordered << section;
    for (const int block : {0, 2, 3, 1, 4, 5})
    {
        QVector<QWidget *> recordCards;
        auto sectionPage = new QWidget(navigation);
        body = pageBody(sectionPage, &box);
        box->setContentsMargins(4, 8, 14, 18);
        box->setSpacing(18);
        auto heading = copy(t(en[block], ar[block]), body, "title");

        const char *blockIcons[] = {"computer", "settings", "monitor", "audio", "apps", "shield"};
        navigation->addTab(sectionPage,
                           VectorIcons::icon(QString::fromLatin1(blockIcons[block]), Theme::tint(QColor("#00aaa9")), 22),
                           block == 1 ? t("Activity", "النشاط") : heading->text());
        navigation->setTabToolTip(navigation->count() - 1, heading->text());
        heading->hide();
        box->addSpacing(8);
        auto compact = new DiagnosticGrid(body);
        compact->setObjectName(QStringLiteral("diagnosticCardGrid"));
        box->addWidget(compact);
        for (const auto &value : ordered)
        {
            const auto data = value.toObject();
            const QString klass = data.value(QStringLiteral("class")).toString();
            if (blockFor(klass) != block)
                continue;
            if (klass == QStringLiteral("Win32_BaseBoard"))
            {
                compact = new DiagnosticGrid(body);
                compact->setObjectName(QStringLiteral("diagnosticCardGrid"));
                box->addWidget(compact);
            }
            const auto items = data.value(QStringLiteral("items")).toArray();
            QString caption =
                data.value(m_arabic ? QStringLiteral("arabic") : QStringLiteral("name")).toString();
            if (!m_arabic)
                caption = UiLanguage::text(caption);
            auto card = new SurfaceCard(body);
            card->setProperty("diagnosticClass", klass);
            card->setProperty("tone", block == 0   ? QStringLiteral("blue")
                                      : block == 1 ? QStringLiteral("violet")
                                                   : QStringLiteral("teal"));
            auto content = new QVBoxLayout(card);
            content->setContentsMargins(20, 18, 20, 22);
            content->setSpacing(16);
            auto header = new QHBoxLayout;
            auto icon = copy(QString(), card);
            QString symbol =
                klass.contains(QStringLiteral("Network")) ? QStringLiteral("network")
                : klass.contains(QStringLiteral("Disk"))  ? QStringLiteral("storage")
                : klass.contains(QStringLiteral("Video")) || klass.contains(QStringLiteral("Monitor"))
                    ? QStringLiteral("monitor")
                : klass.contains(QStringLiteral("Sound"))    ? QStringLiteral("audio")
                : klass.contains(QStringLiteral("USB"))      ? QStringLiteral("usb")
                : klass.contains(QStringLiteral("Computer")) ? QStringLiteral("computer")
                : klass.contains(QStringLiteral("Battery"))  ? QStringLiteral("battery")
                                                             : QStringLiteral("chip");
            icon->setPixmap(VectorIcons::icon(symbol, Theme::tint(QColor(QStringLiteral("#12aab5"))), 25).pixmap(25, 25));
            icon->setFixedSize(30, 30);
            header->addWidget(icon);
            auto title = copy(caption, card, "section");
            title->setStyleSheet(Theme::tinted(QStringLiteral("font-size:18px;font-weight:600;")));
            header->addWidget(title, 1);
            if (items.size() > 1)
                header->addWidget(copy(QString::number(items.size()), card, "caption"));
            content->addLayout(header);
            if (items.isEmpty())
            {
                const QString status = data.value(QStringLiteral("queryStatus")).toString();
                const bool slow = data.value(QStringLiteral("nextStatus")).toString() == QStringLiteral("0x00040004");
                content->addWidget(copy(slow ? t("Windows took too long to answer. Choose Refresh to try again.",
                                                 "تأخر ويندوز في الرد. اختر تحديث للمحاولة مرة أخرى.")
                                        : status != QStringLiteral("0x00000000")
                                            ? t("Windows could not report this section: %1",
                                                "تعذرت قراءة هذا القسم من ويندوز: %1")
                                                  .arg(status)
                                            : t("Not reported by Windows", "غير مُبلغ من ويندوز"),
                                        card, "caption"));
                compact->addCard(card);
                continue;
            }
            const bool list =
                (items.size() > 1) || klass == QStringLiteral("Win32_VideoController") ||
                klass == QStringLiteral("Win32_DesktopMonitor") ||
                klass.contains(QStringLiteral("Network")) || klass == QStringLiteral("Win32_Process") ||
                klass == QStringLiteral("Win32_Service") || klass == QStringLiteral("Win32_PhysicalMemory") ||
                klass == QStringLiteral("Win32_USBController") ||
                klass == QStringLiteral("Win32_IDEController") || klass == QStringLiteral("Win32_Keyboard") ||
                klass == QStringLiteral("Win32_PointingDevice");
            if (list)
            {
                QStringList fields;
                for (const auto &item : items)
                    for (const QString &field : item.toObject().keys())
                        if (!fields.contains(field))
                            fields << field;
                for (const QString &first : {QStringLiteral("Manufacturer"), QStringLiteral("Description"),
                                             QStringLiteral("Name"), QStringLiteral("DisplayName")})
                    if (fields.removeOne(first))
                        fields.prepend(first);
                auto table = new ProjectTable(card);
                table->setProperty("diagnosticTable", true);
                table->setObjectName(QStringLiteral("diagnosticRecordTable"));
                table->setRootIsDecorated(false);
                table->setAlternatingRowColors(false);
                table->setUniformRowHeights(true);
                table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
                QStringList labels;
                for (const QString &field : fields)
                    labels << propertyCaption(field);
                table->setHeaderLabels(labels);
                table->header()->setSectionResizeMode(QHeaderView::Interactive);
                table->header()->setDefaultSectionSize(145);
                table->header()->setSectionResizeMode(0, QHeaderView::Interactive);
                table->setColumnWidth(0, 300);
                const int rowHeight = qMax(42, table->fontMetrics().height() + 20);
                table->setFixedHeight(
                    qMin(390, table->header()->minimumHeight() + items.size() * rowHeight + 28));
                content->setAlignment(Qt::AlignTop);
                for (const auto &item : items)
                {
                    auto row = new QTreeWidgetItem(table);
                    const auto object = item.toObject();
                    for (int column = 0; column < fields.size(); ++column)
                    {
                        const QString text = object.value(fields[column]).toString();
                        row->setText(column, text);
                        row->setToolTip(column, text);
                        row->setSizeHint(column, QSize(0, rowHeight));
                    }
                }
                content->addWidget(table);
                if (block == 2)
                    box->addWidget(card);
                else
                    recordCards << card;
            }
            else
            {
                for (const auto &record : items)
                {
                    auto fields = new QGridLayout;
                    fields->setColumnStretch(0, 3);
                    fields->setColumnStretch(1, 7);
                    fields->setVerticalSpacing(12);
                    const auto object = record.toObject();
                    int row = 0;
                    for (auto it = object.begin(); it != object.end(); ++it)
                    {
                        auto label = copy(propertyCaption(it.key()), card, "caption");
                        fields->addWidget(label, row, 0);
                        QString text = it.value().toString();
                        if (text == QStringLiteral("True"))
                            text = t("Yes", "نعم");
                        if (text == QStringLiteral("False"))
                            text = t("No", "لا");
                        auto field = copy(ltr(text), card);
                        field->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
                        field->setTextInteractionFlags(Qt::TextSelectableByMouse |
                                                       Qt::TextSelectableByKeyboard);
                        field->setFocusPolicy(Qt::ClickFocus);
                        field->setToolTip(text);
                        fields->addWidget(field, row++, 1);
                    }
                    content->addLayout(fields);
                }
                content->addStretch();
                compact->addCard(card);
            }
        }
        if (!recordCards.isEmpty())
        {
            section(box, t("Component records", "سجلات المكونات"));
            for (auto card : recordCards)
                box->addWidget(card);
        }
        if (block == 1)
        {
            const auto log = m_hardwareData.value(QStringLiteral("eventLog")).toObject();
            section(box, t("Daily and weekly errors", "الأخطاء اليومية والأسبوعية"));
            if (log.contains(QStringLiteral("error")))
                box->addWidget(copy(t("System event log is unavailable. Windows error: %1",
                                      "سجل أحداث النظام غير متاح. خطأ ويندوز: %1")
                                        .arg(log.value(QStringLiteral("error")).toInt()),
                                    body, "caption"));
            else
            {
                box->addWidget(
                    copy(t("Last 24 hours: %1 · Last 7 days: %2", "آخر 24 ساعة: %1 · آخر 7 أيام: %2")
                             .arg(log.value(QStringLiteral("last24Hours")).toInt())
                             .arg(log.value(QStringLiteral("last7Days")).toInt()),
                         body));
                if (log.value(QStringLiteral("boundedRead")).toBool())
                    box->addWidget(copy(t("Counts cover the bounded portion read from the System log.",
                                          "الأعداد تخص الجزء المقروء ضمن حدود سجل النظام."),
                                        body, "caption"));
                auto table = new ProjectTable(body);
                table->setRootIsDecorated(false);
                table->setHeaderLabels(QStringList() << t("Time", "الوقت") << t("Source", "المصدر")
                                                     << t("Event ID", "رقم الحدث"));
                table->header()->setSectionResizeMode(1, QHeaderView::Stretch);
                for (const auto &error : log.value(QStringLiteral("errors")).toArray())
                {
                    const auto event = error.toObject();
                    auto row = new QTreeWidgetItem(table);
                    row->setText(0, event.value(QStringLiteral("time")).toString());
                    row->setText(1, event.value(QStringLiteral("source")).toString());
                    row->setText(2, QString::number(event.value(QStringLiteral("eventId")).toInt()));
                }
                table->setMinimumHeight(220);
                box->addWidget(table);
            }
        }
        if (block == 4)
        {
            section(box, t("Installed software", "البرامج المثبتة"));
            auto table = new ProjectTable(body);
            table->setRootIsDecorated(false);
            table->setHeaderLabels(QStringList() << t("Program", "البرنامج") << t("Version", "الإصدار")
                                                 << t("Publisher", "المطور"));
            table->header()->setSectionResizeMode(0, QHeaderView::Stretch);
            for (const auto &installed : (m_demo?QVector<DriverPackSoftware::Installed>{{QStringLiteral("7-Zip — sample"),QStringLiteral("Igor Pavlov"),QStringLiteral("Preview")}}:DriverPackSoftware::installedPrograms()))
            {
                auto row = new QTreeWidgetItem(table);
                row->setText(0, installed.name);
                row->setText(1, installed.version);
                row->setText(2, installed.publisher);
            }
            table->setMinimumHeight(360);
            box->addWidget(table);
        }
        if (block == 5)
        {
            const auto security = m_hardwareData.value(QStringLiteral("security")).toObject();
            const auto defenderRows = security.value(QStringLiteral("defender"))
                                          .toObject()
                                          .value(QStringLiteral("items"))
                                          .toArray();
            const QJsonObject defender =
                defenderRows.isEmpty() ? QJsonObject() : defenderRows.at(0).toObject();
            auto status = [this](const QJsonObject &data, const QString &key)
            {
                return !data.value(key).isBool()  ? t("Unavailable", "غير متاح")
                       : data.value(key).toBool() ? t("Enabled", "مفعّل")
                                                  : t("Disabled", "معطّل");
            };
            auto card = [this, body, compact](const QString &title, const QString &value,
                                              const QString &detail, const QString &symbol)
            {
                auto face = new SurfaceCard(body);
                face->setObjectName(QStringLiteral("securityStatusCard"));
                face->setProperty("tone", QStringLiteral("teal"));
                auto layout = new QVBoxLayout(face);
                layout->setContentsMargins(22, 18, 22, 22);
                layout->setSpacing(12);
                auto heading = new QHBoxLayout;
                auto icon = copy(QString(), face);
                icon->setPixmap(VectorIcons::icon(symbol, Theme::tint(QColor("#00aaa9")), 24).pixmap(24, 24));
                heading->addWidget(icon);
                heading->addWidget(copy(title, face, "heading"), 1);
                layout->addLayout(heading);
                auto state = copy(value, face, "heading");
                if (value == t("Enabled", "مفعّل"))
                    state->setStyleSheet(Theme::tinted(QStringLiteral("color:#00a99c;font-weight:600;")));
                else if (value == t("Disabled", "معطّل"))
                    state->setStyleSheet(Theme::tinted(QStringLiteral("color:#c18a26;font-weight:600;")));
                layout->addWidget(state);
                layout->addWidget(copy(detail, face, "caption"));
                compact->addCard(face);
            };
            const QString reported = t("Read from the local Windows provider", "من مزود ويندوز المحلي");
            card(t("Microsoft Defender Antivirus", "مكافحة الفيروسات من Microsoft Defender"),
                 status(defender, QStringLiteral("AntivirusEnabled")), reported, QStringLiteral("shield"));
            card(t("Real-time protection", "الحماية في الوقت الفعلي"),
                 status(defender, QStringLiteral("RealTimeProtectionEnabled")), reported,
                 QStringLiteral("shield"));
            auto date = [this](const QJsonValue &value)
            {
                const QString raw = value.toString();
                auto parsed = QDateTime::fromString(raw.left(14), QStringLiteral("yyyyMMddHHmmss"));
                bool validOffset = false;
                const int minutes = raw.mid(22, 3).toInt(&validOffset);
                if (raw.size() >= 25 && validOffset &&
                    (raw.at(21) == QLatin1Char('+') || raw.at(21) == QLatin1Char('-')))
                    parsed.setOffsetFromUtc(minutes * 60 * (raw.at(21) == QLatin1Char('-') ? -1 : 1));
                return parsed.isValid() && parsed.date().year() > 1900
                           ? parsed.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"))
                           : t("Not recorded", "غير مسجّل");
            };
            card(t("Last signature update", "آخر تحديث لقاعدة الحماية"),
                 date(defender.value(QStringLiteral("AntivirusSignatureLastUpdated"))), reported,
                 QStringLiteral("refresh"));
            card(t("Last quick scan", "آخر فحص سريع"),
                 date(defender.value(QStringLiteral("QuickScanEndTime"))), reported,
                 QStringLiteral("search"));
            card(t("Windows Firewall", "جدار حماية ويندوز"),
                 t("Domain: %1 · Private: %2 · Public: %3", "النطاق: %1 · الخاص: %2 · العام: %3")
                     .arg(status(security, QStringLiteral("firewall1")),
                          status(security, QStringLiteral("firewall2")),
                          status(security, QStringLiteral("firewall4"))),
                 t("Reported separately for each network profile", "حالة كل ملف شبكة على حدة"),
                 QStringLiteral("shield"));
            card(t("UAC configuration", "إعداد التحكم في حساب المستخدم"),
                 status(security, QStringLiteral("uacConfigured")),
                 t("Configured Windows setting", "القيمة المضبوطة في إعدادات ويندوز"),
                 QStringLiteral("settings"));
            card(t("Secure Boot", "الإقلاع الآمن"), status(security, QStringLiteral("secureBoot")), reported,
                 QStringLiteral("shield"));
            QStringList products;
            for (const auto &item : security.value(QStringLiteral("antivirus"))
                                        .toObject()
                                        .value(QStringLiteral("items"))
                                        .toArray())
                products << item.toObject().value(QStringLiteral("displayName")).toString();
            card(t("Registered antivirus products", "برامج مكافحة الفيروسات المسجّلة"),
                 products.isEmpty() ? t("Unavailable", "غير متاح") : products.join(QStringLiteral(" · ")),
                 t("Registration does not certify current protection state",
                   "التسجيل لا يثبت حالة الحماية الحالية"),
                 QStringLiteral("apps"));
            auto actions = new QHBoxLayout;
            auto open = action(t("Windows Security", "أمان ويندوز"), body);
            connect(open, &QPushButton::clicked, this, [this]() { expert(2); });
            actions->addWidget(open);
            auto firewall = action(t("Firewall settings", "إعدادات الجدار الناري"), body);
            connect(firewall, &QPushButton::clicked, this,
                    [this]()
                    {
                        windowsTool(QStringLiteral("control.exe"), QStringList()
                                                                       << QStringLiteral("firewall.cpl"));
                    });
            actions->addWidget(firewall);
            actions->addStretch();
            box->addLayout(actions);
        }
    }
    navigation->setCurrentIndex(qBound(0, m_diagnosticTab, navigation->count() - 1));
    connect(navigation, &QTabWidget::currentChanged, this, [this](int index) { m_diagnosticTab = index; });
    if (m_hardware->isRunning())
        new ContentLoader(page, t("Refreshing diagnostics", "تحديث التشخيص"),
                          t("Please wait while the component information is refreshed.",
                            "يرجى الانتظار أثناء تحديث معلومات المكونات."));
    box->addWidget(copy(t("Read-only Windows status. Unavailable does not mean protection is disabled.",
                          "قراءة فقط لحالة ويندوز. غير متاح لا تعني أن الحماية معطّلة."),
                        body, "caption"));
}
