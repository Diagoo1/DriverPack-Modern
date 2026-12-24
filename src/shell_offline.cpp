// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the Offline page and package downloads.
#include "shell_transfer.h"

QStringList DriverPackShell::neededPackages() const
{
    QStringList packages;
    for (const auto &e : m_catalog->entries())
        for (const auto &c : e.candidates)
            if (c.engineToken && !c.packageSource.isEmpty())
                packages << QFileInfo(c.packageSource).fileName();
    packages.removeDuplicates();
    return packages;
}
void DriverPackShell::downloads(bool builder)
{
    if (busy())
        return;
    DrpTransferDialog dialog(m_library, neededPackages(), m_arabic, this, builder);
    dialog.exec();
    if (builder && dialog.transferCompleted &&
        m_settings->value(QStringLiteral("offline/category0"), true).toBool())
    {
        if (dialog.changed)
            m_catalog->invalidateNative();
        downloadSoftwareOnly();
        return;
    }
    if (dialog.changed)
    {
        m_wanted = m_remote;
        m_remote.clear();
        beginScan();
    }
}
void DriverPackShell::buildOffline(QWidget *page)
{
    QVBoxLayout *box;
    auto body = pageBody(page, &box);
    auto hero = new AccentCard(body);
    hero->setObjectName(QStringLiteral("pageHero"));
    auto heroLine = new QHBoxLayout(hero);
    heroLine->setContentsMargins(26, 24, 26, 24);
    heroLine->setSpacing(24);
    auto heroBox = new QVBoxLayout;
    heroBox->setSpacing(6);
    heroLine->addLayout(heroBox, 1);
    hero->setStyleSheet(Theme::tinted(QStringLiteral("QLabel{color:white;} QLabel#caption{color:#c8ecec;}")));
    heroBox->addWidget(
        copy(t("Your DriverPack Offline build", "مكتبتك من درايفر باك أوفلاين"), hero, "title"));
    heroBox->addWidget(
        copy(t("Choose the driver categories to keep available without an Internet connection.",
               "اختر فئات التعريفات التي تريد إتاحتها دون اتصال بالإنترنت."),
             hero, "caption"));
    box->addWidget(hero);
    auto download = action(t("Download DriverPack Offline…", "تنزيل درايفر باك أوفلاين…"), hero, true);
    download->setMaximumWidth(520);
    download->setIcon(VectorIcons::icon(QStringLiteral("download"), QColor(Qt::white), 24));
    download->setIconSize(QSize(24, 24));
    heroLine->addWidget(download, 0, Qt::AlignVCenter);
    QString catalogPath = QString::fromUtf8(qgetenv("DRIVERPACK_PREVIEW_CATALOG"));
    if (catalogPath.isEmpty())
        catalogPath =
            QDir(m_library).filePath(QStringLiteral("drivers/.driverpack-modern-downloads/catalog.torrent"));
    OnlinePackages::Catalog available;
    QFile metadata(catalogPath);
    if (metadata.open(QIODevice::ReadOnly) && metadata.size() < 8 * 1024 * 1024)
        try
        {
            available = OnlinePackages::parse(metadata.readAll());
        }
        catch (...)
        {
        }
    auto total = [this, download, available]()
    {
        qint64 amount = 0;
        for (const auto &file : available.files)
            if (file.kind != OnlinePackages::Other &&
                offlineCategoryEnabled(*m_settings, OnlinePackages::packageCategory(file.targetName)))
                amount += file.size;
        download->setText(
            amount > 0
                ? t("Download DriverPack Offline — %1", "تنزيل درايفر باك أوفلاين — %1").arg(bytes(amount))
                : t("Download DriverPack Offline…", "تنزيل درايفر باك أوفلاين…"));
    };
    total();
    connect(download, &QPushButton::clicked, this, [this]() { downloads(true); });
    section(box, t("Download parameters", "خيارات التنزيل"));
    auto categoryCard = new SurfaceCard(body);
    categoryCard->setProperty("tone", QStringLiteral("blue"));
    auto categories = new QGridLayout(categoryCard);
    categories->setContentsMargins(24, 22, 24, 22);
    categories->setHorizontalSpacing(14);
    categories->setVerticalSpacing(24);
    const char *en[] = {"Programs",     "Chipset",      "Monitor",     "TV-Tuner",     "Video card",
                        "Network card", "Printer",      "Webcam",      "Other device", "Controller",
                        "Sound card",   "Wi-Fi device", "Card reader", "Modem",        "Input device"};
    const char *ar[] = {"البرامج",     "الشيبست",   "الشاشة",        "مستقبل التلفاز", "كارت الشاشة",
                        "كارت الشبكة", "الطابعة",   "الكاميرا",      "أجهزة أخرى",     "وحدات التحكم",
                        "كارت الصوت",  "الواي فاي", "قارئ البطاقات", "المودم",         "أجهزة الإدخال"};
    for (int i = 0; i < 15; ++i)
    {
        auto c = new QCheckBox(t(en[i], ar[i]), body);
        const QString key = QStringLiteral("offline/category%1").arg(i);
        c->setChecked(m_settings->value(key, true).toBool());
        connect(c, &QCheckBox::toggled, this,
                [this, key, total](bool value)
                {
                    m_settings->setValue(key, value);
                    total();
                });
        categories->addWidget(c, i % 4, i / 4);
    }
    box->addWidget(categoryCard);
    section(box, t("Local library", "المكتبة المحلية"));
    auto libraryCard = new SurfaceCard(body);
    auto libraryBox = new QVBoxLayout(libraryCard);
    libraryBox->setContentsMargins(24, 20, 24, 24);
    libraryBox->setSpacing(8);
    auto location = copy(QDir::toNativeSeparators(m_library), libraryCard, "heading");
    location->setTextInteractionFlags(Qt::TextSelectableByMouse);
    libraryBox->addWidget(location);
    auto commands = new QHBoxLayout;
    commands->setSpacing(10);
    auto folder = action(t("Open the Download folder", "فتح مجلد التنزيل"), libraryCard);
    folder->setIcon(VectorIcons::icon(QStringLiteral("folder"), Theme::tint(QColor("#00aaa9")), 18));
    connect(folder, &QPushButton::clicked, this,
            [this]() { QDesktopServices::openUrl(QUrl::fromLocalFile(m_library)); });
    commands->addWidget(folder);
    auto library = action(t("Choose library…", "اختيار مكتبة…"), libraryCard);
    library->setIcon(VectorIcons::icon(QStringLiteral("layers"), Theme::tint(QColor("#00aaa9")), 18));
    connect(library, &QPushButton::clicked, this, [this]() { chooseLibrary(); });
    commands->addWidget(library);
    auto portable =
        action(t("Copy to USB…", "نسخ إلى USB…"), libraryCard);
    portable->setToolTip(t("Copy this offline build to USB…", "نسخ المكتبة الأوفلاين إلى USB…"));
    portable->setIcon(VectorIcons::icon(QStringLiteral("usb"), Theme::tint(QColor("#00aaa9")), 18));
    connect(portable, &QPushButton::clicked, this,
            [this]()
            {
                openPortableLibrary(this, QDir(m_library).filePath(QStringLiteral("drivers")),
                                    QDir(m_library).filePath(QStringLiteral("index")), neededPackages(),
                                    m_arabic);
            });
    commands->addWidget(portable);
    commands->addStretch(1);
    const QFileInfo db(QDir(m_library).filePath(QStringLiteral("index/db.sqlite")));
    libraryBox->addWidget(copy(
        db.exists() ? t("DriverPack SQLite index · %1", "فهرس SQLite لدرايفر باك · %1").arg(bytes(db.size()))
                    : t("No compatible SQLite index selected.", "لم يُحدد فهرس SQLite متوافق."),
        libraryCard, "caption"));
    libraryBox->addSpacing(8);
    libraryBox->addLayout(commands);
    box->addWidget(libraryCard);
    box->addWidget(copy(t("The catalog may contain archives without a matching standalone database. A "
                          "library becomes ready only after its compatible index is available.",
                          "قد يحتوي كتالوج التنزيل أرشيفات دون قاعدة بيانات مستقلة مطابقة. تصبح المكتبة "
                          "جاهزة بعد توفر فهرسها المتوافق."),
                        body, "caption"));
    box->addStretch();
}
