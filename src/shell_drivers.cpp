// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the Drivers page and driver details.
#include "shell_common.h"

void DriverPackShell::section(QVBoxLayout *box, const QString &title, const QVector<int> &rows)
{
    auto group = new QWidget;
    group->setObjectName(QStringLiteral("drpGroup"));
    auto bar = new QHBoxLayout(group);
    // The group's check box lines up with the check boxes of its rows.
    bar->setContentsMargins(4, 12, rows.isEmpty() ? 18 : 79, 0);
    bar->setSpacing(10);
    auto name = copy(title, group, "section");
    name->setWordWrap(false);
    bar->addWidget(name);
    if (!rows.isEmpty())
        bar->addWidget(countChip(rows.size(), group), 0, Qt::AlignVCenter);
    bar->addStretch(1);
    if (!rows.isEmpty())
    {
        auto all = new GroupCheck(group);
        all->setObjectName(QStringLiteral("driverGroupToggle"));
        QVariantList ids;
        for (int row : rows)
            ids << row;
        all->setProperty("groupRows", ids);
        all->setAccessibleName(t("Select or clear this group", "تحديد المجموعة أو إلغاء تحديدها"));
        connect(
            all, &QCheckBox::clicked, this,
            [this, rows, all]()
            {
                const bool select = all->checkState() == Qt::Checked;
                QStringList older;
                if (select && !m_capture)
                    for (int row : rows)
                    {
                        const int candidate = groupCandidate(m_catalog, row);
                        if (candidate > 0 &&
                            (m_catalog->entryRef(row).candidates[candidate].statusBits & 0x80u))
                            older << m_catalog->entryRef(row).device.name;
                    }
                if (!older.isEmpty() &&
                    !confirm(t("Downgrade", "الرجوع لإصدار أقدم"),
                             t("This group includes older driver versions. Select them manually?\n\n%1",
                               "تحتوي المجموعة إصدارات تعريفات أقدم من المثبتة. هل تريد تحديدها يدويًا؟\n\n%1")
                                 .arg(older.join(QLatin1Char('\n')))))
                {
                    updateCounts();
                    return;
                }
                {
                    const QSignalBlocker signalGuard(m_catalog);
                    QScopedValueRollback<bool> batch(m_batchSelecting, true);
                    for (int row : rows)
                        if (!select || groupCandidate(m_catalog, row) >= 0)
                            setDriver(row, select);
                }
                updateCounts();
            });
        bar->addWidget(all);
    }
    box->addWidget(group);
}
void DriverPackShell::buildDrivers(QWidget *page)
{
    QVBoxLayout *box;
    auto body = pageBody(page, &box);
    // Keep the card width stable when an expansion first needs scrolling.
    page->findChild<QScrollArea *>()->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    box->setSpacing(12);
    auto hero = new AccentCard(body);
    hero->setObjectName(QStringLiteral("pageHero"));
    hero->setStyleSheet(Theme::tinted(QStringLiteral("QLabel{color:white;} QLabel#caption{color:#c8ecec;}")));
    auto header = new QHBoxLayout(hero);
    header->setContentsMargins(26, 24, 26, 24);
    header->setSpacing(24);
    auto headings = new QVBoxLayout;
    headings->setSpacing(6);
    headings->addWidget(copy(t("Drivers for this computer", "تعريفات هذا الكمبيوتر"), hero, "title"));
    headings->addWidget(copy(t("Choose what to install. Everything is reviewed before it starts.",
                               "اختر ما تريد تثبيته، وستتم مراجعة كل شيء قبل البدء."),
                             hero, "caption"));
    header->addLayout(headings, 1);
    m_primary = action(QString(), hero, true);
    m_primary->setMinimumWidth(290);
    m_primary->setIcon(VectorIcons::icon(QStringLiteral("download"), Theme::tint(QColor("#0b5c66")), 24));
    m_primary->setIconSize(QSize(24, 24));
    header->addWidget(m_primary, 0, Qt::AlignVCenter);
    box->addWidget(hero);
    box->addSpacing(4);
    connect(m_primary, &QPushButton::clicked, this, [this]() { startInstall(); });
    auto options = new QHBoxLayout;
    options->setContentsMargins(4, 0, 4, 0);
    options->setSpacing(28);
    auto installed = new DrpSwitch(
        t("View the installed and alternative drivers", "عرض التعريفات المثبتة والبديلة"), body);
    installed->setObjectName(QStringLiteral("showInstalledToggle"));
    installed->setChecked(m_showInstalled);
    auto installedRefresh = new QTimer(installed);
    installedRefresh->setSingleShot(true);
    connect(installedRefresh, &QTimer::timeout, this,
            [this]()
            {
                if (m_page == 0 && m_root->currentWidget() == m_expert)
                    expert(0);
            });
    connect(installed, &QCheckBox::toggled, this,
            [this, installedRefresh](bool value)
            {
                m_showInstalled = value;
                installedRefresh->start(180);
            });
    auto additional = new DrpSwitch(t("View additional information", "عرض معلومات إضافية"), body);
    additional->setObjectName(QStringLiteral("showAdditionalToggle"));
    additional->setChecked(m_additional);
    auto additionalRefresh = new QTimer(additional);
    additionalRefresh->setSingleShot(true);
    connect(additionalRefresh, &QTimer::timeout, this,
            [this]()
            {
                if (m_page == 0 && m_root->currentWidget() == m_expert)
                    expert(0);
            });
    connect(additional, &QCheckBox::toggled, this,
            [this, additionalRefresh](bool value)
            {
                m_additional = value;
                additionalRefresh->start(180);
            });
    options->addWidget(installed);
    options->addWidget(additional);
    options->addStretch(1);
    box->addLayout(options);
    auto settingsLink = action(t("Software and driver utilities can be enabled or disabled in Settings",
                                 "يمكن تفعيل البرامج وأدوات التعريفات أو إخفاؤها من الإعدادات"),
                               body);
    settingsLink->setObjectName(QStringLiteral("link"));
    connect(settingsLink, &QPushButton::clicked, this, [this]() { expert(5); });
    settingsLink->setContentsMargins(4, 0, 4, 0);
    box->addWidget(settingsLink);
    if (m_additional)
    {
        auto fields = action(t("Additional information fields ▾", "حقول المعلومات الإضافية ▾"), body);
        fields->setObjectName(QStringLiteral("driverFieldPicker"));
        connect(
            fields, &QPushButton::clicked, this,
            [this, fields]()
            {
                RoundedDialog panel(this);
                panel.setObjectName(QStringLiteral("driverFieldPanel"));
                panel.setWindowTitle(t("Additional information", "المعلومات الإضافية"));
                panel.resize(qMin(560, width() - 60), 420);
                auto frame = new QVBoxLayout(&panel);
                frame->setContentsMargins(0, 0, 0, 0);
                frame->setSpacing(0);
                frame->addWidget(new DialogHeader(t("Additional information", "المعلومات الإضافية"),
                                                  QStringLiteral("layers"), &panel, UiLanguage::isRtl()));
                auto content = new QWidget(&panel);
                auto layout = new QVBoxLayout(content);
                layout->setContentsMargins(24, 18, 24, 22);
                layout->setSpacing(18);
                frame->addWidget(content);
                layout->addWidget(copy(t("Choose the details shown beneath each driver version.",
                                         "اختر التفاصيل التي تظهر أسفل كل إصدار للتعريف."),
                                       content, "caption"));
                const char *keys[] = {"version", "date", "deviceId", "vendor", "inf", "section", "os"};
                const char *en[] = {"Version",  "Date",        "Hardware ID", "Manufacturer",
                                    "INF file", "INF section", "Windows"};
                const char *ar[] = {"الإصدار", "التاريخ", "معرّف الجهاز", "الشركة",
                                    "ملف INF", "قسم INF", "ويندوز"};
                QVector<QCheckBox *> choices;
                auto grid = new QGridLayout;
                grid->setSpacing(16);
                for (int i = 0; i < 7; ++i)
                {
                    auto option = new QCheckBox(t(en[i], ar[i]), content);
                    option->setMinimumHeight(38);
                    option->setChecked(
                        m_settings
                            ->value(QStringLiteral("driverpack/view/") + QString::fromLatin1(keys[i]), i < 3)
                            .toBool());
                    choices << option;
                    grid->addWidget(option, i / 2, i % 2);
                }
                layout->addLayout(grid);
                auto commands = new QHBoxLayout;
                auto reset = action(t("Restore default", "استعادة الافتراضي"), content);
                connect(reset, &QPushButton::clicked, &panel,
                        [choices]()
                        {
                            for (int i = 0; i < choices.size(); ++i)
                                choices[i]->setChecked(i < 3);
                        });
                commands->addWidget(reset);
                auto apply = action(t("Apply", "تطبيق"), content);
                connect(apply, &QPushButton::clicked, &panel, &QDialog::accept);
                commands->addWidget(apply);
                layout->addLayout(commands);
                if (panel.exec() == QDialog::Accepted)
                {
                    for (int i = 0; i < choices.size(); ++i)
                        m_settings->setValue(QStringLiteral("driverpack/view/") +
                                                 QString::fromLatin1(keys[i]),
                                             choices[i]->isChecked());
                    expert(0);
                }
            });
        box->addWidget(fields, 0, Qt::AlignTrailing);
    }
    QVector<int> missing, updates, current, broken;
    for (int i = 0; i < m_catalog->size(); ++i)
    {
        const auto &e = m_catalog->entryRef(i);
        bool has = false;
        for (const auto &c : e.candidates)
            if (c.engineToken)
                has = true;
        if (!e.installedDriverPresent && has)
            missing << i;
        else if (driverStatus(e) == QStringLiteral("Upgrade"))
            updates << i;
        else if (e.device.hasProblem)
            broken << i;
        else if (m_showInstalled && has)
            current << i;
    }
    auto list = [&](const QString &title, const QVector<int> &rows)
    {
        if (rows.isEmpty())
            return;
        section(box, title, rows);
        for (int i : rows)
        {
            auto family = new SurfaceCard(body);
            family->setObjectName(QStringLiteral("driverFamily"));
            family->setProperty("tone", QStringLiteral("blue"));
            auto familyBox = new QVBoxLayout(family);
            familyBox->setContentsMargins(10, compact() ? 2 : 6, 10, compact() ? 5 : 10);
            familyBox->setSpacing(4);
            familyBox->setAlignment(Qt::AlignTop);
            driverRow(familyBox, i);
            const auto e = m_catalog->entry(i);
            auto alternatives = new DriverAlternatives(family);
            auto versions = new QVBoxLayout(alternatives->canvas());
            versions->setContentsMargins(UiLanguage::isRtl() ? 4 : 48, 0, UiLanguage::isRtl() ? 48 : 4, 0);
            versions->setSpacing(4);
            alternatives->populate = [this, i, versions, e]()
            {
                for (int j = 0; j < e.candidates.size(); ++j)
                    driverRow(versions, i, j);
            };
            familyBox->addWidget(alternatives);
            alternatives->setOpen(m_expanded.contains(e.device.instanceId), false);
            box->addWidget(family);
        }
    };
    list(t("Driver installation", "تثبيت التعريفات الناقصة"), missing);
    list(t("Driver updates", "تحديثات التعريفات"), updates);
    list(t("Installed and alternative drivers", "التعريفات المثبتة والبديلة"), current);
    list(t("Devices with a problem", "أجهزة بها مشكلة"), broken);
    if (missing.isEmpty() && updates.isEmpty() && !m_showInstalled)
    {
        int matched = 0, alternatives = 0;
        QString newest;
        for (const auto &entry : m_catalog->entries())
        {
            bool has = false;
            for (const auto &candidate : entry.candidates)
                if (candidate.engineToken)
                {
                    has = true;
                    ++alternatives;
                    if (candidate.date > newest)
                        newest = candidate.date;
                }
            if (has)
                ++matched;
        }
        auto coverage = new SurfaceCard(body);
        coverage->setObjectName(QStringLiteral("libraryCoverage"));
        coverage->setProperty("tone", QStringLiteral("teal"));
        auto content = new QHBoxLayout(coverage);
        content->setContentsMargins(22, 18, 22, 20);
        auto labels = new QVBoxLayout;
        labels->addWidget(copy(t("No newer matches in this library", "لا توجد مطابقات أحدث في هذه المكتبة"),
                               coverage, "heading"));
        labels->addWidget(copy(
            t("%1 devices with matches · %2 catalog alternatives", "%1 جهاز له مطابقات · %2 بديل في الفهرس")
                .arg(matched)
                .arg(alternatives),
            coverage, "caption"));
        if (!newest.isEmpty())
            labels->addWidget(
                copy(t("Newest matching catalog date: %1. Newer installed drivers are kept.",
                       "أحدث تاريخ للمطابقات في الفهرس: %1. يتم الاحتفاظ بالتعريفات الأحدث المثبتة.")
                         .arg(newest),
                     coverage, "caption"));
        content->addLayout(labels, 1);
        auto view = action(t("View alternatives", "عرض البدائل"), coverage);
        view->setEnabled(matched > 0);
        connect(view, &QPushButton::clicked, this,
                [this]()
                {
                    m_showInstalled = true;
                    expert(0);
                });
        content->addWidget(view, 0, Qt::AlignVCenter);
        box->addWidget(coverage);
    }
    if (m_settings->value(QStringLiteral("driverpack/showSoftware"), true).toBool())
    {
        section(box, t("Driver toolkits", "أدوات التعريفات"));
        for (int i = 0; i < m_programs.size(); ++i)
            if (m_programs[i].toolkit && !m_programs[i].excluded)
                programRow(box, i, true);
    }
    m_footerPrimary = action(QString(), body, true);
    m_footerPrimary->setMaximumWidth(500);
    connect(m_footerPrimary, &QPushButton::clicked, this, [this]() { startInstall(); });
    box->addWidget(m_footerPrimary, 0, Qt::AlignLeading);
    box->addStretch();
    updateCounts();
}
void DriverPackShell::driverRow(QVBoxLayout *box, int row, int candidate)
{
    const auto e = m_catalog->entry(row);
    const bool alternative = candidate >= 0;
    int chosen = alternative ? candidate : m_remoteChoices.value(e.device.instanceId, e.chosenCandidate);
    if (!alternative && chosen < 1)
        for (int j = 1; j < e.candidates.size(); ++j)
            if (e.candidates[j].valid)
            {
                chosen = j;
                if (e.candidates[j].recommended)
                    break;
            }
    DriverCandidate c;
    if (chosen >= 0 && chosen < e.candidates.size())
        c = e.candidates[chosen];
    auto line = new ClickRow(box->parentWidget());
    const int pad = compact() ? 5 : 14, least = compact() ? 54 : (alternative ? 76 : 80);
    line->setMinimumHeight(least);
    line->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    line->setObjectName(QStringLiteral("driverChoiceRow"));
    auto layout = new QHBoxLayout(line);
    layout->setContentsMargins(alternative ? 34 : 15, pad, 15, pad);
    layout->setSpacing(20);
    auto tick = alternative ? static_cast<QAbstractButton *>(new QRadioButton(line))
                            : static_cast<QAbstractButton *>(new QCheckBox(line));
    if (auto radio = qobject_cast<QRadioButton *>(tick))
        radio->setAutoExclusive(false);
    const bool can =
        (c.engineToken && c.valid) || (alternative && candidate == 0 && reinstallCandidateIndex(e) > 0);
    tick->setProperty("driverRowIndex", row);
    tick->setProperty("driverCandidateIndex", alternative ? candidate : -1);
    tick->setEnabled(can);
    if (!can)
        line->setCursor(Qt::ArrowCursor);
    tick->setToolTip(t("Select this driver", "تحديد هذا التعريف"));
    tick->setChecked(alternative ? ((e.checked && e.chosenCandidate == candidate) ||
                                    (m_remote.contains(e.device.instanceId) &&
                                     m_remoteChoices.value(e.device.instanceId, -1) == candidate))
                                 : (e.checked || m_remote.contains(e.device.instanceId)));
    connect(tick, &QAbstractButton::toggled, this,
            [this, row, candidate, alternative, e](bool value)
            {
                if (alternative && value)
                    m_remoteChoices[e.device.instanceId] = candidate;
                setDriver(row, value);
            });
    if (alternative)
        layout->addWidget(tick);
    else
    {
        auto expand = new DriverChevron(m_expanded.contains(e.device.instanceId), line);
        expand->setObjectName(QStringLiteral("driverChevron"));
        expand->setProperty("driverKey", e.device.instanceId);
        expand->setToolTip(t("Show or hide driver versions", "عرض إصدارات التعريف أو إخفاؤها"));
        connect(expand, &QAbstractButton::clicked, this,
                [this, e, line, expand]()
                {
                    const bool open = !m_expanded.contains(e.device.instanceId);
                    if (open)
                        m_expanded.insert(e.device.instanceId);
                    else
                        m_expanded.remove(e.device.instanceId);
                    expand->setOpen(open);
                    QWidget *family = line->parentWidget();
                    if (auto panel = family->findChild<QWidget *>(QStringLiteral("driverAlternatives")))
                        static_cast<DriverAlternatives *>(panel)->setOpen(open, true);
                });
        layout->addWidget(expand);
        auto icon = copy(QString(), line);
        icon->setPixmap(
            VectorIcons::icon(deviceIcon(e.device.deviceClass), Theme::tint(QColor(QStringLiteral("#20b6dc"))), 28)
                .pixmap(28, 28));
        icon->setFixedWidth(32);
        icon->setAttribute(Qt::WA_TransparentForMouseEvents);
        layout->addWidget(icon);
    }
    auto names = new QVBoxLayout;
    const QString klass = e.device.deviceClass.toLower();
    QString category = t("Device", "جهاز");
    if (klass == QStringLiteral("display"))
        category = t("Video card", "كارت شاشة");
    else if (klass == QStringLiteral("net"))
        category = t("Network card", "كارت شبكة");
    else if (klass.contains(QStringLiteral("media")) || klass.contains(QStringLiteral("audio")))
        category = t("Sound card", "كارت صوت");
    else if (klass == QStringLiteral("system"))
        category = t("System device", "جهاز نظام");
    else if (klass.contains(QStringLiteral("hid")) || klass.contains(QStringLiteral("mouse")))
        category = t("Input device", "جهاز إدخال");
    else if (klass.contains(QStringLiteral("monitor")))
        category = t("Monitor", "شاشة");
    else if (klass.contains(QStringLiteral("storage")) || klass == QStringLiteral("hdc"))
        category = t("Controller", "وحدة تحكم");
    else if (klass.contains(QStringLiteral("software")))
        category = t("Software component", "مكوّن برمجي");
    if (alternative)
    {
        QStringList heading;
        if (m_settings->value(QStringLiteral("driverpack/view/version"), true).toBool())
            heading << t("Version: ", "الإصدار: ") + c.version;
        if (m_settings->value(QStringLiteral("driverpack/view/date"), true).toBool())
            heading << t("Date: ", "التاريخ: ") + c.date;
        auto label = copy(ltr(heading.join(QStringLiteral(" / "))), line);
        label->setAttribute(Qt::WA_TransparentForMouseEvents);
        names->addWidget(label);
        QStringList details;
        if (m_settings->value(QStringLiteral("driverpack/view/deviceId"), true).toBool())
            details << c.hardwareId;
        if (m_additional)
        {
            if (m_settings->value(QStringLiteral("driverpack/view/vendor"), false).toBool())
                details << c.provider;
            if (m_settings->value(QStringLiteral("driverpack/view/inf"), false).toBool())
                details << c.inf;
            if (m_settings->value(QStringLiteral("driverpack/view/section"), false).toBool())
                details << c.section;
            if (m_settings->value(QStringLiteral("driverpack/view/os"), false).toBool())
                details << t("Minimum Windows build: ", "الحد الأدنى لبناء ويندوز: ") +
                               QString::number(c.minimumBuild);
        }
        auto detail = copy(ltr(details.join(QLatin1Char('\n'))), line, "caption");
        detail->setAttribute(Qt::WA_TransparentForMouseEvents);
        names->addWidget(detail);
    }
    else
    {
        auto titleLine = new QHBoxLayout;
        titleLine->setSpacing(10);
        auto title =
            new OneLineLabel(category + QStringLiteral(" · ") + e.device.manufacturer, line, "body");
        title->setStyleSheet(Theme::tinted(QStringLiteral("font-size:18px;font-weight:600;")));
        titleLine->addWidget(title);
        if (!c.local && c.engineToken)
        {
            auto missing = copy(t("[Not downloaded]", "[غير محمّل]"), line, "caption");
            missing->setWordWrap(false);
            missing->setAttribute(Qt::WA_TransparentForMouseEvents);
            titleLine->addWidget(missing);
        }
        titleLine->addStretch(1);
        names->setSpacing(4);
        names->addStretch(1);
        names->addLayout(titleLine);
        names->addWidget(new OneLineLabel(e.device.name, line, "caption"));
        names->addStretch(1);
        line->setToolTip(e.device.name);
    }
    layout->addLayout(names, 1);
    if (alternative)
    {
        auto recommended = copy(candidate == 0                       ? t("Current driver", "التعريف الحالي")
                                : c.valid && c.unsignedDriver ? t("Unsigned", "بدون توقيع")
                                : isReinstallCandidate(e, candidate) ? t("Reinstall", "إعادة تثبيت")
                                : (c.statusBits & 0x80u)             ? t("Downgrade", "إصدار أقدم")
                                : c.recommended                      ? t("Recommended", "موصى به")
                                                                     : QString(),
                                line, "caption");
        recommended->setMinimumWidth(135);
        layout->addWidget(recommended);
        auto stars = copy(candidate == 0 ? QString(5, QChar(0x2606))
                                         : QString(matchPriorityStars(e, candidate), QChar(0x2605)),
                          line, "caption");
        stars->setMinimumWidth(95);
        stars->setToolTip(t("Priority derived from DriverPack's catalog rank, not a safety rating.",
                            "أولوية مشتقة من ترتيب كتالوج درايفر باك وليست تقييم أمان."));
        layout->addWidget(stars);
    }
    else
    {
        auto current =
            copy(t("Current version", "الإصدار الحالي") + QLatin1Char('\n') + e.device.driverVersion, line,
                 "caption");
        current->setMinimumWidth(130);
        current->setWordWrap(false);
        layout->addWidget(current);
        QString state = driverStatus(e);
        if (state == QStringLiteral("Upgrade"))
            state = t("Update", "تحديث");
        else if (state == QStringLiteral("Missing"))
            state = t("Installation", "تثبيت");
        else if (state == QStringLiteral("Reinstall"))
            state = t("Reinstall", "إعادة تثبيت");
        else if (state == QStringLiteral("Downgrade"))
            state = t("Downgrade", "إصدار أقدم");
        else
            state = t("Installed", "مثبت");
        auto available = copy(state + QLatin1Char('\n') + c.version, line, "caption");
        available->setMinimumWidth(115);
        available->setWordWrap(false);
        layout->addWidget(available);
        layout->addWidget(tick);
    }
    auto more = action(QStringLiteral("⋮"), line);
    more->setFixedWidth(34);
    more->setObjectName(QStringLiteral("rowIconAction"));
    more->setProperty("ownHover", true);
    more->setToolTip(t("Driver actions", "إجراءات التعريف"));
    layout->addWidget(more);
    connect(more, &QPushButton::clicked, this,
            [this, row, chosen, e, c, more]()
            {
                ProjectMenu menu(this);
                auto info = menu.addAction(t("Driver information", "معلومات التعريف"));
                connect(info, &QAction::triggered, this, [this, row, chosen]() { details(row, chosen); });
                auto properties = menu.addAction(t("Device properties", "خصائص الجهاز"));
                connect(properties, &QAction::triggered, this,
                        [this, e]()
                        {
                            windowsTool(QStringLiteral("rundll32.exe"),
                                        QStringList() << QStringLiteral("devmgr.dll,DeviceProperties_RunDLL")
                                                      << QStringLiteral("/DeviceID") << e.device.instanceId);
                        });
                auto select = menu.addAction(t("Select this driver", "تحديد هذا التعريف"));
                select->setEnabled(c.engineToken && c.valid);
                connect(select, &QAction::triggered, this,
                        [this, row, chosen, e]()
                        {
                            m_remoteChoices[e.device.instanceId] = chosen;
                            setDriver(row, true);
                            expert(0);
                        });
                auto search =
                    menu.addAction(t("Find this driver in the catalog", "البحث عن التعريف في الكتالوج"));
                connect(search, &QAction::triggered, this,
                        [this, e]()
                        {
                            if (m_capture)
                                return;
                            QUrl url(QStringLiteral("https://drp.su/en/hwids/") +
                                     QString::fromLatin1(QUrl::toPercentEncoding(e.device.hardwareId)));
                            QDesktopServices::openUrl(url);
                        });
                menu.exec(more->mapToGlobal(QPoint(0, more->height())));
            });
    tick->setAttribute(Qt::WA_TransparentForMouseEvents, false);
    line->setProperty("selectedDriver", tick->isChecked());
    line->clicked = [tick]()
    {
        if (tick->isEnabled())
            tick->setChecked(!tick->isChecked());
    };
    line->doubled = [this, row, candidate]() { details(row, candidate); };
    line->ensurePolished();
    if (line->layout())
        line->layout()->activate();
    line->setFixedHeight(qMax(least, line->sizeHint().height()));
    box->addWidget(line);
}
QDialog *DriverPackShell::detailDialog(int row, int candidate)
{
    const auto e = m_catalog->entry(row);
    if (candidate < 0)
        candidate = e.chosenCandidate;
    DriverCandidate c;
    if (candidate >= 0 && candidate < e.candidates.size())
        c = e.candidates[candidate];
    auto dialog = new RoundedDialog(this);
    dialog->setObjectName(QStringLiteral("driverDetails"));
    dialog->setWindowTitle(t("Driver information", "معلومات التعريف"));
    dialog->setLayoutDirection(UiLanguage::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    dialog->resize(qMin(820, width() - 48), qMin(650, height() - 48));
    auto frame = new QVBoxLayout(dialog);
    frame->setContentsMargins(0, 0, 0, 0);
    frame->setSpacing(0);
    frame->addWidget(new DialogHeader(t("Driver information", "معلومات التعريف"),
                                      deviceIcon(e.device.deviceClass), dialog, UiLanguage::isRtl()));
    auto content = new QWidget(dialog);
    auto box = new QVBoxLayout(content);
    box->setContentsMargins(22, 18, 22, 22);
    box->setSpacing(16);
    frame->addWidget(content, 1);
    auto hero = new AccentCard(content);
    auto summary = new QVBoxLayout(hero);
    summary->setContentsMargins(20, 16, 20, 18);
    summary->setSpacing(8);
    hero->setStyleSheet(Theme::tinted(QStringLiteral("QLabel{color:white;} QLabel#caption{color:#c4ebec;}")));
    auto name = copy(e.device.name, hero, "section");
    name->setStyleSheet(Theme::tinted(QStringLiteral("font-size:19px;font-weight:600;")));
    summary->addWidget(name);
    summary->addWidget(copy((candidate == 0 ? t("Current installed driver", "التعريف المثبت حاليًا")
                                            : t("Catalog driver", "تعريف من الكتالوج")) +
                                (c.version.isEmpty() ? QString() : QStringLiteral(" · ") + c.version),
                            hero, "caption"));
    box->addWidget(hero);
    auto scroll = new QScrollArea(content);
    scroll->setObjectName(QStringLiteral("driverDetailScroll"));
    scroll->viewport()->setObjectName(QStringLiteral("driverDetailViewport"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumSize(0, 0);
    auto data = new QWidget;
    data->setObjectName(QStringLiteral("driverDetailCanvas"));
    auto cards = new QVBoxLayout(data);
    cards->setContentsMargins(10, 8, 10, 8);
    cards->setSpacing(12);
    auto card = [&](const QString &heading, const QString &symbol, const QString &tone)
    {
        auto face = new SurfaceCard(data);
        face->setProperty("tone", tone);
        auto layout = new QVBoxLayout(face);
        layout->setContentsMargins(18, 15, 18, 20);
        layout->setSpacing(12);
        auto title = new QHBoxLayout;
        auto icon = copy(QString(), face);
        icon->setPixmap(VectorIcons::icon(symbol, Theme::tint(QColor("#00aaa9")), 22).pixmap(22, 22));
        icon->setFixedSize(24, 24);
        title->addWidget(icon);
        auto headingLabel = copy(heading, face, "settingTitle");
        headingLabel->setStyleSheet(Theme::tinted(QStringLiteral("font-size:17px;font-weight:600;")));
        title->addWidget(headingLabel, 1);
        layout->addLayout(title);
        auto fields = new QGridLayout;
        fields->setColumnStretch(0, 2);
        fields->setColumnStretch(1, 5);
        fields->setHorizontalSpacing(18);
        fields->setVerticalSpacing(11);
        layout->addLayout(fields);
        cards->addWidget(face);
        return fields;
    };
    auto field = [&](QGridLayout *fields, const QString &label, const QString &value)
    {
        const int n = fields->rowCount();
        auto heading = copy(label, data, "caption");
        auto text = copy(ltr(value.isEmpty() ? QStringLiteral("—") : value), data);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        text->setStyleSheet(Theme::tinted(QStringLiteral("font-size:14px;font-weight:400;")));
        fields->addWidget(heading, n, 0);
        fields->addWidget(text, n, 1);
    };
    auto release =
        card(t("Version and package", "الإصدار والحزمة"), QStringLiteral("layers"), QStringLiteral("blue"));
    field(release, t("Version", "الإصدار"), c.version);
    field(release, t("Date", "التاريخ"), c.date);
    field(release, t("Provider", "المزود"), c.provider);
    field(release, t("Driver package", "أرشيف التعريف"), QFileInfo(c.packageSource).fileName());
    auto identity =
        card(t("Device and INF", "الجهاز وملف INF"), QStringLiteral("chip"), QStringLiteral("violet"));
    field(identity, QStringLiteral("INF"), c.inf);
    field(identity, t("Section", "القسم"), c.section);
    field(identity, t("Hardware ID", "معرّف الجهاز"),
          c.hardwareId.isEmpty() ? e.device.hardwareId : c.hardwareId);
    field(identity, t("Device instance", "مثيل الجهاز"), e.device.instanceId);
    auto availability = card(t("Availability", "التوفر"), QStringLiteral("shield"), QStringLiteral("teal"));
    field(availability, t("Match / availability", "المطابقة / التوفر"),
          c.matchReason.isEmpty() ? (c.engineToken ? (c.local ? t("Available offline", "متاح أوفلاين")
                                                              : t("Download required", "يتطلب التنزيل"))
                                                   : t("Current installed driver", "التعريف المثبت حاليًا"))
                                  : c.matchReason);
    cards->addStretch();
    scroll->setWidget(data);
    box->addWidget(scroll, 1);
    auto actions = new QHBoxLayout;
    auto device = action(t("Device properties", "خصائص الجهاز"), content);
    device->setIcon(VectorIcons::icon(QStringLiteral("computer"), Theme::tint(QColor("#00aaa9")), 20));
    connect(device, &QPushButton::clicked, this,
            [this, e]()
            {
                windowsTool(QStringLiteral("rundll32.exe"),
                            QStringList() << QStringLiteral("devmgr.dll,DeviceProperties_RunDLL")
                                          << QStringLiteral("/DeviceID") << e.device.instanceId);
            });
    actions->addWidget(device, 1);
    auto select = action(t("Select this driver", "تحديد هذا التعريف"), content);
    select->setIcon(VectorIcons::icon(QStringLiteral("check"), Theme::tint(QColor("#00aaa9")), 20));
    select->setEnabled((c.engineToken && c.valid) || (candidate == 0 && reinstallCandidateIndex(e) > 0));
    connect(select, &QPushButton::clicked, this,
            [this, row, candidate, dialog]()
            {
                m_remoteChoices[m_catalog->entry(row).device.instanceId] = candidate;
                setDriver(row, true);
                dialog->accept();
                expert(0);
            });
    actions->addWidget(select, 1);
    box->addLayout(actions);
    return dialog;
}
void DriverPackShell::details(int row, int candidate)
{
    auto dialog = detailDialog(row, candidate);
    dialog->exec();
    delete dialog;
}
