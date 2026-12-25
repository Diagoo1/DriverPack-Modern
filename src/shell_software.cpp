// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the Software page, its editor and the setup queue.
#include "page_scroll.h"
#include "shell_fetch.h"

// Two antivirus programs fight each other and two editions of one program replace each other,
// so choosing one lets go of the other.
void DriverPackShell::pickProgram(const QString &id)
{
    const DriverPackSoftware::Program *picked = 0;
    for (const auto &p : m_programs)
        if (p.id == id)
            picked = &p;
    if (picked)
        for (const auto &p : m_programs)
            if (p.id != id && (p.name == picked->name || (p.category == QStringLiteral("Antivirus") &&
                                                           picked->category == QStringLiteral("Antivirus"))))
                m_programSelection.remove(p.id);
    m_programSelection.insert(id);
}
void DriverPackShell::toggleSoftware(const QString &id, bool value)
{
    if (value)
        pickProgram(id);
    else
        m_programSelection.remove(id);
    if (value && m_mode == 0)
        m_mode = 1;
    updateCounts();
}
void DriverPackShell::softwareSection(QVBoxLayout *box, const QString &icon, const QString &title, const QVector<int> &rows)
{
    bool oneOnly = !rows.isEmpty();
    for (int index : rows)
        oneOnly = oneOnly && m_programs[index].category == QStringLiteral("Antivirus");
    QString installed;
    for (int index : rows)
        if (oneOnly && m_programs[index].installed && installed.isEmpty())
            installed = m_programs[index].name;
    const QString note = !oneOnly ? QString()
                         : installed.isEmpty()
                             ? t("Choose one; two antivirus programs slow each other down",
                                 "اختر واحدًا فقط؛ وجود برنامجين للحماية معًا يبطئ الجهاز")
                             : t("%1 is already installed and one antivirus program is enough",
                                 "%1 مثبت بالفعل، وبرنامج حماية واحد يكفي").arg(ltr(installed));
    auto header = listHeader(box, icon, Tone::update(), title, note, rows.size());
    auto all = new GroupCheck(header);
    all->setObjectName(QStringLiteral("softwareGroupToggle"));
    // The whole group takes one edition of each program, one that is already downloaded when there is one.
    QStringList ids, taken;
    for (int pass = 0; pass < 3 && !oneOnly; ++pass)
        for (int index : rows)
        {
            const auto &program = m_programs[index];
            const bool ready = !program.localPath.isEmpty();
            if (taken.contains(program.name) ||
                (pass == 0 ? !program.installed : pass == 1 ? !ready : ready || !DriverPackSoftware::allowedUrl(program.url)))
                continue;
            taken << program.name;
            if (pass)
                ids << program.id;
        }
    if (oneOnly && installed.isEmpty())
        for (int index : rows)
            if (!m_programs[index].localPath.isEmpty() || DriverPackSoftware::allowedUrl(m_programs[index].url))
                ids << m_programs[index].id;
    all->setProperty("oneOnly", oneOnly);
    all->setProperty("softwareIds", ids);
    all->setToolTip(!installed.isEmpty() ? note
                    : oneOnly ? t("Select the highest rated program or clear the selection", "تحديد البرنامج الأعلى تقييمًا أو إلغاء التحديد")
                              : t("Select or clear available programs", "تحديد البرامج المتاحة أو إلغاء تحديدها"));
    auto headerLine = static_cast<QHBoxLayout *>(header->layout());
    // Above the check boxes of the rows, with the same space after it.
    headerLine->setSpacing(14);
    headerLine->insertWidget(0, all);
    connect(all, &QCheckBox::clicked, this,
            [this, all, ids, oneOnly]()
            {
                const bool select = all->checkState() == Qt::Checked;
                if (oneOnly && select)
                {
                    // The best rated one; among equals the one that is already downloaded.
                    const DriverPackSoftware::Program *best = 0;
                    for (const auto &p : m_programs)
                        if (ids.contains(p.id) &&
                            (!best || p.rating * 2 + !p.localPath.isEmpty() > best->rating * 2 + !best->localPath.isEmpty()))
                            best = &p;
                    if (best)
                        pickProgram(best->id);
                    updateCounts();
                    return;
                }
                for (const auto &id : ids)
                    if (select)
                        pickProgram(id);
                    else
                        m_programSelection.remove(id);
                updateCounts();
            });
}
void DriverPackShell::programRow(QVBoxLayout *box, int index, bool toolkit)
{
    const auto p = m_programs[index];
    box = groupRows(box);
    auto row = new ClickRow(box->parentWidget());
    row->setObjectName(QStringLiteral("flatRow"));
    row->setMinimumHeight(compact() ? 58 : 74);
    auto line = new QHBoxLayout(row);
    line->setContentsMargins(15, compact() ? 5 : 10, 15, compact() ? 5 : 10);
    line->setSpacing(14);
    auto checked = new QCheckBox(row);
    checked->setProperty("softwareId", p.id);
    // A round mark says that only one of these can be chosen.
    checked->setProperty("oneOnly", p.category == QStringLiteral("Antivirus"));
    checked->setChecked(m_programSelection.contains(p.id));
    checked->setToolTip(t("Select %1", "تحديد %1").arg(p.name));
    checked->setEnabled(!p.installed && (!p.localPath.isEmpty() || DriverPackSoftware::allowedUrl(p.url)));
    connect(checked, &QCheckBox::toggled, this, [this, p](bool value) { toggleSoftware(p.id, value); });
    line->addWidget(checked);
    auto programIcon = copy(QString(), row);
    programIcon->setObjectName(QStringLiteral("programIcon"));
    QPixmap logo(DriverPackSoftware::iconPath(m_library, p));
    if (logo.isNull())
    {
        const QString installer = DriverPackSoftware::localProgram(m_library, p, true);
        if (!installer.isEmpty())
        {
            static QHash<QString, QPixmap> cache;
            const QFileInfo file(installer);
            const int pixels = qRound(36 * programIcon->devicePixelRatioF());
            const QString key = installer + QString::number(file.lastModified().toMSecsSinceEpoch()) +
                                QString::number(pixels);
            if (!cache.contains(key))
            {
                if (cache.size() > 128)
                    cache.clear();
                QFileIconProvider provider;
                cache.insert(key, provider.icon(file).pixmap(pixels, pixels));
            }
            logo = cache.value(key);
        }
    }
    if (!logo.isNull())
    {
        const qreal dpr = programIcon->devicePixelRatioF();
        logo = logo.scaled(qRound(34 * dpr), qRound(34 * dpr), Qt::KeepAspectRatio, Qt::SmoothTransformation);
        logo.setDevicePixelRatio(dpr);
        programIcon->setPixmap(logo);
    }
    else
    {
        const qreal dpr = programIcon->devicePixelRatioF();
        const int pixels = qRound(30 * dpr);
        logo = VectorIcons::icon(p.toolkit ? QStringLiteral("settings") : QStringLiteral("apps"),
                                 Theme::tint(QColor("#00aaa9")), pixels)
                   .pixmap(pixels, pixels);
        logo.setDevicePixelRatio(dpr);
        programIcon->setPixmap(logo);
    }
    programIcon->setFixedSize(46, 46);
    programIcon->setAlignment(Qt::AlignCenter);
    programIcon->setStyleSheet(Theme::tinted(QStringLiteral("background:%1;border-radius:13px;")
                                   .arg(Theme::color("elevated", m_dark).name())));
    programIcon->setAttribute(Qt::WA_TransparentForMouseEvents);
    programIcon->setToolTip(p.name);
    line->addWidget(programIcon);
    auto nameBox = new QVBoxLayout;
    auto name = new OneLineLabel(ltr(p.name), row, "body");
    name->setToolTip(p.name);
    name->setStyleSheet(Theme::tinted(QStringLiteral("font-size:16px;font-weight:700;")));
    nameBox->addWidget(name);
    // Several editions of one program are told apart by their files.
    bool editions = false;
    for (int i = 0; i < m_programs.size(); ++i)
        editions = editions || (i != index && !m_programs[i].excluded && m_programs[i].name == p.name);
    const QString file = p.fileName.isEmpty() ? QUrl(p.url).fileName() : p.fileName;
    nameBox->addWidget(new OneLineLabel(p.publisher.isEmpty() && toolkit
                                ? t("Device and driver utilities", "أدوات الجهاز والتعريفات")
                                : editions && !file.isEmpty() ? ltr(QFileInfo(file).completeBaseName())
                                                              : ltr(p.publisher),
                            row, "caption"));
    auto names = new QWidget(row);
    names->setLayout(nameBox);
    names->setMinimumWidth(130);
    // Equal shares for the names of all rows keep the columns under each other.
    names->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    names->setAttribute(Qt::WA_TransparentForMouseEvents);
    line->addWidget(names, 5);
    if (!toolkit)
    {
        auto stars = copy(p.rating ? QString(p.rating, QChar(0x2605)) : QStringLiteral("—"), row, "caption");
        stars->setFixedWidth(96);
        stars->setStyleSheet(QStringLiteral("color:%1;").arg(m_dark ? QStringLiteral("#e8b04a") : QStringLiteral("#b9770e")));
        stars->setToolTip(t("Rating recorded in this DriverPack software catalog",
                            "التقييم المسجل في كتالوج برامج درايفر باك"));
        stars->setProperty("wideOnly", 860);
        line->addWidget(stars);
    }
    QString description = p.description;
    // The library describes its programs in English only.
    if (UiLanguage::language() != QStringLiteral("english") || description.isEmpty())
    {
        const QMap<QString, QString> descriptions = {
            {QStringLiteral("Archiver"),
             t("Archive and extract compressed files", "ضغط الملفات وفك الأرشيفات")},
            {QStringLiteral("Browser"), t("Web browser", "متصفح للإنترنت")},
            {QStringLiteral("Antivirus"), t("Antivirus software", "برنامج لمكافحة الفيروسات")},
            {QStringLiteral("Player"), t("Play audio and video files", "تشغيل ملفات الصوت والفيديو")},
            {QStringLiteral("Viewer"), t("View documents and images", "عرض المستندات والصور")},
            {QStringLiteral("Backup"),
             t("Back up files and system data", "نسخ الملفات وبيانات النظام احتياطيًا")},
            {QStringLiteral("ImageViewer"), t("View documents and images", "عرض المستندات والصور")},
            {QStringLiteral("Codec"), t("Audio and video codecs", "حزم ترميز الصوت والفيديو")},
            {QStringLiteral("Internet"), t("Download files from the Internet", "تنزيل الملفات من الإنترنت")},
            {QStringLiteral("Support"), t("Remote help and support", "المساعدة والتحكم عن بُعد")},
            {QStringLiteral("Drivers"), p.id.toInt() >= 900
                                            ? t("Device and driver utilities", "أدوات الجهاز والتعريفات")
                                            : t("Needed by some programs and drivers", "تحتاجه بعض البرامج والتعريفات")},
            {QStringLiteral("Messenger"), t("Messaging and calls", "المراسلة والمكالمات")}};
        // A program of an unknown kind keeps its own words; its name alone would say nothing new.
        description = descriptions.value(p.category, p.description);
        if (p.knownPackage && p.id == QStringLiteral("11"))
            description = t("Audio and video codecs", "حزم ترميز الصوت والفيديو");
        if (p.knownPackage && (p.id == QStringLiteral("12") || p.id == QStringLiteral("13")))
            description = t("Messaging and calls", "المراسلة والمكالمات");
    }
    auto desc = copy(description, row, "caption");
    desc->setAttribute(Qt::WA_TransparentForMouseEvents);
    desc->setProperty("wideOnly", 760);
    desc->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    line->addWidget(desc, 5);
    auto legal = new QWidget(row);
    legal->setFixedWidth(108);
    auto links = new QHBoxLayout(legal);
    links->setContentsMargins(0, 0, 0, 0);
    links->setSpacing(6);
    links->setAlignment(Qt::AlignTrailing);
    for (int k = 0; k < 2; ++k)
    {
        const QString address = k ? p.policy : p.license;
        auto link = action(QString(), legal);
        link->setObjectName(QStringLiteral("rowIconAction"));
        link->setProperty("ownHover", true);
        link->setFixedSize(32, 36);
        link->setProperty("projectAction",false);
        link->setMinimumHeight(0);
        link->setIcon(
            VectorIcons::icon(k ? QStringLiteral("shield") : QStringLiteral("info"), Theme::color("muted", m_dark), 19));
        link->setToolTip(k ? t("Privacy Policy", "سياسة الخصوصية")
                           : t("License Agreement", "اتفاقية الترخيص"));
        link->setVisible(!address.isEmpty());
        connect(link, &QPushButton::clicked, this,
                [this, address]()
                {
                    if (!m_capture && DriverPackSoftware::allowedUrl(address))
                        QDesktopServices::openUrl(QUrl(address));
                });
        links->addWidget(link);
    }

    auto edit = action(QString(), legal);
    edit->setObjectName(QStringLiteral("rowIconAction"));
    edit->setProperty("ownHover", true);
    edit->setProperty("projectAction", false);
    edit->setFixedSize(32, 36);
    edit->setMinimumHeight(0);
    edit->setIcon(VectorIcons::icon(QStringLiteral("edit"), Theme::color("muted", m_dark), 19));
    edit->setToolTip(t("Edit or remove program", "تعديل البرنامج أو حذفه"));
    edit->setProperty("editSoftwareId", p.id);
    connect(edit, &QPushButton::clicked, this, [this, index]() { addProgramDialog(false, index); });
    links->addWidget(edit);
    line->addWidget(legal);
    const bool downloadable = !p.installed && p.localPath.isEmpty() && DriverPackSoftware::allowedUrl(p.url);
    const bool statusOnly = p.installed || (p.localPath.isEmpty() && !downloadable);
    auto state = action(p.installed      ? t("✓  Installed", "✓  مثبت")
                        : downloadable   ? t("Download", "تنزيل")
                        : statusOnly     ? t("Not downloaded", "غير محمّل")
                                         : t("Install", "تثبيت"),
                        row);
    if (downloadable)
        state->setToolTip(t("Not downloaded", "غير محمّل"));
    if (statusOnly) // A state, not a command.
        state->setStyleSheet(QStringLiteral("background:transparent;border:0;font-weight:700;color:%1;")
                                 .arg((p.installed ? Tone::ink(Tone::good(), m_dark) : Theme::color("muted", m_dark)).name()));
    else
    {
        // A calm button on every row; the filled one is kept for the whole selection.
        state->setIcon(VectorIcons::icon(downloadable ? QStringLiteral("download") : QStringLiteral("install"),
                                         Theme::color("link", m_dark), 17));
        state->setIconSize(QSize(17, 17));
    }
    // As wide as the longest of the names in this language, so the buttons of all rows are equal.
    state->ensurePolished();
    QFont strong = font();
    strong.setPixelSize(14);
    strong.setBold(true);
    const QFontMetrics metrics(strong);
    int widest = 0;
    for (const QString &name : {t("✓  Installed", "✓  مثبت"), t("Download", "تنزيل"), t("Install", "تثبيت"),
                                t("Not downloaded", "غير محمّل")})
        widest = qMax(widest, metrics.width(name));
    state->setFixedWidth(qBound(150, widest + 66, 230));
    state->setEnabled(!statusOnly);
    connect(state, &QPushButton::clicked, this,
            [this, p]()
            {
                m_singleSoftware = p.id;
                startInstall();
                m_singleSoftware.clear();
            });
    line->addWidget(state);
    for (auto label : row->findChildren<QLabel *>())
        if (label != programIcon)
            label->setStyleSheet(Theme::tinted(label->styleSheet() + QStringLiteral(";background:transparent;")));
    names->setStyleSheet(Theme::tinted(QStringLiteral("background:transparent;")));
    legal->setStyleSheet(Theme::tinted(QStringLiteral("background:transparent;")));
    if (p.installed)
        row->setCursor(Qt::ArrowCursor);
    if (statusOnly)
        state->setCursor(Qt::ArrowCursor);
    row->clicked = [checked]()
    {
        if (checked->isEnabled())
            checked->setChecked(!checked->isChecked());
    };
    box->addWidget(row);
}
void DriverPackShell::buildSoftware(QWidget *page, bool security)
{
    QVBoxLayout *box;
    auto body = pageBody(page, &box);
    box->setSpacing(10);
    QHBoxLayout *header;
    auto hero = pageHero(page, security ? QStringLiteral("shield") : QStringLiteral("apps"),
                         security ? t("Important security software", "برامج الحماية")
                                  : t("All useful software in one place", "البرامج المفيدة في مكان واحد"),
                         t("Choose the programs you need, then review their local setup wizards. Nothing is added "
                           "automatically.",
                           "اختر البرامج التي تحتاجها ثم راجع مثبتاتها المحلية. لا يُضاف أي برنامج تلقائيًا."),
                         &header);
    auto add = action(t("Add a program…", "إضافة برنامج…"), hero);
    add->setObjectName(QStringLiteral("addSoftware"));
    add->setIcon(VectorIcons::icon(QStringLiteral("apps"), Theme::color("link", m_dark), 20));
    connect(add, &QPushButton::clicked, this, [this]() { addProgramDialog(); });
    header->addWidget(add, 0, Qt::AlignVCenter);
    m_softwarePrimary = selectionBar(page, true);
    connect(m_softwarePrimary, &QPushButton::clicked, this,
            [this]()
            {
                if (m_programSelection.isEmpty())
                    return;
                m_softwareOnly = true;
                startInstall();
                m_softwareOnly = false;
            });
    struct Kind
    {
        const char *icon, *english, *arabic, *members;
    };
    const Kind kinds[] = {{"globe", "Browsers and Internet", "المتصفحات والإنترنت", "Browser Internet"},
                          {"folder", "Files and documents", "الملفات والمستندات", "Archiver Viewer ImageViewer Office"},
                          {"audio", "Audio and video", "الصوت والفيديو", "Player Codec Media"},
                          {"network", "Messaging and calls", "المراسلة والمكالمات", "Messenger"},
                          {"shield", "Protection", "الحماية", "Antivirus Security"},
                          {"settings", "Tools and backup", "الأدوات والنسخ الاحتياطي", ""}};
    enum { Kinds = sizeof(kinds) / sizeof(kinds[0]) };
    QVector<QVector<int>> rows(Kinds);
    QVector<int> open(Kinds);
    int count = 0;
    for (int i = 0; i < m_programs.size(); ++i)
    {
        const auto &p = m_programs[i];
        if (p.excluded || p.toolkit || (security && p.category != QStringLiteral("Antivirus")))
            continue;
        // Two records of one installer are one program to the user.
        bool repeated = false;
        for (const auto &kindRows : rows)
            for (int other : kindRows)
                repeated = repeated || (!p.fileName.isEmpty() && m_programs[other].name == p.name &&
                                        m_programs[other].fileName.compare(p.fileName, Qt::CaseInsensitive) == 0);
        if (repeated && !m_programSelection.contains(p.id))
            continue;
        int kind = Kinds - 1;
        for (int k = 0; k < Kinds - 1; ++k)
            if (QString::fromLatin1(kinds[k].members).split(QLatin1Char(' ')).contains(p.category))
                kind = k;
        rows[kind] << i;
        open[kind] += !p.installed && (!p.localPath.isEmpty() || DriverPackSoftware::allowedUrl(p.url));
        ++count;
    }
    // Types with something to install come first.
    for (int pass = 0; pass < 2; ++pass)
        for (int k = 0; k < Kinds; ++k)
        {
            if (rows[k].isEmpty() || (open[k] == 0) != (pass == 1))
                continue;
            softwareSection(box, QString::fromLatin1(kinds[k].icon), t(kinds[k].english, kinds[k].arabic), rows[k]);
            for (int i : rows[k])
                programRow(box, i);
        }
    if (!count)
        box->addWidget(copy(t("No supported software records were found in this library.",
                              "لم يُعثر على بيانات برامج مدعومة في المكتبة."),
                            body, "largeCaption"));
    box->addStretch();
    updateCounts();
}
void DriverPackShell::addProgramDialog(bool security, int editIndex)
{
    const bool editing = editIndex >= 0 && editIndex < m_programs.size();
    const auto original = editing ? m_programs[editIndex] : DriverPackSoftware::Program();
    const int returnPage = m_page;
    RoundedDialog dialog(this);
    dialog.setObjectName(QStringLiteral("addProgramDialog"));
    dialog.setWindowTitle(t("Program editor", "تعديل البرامج"));
    dialog.resize(qMin(650, width() - 60), qMin((UiLanguage::isRtl() ? 590 : 570) + (editing ? 56 : 0), height() - 60));
    auto frame = new QVBoxLayout(&dialog);
    frame->setContentsMargins(0, 0, 0, 0);
    frame->setSpacing(0);
    frame->addWidget(
        new DialogHeader(t("Program editor", "تعديل البرامج"), QStringLiteral("apps"), &dialog, UiLanguage::isRtl()));
    auto content = new QWidget;
    auto box = new QVBoxLayout(content);
    box->setContentsMargins(24, 18, 24, 22);
    box->setSpacing(14);
    frame->addWidget(content, 1);
    box->addWidget(
        copy(t("Place the installer in this library's programs folder, or enter its publisher URL. Adding a "
               "record does not install anything.",
               "ضع ملف التثبيت داخل مجلد programs بالمكتبة، أو أدخل رابط الناشر. إضافة البرنامج لا تثبته."),
             content, "caption"));
    auto formHost = new QWidget;
    formHost->setObjectName(QStringLiteral("addProgramCanvas"));
    auto form = new QGridLayout(formHost);
    form->setContentsMargins(0, 0, 0, 0);
    form->setHorizontalSpacing(16);
    form->setVerticalSpacing(6);
    form->setColumnStretch(0, 1);
    form->setColumnStretch(1, 1);
    form->setAlignment(Qt::AlignTop);
    int fieldIndex = 0;
    auto field = [&](const QString &label, const QString &hint)
    {
        auto edit = new QLineEdit(formHost);
        edit->setPlaceholderText(hint);
        const int column = fieldIndex % 2, row = (fieldIndex / 2) * 2;
        ++fieldIndex;
        auto title = copy(label, formHost, "caption");
        title->setContentsMargins(2, row ? 8 : 0, 2, 0);
        form->addWidget(title, row, column);
        form->addWidget(edit, row + 1, column);
        return edit;
    };
    auto name = field(t("Name", "الاسم"), t("Program name", "اسم البرنامج"));
    name->setObjectName(QStringLiteral("customProgramName"));
    auto publisher = field(t("Publisher", "الناشر"), QString());
    auto version = field(t("Version", "الإصدار"), QString());
    auto filename = field(t("Installer file", "ملف التثبيت"), QStringLiteral("my-app.exe"));
    auto url = field(t("Publisher URL", "رابط الناشر"), ltr(QStringLiteral("https://…")));
    auto icon = field(t("Icon", "الأيقونة"), QStringLiteral("programs/icons/my-app.png"));
    auto description = field(t("Description", "الوصف"), QString());
    auto category = new SearchableLanguageCombo(content);
    category->setObjectName(QStringLiteral("customProgramCategory"));
    category->addItem(t("Utility", "أدوات"), QStringLiteral("Utility"));
    category->addItem(t("Antivirus", "مكافحة الفيروسات"), QStringLiteral("Antivirus"));
    category->addItem(t("Browser", "متصفح"), QStringLiteral("Browser"));
    category->addItem(t("Player", "مشغل وسائط"), QStringLiteral("Player"));
    category->addItem(t("Document viewer", "عارض مستندات"), QStringLiteral("Viewer"));
    category->addItem(t("Backup", "نسخ احتياطي"), QStringLiteral("Backup"));
    category->addItem(t("Messaging", "مراسلة"), QStringLiteral("Messenger"));
    category->addItem(t("System", "النظام"), QStringLiteral("System"));
    category->addItem(t("File compression", "ضغط الملفات"), QStringLiteral("Archiver"));
    category->addItem(t("Audio and video codecs", "حزم ترميز الصوت والفيديو"), QStringLiteral("Codec"));
    category->addItem(t("Image viewer", "عارض صور"), QStringLiteral("ImageViewer"));
    category->addItem(t("Remote support", "دعم عن بُعد"), QStringLiteral("Support"));
    if (security)
        category->setCurrentIndex(1);
    if (editing)
    {
        name->setText(original.name);
        publisher->setText(original.publisher);
        version->setText(original.version);
        filename->setText(original.fileName);
        url->setText(original.url);
        icon->setText(original.icon);
        description->setText(original.description);
        int at = category->findData(original.category);
        if (at < 0)
        {
            category->addItem(original.category, original.category);
            at = category->count() - 1;
        }
        category->setCurrentIndex(at);
        // Long values are read from their start.
        for (auto edit : formHost->findChildren<QLineEdit *>())
            edit->setCursorPosition(0);
    }
    auto categoryTitle = copy(t("Category", "الفئة"), formHost, "caption");
    categoryTitle->setContentsMargins(2, 8, 2, 0);
    form->addWidget(categoryTitle, 6, 1);
    form->addWidget(category, 7, 1);
    auto scroll = new PageScroll(content);
    scroll->setObjectName(QStringLiteral("addProgramScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setMinimumSize(0, 0);
    scroll->setWidget(formHost);
    box->addWidget(scroll, 1);
    auto commands = new QHBoxLayout;
    auto folder = action(t("Open programs folder", "فتح مجلد البرامج"), content);
    connect(folder, &QPushButton::clicked, this,
            [this]()
            {
                if (m_capture)
                    return;
                const QString folder = QDir(m_library).filePath(QStringLiteral("programs"));
                if (QDir().mkpath(folder))
                    QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
            });
    commands->addWidget(folder);
    if (editing)
    {
        auto removeFile =
            new QCheckBox(t("Also delete the local installer", "حذف ملف التثبيت المحلي أيضًا"), content);
        removeFile->setEnabled(!original.localPath.isEmpty());
        box->addWidget(removeFile);
        auto remove = action(t("Remove program", "حذف البرنامج"), content);
        commands->addWidget(remove);
        connect(remove, &QPushButton::clicked, &dialog,
                [=, &dialog]()
                {
                    if (m_capture ||
                        !confirm(t("Remove program", "حذف البرنامج"),
                                 t("Remove %1 from the catalog? This does not uninstall it from Windows.",
                                   "حذف %1 من الكتالوج؟ لن يتم إلغاء تثبيته من ويندوز.")
                                     .arg(original.name)))
                        return;
                    try
                    {
                        const QString warning = DriverPackSoftware::removeProgram(m_library, original.id,
                                                                                  removeFile->isChecked());
                        m_programSelection.remove(original.id);
                        if (!warning.isEmpty())
                            showMessage(t("Program removed", "تم حذف البرنامج"), warning);
                        dialog.accept();
                    }
                    catch (const std::exception &error)
                    {
                        showMessage(t("Remove program", "حذف البرنامج"), QString::fromUtf8(error.what()));
                    }
                });
    }
    auto save = action(t("Save program", "حفظ البرنامج"), content);
    save->setObjectName(QStringLiteral("saveCustomProgram"));
    save->setProperty("mainAction", true);
    commands->addWidget(save);
    box->addLayout(commands);
    connect(save, &QPushButton::clicked, &dialog,
            [=, &dialog]()
            {
                if (m_capture)
                    return;
                DriverPackSoftware::Program program = original;
                if (!editing)
                    program.id =
                        QStringLiteral("user-") +
                        QUuid::createUuid().toString().remove(QLatin1Char('{')).remove(QLatin1Char('}'));
                program.name = name->text().trimmed();
                program.publisher = publisher->text().trimmed();
                program.version = version->text().trimmed();
                program.fileName = filename->text().trimmed();
                program.url = url->text().trimmed();
                program.icon = icon->text().trimmed();
                program.description = description->text().trimmed();
                program.category = category->currentData().toString();
                try
                {
                    DriverPackSoftware::saveCustomProgram(m_library, program);
                    if (editing)
                        m_programSelection.remove(original.id);
                    dialog.accept();
                }
                catch (const std::exception &error)
                {
                    showMessage(t("Add program", "إضافة برنامج"), QString::fromUtf8(error.what()));
                }
            });
    if (dialog.exec() == QDialog::Accepted)
    {
        loadSoftware();
        expert(returnPage);
    }
}
void DriverPackShell::downloadSoftwareOnly()
{
    if (m_capture || m_demo || busy())
        return;
    loadSoftware();
    m_activeSoftware.clear();
    m_resultRows.clear();
    m_resultNames.clear();
    m_resultStates.clear();
    m_resultFailed = false;
    m_error.clear();
    m_restoreFailed = m_restoreSkipped = false;
    m_lastReboot = false;
    m_downloadOnly = true;
    m_resultDownloadOnly = true;
    m_setupStopped = false;
    int row = 0;
    for (const auto &program : m_programs)
        if (!program.excluded && DriverPackSoftware::allowedUrl(program.url))
        {
            m_activeSoftware.insert(program.id);
            m_resultRows.insert(QStringLiteral("software:") + program.id, row++);
            m_resultNames << program.name;
        }
    if (m_activeSoftware.isEmpty())
    {
        showMessage(t("Offline software", "البرامج الأوفلاين"),
                    t("No supported software packages are available.", "لا توجد حزم برامج مدعومة متاحة."));
        return;
    }
    installationPage();
    m_installText->setText(t("Downloading software for offline use. No setup will be started.",
                             "جارٍ تنزيل البرامج للاستخدام الأوفلاين. لن يبدأ أي مثبت."));
    beginSoftware();
}
void DriverPackShell::beginSoftware()
{
    m_pendingSoftware = false;
    m_cancelSoftware = false;
    m_softwareQueue.clear();
    for (int i = 0; i < m_programs.size(); ++i)
        if (m_activeSoftware.contains(m_programs[i].id))
            m_softwareQueue << i;
    m_softwarePosition = 0;
    m_softwareActive = true;
    nextSoftware();
}
void DriverPackShell::nextSoftware()
{
    if (!m_softwareActive)
        return; // A queued step arrived after the operation had already closed.
    if (m_cancelSoftware && !m_setup && !(m_fetch && m_fetch->isRunning()))
        m_softwareQueue.clear();
    if (m_softwarePosition >= m_softwareQueue.size())
    {
        m_softwareActive = false;
        m_setupTimer->stop();
        m_clock->stop();
        loadSoftware();
        if (!m_downloadOnly)
            for (const QString &id : m_activeSoftware)
                m_programSelection.remove(id);
        m_activeSoftware.clear();
        if (!m_downloadOnly)
            m_catalog->invalidateNative();
        presentInstallationResult();
        return;
    }
    auto &program = m_programs[m_currentProgram = m_softwareQueue[m_softwarePosition]];
    const QString id = QStringLiteral("software:") + program.id;
    m_activeItem = id;
    if (!m_itemStarted.contains(id))
        m_itemStarted[id] = m_elapsed.elapsed();
    if (m_resultRows.contains(id))
    {
        auto row = m_installItemMap.value(id);
        row->setText(1, t("Preparing setup", "تجهيز المثبت"));
    }
    const QString file = DriverPackSoftware::localProgram(m_library, program, !m_downloadOnly);
    if (file.isEmpty())
    {
        if (!DriverPackSoftware::allowedUrl(program.url))
        {
            m_resultFailed = true;
            m_error = t("This program has no supported static download URL.",
                        "لا يملك هذا البرنامج رابط تنزيل ثابتًا مدعومًا.");
            m_softwareQueue.clear();
            nextSoftware();
            return;
        }
        m_fetch = new DrpSoftwareFetch(this);
        m_fetch->source = program.url;
        m_fetch->targetName = program.fileName;
        m_fetch->folder = QDir(m_library).filePath(QStringLiteral("programs/") +
                                                   DriverPackSoftware::categoryFolder(program.category));
        m_installText->setText(t("Downloading %1…", "جارٍ تنزيل %1…").arg(program.name));
        connect(m_fetch, &QThread::finished, this,
                [this]()
                {
                    auto fetch = m_fetch;
                    m_fetch = 0;
                    if (m_cancelSoftware)
                    {
                        m_softwareQueue.clear();
                        fetch->deleteLater();
                        nextSoftware();
                        return;
                    }
                    if (!fetch->error.isEmpty())
                    {
                        m_resultFailed = true;
                        m_error = fetch->error;
                        m_softwareQueue.clear();
                        fetch->deleteLater();
                        nextSoftware();
                        return;
                    }
                    if (m_currentProgram >= 0 && m_currentProgram < m_programs.size())
                        m_programs[m_currentProgram].localPath = fetch->path;
                    fetch->deleteLater();
                    nextSoftware();
                });
        m_fetch->start();
        m_setupTimer->start();
        return;
    }
    if (m_downloadOnly)
    {
        const QString state = t("Available offline", "متاح أوفلاين");
        m_resultStates[id] = state;
        if (m_installItemMap.contains(id))
            m_installItemMap[id]->setText(1, state);
        ++m_softwarePosition;
        QTimer::singleShot(0, this, [this]() { nextSoftware(); });
        return;
    }
#ifdef Q_OS_WIN
    const QString native = QDir::toNativeSeparators(file), folder = QFileInfo(file).absolutePath();
    SHELLEXECUTEINFOW info = {};
    info.cbSize = sizeof(info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    info.hwnd = reinterpret_cast<HWND>(winId());
    info.lpVerb = L"open";
    info.lpFile = reinterpret_cast<LPCWSTR>(native.utf16());
    info.lpDirectory = reinterpret_cast<LPCWSTR>(folder.utf16());
    info.nShow = SW_SHOWNORMAL;
    if (!ShellExecuteExW(&info) || !info.hProcess)
    {
        const DWORD error=GetLastError();m_setupStopped=true;
        if(SoftwareSetupStatus::cancelled(error))m_cancelSoftware=true;else m_resultFailed=true;
        m_error=SoftwareSetupStatus::cancelled(error)?t("Software setup was cancelled. Remaining setups were stopped.","أُلغي تثبيت البرنامج. تم إيقاف باقي المثبتات."):
            t("The setup could not start. Windows error: %1","تعذر تشغيل المثبت. خطأ ويندوز: %1").arg(error);
        m_resultStates[id]=SoftwareSetupStatus::cancelled(error)?t("Cancelled","أُلغي"):t("Could not start","تعذر التشغيل");
        CrashDiagnostics::checkpoint(QStringLiteral("software-launch-ended name=%1 code=%2").arg(program.name).arg(error));
        m_softwareQueue.clear();
        nextSoftware();
        return;
    }
    m_setup = info.hProcess;
    CrashDiagnostics::checkpoint(QStringLiteral("software-start name=%1 file=%2").arg(program.name,file));
    m_installText->setText(
        t("%1 setup is open. Follow its wizard to continue.", "مثبت %1 مفتوح. اتبع معالجه للمتابعة.")
            .arg(program.name));
    m_installBar->setRange(0,0); // Interactive setup does not expose a trustworthy percentage.
    m_setupTimer->start();
#else
    m_error = t("Windows installer required.", "يتطلب مثبت ويندوز.");
    m_resultFailed = true;
    m_softwareQueue.clear();
    nextSoftware();
#endif
}
void DriverPackShell::pollSoftware()
{
    if (m_fetch && m_fetch->isRunning())
    {
        const qint64 total = m_fetch->total.load();
        if (total > 0)
        {
            m_installBar->setRange(0, 1000);
            m_installBar->setValue(m_fetch->received.load() * 1000 / total);
        }
        return;
    }
#ifdef Q_OS_WIN
    if (!m_setup)
        return;
    DWORD code = STILL_ACTIVE;
    if (GetExitCodeProcess(static_cast<HANDLE>(m_setup), &code) && code != STILL_ACTIVE)
    {
        CloseHandle(static_cast<HANDLE>(m_setup));
        m_setup = 0;
        const auto program = m_programs[m_currentProgram];
        const QString id = QStringLiteral("software:") + program.id;
        const bool existing = SoftwareSetupStatus::alreadyInstalled(code);
        const bool success = SoftwareSetupStatus::success(code) || existing,
                   cancelled = SoftwareSetupStatus::cancelled(code);
        QString state = existing ? t("Another version is already installed", "نسخة أخرى مثبتة بالفعل")
                                 : success ? t("Setup finished", "انتهى المثبت")
                                : cancelled?t("Cancelled","أُلغي"):t("Setup stopped (code %1)","توقف المثبت (رمز %1)").arg(code);
        CrashDiagnostics::checkpoint(QStringLiteral("software-exit name=%1 code=%2 confirmedCancellation=%3").arg(program.name).arg(code).arg(cancelled));
        m_resultStates.insert(id, state);
        if (m_resultRows.contains(id))
            m_installItemMap.value(id)->setText(1, state);
        if (!success)
        {
            if (!cancelled && m_softwarePosition + 1 < m_softwareQueue.size() &&
                confirm(t("A setup did not complete", "لم يكتمل أحد المثبتات"),
                        t("%1 closed with exit code %2. Continue with the remaining setups?",
                          "أُغلق مثبت %1 برمز الخروج %2. هل تريد متابعة باقي المثبتات؟")
                            .arg(program.name)
                            .arg(code)))
            {
                m_resultFailed = true;
                ++m_softwarePosition;
                nextSoftware();
                return;
            }
            m_setupStopped=true;if(cancelled)m_cancelSoftware=true;else m_resultFailed=true;
            m_error=cancelled?t("Software setup was cancelled. Remaining setups were stopped.","أُلغي تثبيت البرنامج. تم إيقاف باقي المثبتات."):
                t("The installer closed without confirming completion (exit code %1). This can happen after cancellation; remaining setups were stopped.","أُغلق المثبت دون تأكيد اكتماله (رمز الخروج %1). قد يحدث ذلك عند الإلغاء؛ تم إيقاف باقي المثبتات.").arg(code);
            m_softwareQueue.clear();
        }
        else
        {
            if (SoftwareSetupStatus::restartRequired(code))
                m_lastReboot = true;
            ++m_softwarePosition;
            if (SoftwareSetupStatus::restarting(code) && m_softwarePosition < m_softwareQueue.size())
            {
                m_setupStopped = true;
                m_error = t("%1 asked Windows to restart now. Remaining setups were not started.",
                            "طلب %1 إعادة تشغيل ويندوز الآن. لم تبدأ باقي المثبتات.")
                              .arg(program.name);
                m_softwareQueue.clear();
            }
        }
        nextSoftware();
    }
#endif
}
