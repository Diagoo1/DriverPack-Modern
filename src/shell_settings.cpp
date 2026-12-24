// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the Settings page and what its choices apply.
#include "shell_common.h"

void DriverPackShell::setting(QVBoxLayout *box, const char *en, const char *ar, const char *captionEn,
                              const char *captionAr, const QString &key, bool initial)
{
    auto row = new SurfaceCard(box->parentWidget());
    row->setProperty("tone", QStringLiteral("teal"));
    auto layout = new QHBoxLayout(row);
    layout->setContentsMargins(22, 18, 22, 21);
    layout->setSpacing(18);
    auto labels = new QVBoxLayout;
    labels->setSpacing(4);
    labels->addStretch();
    labels->addWidget(copy(t(en, ar), row, "settingTitle"));
    labels->addWidget(copy(t(captionEn, captionAr), row, "caption"));
    labels->addStretch();
    layout->addLayout(labels, 1);
    auto toggle = new DrpSwitch(QString(), row);
    toggle->setObjectName(key);
    toggle->setChecked(m_settings->value(key, initial).toBool());
    toggle->setEnabled(true);
    toggle->setToolTip(t(captionEn, captionAr));
    toggle->setAccessibleName(t(en, ar));
    connect(toggle, &QCheckBox::toggled, this,
            [this, key, toggle](bool value)
            {
                m_settings->setValue(key, value);
                m_settings->sync();
                if (key == QStringLiteral("driverpack/compactMenu") ||
                    key == QStringLiteral("driverpack/showProtection") ||
                    key == QStringLiteral("driverpack/enableDiagnostics"))
                    QTimer::singleShot(180, toggle,
                                       [this]()
                                       {
                                           if (m_page != 5)
                                               return;
                                           rebuild();
                                           expert(5);
                                       });
                if (key == QStringLiteral("driverpack/showProtection") && m_nav.contains(2))
                    m_nav[2]->setVisible(value);
                if (key == QStringLiteral("driverpack/enableDiagnostics") && m_nav.contains(3))
                    m_nav[3]->setVisible(value);
            });
    layout->addWidget(toggle);
    if (m_settingsGrid)
        static_cast<DiagnosticGrid *>(m_settingsGrid)->addCard(row);
    else
        box->addWidget(row);
}
void DriverPackShell::buildSettings(QWidget *page)
{
    m_settingsGrid = 0;
    QVBoxLayout *box = new QVBoxLayout(page);
    box->setContentsMargins(28, 22, 28, 22);
    box->setSpacing(16);
    QWidget *body = page;
    page->setObjectName(QStringLiteral("settingsPage"));
    auto hero = new AccentCard(page);
    hero->setStyleSheet(Theme::tinted(
        QStringLiteral("QLabel{color:white;} QPushButton{padding:0;border:0;background:transparent;}")));
    auto heroBox = new QHBoxLayout(hero);
    auto labels = new QVBoxLayout;
    labels->setSpacing(6);
    labels->addWidget(copy(t("Settings", "الإعدادات"), hero, "title"));
    labels->addWidget(copy(
        t("Make DriverPack Modern work the way you prefer.", "اضبط درايفر باك مودرن بالطريقة المناسبة لك."),
        hero, "caption"));
    heroBox->addLayout(labels, 1);
    heroBox->setContentsMargins(22, 18, 22, 20);
    auto heading = new QHBoxLayout;

    auto report = action(t("Report a problem", "الإبلاغ عن مشكلة"), hero);
    report->setIcon(VectorIcons::icon(QStringLiteral("bug"), Qt::white, 22));
    connect(report, &QPushButton::clicked, this, [this]() { reportDialog(); });
    heading->addWidget(report);
    heroBox->addLayout(heading);
    heroBox->setAlignment(heading, Qt::AlignVCenter);
    box->addWidget(hero);
    auto tabs = new SettingsTabs(page);
    tabs->setObjectName(QStringLiteral("settingsTabs"));
    tabs->setDocumentMode(true);
    tabs->tabBar()->setExpanding(true);
    tabs->setElideMode(Qt::ElideRight);
    tabs->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    box->addWidget(tabs, 1);
    auto category = [&](const QString &name, const QString &symbol)
    {
        if (body != page)
            box->addStretch();
        auto tab = new QWidget(tabs);
        tabs->addTab(tab, VectorIcons::icon(symbol, Theme::tint(QColor("#00aaa9")), 20), name);
        body = pageBody(tab, &box);
        box->setContentsMargins(4, 18, 12, 16);
        m_settingsGrid = 0;
    };
    category(t("General", "عام"), QStringLiteral("settings"));
    section(box, t("General settings", "الإعدادات العامة"));
    auto language = new SurfaceCard(body);
    auto langLayout = new QHBoxLayout(language);
    langLayout->setContentsMargins(22, 20, 22, 24);
    auto langLabels = new QVBoxLayout;
    langLabels->addWidget(copy(t("Application language", "لغة البرنامج"), language, "settingTitle"));
    langLabels->addWidget(copy(t("Choose the language used in every screen. A percentage marks a partial translation; the rest "
                                    "appears in English.",
                                    "اختر لغة كل شاشات البرنامج. النسبة بجوار اللغة تعني أن ترجمتها غير كاملة، ويظهر "
                                    "الباقي بالإنجليزية."),
                               language, "caption"));
    langLayout->addLayout(langLabels, 1);
    auto lang = new SearchableLanguageCombo(language);
    lang->setObjectName(QStringLiteral("applicationLanguage"));
    lang->setProperty("languageSelector", true);
    lang->setMinimumWidth(260);
    lang->setToolTip(t("Choose application language", "اختيار لغة البرنامج"));
    for (const auto &locale : UiLanguage::available())
        lang->addItem(UiLanguage::label(locale.first), locale.first);
    lang->setCurrentIndex(qMax(0, lang->findData(m_language)));
    connect(lang, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this,
            [this, lang](int i)
            {
                const QString locale = lang->itemData(i).toString();
                QTimer::singleShot(0, this, [this, locale]() { applyLanguage(locale); });
            });
    langLayout->addWidget(lang);
    box->addWidget(language);
    auto settingsGroup = [this, &body, &box]()
    {
        auto grid = new DiagnosticGrid(body);
        grid->setProperty("settingsGrid", true);
        m_settingsGrid = grid;
        box->addWidget(grid);
    };
    settingsGroup();
    setting(box, "Enable logging", "حفظ سجلات العمل",
            "Keep detailed engine activity. Basic crash diagnostics always stay local.",
            "حفظ أحداث المحرك التفصيلية. تبقى سجلات الكراش الأساسية محلية دائمًا.", QStringLiteral("driverpack/enableLogging"),
            true);
    setting(box, "Remove installation temporary files", "حذف الملفات المؤقتة للتثبيت",
            "Remove extracted driver files after an installation finishes.",
            "حذف ملفات التعريف المستخرجة بعد انتهاء التثبيت.", QStringLiteral("driverpack/removeTemp"),
            false);
    setting(box, "Software and driver utilities", "البرامج وأدوات التعريفات",
            "Show optional driver toolkits in the driver installation list.",
            "إظهار أدوات التعريفات الاختيارية ضمن قائمة تثبيت التعريفات.",
            QStringLiteral("driverpack/showSoftware"), true);
    setting(box, "Protection and cleanup", "الحماية والتنظيف",
            "Show the protection and installed-software page.", "إظهار صفحة الحماية والبرامج المثبتة.",
            QStringLiteral("driverpack/showProtection"), true);
    setting(box, "Computer diagnostics", "تشخيص الكمبيوتر",
            "Read and display component information from Windows locally.",
            "قراءة بيانات المكونات محليًا من ويندوز وعرضها.", QStringLiteral("driverpack/enableDiagnostics"),
            true);
    setting(box, "Start in expert mode", "البدء في وضع الخبير",
            "Open the Drivers page instead of the automatic configuring screen.",
            "فتح صفحة التعريفات بدل شاشة الإعداد التلقائي عند بدء البرنامج.",
            QStringLiteral("driverpack/startExpert"), false);
    setting(box, "Compact menu", "القائمة المصغرة", "Use an icon-only side menu.",
            "استخدام قائمة جانبية تحتوي أيقونات فقط.", QStringLiteral("driverpack/compactMenu"), false);
    setting(box, "Select drivers by default", "تحديد التعريفات افتراضيًا",
            "Select recommended local packages after a successful scan.",
            "تحديد الحزم المحلية الموصى بها بعد نجاح الفحص.",
            QStringLiteral("driverpack/defaultRecommendations"), false);
    auto storage=new SurfaceCard(body);storage->setObjectName(QStringLiteral("storageCleanupCard"));
    auto storageBox=new QVBoxLayout(storage);storageBox->setContentsMargins(22,20,22,22);storageBox->setSpacing(18);
    auto storageHeader=new QHBoxLayout;storageHeader->setSpacing(14);
    auto storageIcon=new QLabel(storage);storageIcon->setPixmap(VectorIcons::pixmap(QStringLiteral("activity"),Theme::tint(QColor("#00aaa9")),24));storageIcon->setFixedSize(46,46);storageIcon->setAlignment(Qt::AlignCenter);storageIcon->setStyleSheet(Theme::tinted(QStringLiteral("background:%1;border-radius:14px;").arg(Theme::color("elevated",m_dark).name())));storageHeader->addWidget(storageIcon);
    auto storageLabels=new QVBoxLayout;storageLabels->setSpacing(6);
    auto storageTitle=copy(t("Storage & diagnostics","التخزين والتشخيص"),storage,"settingTitle");QFont storageFont=font();storageFont.setPixelSize(16);storageFont.setWeight(QFont::DemiBold);storageTitle->setFont(storageFont);storageLabels->addWidget(storageTitle);
    storageLabels->addWidget(copy(t("Review activity or clear local data. Recent sessions and crash reports are retained automatically.","راجع النشاط أو نظّف البيانات المحلية. يُحتفظ بآخر الجلسات وتقارير الكراش تلقائيًا."),storage,"caption"));storageHeader->addLayout(storageLabels,1);storageBox->addLayout(storageHeader);
    auto storageButtons=new QHBoxLayout;storageButtons->setSpacing(12);
    auto viewLog=action(t("Activity log…","سجل النشاط…"),storage);viewLog->setObjectName(QStringLiteral("viewActivityLog"));viewLog->setIcon(VectorIcons::icon(QStringLiteral("activity"),Theme::tint(QColor("#00aaa9")),20));
    auto logs=action(t("Clear logs…","مسح السجلات…"),storage);logs->setObjectName(QStringLiteral("clearDiagnosticLogs"));logs->setIcon(VectorIcons::icon(QStringLiteral("close"),Theme::tint(QColor("#00aaa9")),20));
    auto cache=action(t("Clear cache…","تنظيف الكاش…"),storage);cache->setObjectName(QStringLiteral("clearDownloadCache"));cache->setIcon(VectorIcons::icon(QStringLiteral("layers"),Theme::tint(QColor("#00aaa9")),20));
    for(auto button:{viewLog,logs,cache}){button->setMinimumHeight(46);storageButtons->addWidget(button,1);}
    for(auto button:{logs,cache})button->setEnabled(!m_demo&&!m_capture&&!busy());
    connect(viewLog,&QPushButton::clicked,this,[this](){logDialog();});
    connect(logs,&QPushButton::clicked,this,[this](){cleanupStorage(false);});connect(cache,&QPushButton::clicked,this,[this](){cleanupStorage(true);});storageBox->addLayout(storageButtons);box->addWidget(storage);
    category(t("Recovery", "الاستعادة"), QStringLiteral("shield"));
    section(box, t("Errors and recovery", "الأخطاء والاستعادة"));
    settingsGroup();
    setting(box, "Create a restore point", "إنشاء نقطة استعادة",
            "Create a Windows restore point before changing drivers; failure stops installation.",
            "إنشاء نقطة استعادة لويندوز قبل تغيير التعريفات؛ فشلها يوقف التثبيت.",
            QStringLiteral("installation/restorePointRequired"), true);
    setting(box, "Check system conditions", "فحص ظروف النظام",
            "Verify administrator access and available temporary storage before installation.",
            "التحقق من صلاحيات المسؤول ومساحة التخزين المؤقتة قبل التثبيت.",
            QStringLiteral("driverpack/systemCheck"), true);
    setting(box, "Offer restart when required", "عرض إعادة التشغيل عند الحاجة",
            "Show the restart action on the result page when Windows requires a restart.",
            "إظهار زر إعادة التشغيل في صفحة النتيجة عندما يطلب ويندوز ذلك.",
            QStringLiteral("installation/rebootAfter"), true);
    auto backup = action(t("Create a driver backup…", "إنشاء نسخة احتياطية للتعريفات…"), body);
    connect(backup, &QPushButton::clicked, this,
            [this]()
            {
                toolAction(QStringLiteral("backup"));
            });
    box->addWidget(backup, 0, Qt::AlignLeading);
    category(t("Matching", "المطابقة"), QStringLiteral("chip"));
    section(box, t("Driver selection algorithm", "خوارزمية اختيار التعريفات"));
    settingsGroup();
    box->addWidget(copy(t("Matching uses this library's hardware IDs, Windows version and architecture, INF "
                          "sections and DriverPack rank. Online tracking and cloud machine-learning requests "
                          "are removed. Unsupported original rules are reported rather than ignored.",
                          "تعتمد المطابقة على معرّفات الأجهزة وإصدار ويندوز والمعمارية وأقسام INF وترتيب "
                          "درايفر باك في المكتبة. أزيلت طلبات التتبع والتعلم السحابي. القواعد الأصلية غير "
                          "المدعومة يُوضّح سببها بدل تجاهلها."),
                        body, "caption"));
    auto library = action(t("Library and matching source…", "المكتبة ومصدر المطابقة…"), body);
    connect(library, &QPushButton::clicked, this, [this]() { expert(4); });
    box->addWidget(library, 0, Qt::AlignLeading);
    category(t("Appearance", "المظهر"), QStringLiteral("layers"));
    section(box, t("Your additions · Appearance and themes", "إضافاتك · المظهر والثيمات"));
    auto appearanceCard = new SurfaceCard(body);
    auto appearanceBox = new QVBoxLayout(appearanceCard);
    appearanceBox->setContentsMargins(22, 22, 22, 24);
    appearanceBox->setSpacing(18);
    auto appearanceRow = new QHBoxLayout;
    appearanceRow->addWidget(copy(t("Appearance", "المظهر"), body, "settingTitle"), 1);
    auto theme = new SearchableLanguageCombo(body);
    theme->setMinimumWidth(300);
    theme->setObjectName(QStringLiteral("appearanceSelector"));
    theme->addItem(t("Light", "فاتح"), QStringLiteral("light"));
    theme->addItem(t("Dark", "داكن"), QStringLiteral("dark"));
    theme->addItem(t("Follow Windows", "اتباع ويندوز"), QStringLiteral("system"));
    theme->setCurrentIndex(qMax(0, theme->findData(m_themeMode)));
    connect(theme, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this,
            [this, theme](int i) { setDark(theme->itemData(i).toString()); });
    appearanceRow->addWidget(theme);
    appearanceBox->addLayout(appearanceRow);
    // A row with one choice that rebuilds the open page.
    auto choiceRow = [&](const QString &title, const QString &note, const QString &name, const QString &key,
                         const QList<QPair<QString, QString>> &choices)
    {
        auto line = new QHBoxLayout;
        auto labels = new QVBoxLayout;
        labels->setSpacing(4);
        labels->addStretch();
        labels->addWidget(copy(title, body, "settingTitle"));
        labels->addWidget(copy(note, body, "caption"));
        labels->addStretch();
        line->addLayout(labels, 1);
        auto choice = new SearchableLanguageCombo(body);
        choice->setMinimumWidth(300);
        choice->setObjectName(name);
        for (const auto &item : choices)
            choice->addItem(item.second, item.first);
        choice->setCurrentIndex(qMax(0, choice->findData(m_settings->value(key).toString())));
        connect(choice, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this,
                [this, choice, key](int i)
                {
                    if (busy())
                        return;
                    m_settings->setValue(key, choice->itemData(i).toString());
                    m_settings->sync();
                    // The selector itself is replaced, so wait until its event is done.
                    QTimer::singleShot(0, this,
                                       [this]()
                                       {
                                           Theme::setAccent(
                                               m_settings->value(QStringLiteral("theme/accent")).toString());
                                           rebuild();
                                           expert(5);
                                       });
                });
        line->addWidget(choice);
        appearanceBox->addLayout(line);
    };
    choiceRow(t("Accent colour", "لون الواجهة"),
              t("Changes buttons, headers and icons. Text contrast stays the same.",
                "يغيّر الأزرار والعناوين والأيقونات، ويبقى وضوح النص كما هو."),
              QStringLiteral("accentSelector"), QStringLiteral("theme/accent"),
              {{QStringLiteral("teal"), t("Teal (default)", "تركوازي (الافتراضي)")},
               {QStringLiteral("blue"), t("Blue", "أزرق")},
               {QStringLiteral("violet"), t("Violet", "بنفسجي")},
               {QStringLiteral("rose"), t("Rose", "وردي")},
               {QStringLiteral("green"), t("Green", "أخضر")},
               {QStringLiteral("graphite"), t("Graphite", "رمادي")}});
    choiceRow(t("List density", "كثافة القوائم"),
              t("Compact shows more drivers and programs at once.",
                "الوضع المضغوط يعرض تعريفات وبرامج أكثر في الشاشة."),
              QStringLiteral("densitySelector"), QStringLiteral("ui/density"),
              {{QStringLiteral("comfortable"), t("Comfortable", "مريح")},
               {QStringLiteral("compact"), t("Compact", "مضغوط")}});
    auto motionRow = new QHBoxLayout;
    auto motionLabels = new QVBoxLayout;
    motionLabels->addWidget(copy(t("Animation", "الحركة"), body, "settingTitle"));
    motionLabels->addWidget(copy(t("Calm switches itself off on battery, in remote sessions and on Windows XP.",
                                   "الوضع الهادئ يتوقف تلقائيًا على البطارية وفي الجلسات البعيدة وعلى ويندوز XP."),
                                 body, "caption"));
    motionRow->addLayout(motionLabels, 1);
    auto motion = new SearchableLanguageCombo(body);
    motion->setMinimumWidth(300);
    motion->setObjectName(QStringLiteral("motionSelector"));
    motion->addItem(t("Calm", "هادئة"), QStringLiteral("calm"));
    motion->addItem(t("Full", "كاملة"), QStringLiteral("full"));
    motion->addItem(t("None", "بدون"), QStringLiteral("none"));
    motion->setCurrentIndex(qMax(0, motion->findData(m_settings->value(QStringLiteral("driverpack/motion"),
                                                                       QStringLiteral("calm")))));
    connect(motion, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this,
            [this, motion](int i)
            {
                m_settings->setValue(QStringLiteral("driverpack/motion"), motion->itemData(i).toString());
                m_settings->sync();
                applyMotion();
            });
    motionRow->addWidget(motion);
    appearanceBox->addLayout(motionRow);
    auto scaleRow = new QHBoxLayout;
    auto scaleLabels = new QVBoxLayout;
    scaleLabels->addWidget(copy(t("Interface size", "حجم الواجهة"), body, "settingTitle"));
    scaleLabels->addWidget(copy(t("Applied after reopening the program. A size that does not fit the screen is reduced.",
                                  "يُطبق بعد إعادة فتح البرنامج. يُصغّر الحجم الذي لا تتسع له الشاشة."),
                                body, "caption"));
    scaleRow->addLayout(scaleLabels, 1);
    auto scale = new SearchableLanguageCombo(body);
    scale->setMinimumWidth(300);
    scale->setObjectName(QStringLiteral("scaleSelector"));
    for (int percent : {80, 90, 100, 110, 125, 150})
        scale->addItem(QString::number(percent) + QLatin1Char('%'), percent);
    const int savedScale = m_settings->value(QStringLiteral("ui/scalePercent"), 100).toInt();
    if (scale->findData(savedScale) < 0) // Set by hand or by an older version.
        scale->addItem(QString::number(savedScale) + QLatin1Char('%'), savedScale);
    scale->setCurrentIndex(scale->findData(savedScale));
    connect(scale, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this,
            [this, scale](int i)
            {
                const int percent = scale->itemData(i).toInt();
                if (m_capture || percent == m_settings->value(QStringLiteral("ui/scalePercent"), 100).toInt())
                    return;
                m_settings->setValue(QStringLiteral("ui/scalePercent"), percent);
                m_settings->sync();
                if (m_demo || busy() ||
                    !confirm(t("Interface size", "حجم الواجهة"),
                             t("Reopen the program now to apply the new size? Your selection is kept.",
                               "إعادة فتح البرنامج الآن لتطبيق الحجم الجديد؟ ستبقى العناصر المحددة.")))
                    return;
                savePendingReview();
                if (const quint32 error = UiScale::restart(m_library))
                {
                    clearPendingReview();
                    showMessage(t("Interface size", "حجم الواجهة"),
                                t("Close and reopen the program to apply the size. Windows error: %1",
                                  "أغلق البرنامج وافتحه لتطبيق الحجم. خطأ ويندوز: %1").arg(error));
                }
                else
                    QCoreApplication::quit();
            });
    scaleRow->addWidget(scale);
    appearanceBox->addLayout(scaleRow);
    box->addWidget(appearanceCard);
    auto packs = new QHBoxLayout;
    auto import = action(t("Import theme…", "استيراد ثيم…"), body);
    connect(import, &QPushButton::clicked, this,
            [this]()
            {
                const QString file = QFileDialog::getOpenFileName(
                    this, t("Import theme", "استيراد ثيم"), QString(), QStringLiteral("Theme (*.json)"));
                if (file.isEmpty())
                    return;
                try
                {
                    Theme::setDocument(Theme::readPack(file));
                    m_settings->setValue(QStringLiteral("theme/nativePack"), file);
                    // The imported colours are the choice now.
                    Theme::setAccent(QString());
                    m_settings->remove(QStringLiteral("theme/accent"));
                    m_settings->sync();
                    appearance();
                    refreshThemedPages();
                }
                catch (const std::exception &e)
                {
                    showMessage(t("Theme", "الثيم"), QString::fromUtf8(e.what()));
                }
            });
    packs->addWidget(import);
    auto exportTheme = action(t("Export theme…", "تصدير الثيم…"), body);
    connect(exportTheme, &QPushButton::clicked, this,
            [this]()
            {
                const QString file = QFileDialog::getSaveFileName(this, t("Export theme", "تصدير الثيم"),
                                                                  QStringLiteral("DriverPack.dpm-theme.json"),
                                                                  QStringLiteral("Theme (*.json)"));
                if (!file.isEmpty())
                    try
                    {
                        Theme::writePack(file, Theme::tintedDocument());
                    }
                    catch (const std::exception &e)
                    {
                        showMessage(t("Theme", "الثيم"), QString::fromUtf8(e.what()));
                    }
            });
    packs->addWidget(exportTheme);
    appearanceBox->addLayout(packs);
    auto reset = action(t("Restore default settings", "استعادة الإعدادات الافتراضية"), body);
    connect(reset, &QPushButton::clicked, this, [this]() { restoreDefaults(); });
    box->addWidget(reset, 0, Qt::AlignLeading);
    box->addWidget(copy(t("DriverPack data and original authors retain their rights. Native interface and "
                          "adaptation: Tarek Sadek (Diagoo1).",
                          "حقوق بيانات درايفر باك ومؤلفيه محفوظة. الواجهة الأصلية لويندوز وإعادة البناء: "
                          "طارق صادق (Diagoo1)."),
                        body, "caption"));
    box->addStretch();
    tabs->setCurrentIndex(qBound(0, m_settingsTab, tabs->count() - 1));
    connect(tabs, &QTabWidget::currentChanged, this, [this](int index) { m_settingsTab = index; });
}
void DriverPackShell::buildAbout(QWidget *page)
{
    auto box = new QVBoxLayout(page);
    box->setContentsMargins(0, 0, 0, 0);
    auto about = new AboutPage(m_arabic, page);
    about->setProperty("darkMode", m_dark);
    about->setStyleSheet(Theme::styleSheet(m_dark));
    box->addWidget(about);
}
void DriverPackShell::setLanguage(bool ar)
{
    applyLanguage(ar ? QStringLiteral("arabic") : QStringLiteral("english"));
}
void DriverPackShell::applyLanguage(const QString &locale)
{
    if (busy())
        return;
    bool valid = false;
    for (const auto &item : UiLanguage::available())
        if (item.first == locale)
            valid = true;
    if (!valid)
        return;
    m_language = locale;
    m_arabic = locale == QStringLiteral("arabic");
    m_settings->setValue(QStringLiteral("language"), locale);
    m_settings->sync();
    UiLanguage::setLanguage(locale);
    UiFont::applyLanguage(locale);
    const bool wasStart = m_root->currentWidget() == m_start;
    rebuild();
    if (wasStart)
        m_root->setCurrentWidget(m_start);
    else
        expert(m_page);
}
void DriverPackShell::applyMotion()
{
    // Visual self-checks measure real transitions, so they never depend on this PC's power state.
    Motion::apply(m_capture ? QStringLiteral("full")
                            : m_settings->value(QStringLiteral("driverpack/motion"), QStringLiteral("calm"))
                                  .toString());
}
void DriverPackShell::setDark(const QString &mode)
{
    m_themeMode = mode;
    m_settings->setValue(QStringLiteral("theme/mode"), mode);
    appearance();
    refreshThemedPages();
}
bool DriverPackShell::compact() const
{
    return m_settings->value(QStringLiteral("ui/density")).toString() == QStringLiteral("compact");
}
void DriverPackShell::refreshThemedPages()
{
    if (QApplication::activeModalWidget())
        return; // An open dialog may still refer to the page behind it.
    // Cards on these pages carry explicit colours. The progress page is left alone:
    // rebuilding it would discard the live state of a running operation.
    if (m_root->currentWidget() == m_expert)
        expert(m_page);
    else if (m_root->currentWidget() == m_final)
        finalPage();
    if (!m_initial && m_start->layout())
        startPage();
}
void DriverPackShell::restoreDefaults()
{
    if (!confirm(t("Restore defaults", "استعادة الافتراضيات"),
                 t("Restore application preferences? Your library, drivers and programs will not be deleted.",
                   "استعادة تفضيلات البرنامج؟ لن تُحذف المكتبة أو التعريفات أو البرامج.")))
        return;
    for (const QString &key : m_settings->allKeys())
        if (key.startsWith(QStringLiteral("driverpack/")) ||
            key.startsWith(QStringLiteral("installation/")) || key == QStringLiteral("ui/scalePercent") || key == QStringLiteral("ui/density") ||
            key == QStringLiteral("theme/accent") || key.startsWith(QStringLiteral("offline/")))
            m_settings->remove(key);
    Theme::setAccent(QString());
    m_settings->setValue(QStringLiteral("driverpack/library"), m_library);
    m_settings->setValue(QStringLiteral("driverpack/libraryOwner"), QCoreApplication::applicationDirPath());
    m_showInstalled = true;
    m_additional = false;
    rebuild();
    expert(5);
}
void DriverPackShell::windowsTool(const QString &file, const QStringList &args)
{
    if (m_capture || m_demo)
        return;
#ifdef Q_OS_WIN
    WCHAR system[MAX_PATH] = {};
    if (GetSystemDirectoryW(system, MAX_PATH))
    {
        QString program = QDir(QString::fromWCharArray(system)).filePath(file);
        QStringList arguments = args;
        if (file == QStringLiteral("SystemPropertiesProtection.exe") && !QFileInfo(program).isFile())
        {
            // Windows XP keeps System Restore on a tab of the System panel.
            program = QDir(QString::fromWCharArray(system)).filePath(QStringLiteral("control.exe"));
            arguments = QStringList() << QStringLiteral("sysdm.cpl,,4");
        }
        if (!QProcess::startDetached(program, arguments))
            showMessage(t("Windows tool", "أداة ويندوز"),
                        t("Windows could not open %1.", "تعذر على ويندوز فتح %1.").arg(file));
    }
#else
    Q_UNUSED(file);
    Q_UNUSED(args);
#endif
}
void DriverPackShell::chooseLibrary()
{
    if (busy())
        return;
    const QString root = QFileDialog::getExistingDirectory(
        this, t("Choose DriverPack library", "اختر مكتبة درايفر باك"), m_library);
    if (root.isEmpty())
        return;
    QString candidate = root;
    if (QFileInfo(root).fileName().compare(QStringLiteral("drivers"), Qt::CaseInsensitive) == 0 ||
        QFileInfo(root).fileName().compare(QStringLiteral("index"), Qt::CaseInsensitive) == 0)
        candidate = QFileInfo(root).absolutePath();
    if (!QFileInfo(QDir(candidate).filePath(QStringLiteral("index/db.sqlite"))).isFile())
    {
        showMessage(
            t("DriverPack library", "مكتبة درايفر باك"),
            t("The folder must contain index/db.sqlite and drivers. SDI/SDIO .bin indexes belong to a "
              "different project.",
              "يجب أن يحتوي المجلد index/db.sqlite وdrivers. فهارس SDI/SDIO ذات صيغة bin تخص مشروعًا آخر."));
        return;
    }
    m_library = candidate;
    m_settings->setValue(QStringLiteral("driverpack/library"), candidate);
    m_settings->setValue(QStringLiteral("driverpack/libraryOwner"), QCoreApplication::applicationDirPath());
    m_programSelection.clear();
    m_remote.clear();
    loadSoftware();
    beginScan();
}
