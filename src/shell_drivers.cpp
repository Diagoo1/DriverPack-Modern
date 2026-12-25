// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the Drivers page and driver details.
#include "page_scroll.h"
#include "shell_common.h"

// The columns at the end of the rows and of the titles above them.
enum { RowSide = 15, VersionWide = 152, DateWide = 104, StateWide = 150, MenuWide = 34 };

void DriverPackShell::section(QVBoxLayout *box, const QString &title)
{
    listHeader(box, QString(), QColor(), title, QString(), 0);
}
// Every section is one card. This starts a new one with its title band; what is added with
// groupRows() afterwards stands below the band in the same card.
QWidget *DriverPackShell::listHeader(QVBoxLayout *box, const QString &icon, const QColor &tone, const QString &title,
                                     const QString &note, int count)
{
    if (box->count())
        box->addSpacing(qMax(0, 26 - box->spacing()));
    auto card = new GroupCard(box->parentWidget());
    auto group = new ClickRow(card);
    group->setObjectName(QStringLiteral("drpGroup"));
    group->setCursor(Qt::ArrowCursor);
    group->setMinimumHeight(48);
    auto line = new QHBoxLayout(group);
    line->setContentsMargins(RowSide, 7, RowSide, 7);
    line->setSpacing(12);
    if (!icon.isEmpty())
        line->addWidget(new IconTile(icon, tone, group, 34));
    auto words = new QVBoxLayout;
    words->setSpacing(1);
    auto first = new QHBoxLayout;
    first->setSpacing(10);
    auto name = copy(title, group, "heading");
    name->setWordWrap(false);
    name->setStyleSheet(QStringLiteral("font-size:16px;"));
    first->addWidget(name);
    if (count > 0)
        first->addWidget(countChip(count, group), 0, Qt::AlignVCenter);
    first->addStretch(1);
    words->addLayout(first);
    if (!note.isEmpty())
        words->addWidget(copy(note, group, "caption"));
    line->addLayout(words, 1);
    line->setAlignment(words, Qt::AlignVCenter);
    card->setHead(group);
    box->addWidget(card);
    return group;
}
// Devices are listed by what they do, the way people look for them.
struct DeviceFamily
{
    const char *icon, *english, *arabic;
};
static const DeviceFamily deviceFamilies[] = {{"monitor", "Display", "الشاشة والعرض"},
                                              {"network", "Network and Bluetooth", "الشبكة والبلوتوث"},
                                              {"audio", "Sound", "الصوت"},
                                              {"chip", "Chipset and system", "الشيبست والنظام"},
                                              {"storage", "Storage and USB", "التخزين وUSB"},
                                              {"mouse", "Input and cameras", "الإدخال والكاميرات"},
                                              {"layers", "Driver software", "برمجيات التعريفات"},
                                              {"apps", "Other devices", "أجهزة أخرى"}};
