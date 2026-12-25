// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the Settings page and what its choices apply.
#include "shell_common.h"
#include "library_finder.h"
#include "accent_picker.h"

QWidget *DriverPackShell::settingRow(QVBoxLayout *box, const QString &icon, const QString &title,
                                     const QString &note, const QList<QWidget *> &controls)
{
    box = groupRows(box);
    auto card = new QFrame(box->parentWidget());
    card->setObjectName(QStringLiteral("flatRow"));
    card->setProperty("settingRow", true);
    card->setMinimumHeight(66);
    QSizePolicy policy(QSizePolicy::Preferred, QSizePolicy::Minimum);
    policy.setHeightForWidth(true);
    card->setSizePolicy(policy);
    auto line = new QHBoxLayout(card);
    line->setContentsMargins(12, 10, 14, 10);
    line->setSpacing(10);
    line->addWidget(new IconTile(icon, Tone::update(), card, 40));
    line->addSpacing(4);
    auto labels = new QVBoxLayout;
    labels->setSpacing(3);
    labels->addStretch();
    labels->addWidget(copy(title, card, "settingTitle"));
    if (!note.isEmpty())
        labels->addWidget(copy(note, card, "caption"));
    labels->addStretch();
    line->addLayout(labels, 1);
    line->addSpacing(8);
    for (QWidget *control : controls)
    {
        if (qobject_cast<QComboBox *>(control) || qobject_cast<QPushButton *>(control))
            control->setFixedHeight(40);
        line->addWidget(control, 0, Qt::AlignVCenter);
    }
    box->addWidget(card);
    return card;
}
void DriverPackShell::setting(QVBoxLayout *box, const char *icon, const char *en, const char *ar,
                              const char *captionEn, const char *captionAr, const QString &key, bool initial)
{
    auto toggle = new DrpSwitch(QString(), box->parentWidget());
    toggle->setObjectName(key);
    toggle->setChecked(m_settings->value(key, initial).toBool());
    toggle->setEnabled(true);
    toggle->setToolTip(t(captionEn, captionAr));
    toggle->setAccessibleName(t(en, ar));
    connect(toggle, &QCheckBox::toggled, this,
            [this, key](bool value)
            {
                m_settings->setValue(key, value);
                m_settings->sync();
                // The menu follows at once; the page itself stays.
                if (key == QStringLiteral("driverpack/compactMenu"))
                    m_expert->setCollapsed(m_narrow || value, true);
                if (key == QStringLiteral("driverpack/showProtection") && m_nav.contains(2))
                    m_nav[2]->setVisible(value);
                if (key == QStringLiteral("driverpack/enableDiagnostics") && m_nav.contains(3))
                    m_nav[3]->setVisible(value);
            });
    settingRow(box, QString::fromLatin1(icon), t(en, ar), t(captionEn, captionAr), {toggle});
}
void DriverPackShell::buildSettings(QWidget *page)
{
    QVBoxLayout *box;
    QWidget *const outer = pageBody(page, &box);
    QWidget *body = outer;
    box->setContentsMargins(28, 18, 28, 14);
    page->setObjectName(QStringLiteral("settingsPage"));
    QHBoxLayout *heading;
    auto hero = pageHero(page, QStringLiteral("settings"), t("Settings", "الإعدادات"),
                         t("Make DriverPack Modern work the way you prefer.", "اضبط درايفر باك مودرن بالطريقة المناسبة لك."),
                         &heading);
    auto report = action(t("Report a problem", "الإبلاغ عن مشكلة"), hero);
    report->setIcon(VectorIcons::icon(QStringLiteral("bug"), Theme::color("link", m_dark), 22));
    connect(report, &QPushButton::clicked, this, [this]() { reportDialog(); });
    heading->addWidget(report);
    auto tabs = new SettingsTabs(outer);
    tabs->setObjectName(QStringLiteral("settingsTabs"));
    tabs->setDocumentMode(true);
    tabs->tabBar()->setExpanding(true);
    tabs->setElideMode(Qt::ElideRight);
    box->addWidget(tabs);
    box->addStretch();
    auto category = [&](const QString &name, const QString &symbol)
    {
        if (body != outer)
            box->addStretch();
        auto tab = new QWidget(tabs);
        tabs->addTab(tab, VectorIcons::icon(symbol, Theme::tint(QColor("#00aaa9")), 20), name);
        body = tab;
        box = new QVBoxLayout(tab);
        box->setContentsMargins(0, 6, 0, 16);
        box->setSpacing(10);
    };
    category(t("General", "عام"), QStringLiteral("settings"));
    section(box, t("Language and start", "اللغة وبدء البرنامج"));
    auto lang = new SearchableLanguageCombo(body);
    lang->setObjectName(QStringLiteral("applicationLanguage"));
    lang->setProperty("languageSelector", true);
    lang->setFixedWidth(230);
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
    settingRow(box, QStringLiteral("globe"), t("Application language", "لغة البرنامج"),
               t("Choose the language used in every screen. A percentage marks a partial translation; the rest "
                 "appears in English.",
                 "اختر لغة كل شاشات البرنامج. النسبة بجوار اللغة تعني أن ترجمتها غير كاملة، ويظهر "
                 "الباقي بالإنجليزية."),
               {lang});
    setting(box, "wrench", "Start on the Drivers page", "البدء من صفحة التعريفات",
            "Skip the welcome screen and open the list of drivers.",
            "تخطي شاشة الترحيب وفتح قائمة التعريفات مباشرة.",
            QStringLiteral("driverpack/startExpert"), false);
    setting(box, "panel-left", "Compact menu", "القائمة المصغرة", "Use an icon-only side menu.",
            "استخدام قائمة جانبية تحتوي أيقونات فقط.", QStringLiteral("driverpack/compactMenu"), false);
    section(box, t("What the program shows", "ما يعرضه البرنامج"));
    setting(box, "apps", "Software and driver utilities", "البرامج وأدوات التعريفات",
            "Show optional driver toolkits in the driver installation list.",
            "إظهار أدوات التعريفات الاختيارية ضمن قائمة تثبيت التعريفات.",
            QStringLiteral("driverpack/showSoftware"), true);
    setting(box, "shield", "Protection and cleanup", "الحماية والتنظيف",
            "Show the protection and installed-software page.", "إظهار صفحة الحماية والبرامج المثبتة.",
            QStringLiteral("driverpack/showProtection"), true);
    setting(box, "computer", "Computer diagnostics", "تشخيص الكمبيوتر",
            "Read and display component information from Windows locally.",
            "قراءة بيانات المكونات محليًا من ويندوز وعرضها.", QStringLiteral("driverpack/enableDiagnostics"),
            true);
    section(box, t("Installation", "التثبيت"));
    setting(box, "check-circle", "Select drivers by default", "تحديد التعريفات افتراضيًا",
            "Select recommended local packages after a successful scan.",
            "تحديد الحزم المحلية الموصى بها بعد نجاح الفحص.",
            QStringLiteral("driverpack/defaultRecommendations"), false);
    setting(box, "layers", "Remove installation temporary files", "حذف الملفات المؤقتة للتثبيت",
            "Remove extracted driver files after an installation finishes.",
            "حذف ملفات التعريف المستخرجة بعد انتهاء التثبيت.", QStringLiteral("driverpack/removeTemp"),
            false);
    section(box, t("Logs and storage", "السجلات والتخزين"));
    setting(box, "activity", "Enable logging", "حفظ سجلات العمل",
            "Keep detailed engine activity. Basic crash diagnostics always stay local.",
            "حفظ أحداث المحرك التفصيلية. تبقى سجلات الكراش الأساسية محلية دائمًا.", QStringLiteral("driverpack/enableLogging"),
            true);
    auto viewLog = action(t("Activity log…", "سجل النشاط…"), body);
    viewLog->setObjectName(QStringLiteral("viewActivityLog"));
    auto logs = action(t("Clear logs…", "مسح السجلات…"), body);
    logs->setObjectName(QStringLiteral("clearDiagnosticLogs"));
    auto cache = action(t("Clear cache…", "تنظيف الكاش…"), body);
    cache->setObjectName(QStringLiteral("clearDownloadCache"));
    for(auto button:{logs,cache})button->setEnabled(!m_demo&&!m_capture&&!busy());
    connect(viewLog,&QPushButton::clicked,this,[this](){logDialog();});
    connect(logs,&QPushButton::clicked,this,[this](){cleanupStorage(false);});connect(cache,&QPushButton::clicked,this,[this](){cleanupStorage(true);});
    settingRow(box, QStringLiteral("storage"), t("Storage & diagnostics", "التخزين والتشخيص"),
               t("Review activity or clear local data. Recent sessions and crash reports are retained automatically.",
                 "راجع النشاط أو نظّف البيانات المحلية. يُحتفظ بآخر الجلسات وتقارير الكراش تلقائيًا."),
               {viewLog, logs, cache})
        ->setObjectName(QStringLiteral("storageCleanupCard"));
    category(t("Recovery", "الاستعادة"), QStringLiteral("shield"));
    section(box, t("Before and after an installation", "قبل التثبيت وبعده"));
    setting(box, "restore", "Create a restore point", "إنشاء نقطة استعادة",
            "Create a Windows restore point before changing drivers; failure stops installation.",
            "إنشاء نقطة استعادة لويندوز قبل تغيير التعريفات؛ فشلها يوقف التثبيت.",
            QStringLiteral("installation/restorePointRequired"), true);
    setting(box, "scan", "Check system conditions", "فحص ظروف النظام",
            "Verify administrator access and available temporary storage before installation.",
            "التحقق من صلاحيات المسؤول ومساحة التخزين المؤقتة قبل التثبيت.",
            QStringLiteral("driverpack/systemCheck"), true);
    setting(box, "power", "Offer restart when required", "عرض إعادة التشغيل عند الحاجة",
            "Show the restart action on the result page when Windows requires a restart.",
            "إظهار زر إعادة التشغيل في صفحة النتيجة عندما يطلب ويندوز ذلك.",
            QStringLiteral("installation/rebootAfter"), true);
    auto backup = action(t("Create backup…", "إنشاء نسخة…"), body);
    connect(backup, &QPushButton::clicked, this,
            [this]()
            {
                toolAction(QStringLiteral("backup"));
            });
    settingRow(box, QStringLiteral("save"), t("Driver backup", "نسخة احتياطية للتعريفات"),
               t("Save the installed drivers to a folder before changing anything.",
                 "احفظ التعريفات المثبتة في مجلد قبل أي تغيير."),
               {backup});
    category(t("Matching", "المطابقة"), QStringLiteral("chip"));
    section(box, t("Driver selection algorithm", "خوارزمية اختيار التعريفات"));
    auto library = action(t("Library source…", "مصدر المكتبة…"), body);
    connect(library, &QPushButton::clicked, this, [this]() { expert(4); });
    settingRow(box, QStringLiteral("folder"), t("Library and matching source", "المكتبة ومصدر المطابقة"),
               t("Matching uses this library's hardware IDs, Windows version and architecture, INF "
                          "sections and DriverPack rank. Online tracking and cloud machine-learning requests "
                          "are removed. Unsupported original rules are reported rather than ignored.",
                          "تعتمد المطابقة على معرّفات الأجهزة وإصدار ويندوز والمعمارية وأقسام INF وترتيب "
                          "درايفر باك في المكتبة. أزيلت طلبات التتبع والتعلم السحابي. القواعد الأصلية غير "
                          "المدعومة يُوضّح سببها بدل تجاهلها."),
               {library});
    category(t("Appearance", "المظهر"), QStringLiteral("layers"));
    section(box, t("Appearance and themes", "المظهر والثيمات"));
    auto theme = new SearchableLanguageCombo(body);
    theme->setFixedWidth(230);
    theme->setObjectName(QStringLiteral("appearanceSelector"));
    for (const auto &look : looks())
        theme->addItem(look.second, look.first);
    theme->setCurrentIndex(qMax(0, theme->findData(m_themeMode)));
    connect(theme, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this,
            [this, theme](int i)
            {
                const QString mode = theme->itemData(i).toString();
                const bool fresh = !Theme::modern() && mode.startsWith(QStringLiteral("modern"));
                if (mode == m_themeMode)
                    return;
                // The page is rebuilt with the new look, so wait until the event of this list is done.
                QTimer::singleShot(0, this, [this, mode]() { setLook(mode); });
                if (fresh && !m_capture)
                    QTimer::singleShot(350, this, [this]() { openPalette(); });
            });
    settingRow(box, QStringLiteral("moon"), t("Appearance", "المظهر"),
               t("Modern Color puts the color of the program on the frame and the pages. Light and dark stay neutral, as in Windows.",
                 "مودرن كلر يضع لون البرنامج على الإطار والصفحات. الفاتح والداكن محايدان كما في ويندوز."), {theme});
    auto accent = new AccentPicker(body);
    accent->setAccessibleName(t("Application color", "لون البرنامج"));
    accent->setChoice(Theme::accentStart(), Theme::accentEnd());
    connect(accent, &AccentPicker::chosen, this,
            [this](const QString &start, const QString &end) { saveAccent(start, end); });
    // The picker lives on this page, so the page is redrawn only after its panel is gone.
    connect(accent, &AccentPicker::panelClosed, this,
            [this]()
            {
                QTimer::singleShot(0, this,
                                   [this]()
                                   {
                                       if (m_recolour)
                                           refreshThemedPages();
                                   });
            });
    connect(accent, &QAbstractButton::clicked, this, [this, accent]() { openPalette(accent); });
    accent->setOpen(m_palette != 0, false);
    settingRow(box, QStringLiteral("palette"), t("Application color", "لون البرنامج"),
               t("One color or a blend for the buttons and marks, and for the whole frame in Modern Color.",
                 "لون واحد أو تدرّج للأزرار والعلامات، وللإطار كله في مودرن كلر."),
               {accent});
    // A row with one choice that rebuilds the open page.
    auto choiceRow = [&](const QString &icon, const QString &title, const QString &note, const QString &name, const QString &key,
                         const QList<QPair<QString, QString>> &choices)
    {
        auto choice = new SearchableLanguageCombo(body);
        choice->setFixedWidth(230);
        choice->setObjectName(name);
        for (const auto &item : choices)
            choice->addItem(item.second, item.first);
        choice->setCurrentIndex(qMax(0, choice->findData(m_settings->value(key).toString())));
        connect(choice, static_cast<void (QComboBox::*)(int)>(&QComboBox::activated), this,
                [this, choice, key](int i)
                {
                    if (busy())
                        return;
                    // Pages are built when they open, so the lists take it from there.
                    m_settings->setValue(key, choice->itemData(i).toString());
                    m_settings->sync();
                });
        settingRow(box, icon, title, note, {choice});
    };
    choiceRow(QStringLiteral("menu"), t("List density", "كثافة القوائم"),
              t("Compact shows more drivers and programs at once.",
                "الوضع المضغوط يعرض تعريفات وبرامج أكثر في الشاشة."),
              QStringLiteral("densitySelector"), QStringLiteral("ui/density"),
              {{QStringLiteral("comfortable"), t("Comfortable", "مريح")},
               {QStringLiteral("compact"), t("Compact", "مضغوط")}});
    auto scale = new SearchableLanguageCombo(body);
    scale->setFixedWidth(230);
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
    settingRow(box, QStringLiteral("maximize"), t("Interface size", "حجم الواجهة"),
               t("Applied after reopening the program. A size that does not fit the screen is reduced.",
                 "يُطبق بعد إعادة فتح البرنامج. يُصغّر الحجم الذي لا تتسع له الشاشة."),
               {scale});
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
                    // The imported colours are the choice now.
                    Theme::setDocument(Theme::readPack(file));
                    m_settings->setValue(QStringLiteral("theme/nativePack"), file);
                    for (const char *key : {"theme/accentStart", "theme/accentEnd", "theme/modernStart", "theme/modernEnd"})
                        m_settings->remove(QLatin1String(key));
                    m_settings->sync();
                    appearance();
                    refreshThemedPages();
                }
                catch (const std::exception &e)
                {
                    showMessage(t("Theme", "الثيم"), QString::fromUtf8(e.what()));
                }
            });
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
                        Theme::writePack(file, Theme::document());
                    }
                    catch (const std::exception &e)
                    {
                        showMessage(t("Theme", "الثيم"), QString::fromUtf8(e.what()));
                    }
            });
    settingRow(box, QStringLiteral("spark"), t("Theme files", "ملفات الثيمات"),
               t("Use the colors of a theme file, or save the current ones as a starting point.",
                 "استخدم ألوان ملف ثيم، أو احفظ الألوان الحالية كبداية لتصميمك."),
               {import, exportTheme});
    auto reset = action(t("Restore defaults…", "استعادة الافتراضيات…"), body);
    connect(reset, &QPushButton::clicked, this, [this]() { restoreDefaults(); });
    settingRow(box, QStringLiteral("refresh"), t("Default settings", "الإعدادات الافتراضية"),
               t("Your library, drivers and programs are not deleted.", "لا تُحذف المكتبة أو التعريفات أو البرامج."),
               {reset});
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
    QVBoxLayout *box;
    auto body = pageBody(page, &box);
    box->setContentsMargins(0, 0, 0, 0);
    QHBoxLayout *line;
    pageHero(page, QStringLiteral("info"), t("DriverPack Modern", "درايفر باك مودرن"),
             t("Find the right driver. Keep the process clear.", "اعثر على التعريف المناسب، بخطوات واضحة."), &line);
    auto about = new AboutPage(m_arabic, body);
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
    for (const auto &item : UiLanguage::available(true))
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
    Curtain *old = curtain(this);
    {
        QScopedValueRollback<bool> covered(m_covered, true);
        rebuild();
        if (wasStart)
            m_root->setCurrentWidget(m_start);
        else
            expert(m_page);
    }
    if (old)
    {
        old->raise();
        old->reveal(this, 0);
    }
}
void DriverPackShell::applyMotion()
{
    // Visual self-checks measure real transitions, so they never depend on this PC's power state.
    Motion::apply(m_capture);
}
void DriverPackShell::loadColors()
{
    const QString named = m_settings->value(QStringLiteral("theme/accent")).toString();
    if (!named.isEmpty())
    {
        // Up to version 0.23 a colour was saved by name.
        const QString start = Theme::namedAccent(named).first();
        if (!start.isEmpty() && !m_settings->contains(QStringLiteral("theme/accentStart")))
            m_settings->setValue(QStringLiteral("theme/accentStart"), start);
        m_settings->remove(QStringLiteral("theme/accent"));
    }
    const QString pack = m_settings->value(QStringLiteral("theme/nativePack")).toString();
    if (!pack.isEmpty())
        try
        {
            Theme::setDocument(Theme::readPack(pack));
            return;
        }
        catch (...)
        {
        }
    const QString place = Theme::modern() ? QStringLiteral("theme/modern") : QStringLiteral("theme/accent");
    const QString start = m_settings->value(place + QStringLiteral("Start")).toString();
    if (start.isEmpty() && !Theme::modern())
        Theme::setAccent(Theme::calmAccent(false), Theme::calmAccent(true));
    else
        Theme::setAccent(start, m_settings->value(place + QStringLiteral("End")).toString());
}
void DriverPackShell::saveAccent(const QString &start, const QString &end)
{
    const QString place = Theme::modern() ? QStringLiteral("theme/modern") : QStringLiteral("theme/accent");
    const bool first = !Theme::modern() && start == Theme::calmAccent(false) && end == Theme::calmAccent(true);
    if (start.isEmpty() || first)
    {
        m_settings->remove(place + QStringLiteral("Start"));
        m_settings->remove(place + QStringLiteral("End"));
    }
    else
    {
        m_settings->setValue(place + QStringLiteral("Start"), start);
        m_settings->setValue(place + QStringLiteral("End"), end);
    }
    m_settings->remove(QStringLiteral("theme/nativePack"));
    m_recolour = true;
    appearance();
}
QList<QPair<QString, QString>> DriverPackShell::looks() const
{
    const QString light = t("Light", "فاتح"), dark = t("Dark", "داكن"), modern = t("Modern Color", "مودرن كلر"),
                  between = QStringLiteral(" · ");
    return {{QStringLiteral("modern"), modern + between + light},
            {QStringLiteral("modern-dark"), modern + between + dark},
            {QStringLiteral("light"), light},
            {QStringLiteral("dark"), dark},
            {QStringLiteral("system"), t("Follow Windows", "اتباع ويندوز")}};
}
void DriverPackShell::setLook(const QString &mode)
{
    m_themeMode = mode;
    m_settings->setValue(QStringLiteral("theme/mode"), mode);
    // The page and its colours change behind one picture of the old look.
    Curtain *old = curtain(this);
    {
        QScopedValueRollback<bool> covered(m_covered, true);
        appearance();
        refreshThemedPages();
    }
    if (old)
        old->reveal(this, 0);
}
void DriverPackShell::lookMenu(QWidget *button)
{
    ProjectMenu menu(this);
    menu.anchorTo(button);
    QString wanted;
    for (const auto &look : looks())
    {
        auto item = menu.addAction(look.second);
        const QString mode = look.first;
        item->setCheckable(true);
        item->setChecked(m_themeMode == mode);
        connect(item, &QAction::triggered, this, [&wanted, mode]() { wanted = mode; });
    }
    menu.addSeparator();
    connect(menu.addAction(t("Choose colors…", "اختيار الألوان…")), &QAction::triggered, this,
            [&wanted]() { wanted = QStringLiteral("palette"); });
    menu.exec(button->mapToGlobal(QPoint(0, button->height())));
    if (wanted.isEmpty() || wanted == m_themeMode)
        return;
    const bool fresh = !Theme::modern() && wanted.startsWith(QStringLiteral("modern"));
    if (wanted != QStringLiteral("palette"))
        setLook(wanted);
    if (wanted == QStringLiteral("palette") || fresh)
        openPalette(button);
}
// The panel belongs to the window and not to the page, so the page can take each colour while it is open.
void DriverPackShell::openPalette(QWidget *field)
{
    if (m_palette)
        return;
    auto swatch = [this]() -> AccentPicker *
    {
        return m_root->currentWidget() == m_expert && m_page == 5 ? m_pages->currentWidget()->findChild<AccentPicker *>() : 0;
    };
    if (!field && swatch() && swatch()->isVisible())
        field = swatch();
    if (!field)
        field = m_header->findChild<QToolButton *>(QStringLiteral("titleAppearance"));
    if (!field)
        return;
    auto picker = new AccentPicker(this);
    picker->hide();
    picker->setFixedSize(field->size());
    picker->move(field->mapTo(this, QPoint()));
    picker->setChoice(Theme::accentStart(), Theme::accentEnd());
    m_palette = picker;
    if (swatch())
        swatch()->setOpen(true);
    connect(picker, &AccentPicker::chosen, this,
            [this](const QString &start, const QString &end)
            {
                saveAccent(start, end);
                m_recolourTimer->start();
            });
    connect(picker, &AccentPicker::panelClosed, this,
            [this, picker, swatch]()
            {
                m_palette = 0;
                picker->deleteLater();
                if (swatch())
                    swatch()->setOpen(false);
            });
    picker->openPanel();
}
bool DriverPackShell::compact() const
{
    return m_settings->value(QStringLiteral("ui/density")).toString() == QStringLiteral("compact");
}
void DriverPackShell::refreshThemedPages()
{
    m_recolour = false;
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
            key.startsWith(QStringLiteral("theme/accent")) || key == QStringLiteral("theme/modernStart") || key == QStringLiteral("theme/modernEnd") ||
            key == QStringLiteral("theme/nativePack") || key.startsWith(QStringLiteral("offline/")))
            m_settings->remove(key);
    m_settings->setValue(QStringLiteral("driverpack/library"), m_library);
    m_settings->setValue(QStringLiteral("driverpack/libraryOwner"), QCoreApplication::applicationDirPath());
    m_showInstalled = true;
    m_additional = false;
    Curtain *old = curtain(this);
    {
        QScopedValueRollback<bool> covered(m_covered, true);
        rebuild();
        expert(5);
    }
    if (old)
    {
        old->raise();
        old->reveal(this, 0);
    }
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
    // One of its two folders, or the folder that holds the library, is a clear enough choice.
    const std::atomic<bool> stop(false);
    if (!DriverPackLibrary::isRoot(root))
        candidate = DriverPackLibrary::isRoot(QFileInfo(root).absolutePath())
                        ? QFileInfo(root).absolutePath()
                        : DriverPackLibrary::findRoot(QStringList(root), 1500, stop);
    if (candidate.isEmpty())
    {
        showMessage(
            t("DriverPack library", "مكتبة درايفر باك"),
            t("There is no driver library in this folder. Choose the folder that holds drivers and index.",
              "لا توجد مكتبة تعريفات في هذا المجلد. اختر المجلد الذي يحتوي drivers وindex."));
        return;
    }
    openLibrary(candidate);
}
void DriverPackShell::openLibrary(const QString &candidate)
{
    if (busy() || candidate.isEmpty())
        return;
    m_library = candidate;
    m_settings->setValue(QStringLiteral("driverpack/library"), candidate);
    m_settings->setValue(QStringLiteral("driverpack/libraryOwner"), QCoreApplication::applicationDirPath());
    m_programSelection.clear();
    m_remote.clear();
    loadSoftware();
    beginScan();
}
