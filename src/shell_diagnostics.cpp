// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the Security and Diagnostics pages.
#include "shell_facts.h"

// Words on their own line of a card stand under its title.
static QLabel *inCard(QLabel *label)
{
    label->setContentsMargins(15, 6, 15, 6);
    return label;
}

void DriverPackShell::buildProtection(QWidget *page)
{
    QVBoxLayout *box;
    auto body = pageBody(page, &box);
    QHBoxLayout *header;
    pageHero(page, "security", t("Protection and cleanup of your computer", "حماية الكمبيوتر وتنظيفه"),
                            t("Review installed software and use the protection tools available in Windows.",
                              "راجع البرامج المثبتة واستخدم أدوات الحماية المتاحة في ويندوز."),
                            &header);
    auto commands = new QHBoxLayout;
    commands->setSpacing(12);
    auto command = [&](const QString &icon, const QColor &tone, const QString &title, const QString &note,
                       const std::function<void()> &run)
    {
        auto tile = new StatTile(icon, title, note, tone, body);
        tile->useTitle();
        connect(tile, &QAbstractButton::clicked, this, run);
        commands->addWidget(tile, 1);
    };
    command(QStringLiteral("shield"), Tone::good(), t("Windows Security", "أمان ويندوز"),
            t("Scan and protection", "الفحص والحماية"),
            [this]()
            {
#ifdef Q_OS_WIN
                if (QSysInfo::windowsVersion() >= QSysInfo::WV_WINDOWS10)
                    QDesktopServices::openUrl(QUrl(QStringLiteral("windowsdefender:")));
                else
                    windowsTool(QStringLiteral("control.exe"), QStringList() << QStringLiteral("wscui.cpl"));
#endif
            });
    command(QStringLiteral("spark"), Tone::update(), t("Disk Cleanup", "تنظيف القرص"),
            t("Free up disk space", "توفير مساحة على القرص"), [this]() { windowsTool(QStringLiteral("cleanmgr.exe")); });
    command(QStringLiteral("apps"), Tone::update(), t("Uninstall programs", "إزالة البرامج"),
            t("Remove what you do not use", "إزالة ما لا تستخدمه"), [this]()
            { windowsTool(QStringLiteral("control.exe"), QStringList() << QStringLiteral("appwiz.cpl")); });
    box->addLayout(commands);
    const auto installed = m_demo?QVector<DriverPackSoftware::Installed>{{QStringLiteral("7-Zip — sample"),QStringLiteral("Igor Pavlov"),QStringLiteral("Preview")}}:DriverPackSoftware::installedPrograms();
    listHeader(box, QStringLiteral("layers"), Tone::update(),
               t("Software installed on the computer", "البرامج المثبتة على الكمبيوتر"),
               t("As recorded by Windows", "كما يسجلها ويندوز"), installed.size());
    auto tree = new ProjectTable(body);
    tree->setHeaderLabels(QStringList() << t("Program", "البرنامج") << t("Version", "الإصدار")
                                        << t("Publisher", "المطور"));
    tree->setRootIsDecorated(false);
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree->setObjectName(QStringLiteral("installedPrograms"));
    tree->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    for (const auto &p : installed)
    {
        auto item = new QTreeWidgetItem(tree);
        item->setSizeHint(0, QSize(0, 44));
        item->setText(0, p.name);
        item->setText(1, p.version);
        item->setText(2, p.publisher);
    }
    tree->setProperty("inCard", true);
    groupRows(box)->addWidget(tree);
    // The table never scrolls inside the page: it shows a few rows, or all of them on request.
    enum { ShortList = 8 };
    auto showPrograms = [tree](bool all)
    {
        const int count = tree->topLevelItemCount(), visible = all ? count : qMin<int>(count, ShortList);
        for (int i = 0; i < count; ++i)
            tree->topLevelItem(i)->setHidden(i >= visible);
        tree->setFixedHeight(tree->header()->minimumHeight() + qMax(1, visible) * 44 + 24);
    };
    showPrograms(false);
    if (installed.size() > ShortList)
    {
        const QString more = t("Show all programs (%1)", "عرض كل البرامج (%1)").arg(installed.size()),
                      less = t("Show fewer programs", "عرض برامج أقل");
        auto toggle = action(more, body);
        toggle->setObjectName(QStringLiteral("allInstalledPrograms"));
        connect(toggle, &QPushButton::clicked, this,
                [toggle, showPrograms, more, less]()
                {
                    const bool all = !toggle->property("all").toBool();
                    toggle->setProperty("all", all);
                    toggle->setText(all ? less : more);
                    showPrograms(all);
                });
        groupRows(box)->addWidget(toggle, 0, Qt::AlignHCenter);
    }
    auto securityHeader = listHeader(box, QStringLiteral("shield"), Tone::good(),
                                     t("Important security software", "برامج الحماية المتاحة"),
                                     t("Choose one only if you need another product", "اختر برنامجًا فقط إذا احتجت إلى بديل"), 0);
    auto addSecurity = action(t("Add security software…", "إضافة برنامج حماية…"), securityHeader);
    addSecurity->setObjectName(QStringLiteral("addSecuritySoftware"));
    connect(addSecurity, &QPushButton::clicked, this, [this]() { addProgramDialog(true); });
    static_cast<QHBoxLayout *>(securityHeader->layout())->addWidget(addSecurity, 0, Qt::AlignVCenter);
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
// A size as the report writes it, "198.95 GB".
static double gigabytes(const QString &text)
{
    return text.section(QLatin1Char(' '), 0, 0).toDouble();
}
// One tab of the diagnostics page.
void DriverPackShell::fillDiagnostics(QWidget *body, int block)
{
    auto box = new QVBoxLayout(body);
    box->setContentsMargins(0, 16, 0, 18);
    box->setSpacing(16);
    auto propertyCaption = [this](const QString &field)
    {
        QString label = hardwarePropertyLabel(field, m_arabic);
        if (!m_arabic)
        {
            label.replace(QRegularExpression(QStringLiteral("([A-Z]+)([A-Z][a-z])")), QStringLiteral("\\1 \\2"));
            label.replace(QRegularExpression(QStringLiteral("([a-z])([A-Z])")), QStringLiteral("\\1 \\2"));
            label = UiLanguage::text(label);
        }
        return label;
    };
    auto shownValue = [this](QString text)
    {
        if (text.endsWith(QStringLiteral(" 00:00:00")))
            text.chop(9); // A date without a time of day.
        return text == QStringLiteral("True")    ? t("Yes", "نعم")
               : text == QStringLiteral("False") ? t("No", "لا")
               : text == QStringLiteral("OK")    ? t("Working", "يعمل")
                                                 : text;
    };
    auto empty = [](const QString &text)
    {
        return text.isEmpty() || text.compare(QStringLiteral("Unknown"), Qt::CaseInsensitive) == 0 ||
               text == QString::fromUtf8("غير معروف");
    };
    auto blockFor = [](const QString &klass)
    {
        return klass == QStringLiteral("Win32_Process") || klass == QStringLiteral("Win32_Service")                   ? 1
               : klass == QStringLiteral("Win32_VideoController") || klass == QStringLiteral("Win32_DesktopMonitor") ? 2
               : klass == QStringLiteral("Win32_SoundDevice")                                                        ? 3
                                                                                                                     : 0;
    };
    auto symbolFor = [](const QString &klass)
    {
        return klass.contains(QStringLiteral("Network"))    ? QStringLiteral("network")
               : klass.contains(QStringLiteral("Disk"))     ? QStringLiteral("storage")
               : klass.contains(QStringLiteral("Video")) || klass.contains(QStringLiteral("Monitor"))
                   ? QStringLiteral("monitor")
               : klass.contains(QStringLiteral("Sound"))    ? QStringLiteral("audio")
               : klass.contains(QStringLiteral("USB"))      ? QStringLiteral("usb")
               : klass.contains(QStringLiteral("Computer")) ? QStringLiteral("computer")
               : klass.contains(QStringLiteral("Battery"))  ? QStringLiteral("battery")
               : klass.contains(QStringLiteral("Keyboard")) ? QStringLiteral("keyboard")
               : klass.contains(QStringLiteral("Pointing")) ? QStringLiteral("mouse")
                                                            : QStringLiteral("chip");
    };
    // The same face for every card of the tab.
    auto newCard = [this, body](const QString &symbol, const QColor &tone, const QString &caption, int count)
    {
        auto card = new SurfaceCard(body);
        auto content = new QVBoxLayout(card);
        content->setContentsMargins(20, 16, 20, 20);
        content->setSpacing(14);
        auto header = new QHBoxLayout;
        header->setSpacing(12);
        header->addWidget(new IconTile(symbol, tone, card, 38));
        auto title = copy(caption, card, "section");
        title->setStyleSheet(Theme::tinted(QStringLiteral("font-size:17px;font-weight:700;")));
        header->addWidget(title, 1);
        if (count > 1)
            header->addWidget(countChip(count, card), 0, Qt::AlignVCenter);
        content->addLayout(header);
        return card;
    };
    auto columns = new CardColumns(body);
    box->addWidget(columns);
    const QStringList priority = {QStringLiteral("Win32_ComputerSystem"), QStringLiteral("Win32_OperatingSystem"),
                                  QStringLiteral("Win32_Processor"), QStringLiteral("Win32_BaseBoard"),
                                  QStringLiteral("Win32_BIOS")};
    const auto sections = m_hardwareData.value(QStringLiteral("sections")).toArray();
    QVector<QJsonObject> ordered;
    for (int pass = 0; pass <= priority.size(); ++pass)
        for (const auto &section : sections)
        {
            const auto data = section.toObject();
            const QString klass = data.value(QStringLiteral("class")).toString();
            if (blockFor(klass) == block && (pass < priority.size() ? klass == priority[pass] : !priority.contains(klass)))
                ordered << data;
        }
    // What this computer does not have needs one line at the end, not a card of its own.
    QStringList absent, failed;
    for (const auto &data : ordered)
    {
        const QString klass = data.value(QStringLiteral("class")).toString();
        QString caption = data.value(m_arabic ? QStringLiteral("arabic") : QStringLiteral("name")).toString();
        if (!m_arabic)
            caption = UiLanguage::text(caption);
        QVector<QJsonObject> items;
        for (const auto &item : data.value(QStringLiteral("items")).toArray())
            items << item.toObject();
        if (items.isEmpty())
        {
            const QString status = data.value(QStringLiteral("queryStatus")).toString();
            if (data.value(QStringLiteral("nextStatus")).toString() == QStringLiteral("0x00040004"))
                failed << caption + QStringLiteral(" — ") +
                              t("Windows took too long to answer. Choose Refresh to try again.",
                                "تأخر ويندوز في الرد. اختر تحديث للمحاولة مرة أخرى.");
            else if (status != QStringLiteral("0x00000000"))
                failed << caption + QStringLiteral(" — ") +
                              t("Windows could not report this section: %1", "تعذرت قراءة هذا القسم من ويندوز: %1").arg(status);
            else
                absent << caption;
            continue;
        }
        // Adapters with a connection come before the virtual ones Windows keeps for itself.
        if (klass == QStringLiteral("Win32_NetworkAdapter"))
            std::stable_partition(items.begin(), items.end(), [](const QJsonObject &item)
                                  { return !item.value(QStringLiteral("NetConnectionID")).toString().isEmpty(); });
        if (klass == QStringLiteral("Win32_NetworkAdapterConfiguration"))
            std::stable_partition(items.begin(), items.end(), [](const QJsonObject &item)
                                  { return item.value(QStringLiteral("IPEnabled")).toString() == QStringLiteral("True"); });
        // The fields in the order they are asked for; one that says nothing about any item is left out.
        QStringList fields;
        for (const QString &field : hardwareFields(klass))
            for (const auto &item : items)
                if (!empty(item.value(field).toString().trimmed()))
                {
                    fields << field;
                    break;
                }
        // A long identifier is the last thing to read.
        for (const QString &last : {QStringLiteral("PNPDeviceID"), QStringLiteral("PathName")})
            if (fields.removeOne(last))
                fields << last;
        auto card = newCard(symbolFor(klass), Tone::update(), caption, items.size());
        card->setProperty("diagnosticClass", klass);
        auto content = static_cast<QVBoxLayout *>(card->layout());
        if (items.size() <= 4)
        {
            // The name of a record is its title when there are several of them.
            QString naming;
            for (const QString &name : {QStringLiteral("DeviceLocator"), QStringLiteral("DisplayName"), QStringLiteral("Name"),
                                        QStringLiteral("Model"), QStringLiteral("Description")})
                if (naming.isEmpty() && fields.contains(name))
                    naming = name;
            QVector<FactRecord> records;
            for (const auto &item : items)
            {
                FactRecord record;
                if (items.size() > 1 || klass == QStringLiteral("Win32_LogicalDisk"))
                    record.title = item.value(naming).toString();
                for (const QString &field : fields)
                {
                    const QString text = shownValue(item.value(field).toString().trimmed());
                    if (!empty(text) && text != record.title)
                        record.facts << qMakePair(propertyCaption(field), text);
                }
                const double size = gigabytes(item.value(QStringLiteral("Size")).toString());
                if (klass == QStringLiteral("Win32_LogicalDisk") && size > 0)
                {
                    record.part = 1 - gigabytes(item.value(QStringLiteral("FreeSpace")).toString()) / size;
                    record.alarm = record.part > .9;
                }
                bool charged = false;
                const int charge = item.value(QStringLiteral("EstimatedChargeRemaining")).toString().remove(QLatin1Char('%')).toInt(&charged);
                if (charged)
                {
                    record.part = charge / 100.;
                    record.alarm = charge < 15;
                }
                records << record;
            }
            content->addWidget(new FactList(records, card));
            content->addStretch();
            columns->addCard(card);
            continue;
        }
        // Many items read better as a table, one line for each.
        for (const QString &first : {QStringLiteral("Description"), QStringLiteral("Name"), QStringLiteral("DisplayName")})
            if (fields.removeOne(first))
                fields.prepend(first);
        auto table = new ProjectTable(card);
        table->setProperty("diagnosticTable", true);
        table->setObjectName(QStringLiteral("diagnosticRecordTable"));
        table->setRootIsDecorated(false);
        QStringList labels;
        for (const QString &field : fields)
            labels << propertyCaption(field);
        table->setHeaderLabels(labels);
        table->header()->setSectionResizeMode(QHeaderView::Interactive);
        const int rowHeight = qMax(42, table->fontMetrics().height() + 20);
        table->setProperty("rowHeight", rowHeight);
        table->setFixedHeight(qMin(390, table->header()->minimumHeight() + items.size() * rowHeight + 4));
        QVariantList side;
        for (const QString &name : {QStringLiteral("PathName"), QStringLiteral("PNPDeviceID"), QStringLiteral("Manufacturer")})
            if (fields.indexOf(name) > 0)
                side << fields.indexOf(name);
        table->setProperty("sideColumns", side);
        QList<QTreeWidgetItem *> rows;
        for (const auto &item : items)
        {
            auto row = new QTreeWidgetItem;
            row->setSizeHint(0, QSize(0, rowHeight));
            for (int column = 0; column < fields.size(); ++column)
            {
                const QString text = shownValue(item.value(fields[column]).toString());
                row->setText(column, text);
                row->setToolTip(column, text);
            }
            QStringList details(row->text(0));
            for (const QVariant &column : side)
                if (!row->text(column.toInt()).isEmpty())
                    details << labels[column.toInt()] + QStringLiteral(": ") + row->text(column.toInt());
            row->setToolTip(0, details.join(QLatin1Char('\n')));
            rows << row;
        }
        table->addTopLevelItems(rows);
        content->addWidget(table);
        box->addWidget(card);
    }
    if (!absent.isEmpty())
        failed << t("Not reported by Windows", "غير مُبلغ من ويندوز") + QStringLiteral(": ") + absent.join(QStringLiteral(" · "));
    if (!failed.isEmpty())
        box->addWidget(copy(failed.join(QLatin1Char('\n')), body, "caption"));
    if (block == 1)
    {
        const auto log = m_hardwareData.value(QStringLiteral("eventLog")).toObject();
        section(box, t("Daily and weekly errors", "الأخطاء اليومية والأسبوعية"));
        if (log.contains(QStringLiteral("error")))
            groupRows(box)->addWidget(inCard(copy(t("System event log is unavailable. Windows error: %1",
                                                    "سجل أحداث النظام غير متاح. خطأ ويندوز: %1")
                                                      .arg(log.value(QStringLiteral("error")).toInt()),
                                                  body, "caption")));
        else
        {
            groupRows(box)->addWidget(inCard(copy(t("Last 24 hours: %1 · Last 7 days: %2", "آخر 24 ساعة: %1 · آخر 7 أيام: %2")
                                                      .arg(log.value(QStringLiteral("last24Hours")).toInt())
                                                      .arg(log.value(QStringLiteral("last7Days")).toInt()),
                                                  body)));
            if (log.value(QStringLiteral("boundedRead")).toBool())
                groupRows(box)->addWidget(inCard(copy(t("Counts cover the bounded portion read from the System log.",
                                                        "الأعداد تخص الجزء المقروء ضمن حدود سجل النظام."),
                                                      body, "caption")));
            auto table = new ProjectTable(body);
            table->setRootIsDecorated(false);
            table->setHeaderLabels(QStringList() << t("Time", "الوقت") << t("Source", "المصدر") << t("Event ID", "رقم الحدث"));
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
            table->setProperty("inCard", true);
            groupRows(box)->addWidget(table);
        }
    }
    if (block == 4)
    {
        section(box, t("Installed software", "البرامج المثبتة"));
        auto table = new ProjectTable(body);
        table->setRootIsDecorated(false);
        table->setHeaderLabels(QStringList() << t("Program", "البرنامج") << t("Version", "الإصدار") << t("Publisher", "المطور"));
        table->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        for (const auto &installed : (m_demo?QVector<DriverPackSoftware::Installed>{{QStringLiteral("7-Zip — sample"),QStringLiteral("Igor Pavlov"),QStringLiteral("Preview")}}:DriverPackSoftware::installedPrograms()))
        {
            auto row = new QTreeWidgetItem(table);
            row->setText(0, installed.name);
            row->setText(1, installed.version);
            row->setText(2, installed.publisher);
        }
        table->setMinimumHeight(480);
        table->setProperty("inCard", true);
        groupRows(box)->addWidget(table);
    }
    if (block == 5)
    {
        const auto security = m_hardwareData.value(QStringLiteral("security")).toObject();
        const auto defenderRows =
            security.value(QStringLiteral("defender")).toObject().value(QStringLiteral("items")).toArray();
        const QJsonObject defender = defenderRows.isEmpty() ? QJsonObject() : defenderRows.at(0).toObject();
        auto status = [this](const QJsonObject &data, const QString &key)
        {
            return !data.value(key).isBool()  ? t("Unavailable", "غير متاح")
                   : data.value(key).toBool() ? t("Enabled", "مفعّل")
                                              : t("Disabled", "معطّل");
        };
        auto card = [&](const QString &title, const QString &value, const QString &detail, const QString &symbol)
        {
            const bool on = value == t("Enabled", "مفعّل"), off = value == t("Disabled", "معطّل");
            const QColor tone = on ? Tone::good() : off ? Tone::warning() : Tone::update();
            auto face = newCard(symbol, tone, title, 0);
            face->setObjectName(QStringLiteral("securityStatusCard"));
            auto layout = static_cast<QVBoxLayout *>(face->layout());
            layout->setSpacing(8);
            auto state = copy(value, face, "heading");
            if (on || off)
                state->setStyleSheet(QStringLiteral("color:%1;font-weight:700;").arg(Tone::ink(tone, m_dark).name()));
            layout->addWidget(state);
            layout->addWidget(copy(detail, face, "caption"));
            layout->addStretch();
            columns->addCard(face);
        };
        const QString reported = t("Read from the local Windows provider", "من مزود ويندوز المحلي");
        card(t("Microsoft Defender Antivirus", "مكافحة الفيروسات من Microsoft Defender"),
             status(defender, QStringLiteral("AntivirusEnabled")), reported, QStringLiteral("shield"));
        card(t("Real-time protection", "الحماية في الوقت الفعلي"),
             status(defender, QStringLiteral("RealTimeProtectionEnabled")), reported, QStringLiteral("shield"));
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
             date(defender.value(QStringLiteral("AntivirusSignatureLastUpdated"))), reported, QStringLiteral("refresh"));
        card(t("Last quick scan", "آخر فحص سريع"), date(defender.value(QStringLiteral("QuickScanEndTime"))), reported,
             QStringLiteral("search"));
        card(t("Windows Firewall", "جدار حماية ويندوز"),
             t("Domain: %1 · Private: %2 · Public: %3", "النطاق: %1 · الخاص: %2 · العام: %3")
                 .arg(status(security, QStringLiteral("firewall1")), status(security, QStringLiteral("firewall2")),
                      status(security, QStringLiteral("firewall4"))),
             t("Reported separately for each network profile", "حالة كل ملف شبكة على حدة"), QStringLiteral("shield"));
        card(t("UAC configuration", "إعداد التحكم في حساب المستخدم"), status(security, QStringLiteral("uacConfigured")),
             t("Configured Windows setting", "القيمة المضبوطة في إعدادات ويندوز"), QStringLiteral("settings"));
        card(t("Secure Boot", "الإقلاع الآمن"), status(security, QStringLiteral("secureBoot")), reported,
             QStringLiteral("shield"));
        QStringList products;
        for (const auto &item :
             security.value(QStringLiteral("antivirus")).toObject().value(QStringLiteral("items")).toArray())
            products << item.toObject().value(QStringLiteral("displayName")).toString();
        card(t("Registered antivirus products", "برامج مكافحة الفيروسات المسجّلة"),
             products.isEmpty() ? t("Unavailable", "غير متاح") : products.join(QStringLiteral(" · ")),
             t("Registration does not certify current protection state", "التسجيل لا يثبت حالة الحماية الحالية"),
             QStringLiteral("apps"));
        auto actions = new QHBoxLayout;
        auto open = action(t("Windows Security", "أمان ويندوز"), body);
        connect(open, &QPushButton::clicked, this, [this]() { expert(2); });
        actions->addWidget(open);
        auto firewall = action(t("Firewall settings", "إعدادات الجدار الناري"), body);
        connect(firewall, &QPushButton::clicked, this,
                [this]() { windowsTool(QStringLiteral("control.exe"), QStringList() << QStringLiteral("firewall.cpl")); });
        actions->addWidget(firewall);
        actions->addStretch();
        box->addLayout(actions);
        box->addWidget(copy(t("Read-only Windows status. Unavailable does not mean protection is disabled.",
                              "قراءة فقط لحالة ويندوز. غير متاح لا تعني أن الحماية معطّلة."),
                            body, "caption"));
    }
    if (columns->isEmpty())
        delete columns;
    box->addStretch();
    // On a tab that is open already its new parts count in the layout only after they are shown.
    if (body->isVisible())
        for (auto part : body->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly))
            part->show();
    box->activate();
}
void DriverPackShell::buildDiagnostics(QWidget *page)
{
    page->setObjectName(QStringLiteral("diagnosticsPage"));
    page->setAttribute(Qt::WA_StyledBackground, true);
    QVBoxLayout *box;
    QWidget *body = pageBody(page, &box);
    box->setContentsMargins(28, m_hardwareData.isEmpty() ? 20 : 0, 28, 14);
    box->setSpacing(14);
    QHBoxLayout *title;
    auto hero = pageHero(page, "diagnostics", t("Computer diagnostics", "تشخيص الكمبيوتر"),
                         t("Explore your hardware, system records and Windows information.",
                           "استعرض مكونات جهازك وسجلات النظام ومعلومات ويندوز."),
                         &title);
    auto refresh = action(t("Refresh", "تحديث"), hero);
    refresh->setIcon(VectorIcons::icon(QStringLiteral("refresh"), Theme::color("link", m_dark), 20));
    refresh->setEnabled(!m_hardware->isRunning());
    connect(refresh, &QPushButton::clicked, this,
            [this]()
            {
                refreshHardware();
                expert(3);
            });
    title->addWidget(refresh, 0, Qt::AlignVCenter);
    auto save = action(t("Save report…", "حفظ تقرير…"), hero);
    save->setIcon(VectorIcons::icon(QStringLiteral("save"), Theme::color("link", m_dark), 20));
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
    if (m_hardwareData.isEmpty())
    {
        const bool reading = m_hardware->isRunning() ||
                             (m_hardware->error.isEmpty() &&
                              m_settings->value(QStringLiteral("driverpack/enableDiagnostics"), true).toBool());
        if (!reading)
            box->addWidget(copy(t("Read the component information reported by Windows.",
                                  "قراءة بيانات مكونات الجهاز كما يبلغ عنها ويندوز."),
                                body, "largeCaption"));
        if (!m_hardware->error.isEmpty())
            box->addWidget(copy(UiLanguage::message(m_hardware->error), body, "caption"));
        else if (!m_hardware->isRunning() &&
                 m_settings->value(QStringLiteral("driverpack/enableDiagnostics"), true).toBool())
            QTimer::singleShot(0, this, [this]() { refreshHardware(); });
        box->addStretch();
        if (reading)
            new ContentLoader(
                page, t("Please wait", "يرجى الانتظار"),
                t("Reading your computer's hardware information…", "جارٍ قراءة معلومات مكونات جهازك…"), hero);
        return;
    }
    // The tabs bring their own room above them.
    hero->layout()->setContentsMargins(PageHero::Side, PageHero::Top, PageHero::Side, 6);
    auto navigation = new SettingsTabs(body);
    navigation->setObjectName(QStringLiteral("diagnosticNavigation"));
    box->addWidget(navigation);
    box->addStretch();
    const char *en[] = {"Computer", "Processes and events", "Display", "Multimedia", "Software", "Security"};
    const char *ar[] = {"الكمبيوتر", "العمليات والأحداث", "العرض", "الوسائط المتعددة", "البرامج", "الحماية"};
    const char *blockIcons[] = {"computer", "settings", "monitor", "audio", "apps", "shield"};
    const QVector<int> blocks = {0, 2, 3, 1, 4, 5};
    for (const int block : blocks)
    {
        const QString heading = t(en[block], ar[block]);
        navigation->addTab(new QWidget(navigation),
                           VectorIcons::icon(QString::fromLatin1(blockIcons[block]), Theme::tint(QColor("#00aaa9")), 22),
                           block == 1 ? t("Activity", "النشاط") : heading);
        navigation->setTabToolTip(navigation->count() - 1, heading);
    }
    // Hundreds of records stand on these tabs, so each one is filled when it opens first.
    navigation->prepare = [this, navigation, blocks](int index)
    {
        auto tab = navigation->widget(index);
        if (tab && !tab->layout())
            fillDiagnostics(tab, blocks.value(index));
    };
    navigation->prepare(qBound(0, m_diagnosticTab, navigation->count() - 1));
    navigation->setCurrentIndex(qBound(0, m_diagnosticTab, navigation->count() - 1));
    connect(navigation, &QTabWidget::currentChanged, this, [this](int index) { m_diagnosticTab = index; });
    if (m_hardware->isRunning())
        new ContentLoader(page, t("Refreshing diagnostics", "تحديث التشخيص"),
                          t("Please wait while the component information is refreshed.",
                            "يرجى الانتظار أثناء تحديث معلومات المكونات."), hero);
}