enum { DeviceFamilies = sizeof(deviceFamilies) / sizeof(deviceFamilies[0]) };
static int deviceFamily(const QString &deviceClass)
{
    const QString klass = deviceClass.toLower();
    auto any = [&klass](std::initializer_list<const char *> names)
    {
        for (const char *name : names)
            if (klass.contains(QLatin1String(name)))
                return true;
        return false;
    };
    if (any({"software", "extension"}))
        return 6;
    if (any({"display", "monitor"}))
        return 0;
    if (klass == QStringLiteral("net") || any({"network", "bluetooth", "modem", "netservice"}))
        return 1;
    if (any({"media", "audio", "sound"}))
        return 2;
    if (any({"hid", "mouse", "keyboard", "camera", "image", "biometric", "printer", "printqueue"}))
        return 5;
    if (any({"usb", "storage", "scsi", "hdc", "disk", "volume", "cdrom", "ports", "mtd", "sdhost"}))
        return 4;
    if (any({"system", "processor", "firmware", "security", "battery", "computer"}))
        return 3;
    return 7;
}
QWidget *DriverPackShell::driverHeader(QVBoxLayout *box, int family, const QVector<int> &shown, const QVector<int> &rows)
{
    const auto &kind = deviceFamilies[family];
    auto group = listHeader(box, QString::fromLatin1(kind.icon), Tone::update(), t(kind.english, kind.arabic), QString(), shown.size());
    auto bar = static_cast<QHBoxLayout *>(group->layout());
    // The titles and the check box stand above the columns of the rows.
    const int menu = RowSide + MenuWide + 14;
    bar->setContentsMargins(UiLanguage::isRtl() ? menu : RowSide, 7, UiLanguage::isRtl() ? RowSide : menu, 7);
    bar->setSpacing(14);
    auto column = [&](const QString &text)
    {
        auto label = new OneLineLabel(text, group, "caption");
        label->setFixedWidth(VersionWide);
        bar->addWidget(label, 0, Qt::AlignVCenter);
        return label;
    };
    column(t("Current version", "الإصدار الحالي"))->setProperty("wideOnly", 780);
    auto gap = new QWidget(group);
    gap->setFixedSize(20, 1);
    gap->setProperty("wideOnly", 780);
    bar->addWidget(gap);
    column(t("In the library", "في المكتبة"));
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
    // The dock and its margins disappear together with the bar.
    auto dock = new QWidget(page);
    dock->setObjectName(QStringLiteral("selectionDock"));
    auto bar = new SurfaceCard(dock);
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
    install->setIcon(VectorIcons::icon(QStringLiteral("install"), Theme::fillInk(m_dark), 22));
    install->setIconSize(QSize(22, 22));
    line->addWidget(install);
    bar->hide();
    dock->hide();
    auto margin = new QHBoxLayout(dock);
    margin->setContentsMargins(28, 10, 28, 14);
    margin->addWidget(bar);
    static_cast<QVBoxLayout *>(page->layout())->addWidget(dock);
    return install;
}
void DriverPackShell::buildDrivers(QWidget *page)
{
    QVBoxLayout *box;
    auto body = pageBody(page, &box);
    // Keep the card width stable when an expansion first needs scrolling.
    page->findChild<QScrollArea *>()->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    box->setContentsMargins(28, 0, 28, 30);
    box->setSpacing(10);
    QHBoxLayout *header;
    const auto groups = driverGroups();
    const int updates = groups[UpdateGroup].size(), missing = groups[MissingGroup].size();
    auto hero = pageHero(page, "drivers", updates + missing ? readyText(updates, missing) : t("Drivers for this computer", "تعريفات هذا الكمبيوتر"),
                         m_model, &header);
    auto suggested = action(t("Select recommended", "تحديد الموصى به"), hero);
    suggested->setIcon(VectorIcons::icon(QStringLiteral("check"), Theme::color("link", m_dark), 20));
    connect(suggested, &QPushButton::clicked, this,
            [this]()
            {
                if (!busy())
                    selectRecommended();
            });
    header->addWidget(suggested, 0, Qt::AlignVCenter);
    m_primary = action(t("Scan this computer", "فحص هذا الكمبيوتر"), hero);
    m_primary->setIcon(VectorIcons::icon(QStringLiteral("scan"), Theme::color("link", m_dark), 20));
    m_primary->setIconSize(QSize(20, 20));
    header->addWidget(m_primary, 0, Qt::AlignVCenter);
    connect(m_primary, &QPushButton::clicked, this,
            [this]()
            {
                if (!m_capture && !m_demo)
                    beginScan();
            });
    if (m_driverFilter >= 0 && groups[m_driverFilter].isEmpty())
        m_driverFilter = -1;
    // The states of the devices and the options stand on the band under the title; the device types begin the content.
    auto filters = new QWidget(body);
    filters->setObjectName(QStringLiteral("driverFilters"));
    auto filterRows = new QVBoxLayout(filters);
    filterRows->setContentsMargins(0, 0, 0, 0);
    filterRows->setSpacing(24);
    auto toolbar = new SurfaceCard(filters);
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
                refreshDrivers();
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
    {
        auto fields = action(t("Choose details…", "اختيار التفاصيل…"), toolbar);
        fields->setVisible(m_additional);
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
                auto apply = action(t("Apply", "تطبيق"), content, true);
                connect(apply, &QPushButton::clicked, &panel, &QDialog::accept);
                commands->addWidget(apply);
                layout->addLayout(commands);
                if (panel.exec() == QDialog::Accepted)
                {
                    for (int i = 0; i < choices.size(); ++i)
                        m_settings->setValue(QStringLiteral("driverpack/view/") +
                                                 QString::fromLatin1(keys[i]),
                                             choices[i]->isChecked());
                    refreshDrivers();
                }
            });
        options->addWidget(fields);
    }
    options->addWidget(settingsLink);
    const auto kindsListed = driverFamilies(-1);
    if (m_deviceFilter >= 0 && kindsListed[m_deviceFilter].isEmpty())
        m_deviceFilter = -1;
    if (m_deviceFilter >= 0 && m_driverFilter >= 0 && driverFamilies(m_driverFilter)[m_deviceFilter].isEmpty())
        m_deviceFilter = -1;
    // The pressed button finishes its own event first.
    auto relist = [this]() { QTimer::singleShot(0, this, [this]() { refreshDrivers(); }); };
    // One small tile for each device type, all in one row; pressing it again brings the whole list back.
    auto kinds = new KindRow(filters);
    for (int i = 0; i < DeviceFamilies; ++i)
    {
        if (kindsListed[i].isEmpty())
            continue;
        int ready = 0;
        for (int row : kindsListed[i])
            ready += groups[UpdateGroup].contains(row) || groups[MissingGroup].contains(row);
        auto tile = new KindTile(QString::fromLatin1(deviceFamilies[i].icon), t(deviceFamilies[i].english, deviceFamilies[i].arabic),
                                 ready ? t("Updates: %1", "التحديثات: %1").arg(ready)
                                       : t("Devices: %1", "الأجهزة: %1").arg(kindsListed[i].size()),
                                 ready ? ready : kindsListed[i].size(), ready > 0, kinds);
        kinds->add(tile);
        tile->setProperty("deviceKind", i);
        connect(tile, &QAbstractButton::clicked, this,
                [this, i, relist]()
                {
                    m_deviceFilter = m_deviceFilter == i ? -1 : i;
                    // A type without devices in the chosen state shows all of its devices.
                    if (m_deviceFilter >= 0 && m_driverFilter >= 0 && driverFamilies(m_driverFilter)[i].isEmpty())
                        m_driverFilter = -1;
                    relist();
                });
    }
    auto band = new QWidget(filters);
    auto choices = new QHBoxLayout(band);
    choices->setContentsMargins(0, 0, 0, 0);
    band->setProperty("pageBand", true);
    choices->setSpacing(12);
    auto chips = new ChipRow(band);
    auto chip = [&](const QString &icon, const QString &name, int count, int state)
    {
        if (state >= 0 && !count)
            return;
        auto face = new FilterChip(icon, name, count, chips);
        face->setProperty("driverGroup", state);
        connect(face, &QAbstractButton::clicked, this,
                [this, state, relist]()
                {
                    m_driverFilter = m_driverFilter == state ? -1 : state;
                    if (state < 0 || (m_deviceFilter >= 0 && driverFamilies(m_driverFilter)[m_deviceFilter].isEmpty()))
                        m_deviceFilter = -1;
                    relist();
                });
    };
    int all = 0;
    for (int i = 0; i < DriverGroups; ++i)
        all += i == CurrentGroup && !m_showInstalled ? 0 : groups[i].size();
    chip(QString(), t("All devices", "كل الأجهزة"), all, -1);
    chip(QStringLiteral("refresh"), t("Driver updates", "تحديثات التعريفات"), groups[UpdateGroup].size(), UpdateGroup);
    chip(QStringLiteral("download"), t("Missing drivers", "تعريفات ناقصة"), groups[MissingGroup].size(), MissingGroup);
    chip(QStringLiteral("alert"), t("Device problems", "أجهزة بها مشكلة"), groups[ProblemGroup].size(), ProblemGroup);
    chip(QStringLiteral("check"), t("Up to date", "محدّثة"), groups[CurrentGroup].size(), CurrentGroup);
    choices->addWidget(chips, 1);
    auto view = action(t("View options", "خيارات العرض"), band);
    view->setObjectName(QStringLiteral("viewOptions"));
    view->setFixedHeight(36);
    view->setIcon(VectorIcons::icon(QStringLiteral("sliders"), Theme::color("link", m_dark), 18));
    view->setIconSize(QSize(18, 18));
    connect(view, &QPushButton::clicked, this,
            [this, toolbar]()
            {
                Curtain *before = curtain();
                m_viewOptions = !m_viewOptions;
                toolbar->setVisible(m_viewOptions);
                if (before)
                    before->reveal(m_pages, 0);
            });
    choices->addWidget(view, 0, Qt::AlignTop);
    filterRows->addWidget(band);
    filterRows->addWidget(toolbar);
    filterRows->addWidget(kinds);
    toolbar->setVisible(m_viewOptions);
    box->addWidget(filters);
    // The list is another part of the page, not one more row of the choices.
    box->addSpacing(14);
    auto list = new QWidget(body);
    list->setObjectName(QStringLiteral("driverList"));
    fillDriverList(list);
    box->addWidget(list);
    box->addStretch();
    m_footerPrimary = selectionBar(page, false);
    connect(m_footerPrimary, &QPushButton::clicked, this, [this]() { startInstall(); });
    markDriverFilters(page);
    updateCounts();
}
QStringList DriverPackShell::deviceFamilyNames(const QStringList &classes) const
{
    QStringList names;
    for (int family = 0; family < DeviceFamilies; ++family)
        for (const QString &name : classes)
            if (family < 6 && deviceFamily(name) == family)
            {
                names << t(deviceFamilies[family].english, deviceFamilies[family].arabic);
                break;
            }
    return names;
}
QVector<QVector<int>> DriverPackShell::driverFamilies(int state) const
{
    const auto groups = driverGroups();
    QVector<QVector<int>> families(DeviceFamilies);
    // Inside every device type: what needs a driver first, what already works last.
    for (int group : {MissingGroup, UpdateGroup, ProblemGroup, CurrentGroup})
        if (state < 0 ? group != CurrentGroup || m_showInstalled : state == group)
            for (int row : groups[group])
                families[deviceFamily(m_catalog->entryRef(row).device.deviceClass)] << row;
    return families;
}
void DriverPackShell::markDriverFilters(QWidget *page)
{
    for (auto button : page->findChildren<QAbstractButton *>())
    {
        const QVariant state = button->property("driverGroup"), kind = button->property("deviceKind");
        if (state.isValid())
            button->setChecked(m_driverFilter == state.toInt());
        if (!kind.isValid())
            continue;
        button->setChecked(m_deviceFilter == kind.toInt());
        button->setToolTip(button->isChecked() ? t("Show the whole list", "عرض القائمة كلها")
                                               : t("Show only this group", "عرض هذه المجموعة فقط"));
    }
}
void DriverPackShell::refreshDrivers()
{
    QWidget *page = m_page == 0 && m_root->currentWidget() == m_expert ? m_pages->currentWidget() : 0;
    QWidget *old = page ? page->findChild<QWidget *>(QStringLiteral("driverList")) : 0;
    if (!old)
        return;
    Curtain *before = curtain();
    auto place = static_cast<QVBoxLayout *>(old->parentWidget()->layout());
    auto list = new QWidget(old->parentWidget());
    list->setObjectName(QStringLiteral("driverList"));
    fillDriverList(list);
    for (auto button : list->findChildren<QAbstractButton *>())
        if (button->toolTip().isEmpty() && !button->text().isEmpty())
            button->setToolTip(button->text());
    const int at = place->indexOf(old);
    place->removeWidget(old);
    old->hide();
    old->setParent(0);
    old->deleteLater();
    place->insertWidget(at, list);
    if (auto fields = page->findChild<QPushButton *>(QStringLiteral("driverFieldPicker")))
        fields->setVisible(m_additional);
    list->show();
    markDriverFilters(page);
    updateCounts();
    if (before)
        before->reveal(m_pages, 0);
}
// Everything below the filters. It is replaced as a whole when one of them changes.
void DriverPackShell::fillDriverList(QWidget *list)
{
    auto box = new QVBoxLayout(list);
    box->setContentsMargins(0, 0, 0, 0);
    box->setSpacing(10);
    QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    policy.setHeightForWidth(true);
    list->setSizePolicy(policy);
    const auto groups = driverGroups();
    auto shown = [&](int group)
    {
        const bool open = m_driverFilter < 0 ? group != CurrentGroup || m_showInstalled : m_driverFilter == group;
        return open ? groups[group] : QVector<int>();
    };
    const auto missing = shown(MissingGroup), updates = shown(UpdateGroup), current = shown(CurrentGroup);
    const auto listed = driverFamilies(m_driverFilter);
    QVector<QVector<int>> wanted(DeviceFamilies);
    for (int family = 0; family < DeviceFamilies; ++family)
        for (int row : listed[family])
            if (!current.contains(row))
                wanted[family] << row;
    // Types with something to install come first.
    QVector<int> order;
    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < DeviceFamilies; ++i)
            if (!listed[i].isEmpty() && wanted[i].isEmpty() == (pass == 1) && (m_deviceFilter < 0 || m_deviceFilter == i))
                order << i;
    // The whole list shows what can be improved first; everything else follows under its own title.
    // One chosen type stays in a single card.
    struct Part
    {
        int family;
        QVector<int> rows;
        bool settled;
    };
    QVector<Part> parts;
    int settled = 0;
    if (m_deviceFilter < 0 && m_driverFilter < 0)
    {
        for (int family : order)
            if (!wanted[family].isEmpty())
                parts << Part{family, wanted[family], false};
        const bool divided = !parts.isEmpty();
        for (int family : order)
        {
            QVector<int> rest;
            for (int row : listed[family])
                if (!wanted[family].contains(row))
                    rest << row;
            if (!rest.isEmpty())
                parts << Part{family, rest, divided};
            settled += rest.size();
        }
    }
    else
        for (int family : order)
            parts << Part{family, listed[family], false};
    bool titled = false;
    for (const Part &part : parts)
    {
        const int family = part.family;
        if (part.settled && !titled)
        {
            titled = true;
            listHeader(box, QStringLiteral("check"), Tone::good(),
                       t("Nothing newer in the library", "لا يوجد أحدث منها في المكتبة"),
                       t("These devices already work. You can still reinstall a driver or go back to an older one.",
                         "هذه الأجهزة تعمل بالفعل. يمكنك إعادة تثبيت تعريف أو الرجوع لإصدار أقدم."),
                       settled)
                ->setProperty("settledDrivers", true);
        }
        auto head = driverHeader(box, family, part.rows,
                     m_driverFilter < 0 && m_deviceFilter >= 0 && !wanted[family].isEmpty() ? wanted[family]
                                                                                            : part.rows);
        auto card = static_cast<GroupCard *>(head->parentWidget());
        for (int i : part.rows)
        {
            auto device = new QWidget(card);
            device->setObjectName(QStringLiteral("driverFamily"));
            auto familyBox = new QVBoxLayout(device);
            familyBox->setContentsMargins(0, 0, 0, 0);
            familyBox->setSpacing(4);
            familyBox->setAlignment(Qt::AlignTop);
            driverRow(familyBox, i);
            const auto e = m_catalog->entry(i);
            auto alternatives = new DriverAlternatives(device);
            auto versions = new QVBoxLayout(alternatives->canvas());
            versions->setContentsMargins(DriverAlternatives::Side + 4, 3, DriverAlternatives::Side + 4, DriverAlternatives::Under + 4);
            versions->setSpacing(4);
            alternatives->populate = [this, i, versions, e]()
            {
                const int offered = offeredCandidate(e);
                QStringList shown;
                for (int j = 0; j < e.candidates.size(); ++j)
                {
                    // One package often lists a version once for every Windows build; the best match stands for all.
                    const auto &c = e.candidates[j];
                    const QString key = QStringList({c.version, c.date, c.provider, QFileInfo(c.packageSource).fileName()})
                                            .join(QLatin1Char('\n'));
                    const bool needed = j == 0 || j == offered || j == e.chosenCandidate || c.recommended;
                    if (!needed && (shown.contains(key) ||
                                    (offered > 0 && offered < e.candidates.size() &&
                                     e.candidates[offered].version == c.version && e.candidates[offered].date == c.date &&
                                     e.candidates[offered].provider == c.provider &&
                                     e.candidates[offered].packageSource == c.packageSource)))
                        continue;
                    if (j)
                        shown << key;
                    versionRow(versions, i, j);
                }
            };
            familyBox->addWidget(alternatives);
            alternatives->setOpen(m_expanded.contains(e.device.instanceId), false);
            card->rows()->addWidget(device);
        }
    }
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
        auto coverage = new SurfaceCard(list);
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
    if (m_driverFilter < 0 && m_deviceFilter < 0 && m_settings->value(QStringLiteral("driverpack/showSoftware"), true).toBool())
    {
        listHeader(box, QStringLiteral("settings"), Tone::update(), t("Driver toolkits", "أدوات التعريفات"), QString(), 0);
        for (int i = 0; i < m_programs.size(); ++i)
            if (m_programs[i].toolkit && !m_programs[i].excluded)
                programRow(box, i, true);
    }
}
void DriverPackShell::watchTick(QAbstractButton *tick, int row, int candidate)
{
    const QString id = m_catalog->entryRef(row).device.instanceId;
    tick->setProperty("driverRowIndex", row);
    tick->setProperty("driverCandidateIndex", candidate);
    tick->setToolTip(t("Select this driver", "تحديد هذا التعريف"));
    connect(tick, &QAbstractButton::toggled, this,
            [this, row, candidate, id](bool value)
            {
                if (candidate >= 0 && value)
                    m_remoteChoices[id] = candidate;
                setDriver(row, value);
            });
}
QPushButton *DriverPackShell::driverMenu(QWidget *line, int row, int candidate)
{
    auto more = action(QStringLiteral("⋮"), line);
    more->setFixedWidth(MenuWide);
    more->setObjectName(QStringLiteral("rowIconAction"));
    more->setProperty("ownHover", true);
    more->setToolTip(t("Driver actions", "إجراءات التعريف"));
    connect(more, &QPushButton::clicked, this,
            [this, row, candidate, more]()
            {
                const auto e = m_catalog->entry(row);
                const DriverCandidate c = candidate >= 0 && candidate < e.candidates.size() ? e.candidates[candidate] : DriverCandidate();
                ProjectMenu menu(this);
                menu.anchorTo(more);
                auto info = menu.addAction(t("Driver information", "معلومات التعريف"));
                connect(info, &QAction::triggered, this, [this, row, candidate]() { details(row, candidate); });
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
                        [this, row, candidate, e]()
                        {
                            m_remoteChoices[e.device.instanceId] = candidate;
                            setDriver(row, true);
                            refreshDrivers();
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
    return more;
}
// The height of a row follows its words, never the room left on the page.
static void settleRow(ClickRow *line, QAbstractButton *tick, int least)
{
    if (!tick->isEnabled())
        line->setCursor(Qt::ArrowCursor);
    line->setProperty("selectedDriver", tick->isChecked());
    line->clicked = [tick]()
    {
        if (tick->isEnabled())
            tick->setChecked(!tick->isChecked());
    };
    line->ensurePolished();
    line->layout()->activate();
    line->setFixedHeight(qMax(least, line->sizeHint().height()));
}
void DriverPackShell::driverRow(QVBoxLayout *box, int row)
{
    const auto e = m_catalog->entry(row);
    const int chosen = offeredCandidate(e);
    DriverCandidate c;
    if (chosen >= 0 && chosen < e.candidates.size())
        c = e.candidates[chosen];
    auto line = new ClickRow(box->parentWidget());
    const int pad = compact() ? 5 : 10, least = compact() ? 54 : 66;
    line->setMinimumHeight(least);
    line->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    line->setObjectName(QStringLiteral("driverChoiceRow"));
    auto layout = new QHBoxLayout(line);
    layout->setContentsMargins(RowSide, pad, RowSide, pad);
    layout->setSpacing(14);
    auto tick = new QCheckBox(line);
    tick->setEnabled(c.engineToken && c.valid);
    // Nothing in the library to choose, nothing to press.
    QSizePolicy keep = tick->sizePolicy();
    keep.setRetainSizeWhenHidden(true);
    tick->setSizePolicy(keep);
    tick->setVisible(tick->isEnabled());
    tick->setChecked(e.checked || m_remote.contains(e.device.instanceId));
    watchTick(tick, row, -1);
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
    auto names = new QVBoxLayout;
    auto titleLine = new QHBoxLayout;
    titleLine->setSpacing(10);
    auto title = new OneLineLabel(ltr(e.device.name), line, "body");
    title->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;"));
    titleLine->addWidget(title);
    const QString status = driverStatus(e);
    const bool absent = !e.installedDriverPresent && c.engineToken;
    titleLine->addWidget(
        absent                                  ? new StatePill(t("Missing", "ناقص"), Tone::warning(), line)
        : status == QStringLiteral("Upgrade")   ? new StatePill(t("Update", "تحديث"), Tone::update(), line)
        : e.device.hasProblem                   ? new StatePill(t("Problem", "مشكلة"), Tone::bad(), line)
        : status == QStringLiteral("Reinstall") ? new StatePill(t("Reinstall", "إعادة تثبيت"), Tone::quiet(), line)
        : status == QStringLiteral("Downgrade") ? new StatePill(t("Downgrade", "إصدار أقدم"), Tone::warning(), line)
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
    names->addWidget(new OneLineLabel(ltr(e.device.manufacturer.isEmpty() ? c.provider : e.device.manufacturer), line, "caption"));
    names->addStretch(1);
    line->setToolTip(e.device.name);
    layout->addLayout(names, 1);
    // The installed version, an arrow and the version in the library, under the titles of the header.
    auto column = [&](const QString &value, bool strong)
    {
        auto number = new OneLineLabel(value.isEmpty() ? QStringLiteral("—") : ltr(value), line, "body");
        number->setAttribute(Qt::WA_TransparentForMouseEvents);
        number->setFixedWidth(VersionWide);
        number->setStyleSheet(QStringLiteral("font-size:14px;font-weight:%1;color:%2;")
                                  .arg(strong ? QStringLiteral("700") : QStringLiteral("400"),
                                       Theme::color(strong ? "link" : "text", m_dark).name()));
        layout->addWidget(number, 0, Qt::AlignVCenter);
        return number;
    };
    column(e.device.driverVersion, false)->setProperty("wideOnly", 780);
    auto arrow = new QLabel(line);
    arrow->setAttribute(Qt::WA_TransparentForMouseEvents);
    arrow->setFixedWidth(20);
    arrow->setProperty("wideOnly", 780);
    QPixmap point = VectorIcons::pixmap(QStringLiteral("chevron-right"), Theme::color("muted", m_dark), 18);
    if (UiLanguage::isRtl())
        point = QPixmap::fromImage(point.toImage().mirrored(true, false));
    arrow->setPixmap(point);
    layout->addWidget(arrow);
    column(c.version, status == QStringLiteral("Upgrade") || !e.installedDriverPresent);
    layout->addWidget(tick);
    layout->addWidget(driverMenu(line, row, chosen));
    settleRow(line, tick, least);
    line->doubled = [this, row]() { details(row, -1); };
    box->addWidget(line);
}
// The titles of the small table inside an opened driver.
static QWidget *versionTitles(QWidget *parent, const QString &version, const QString &date, const QString &state)
{
    auto line = new ClickRow(parent);
    line->setObjectName(QStringLiteral("flatRow"));
    line->setCursor(Qt::ArrowCursor);
    line->setFixedHeight(34);
    auto layout = new QHBoxLayout(line);
    layout->setContentsMargins(RowSide, 0, RowSide, 0);
    layout->setSpacing(14);
    auto space = new QWidget(line);
    space->setFixedSize(20, 1);
    layout->addWidget(space);
    layout->addWidget(new OneLineLabel(version, line, "caption"), 1);
    if (!date.isEmpty())
    {
        auto when = new OneLineLabel(date, line, "caption");
        when->setFixedWidth(DateWide);
        when->setProperty("wideOnly", 640);
        layout->addWidget(when);
    }
    auto what = new OneLineLabel(state, line, "caption");
    what->setFixedWidth(StateWide);
    layout->addWidget(what);
    auto menu = new QWidget(line);
    menu->setFixedSize(MenuWide, 1);
    layout->addWidget(menu);
    return line;
}
void DriverPackShell::versionRow(QVBoxLayout *box, int row, int candidate)
{
    const auto e = m_catalog->entry(row);
    const DriverCandidate c = e.candidates[candidate];
    auto view = [this](const char *name, bool initial)
    { return m_settings->value(QStringLiteral("driverpack/view/") + QLatin1String(name), initial).toBool(); };
    if (!box->count())
        box->addWidget(versionTitles(box->parentWidget(), t("Version", "الإصدار"),
                                     view("date", true) ? t("Date", "التاريخ") : QString(), t("State", "الحالة")));
    auto line = new ClickRow(box->parentWidget());
    const int least = compact() ? 44 : 54;
    line->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    line->setObjectName(QStringLiteral("driverChoiceRow"));
    auto layout = new QHBoxLayout(line);
    layout->setContentsMargins(RowSide, 6, RowSide, 6);
    layout->setSpacing(14);
    auto tick = new QRadioButton(line);
    tick->setAutoExclusive(false);
    tick->setFixedWidth(20);
    const bool can = (c.engineToken && c.valid) || (candidate == 0 && reinstallCandidateIndex(e) > 0);
    tick->setEnabled(can);
    // A version that cannot be chosen has no mark to press.
    QSizePolicy keep = tick->sizePolicy();
    keep.setRetainSizeWhenHidden(true);
    tick->setSizePolicy(keep);
    tick->setVisible(can);
    tick->setChecked((e.checked && e.chosenCandidate == candidate) ||
                     (m_remote.contains(e.device.instanceId) && m_remoteChoices.value(e.device.instanceId, -1) == candidate));
    watchTick(tick, row, candidate);
    layout->addWidget(tick);
    auto names = new QVBoxLayout;
    names->setSpacing(2);
    names->addStretch(1);
    if (view("version", true))
    {
        auto number = new OneLineLabel(c.version.isEmpty() ? QStringLiteral("—") : ltr(c.version), line, "body");
        // Versions that are only there to compare stay in the background.
        number->setStyleSheet(QStringLiteral("font-size:14px;font-weight:%1;color:%2;")
                                  .arg(can || candidate == 0 ? 700 : 400)
                                  .arg(Theme::color(can || candidate == 0 ? "text" : "muted", m_dark).name()));
        names->addWidget(number);
    }
    // Who made it and the package it comes from; the rest is one choice away.
    QStringList source;
    if (!c.provider.isEmpty())
        source << c.provider;
    const QString package = QFileInfo(c.packageSource).completeBaseName();
    if (candidate > 0 && !package.isEmpty())
        source << package;
    if (candidate > 0 && !c.local)
        source << t("Not downloaded", "غير محمّل");
    QStringList lines(source.join(QStringLiteral("  ·  ")));
    if (m_additional)
    {
        if (view("deviceId", true))
            lines << c.hardwareId;
        if (view("vendor", false))
            lines << c.provider;
        if (view("inf", false))
            lines << c.inf;
        if (view("section", false))
            lines << c.section;
        if (view("os", false))
            lines << t("Minimum Windows build: ", "الحد الأدنى لبناء ويندوز: ") + QString::number(c.minimumBuild);
    }
    for (const QString &text : lines)
        if (!text.isEmpty())
            names->addWidget(new OneLineLabel(ltr(text), line, "caption"));
    names->addStretch(1);
    layout->addLayout(names, 1);
    if (view("date", true))
    {
        auto when = new OneLineLabel(c.date.isEmpty() ? QStringLiteral("—") : ltr(c.date), line, "body");
        when->setStyleSheet(QStringLiteral("font-size:13px;"));
        when->setFixedWidth(DateWide);
        when->setProperty("wideOnly", 640);
        layout->addWidget(when, 0, Qt::AlignVCenter);
    }
    auto state = new QWidget(line);
    state->setAttribute(Qt::WA_TransparentForMouseEvents);
    state->setFixedWidth(StateWide);
    auto stateBox = new QHBoxLayout(state);
    stateBox->setContentsMargins(0, 0, 0, 0);
    auto pill = [&](const QString &text, const QColor &tone) { stateBox->addWidget(new StatePill(text, tone, state)); };
    if (candidate == 0)
        pill(t("Current driver", "التعريف الحالي"), Tone::good());
    else if (!c.valid)
        pill(t("Not suitable", "غير مناسب"), Tone::quiet());
    else if (c.unsignedDriver)
        pill(t("Unsigned", "بدون توقيع"), Tone::warning());
    else if (c.ownInstaller)
        pill(t("Own installer", "مثبّت خاص"), Tone::quiet());
    else if (isReinstallCandidate(e, candidate))
        pill(t("Reinstall", "إعادة تثبيت"), Tone::quiet());
    else if (c.statusBits & 0x80u)
        pill(t("Downgrade", "إصدار أقدم"), Tone::warning());
    else if (c.recommended)
        pill(t("Recommended", "موصى به"), Tone::update());
    else
        pill(t("Update", "تحديث"), Tone::update());
    stateBox->addStretch(1);
    layout->addWidget(state);
    layout->addWidget(driverMenu(line, row, candidate));
    line->setToolTip(!c.matchReason.isEmpty() ? UiLanguage::message(c.matchReason) : c.hardwareId);
    settleRow(line, tick, least);
    line->doubled = [this, row, candidate]() { details(row, candidate); };
    box->addWidget(line);
}
// The version a device row speaks about: the user's choice, else the recommended one, else the last valid one.
int DriverPackShell::offeredCandidate(const DriverEntry &e) const
{
    int chosen = m_remoteChoices.value(e.device.instanceId, e.chosenCandidate);
    if (chosen < 1)
        for (int j = 1; j < e.candidates.size(); ++j)
            if (e.candidates[j].valid)
            {
                chosen = j;
                if (e.candidates[j].recommended)
                    break;
            }
    return chosen;
}
QDialog *DriverPackShell::detailDialog(int row, int candidate)
{
    const auto e = m_catalog->entry(row);
    if (candidate < 0)
        candidate = offeredCandidate(e);
    // Without a match in the library the installed driver is what there is to show.
    if (candidate < 0 && !e.candidates.isEmpty())
        candidate = 0;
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
    hero->setStyleSheet(Theme::stageSheet(m_dark));
    auto name = copy(e.device.name, hero, "section");
    name->setStyleSheet(Theme::tinted(QStringLiteral("font-size:19px;font-weight:700;")));
    summary->addWidget(name);
    summary->addWidget(copy((candidate == 0 ? t("Current installed driver", "التعريف المثبت حاليًا")
                                            : t("Catalog driver", "تعريف من الكتالوج")) +
                                (c.version.isEmpty() ? QString() : QStringLiteral(" · ") + c.version),
                            hero, "caption"));
    box->addWidget(hero);
    auto scroll = new PageScroll(content);
    scroll->setObjectName(QStringLiteral("driverDetailScroll"));
    scroll->viewport()->setObjectName(QStringLiteral("driverDetailViewport"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumSize(0, 0);
    auto data = new QWidget;
    data->setObjectName(QStringLiteral("driverDetailCanvas"));
    auto cards = new QVBoxLayout(data);
    // In line with the title card above them.
    cards->setContentsMargins(0, 0, 0, 0);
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
                                  : UiLanguage::message(c.matchReason));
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
