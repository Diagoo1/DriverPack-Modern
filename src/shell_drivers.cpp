// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the Drivers page and driver details.
#include "shell_common.h"

void DriverPackShell::section(QVBoxLayout *box, const QString &title)
{
    auto group = new QWidget;
    group->setObjectName(QStringLiteral("drpGroup"));
    auto bar = new QHBoxLayout(group);
    bar->setContentsMargins(4, 12, 4, 0);
    bar->setSpacing(10);
    auto name = copy(title, group, "section");
    name->setWordWrap(false);
    bar->addWidget(name);
    bar->addStretch(1);
    box->addWidget(group);
}
// The card above a list: what the list is, how many it holds and what can be done with all of it.
QWidget *DriverPackShell::listHeader(QVBoxLayout *box, const QString &icon, const QColor &tone, const QString &title,
                                     const QString &note, int count)
{
    auto card = new SurfaceCard(box->parentWidget());
    card->setObjectName(QStringLiteral("listHeader"));
    auto line = new QHBoxLayout(card);
    line->setContentsMargins(16, 12, 16, 12);
    line->setSpacing(14);
    line->addWidget(new IconTile(icon, tone, card, 46));
    auto words = new QVBoxLayout;
    words->setSpacing(3);
    auto first = new QHBoxLayout;
    first->setSpacing(10);
    auto name = copy(title, card, "heading");
    name->setWordWrap(false);
    name->setStyleSheet(QStringLiteral("font-size:18px;"));
    first->addWidget(name);
    if (count > 0)
        first->addWidget(countChip(count, card), 0, Qt::AlignVCenter);
    first->addStretch(1);
    words->addLayout(first);
    words->addWidget(copy(note, card, "caption"));
    line->addLayout(words, 1);
    box->addWidget(card);
    return card;
}
QWidget *DriverPackShell::driverHeader(QVBoxLayout *box, int kind, const QVector<int> &rows)
{
    const QString icons[] = {QStringLiteral("refresh"), QStringLiteral("download"), QStringLiteral("alert"),
                             QStringLiteral("check")};
    const QColor tones[] = {Tone::update(), Tone::warning(), Tone::bad(), Tone::good()};
    const QString titles[] = {t("Driver updates", "تحديثات التعريفات"), t("Driver installation", "تثبيت التعريفات الناقصة"),
                              t("Devices with a problem", "أجهزة بها مشكلة"),
                              t("Installed and alternative drivers", "التعريفات المثبتة والبديلة")};
    const QString notes[] = {t("Newer versions found in your library", "إصدارات أحدث موجودة في مكتبتك"),
                             t("Devices that have no driver yet", "أجهزة ليس لها تعريف حتى الآن"),
                             t("Windows reports a problem with them", "ويندوز يبلّغ عن مشكلة فيها"),
                             t("Already working; change one only if you need to", "تعمل بالفعل؛ لا تغيّرها إلا عند الحاجة")};
    auto group = listHeader(box, icons[kind], tones[kind], titles[kind], notes[kind], rows.size());
    auto bar = static_cast<QHBoxLayout *>(group->layout());
    // The group's check box lines up with the check boxes of its rows.
    bar->setContentsMargins(UiLanguage::isRtl() ? 68 : 16, 12, UiLanguage::isRtl() ? 16 : 68, 12);
    if (!rows.isEmpty())
    {
        if (rows.size() > 1)
        bar->addWidget(copy(t("Select all", "تحديد الكل"), group, "caption"), 0, Qt::AlignVCenter);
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
    return group;
}
QVector<QVector<int>> DriverPackShell::driverGroups() const
{
    QVector<QVector<int>> groups(DriverGroups);
    for (int i = 0; i < m_catalog->size(); ++i)
    {
        const auto &e = m_catalog->entryRef(i);
        bool has = false;
        for (const auto &c : e.candidates)
            has = has || c.engineToken;
        if (!e.installedDriverPresent && has)
            groups[MissingGroup] << i;
        else if (driverStatus(e) == QStringLiteral("Upgrade"))
            groups[UpdateGroup] << i;
        else if (e.device.hasProblem)
            groups[ProblemGroup] << i;
        else if (has)
            groups[CurrentGroup] << i;
    }
    return groups;
}
QPushButton *DriverPackShell::selectionBar(QWidget *page, bool softwareOnly)
{
    auto bar = new SurfaceCard(page);
    bar->setObjectName(QStringLiteral("selectionBar"));
    bar->setProperty("softwareOnly", softwareOnly);
    auto line = new QHBoxLayout(bar);
    line->setContentsMargins(16, 12, 12, 12);
    line->setSpacing(14);
    line->addWidget(new IconTile(QStringLiteral("check"), Tone::good(), bar, 42));
    auto words = new QVBoxLayout;
    words->setSpacing(2);
    auto count = copy(QString(), bar, "selectionText");
    count->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;"));
    words->addWidget(count);
    words->addWidget(copy(t("You review everything once more before it starts.", "ستراجع كل شيء مرة أخرى قبل البدء."), bar, "caption"));
    line->addLayout(words, 1);
    auto clear = action(t("Clear selection", "إلغاء التحديد"), bar);
    clear->setFixedHeight(48);
    connect(clear, &QPushButton::clicked, this,
            [this, softwareOnly]()
            {
                if (busy())
                    return;
                m_programSelection.clear();
                if (!softwareOnly)
                {
                    m_remote.clear();
                    m_remoteChoices.clear();
                    m_catalog->selectAll(false);
                }
                updateCounts();
            });
    line->addWidget(clear);
    auto install = action(QString(), bar, true);
    install->setFixedHeight(48);
    install->setStyleSheet(QStringLiteral("font-size:16px;"));
    install->setIcon(VectorIcons::icon(QStringLiteral("install"), Qt::white, 22));
    install->setIconSize(QSize(22, 22));
    line->addWidget(install);
    bar->hide();
    auto margin = new QHBoxLayout;
    margin->setContentsMargins(28, 10, 28, 14);
    margin->addWidget(bar);
    static_cast<QVBoxLayout *>(page->layout())->addLayout(margin);
    return install;
}
void DriverPackShell::buildDrivers(QWidget *page)
{
    QVBoxLayout *box;
    auto body = pageBody(page, &box);
    // Keep the card width stable when an expansion first needs scrolling.
    page->findChild<QScrollArea *>()->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    box->setSpacing(12);
    QHBoxLayout *header;
    auto hero = pageHero(body, QStringLiteral("wrench"), t("Drivers for this computer", "تعريفات هذا الكمبيوتر"),
                         t("Choose what to install. Everything is reviewed before it starts.",
                           "اختر ما تريد تثبيته، وستتم مراجعة كل شيء قبل البدء."),
                         &header);
    auto suggested = action(t("Select recommended", "تحديد الموصى به"), hero);
    suggested->setIcon(VectorIcons::icon(QStringLiteral("check"), Qt::white, 20));
    connect(suggested, &QPushButton::clicked, this,
            [this]()
            {
                if (!busy())
                    selectRecommended();
            });
    header->addWidget(suggested, 0, Qt::AlignVCenter);
    m_primary = action(t("Scan this computer", "فحص هذا الكمبيوتر"), hero, true);
    m_primary->setIcon(VectorIcons::icon(QStringLiteral("scan"), Qt::white, 20));
    m_primary->setIconSize(QSize(20, 20));
    header->addWidget(m_primary, 0, Qt::AlignVCenter);
    box->addWidget(hero);
    connect(m_primary, &QPushButton::clicked, this,
            [this]()
            {
                if (!m_capture && !m_demo)
                    beginScan();
            });
    const auto groups = driverGroups();
    if (m_driverFilter >= 0 && groups[m_driverFilter].isEmpty())
        m_driverFilter = -1;
    auto tiles = new QHBoxLayout;
    tiles->setSpacing(12);
    const QString symbols[] = {QStringLiteral("refresh"), QStringLiteral("download"), QStringLiteral("alert"),
                               QStringLiteral("check")};
    const QString meanings[] = {t("Driver updates", "تحديثات التعريفات"), t("Missing drivers", "تعريفات ناقصة"),
                                t("Devices with a problem", "أجهزة بها مشكلة"),
                                t("Up to date", "محدّثة")};
    const QColor tones[] = {Tone::update(), Tone::warning(), Tone::bad(), Tone::good()};
    for (int i = 0; i < DriverGroups; ++i)
    {
        auto tile = new StatTile(symbols[i], QString::number(groups[i].size()), meanings[i], tones[i], body);
        tile->setCheckable(true);
        tile->setChecked(m_driverFilter == i);
        tile->setEnabled(!groups[i].isEmpty());
        tile->setToolTip(m_driverFilter == i ? t("Show the whole list", "عرض القائمة كلها")
                                             : t("Show only this group", "عرض هذه المجموعة فقط"));
        connect(tile, &QAbstractButton::clicked, this,
                [this, i]()
                {
                    m_driverFilter = m_driverFilter == i ? -1 : i;
                    QTimer::singleShot(0, this,
                                       [this]()
                                       {
                                           if (m_page == 0 && m_root->currentWidget() == m_expert)
                                               expert(0);
                                       });
                });
        tiles->addWidget(tile, 1);
    }
    box->addLayout(tiles);
    // What the list shows; opened from the button in the first list header.
    auto toolbar = new SurfaceCard(body);
    toolbar->setObjectName(QStringLiteral("viewOptionsPanel"));
    auto options = new QHBoxLayout(toolbar);
    options->setContentsMargins(20, 14, 16, 14);
    options->setSpacing(12);
    auto switches = new QVBoxLayout;
    switches->setSpacing(12);
    options->addLayout(switches, 1);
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
    switches->addWidget(installed, 0, Qt::AlignLeft);
    switches->addWidget(additional, 0, Qt::AlignLeft);
    auto settingsLink = action(t("Settings", "الإعدادات"), toolbar);
    settingsLink->setIcon(VectorIcons::icon(QStringLiteral("settings"), Theme::color("link", m_dark), 18));
    settingsLink->setIconSize(QSize(18, 18));
    settingsLink->setToolTip(t("Software and driver utilities can be enabled or disabled in Settings",
                               "يمكن تفعيل البرامج وأدوات التعريفات أو إخفاؤها من الإعدادات"));
    settingsLink->setAccessibleName(settingsLink->toolTip());
    connect(settingsLink, &QPushButton::clicked, this, [this]() { expert(5); });
    if (m_additional)
    {
        auto fields = action(t("Choose details…", "اختيار التفاصيل…"), toolbar);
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
        options->addWidget(fields);
    }
    options->addWidget(settingsLink);
    QWidget *firstHeader = 0;
    auto shown = [&](int group)
    {
        const bool open = m_driverFilter < 0 ? group != CurrentGroup || m_showInstalled : m_driverFilter == group;
        return open ? groups[group] : QVector<int>();
    };
    const auto missing = shown(MissingGroup), updates = shown(UpdateGroup), current = shown(CurrentGroup),
               broken = shown(ProblemGroup);
    auto list = [&](int kind, const QVector<int> &rows)
    {
        if (rows.isEmpty())
            return;
        auto heading = driverHeader(box, kind, rows);
        if (!firstHeader)
            firstHeader = heading;
        for (int i : rows)
        {
            auto family = new SurfaceCard(body);
            family->setObjectName(QStringLiteral("driverFamily"));
            family->setProperty("tone", QStringLiteral("blue"));
            auto familyBox = new QVBoxLayout(family);
            familyBox->setContentsMargins(5, 5, 5, 5);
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
    list(MissingGroup, missing);
    list(UpdateGroup, updates);
    list(CurrentGroup, current);
    list(ProblemGroup, broken);
    if (!firstHeader)
        firstHeader = listHeader(box, QStringLiteral("check"), Tone::good(), t("Your drivers", "تعريفات جهازك"),
                                 t("Nothing needs attention right now", "لا يوجد ما يحتاج إلى انتباهك الآن"), 0);
    auto view = action(t("View options", "خيارات العرض"), firstHeader);
    view->setObjectName(QStringLiteral("viewOptions"));
    view->setIcon(VectorIcons::icon(QStringLiteral("sliders"), Theme::color("link", m_dark), 18));
    view->setIconSize(QSize(18, 18));
    connect(view, &QPushButton::clicked, this,
            [this, toolbar]()
            {
                m_viewOptions = !m_viewOptions;
                toolbar->setVisible(m_viewOptions);
            });
    auto headerLine = static_cast<QHBoxLayout *>(firstHeader->layout());
    headerLine->insertWidget(2, view, 0, Qt::AlignVCenter);
    headerLine->insertSpacing(3, 6);
    box->insertWidget(box->indexOf(firstHeader) + 1, toolbar);
    toolbar->setVisible(m_viewOptions);
    if (missing.isEmpty() && updates.isEmpty() && !m_showInstalled && m_driverFilter < 0)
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
    if (m_driverFilter < 0 && m_settings->value(QStringLiteral("driverpack/showSoftware"), true).toBool())
    {
        section(box, t("Driver toolkits", "أدوات التعريفات"));
        for (int i = 0; i < m_programs.size(); ++i)
            if (m_programs[i].toolkit && !m_programs[i].excluded)
                programRow(box, i, true);
    }
    box->addStretch();
    m_footerPrimary = selectionBar(page, false);
    connect(m_footerPrimary, &QPushButton::clicked, this, [this]() { startInstall(); });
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
    layout->setSpacing(alternative ? 20 : 14);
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
        const QString symbol = deviceIcon(e.device.deviceClass);
        layout->addWidget(new IconTile(symbol, Tone::device(symbol), line, compact() ? 38 : 48));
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
        title->setStyleSheet(Theme::tinted(QStringLiteral("font-size:16px;font-weight:700;")));
        titleLine->addWidget(title);
        const QString status = driverStatus(e);
        const bool absent = !e.installedDriverPresent && c.engineToken;
        titleLine->addWidget(
            absent                                      ? new StatePill(t("Missing", "ناقص"), Tone::warning(), line)
            : status == QStringLiteral("Upgrade")       ? new StatePill(t("Update", "تحديث"), Tone::update(), line)
            : e.device.hasProblem                       ? new StatePill(t("Problem", "مشكلة"), Tone::bad(), line)
            : status == QStringLiteral("Reinstall")     ? new StatePill(t("Reinstall", "إعادة تثبيت"), Tone::quiet(), line)
            : status == QStringLiteral("Downgrade")     ? new StatePill(t("Downgrade", "إصدار أقدم"), Tone::warning(), line)
                                                        : new StatePill(t("Installed", "مثبت"), Tone::good(), line));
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
        // The installed version, an arrow and the version in the library, in fixed columns.
        auto column = [&](const QString &label, const QString &value, bool strong)
        {
            auto cell = new QWidget(line);
            cell->setAttribute(Qt::WA_TransparentForMouseEvents);
            cell->setFixedWidth(136);
            auto pair = new QVBoxLayout(cell);
            pair->setContentsMargins(0, 0, 0, 0);
            pair->setSpacing(3);
            auto name = new OneLineLabel(label, cell, "caption");
            name->setStyleSheet(QStringLiteral("font-size:12px;"));
            auto number = new OneLineLabel(value.isEmpty() ? QStringLiteral("—") : ltr(value), cell, "body");
            number->setStyleSheet(QStringLiteral("font-size:14px;font-weight:%1;color:%2;")
                                      .arg(strong ? QStringLiteral("700") : QStringLiteral("400"),
                                           Theme::color(strong ? "link" : "text", m_dark).name()));
            pair->addStretch(1);
            pair->addWidget(name);
            pair->addWidget(number);
            pair->addStretch(1);
            layout->addWidget(cell);
            return cell;
        };
        column(t("Current version", "الإصدار الحالي"), e.device.driverVersion, false)->setProperty("wideOnly", 780);
        auto arrow = new QLabel(line);
        arrow->setAttribute(Qt::WA_TransparentForMouseEvents);
        arrow->setFixedWidth(20);
        arrow->setProperty("wideOnly", 780);
        QPixmap point = VectorIcons::pixmap(QStringLiteral("chevron-right"), Theme::color("muted", m_dark), 18);
        if (UiLanguage::isRtl())
            point = QPixmap::fromImage(point.toImage().mirrored(true, false));
        arrow->setPixmap(point);
        layout->addWidget(arrow);
        column(t("In the library", "في المكتبة"), c.version, driverStatus(e) == QStringLiteral("Upgrade") || !e.installedDriverPresent);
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
    name->setStyleSheet(Theme::tinted(QStringLiteral("font-size:19px;font-weight:700;")));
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
        headingLabel->setStyleSheet(Theme::tinted(QStringLiteral("font-size:17px;font-weight:700;")));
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
