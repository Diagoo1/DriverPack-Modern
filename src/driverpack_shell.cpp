// SPDX-License-Identifier: GPL-3.0-or-later
// Independent native screen implementation. The DriverPack distribution is the
// screen/workflow reference; no original JavaScript or HTA is executed here.
// This file holds the window and its navigation; the opening scene and the pages are in shell_*.cpp.
#include "page_scroll.h"
#include "page_art.h"
#include "shell_fetch.h"
#include "library_finder.h"
#include "opening_scene.h"

QString DriverPackShell::t(const char *en, const char *ar) const
{
    return UiLanguage::text(QString::fromUtf8(en), QString::fromUtf8(ar));
}
QLabel *DriverPackShell::copy(const QString &s, QWidget *p, const char *role)
{
    auto l = new QLabel(s, p);
    l->setTextFormat(Qt::PlainText);
    l->setWordWrap(true);
    l->setObjectName(QString::fromLatin1(role));
    return l;
}
QPushButton *DriverPackShell::action(const QString &s, QWidget *p, bool primary)
{
    const bool banner = dynamic_cast<PageHero *>(p) || (p && p->property("pageBand").toBool());
    auto b = banner || (!primary && dynamic_cast<AccentCard *>(p) && Theme::modern()) ? static_cast<QPushButton *>(new HeroButton(s, p))
                                                       : static_cast<QPushButton *>(new IconTextButton(s, p));
    b->setObjectName(primary ? QStringLiteral("drpPrimary") : QStringLiteral("drpAction"));
    b->setProperty("projectAction", !primary);
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(s);
    b->setAccessibleName(s);
    b->setMinimumHeight(primary ? 48 : 40);
    if (banner)
    {
        b->setProperty(primary ? "prominent" : "onBanner", true);
        b->setFixedHeight(44);
    }
    return b;
}
// Every page starts the same way: the title, one line about the page and its buttons.
QWidget *DriverPackShell::pageHero(QWidget *page, const char *art, const QString &title, const QString &note, QHBoxLayout **line)
{
    auto hero = new PageHero(page);
    hero->setProperty("pageArt", QString::fromLatin1(art));
    hero->setStyleSheet(QStringLiteral("QLabel#title{font-size:26px;}"));
    auto stack = new QVBoxLayout(hero);
    stack->setContentsMargins(PageHero::Side, PageHero::Top, PageHero::Side, PageHero::Under);
    stack->setSpacing(12);
    *line = new QHBoxLayout;
    (*line)->setSpacing(10);
    stack->addLayout(*line);
    auto words = new QVBoxLayout;
    words->setSpacing(4);
    words->addWidget(copy(title, hero, "title"));
    words->addWidget(copy(note, hero, "caption"));
    (*line)->addLayout(words, 1);
    auto foot = new QHBoxLayout;
    foot->setSpacing(12);
    stack->addLayout(foot);
    hero->setLines(*line, foot);
    // It is the first thing on the page and scrolls away with it.
    auto scroll = page->findChild<QScrollArea *>(QStringLiteral("drpPageScroll"));
    static_cast<QVBoxLayout *>(scroll->widget()->layout())->insertWidget(0, hero);
    return hero;
}
// Rows added one after the other join the same card.
QVBoxLayout *DriverPackShell::groupRows(QVBoxLayout *box)
{
    if (auto card = dynamic_cast<GroupCard *>(box->parentWidget()))
        return card->rows();
    if (box->count())
        if (auto last = dynamic_cast<GroupCard *>(box->itemAt(box->count() - 1)->widget()))
            return last->rows();
    auto card = new GroupCard(box->parentWidget());
    box->addWidget(card);
    return card->rows();
}
// The smallest height of wrapped words is the one they have in the narrowest column. A scroll area would
// keep that much room under the page, so the page gives only the height for the width it really has.
// One rule for all pages: the band at the top holds the title and what the page is steered with, the ground below
// holds the content. The band has a soft colour from edge to edge with a drawing about the page.
class PageCanvas : public QWidget
{
    // The place of the scroll bar belongs to the band as well.
    class Edge : public QWidget
    {
        PageCanvas *canvas;

      public:
        Edge(PageCanvas *page, QScrollArea *area) : QWidget(area), canvas(page)
        {
            setAttribute(Qt::WA_TransparentForMouseEvents);
            area->installEventFilter(this);
            connect(area->verticalScrollBar(), &QScrollBar::valueChanged, this, [this]() { update(); });
            lower();
        }

      protected:
        bool eventFilter(QObject *object, QEvent *event) Q_DECL_OVERRIDE
        {
            if (event->type() == QEvent::Resize)
                resize(static_cast<QWidget *>(object)->size());
            return QWidget::eventFilter(object, event);
        }
        void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
        {
            QPainter painter(this);
            const int top = canvas->mapTo(parentWidget(), QPoint()).y();
            canvas->paintBand(&painter, QRect(0, top, width(), height()), canvas->bandEnd() + top);
        }
    };
    // The soft colour and the drawing of the page; whole is the page with the place of its scroll bar.
    void paintBand(QPainter *painter, const QRect &whole, int end) const
    {
        if (end <= whole.top())
            return;
        const bool dark = Theme::isDark(this);
        const QRect area(whole.left(), whole.top(), whole.width(), end - whole.top());
        painter->fillRect(area, Theme::band(dark));
        PageArt::paint(painter, area, art(), dark, layoutDirection() == Qt::RightToLeft);
    }
    QString art() const
    {
        for (auto part : findChildren<QWidget *>())
            if (part->property("pageArt").isValid())
                return part->property("pageArt").toString();
        return QString();
    }
    QWidget *edge;

  public:
    explicit PageCanvas(QScrollArea *area) : QWidget(area), edge(new Edge(this, area)) {}
    // The lower end of the title, or of the tabs or choices that belong to it.
    int bandEnd() const
    {
        auto hero = findChild<QWidget *>(QStringLiteral("pageHero"));
        int end = hero ? hero->mapTo(this, QPoint(0, hero->height())).y() : 0;
        for (auto part : findChildren<QWidget *>())
            if (part->property("pageBand").toBool() && !part->isHidden())
                end = qMax(end, part->mapTo(this, QPoint(0, part->height())).y());
        return end;
    }
    QSize minimumSizeHint() const Q_DECL_OVERRIDE
    {
        QSize size = QWidget::minimumSizeHint();
        if (layout() && layout()->hasHeightForWidth())
            size.setHeight(0);
        return size;
    }

  protected:
    void paintEvent(QPaintEvent *) Q_DECL_OVERRIDE
    {
        QPainter painter(this);
        auto area = window();
        for (QWidget *up = parentWidget(); up; up = up->parentWidget())
            if (qobject_cast<QScrollArea *>(up))
            {
                area = up;
                break;
            }
        paintBand(&painter, QRect(-mapTo(area, QPoint()).x(), 0, area->width(), height()), bandEnd());
        edge->update();
    }
};
QWidget *DriverPackShell::pageBody(QWidget *page, QVBoxLayout **layout)
{
    auto host = new QVBoxLayout(page);
    host->setContentsMargins(0, 0, 0, 0);
    host->setSpacing(0);
    auto scroll = new PageScroll(page);
    scroll->setObjectName(QStringLiteral("drpPageScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    // The bar shows only when there is something to scroll, but its place is always kept: a short page
    // or tab after a long one would become wider and move all its words.
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    auto whole = new PageCanvas(scroll);
    whole->setObjectName(QStringLiteral("drpPage"));
    auto parts = new QVBoxLayout(whole);
    parts->setContentsMargins(0, 0, 0, 0);
    parts->setSpacing(0);
    auto body = new QWidget(whole);
    body->setObjectName(QStringLiteral("drpBody"));
    parts->addWidget(body, 1);
    *layout = new QVBoxLayout(body);
    (*layout)->setContentsMargins(28, 24, 28, 30);
    (*layout)->setSpacing(16);
    scroll->setWidget(whole);
    host->addWidget(scroll);
    return body;
}
DriverPackShell::DriverPackShell(bool demo, bool capture, QWidget *parent)
    : QWidget(parent), m_demo(demo), m_capture(capture)
{
    setObjectName(QStringLiteral("driverPackShell"));
    setProperty("readOnlyPreview", m_capture || m_demo);
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
    openingSize();
    m_settings = createAppSettings(QString(), this, false);
    applyMotion();
    m_mode = m_settings->value(QStringLiteral("driverpack/defaultRecommendations"), false).toBool() ? 2 : 0;
    m_language = m_settings->value(QStringLiteral("language"), QStringLiteral("english")).toString();
    UiLanguage::setLanguage(m_language);
    m_arabic = m_language == QStringLiteral("arabic");
    m_themeMode = m_settings->value(QStringLiteral("theme/mode"), QStringLiteral("modern")).toString();
    // Colours were first saved by name; the steps below move the real ones.
    const QString named = Theme::namedAccent(m_settings->value(QStringLiteral("theme/accent")).toString()).first();
    if (!named.isEmpty() && !m_settings->contains(QStringLiteral("theme/accentStart")))
        m_settings->setValue(QStringLiteral("theme/accentStart"), named);
    m_settings->remove(QStringLiteral("theme/accent"));
    if (!m_settings->contains(QStringLiteral("theme/look")))
    {
        // Before version 0.23 the light look carried the colours of the program; that is Modern Color now.
        // Whoever chose to follow Windows keeps following it.
        if (m_themeMode != QStringLiteral("dark") && m_themeMode != QStringLiteral("system"))
            m_themeMode = QStringLiteral("modern");
        m_settings->setValue(QStringLiteral("theme/look"), 2);
        m_settings->setValue(QStringLiteral("theme/mode"), m_themeMode);
        m_settings->remove(QStringLiteral("theme/tiles"));
        m_settings->remove(QStringLiteral("driverpack/motion"));
    }
    if (m_settings->value(QStringLiteral("theme/look")).toInt() < 3)
    {
        // A colour chosen for Modern Color stays there; the neutral looks start with their own blue.
        const bool modern = m_themeMode.startsWith(QStringLiteral("modern"));
        for (const auto &part : {QStringLiteral("Start"), QStringLiteral("End")})
        {
            const QString value = m_settings->value(QStringLiteral("theme/accent") + part).toString();
            if (!modern || value.isEmpty())
                continue;
            m_settings->setValue(QStringLiteral("theme/modern") + part, value);
            m_settings->remove(QStringLiteral("theme/accent") + part);
        }
        m_settings->setValue(QStringLiteral("theme/look"), 3);
    }
    m_recolourTimer = new QTimer(this);
    m_recolourTimer->setSingleShot(true);
    m_recolourTimer->setInterval(220);
    connect(m_recolourTimer, &QTimer::timeout, this,
            [this]()
            {
                if (m_recolour)
                    refreshThemedPages();
            });
    Theme::setModern(m_themeMode.startsWith(QStringLiteral("modern")));
    loadColors();
    m_library = QCoreApplication::applicationDirPath();
    const QStringList args = QCoreApplication::arguments();
    const int arg = args.indexOf(QStringLiteral("--library"));
    if (arg >= 0)
        m_library = QDir(args.value(arg + 1)).absolutePath();
    const QString custom = m_settings->value(QStringLiteral("driverpack/library")).toString();
    const QString owner = m_settings->value(QStringLiteral("driverpack/libraryOwner")).toString();
    if (arg < 0 && !custom.isEmpty() && DriverPackLibrary::locate(custom).valid() &&
        (owner == QCoreApplication::applicationDirPath() || !DriverPackLibrary::locate(m_library).valid()))
        m_library = custom;
    m_engine = new EngineBridge(this);
    m_catalog = new DriverCatalog(this);
    m_hardware = new HardwareWorker(this);
    m_setupTimer = new QTimer(this);
    m_setupTimer->setInterval(400);
    m_clock = new QTimer(this);
    m_clock->setInterval(1000);
    m_root = 0;
    m_primary = 0;
    m_footerPrimary = 0;
    m_softwarePrimary = 0;
    m_elapsedText = 0;
    m_installText = 0;
    m_installItems = 0;
    m_installBar = 0;
    connect(m_engine, &EngineBridge::inventoryReady, this,
            [this](const QVector<DeviceInfo> &devices, const QString &message)
            {
                if (!m_demo)
                    return;
                m_catalog->replace(devices, true);
                m_model = message;
                loadSoftware();
                m_initial = false;
                showSummary();
                m_page = 0;
                finishOpening();
            });
    connect(m_engine, &EngineBridge::nativeSnapshotReady, this,
            [this](const sdiomodern::Snapshot &s) { snapshot(s); });
    connect(m_engine, &EngineBridge::nativeProgress, this,
            [this](const sdiomodern::Event &e) { nativeProgress(e); });
    connect(m_engine, &EngineBridge::nativeInstallationFinished, this,
            [this](const sdiomodern::InstallReport &r) { nativeFinished(r); });
    connect(m_engine, &EngineBridge::engineError, this,
            [this](const QString &e)
            {
                m_error = e;
                for (auto overlay : m_pages->findChildren<QWidget *>(QStringLiteral("contentLoader"),
                                                                     Qt::FindDirectChildrenOnly))
                {
                    overlay->hide();
                    overlay->deleteLater();
                }
                if (m_installing)
                {
                    m_resultFailed = true;
                    m_installing = false;
                    m_restoringPrevious = false;
                    m_catalog->invalidateNative();
                    m_clock->stop();
                    finalPage();
                }
                else
                {
                    m_root->setCurrentWidget(m_loading);
                    openingWords(t("We couldn't read this library", "تعذّرت قراءة المكتبة"), t("Check that the index and driver folders are available, then retry. The technical details below can be copied for a bug report.", "تأكد من توفر الفهرس ومجلد التعريفات ثم أعد المحاولة. يمكنك نسخ التفاصيل التقنية بالأسفل لإرفاقها ببلاغ."));
                    m_loadDetail->setPlainText(UiLanguage::message(e));m_loadDetail->show();
                    m_loadArt->mark(QStringLiteral("alert"), QColor("#ff7d92"));
                    recoveryButtons(QStringList() << QStringLiteral("scan") << QStringLiteral("choose"));
                    emit workspaceReady();
                }
            });
    connect(m_engine, &EngineBridge::toolFinished, this,
            [this](const QString &s)
            {
                closeToolProgress();
                // An exported folder arrives as a path, a finished restore point as a sentence.
                if (QDir::isAbsolutePath(s))
                    showMessage(t("Files saved", "تم حفظ الملفات"),
                                t("The driver files are ready in this folder:\n\n%1",
                                  "ملفات التعريفات جاهزة في هذا المجلد:\n\n%1").arg(ltr(QDir::toNativeSeparators(s))));
                else
                    showMessage(t("Windows operation", "عملية ويندوز"), UiLanguage::message(s));
            });
    connect(m_engine, &EngineBridge::toolFailed, this,
            [this](const QString &e)
            {
                closeToolProgress();
                showMessage(t("The operation did not complete", "لم تكتمل العملية"),
                            t("Your library and selections were not changed.\n\n%1",
                              "لم تتغير المكتبة أو العناصر المحددة.\n\n%1").arg(UiLanguage::message(e)));
            });
    connect(m_engine, &EngineBridge::snapshotSaved, this,
            [this](const QString &s) { showMessage(t("Report saved", "تم حفظ التقرير"), s); });
    connect(m_catalog, &DriverCatalog::changed, this, [this]() { updateCounts(); });
    connect(m_hardware, &QThread::finished, this,
            [this]()
            {
                m_hardwareData = m_hardware->result;
                if (m_root->currentWidget() == m_expert && m_page == 3)
                    expert(3);
            });
    connect(m_setupTimer, &QTimer::timeout, this, [this]() { pollSoftware(); });
    connect(m_clock, &QTimer::timeout, this,
            [this]()
            {
                if (!m_activeItem.isEmpty() && m_installItemMap.contains(m_activeItem))
                    m_installItemMap.value(m_activeItem)
                        ->setText(2, t("%1 s", "%1 ث").arg(
                                         (m_elapsed.elapsed() -
                                          m_itemStarted.value(m_activeItem, m_elapsed.elapsed())) /
                                         1000));
                if (m_elapsedText)
                    m_elapsedText->setText(
                        t("Elapsed: %1:%2", "الوقت: %1:%2")
                            .arg(m_elapsed.elapsed() / 60000, 2, 10, QLatin1Char('0'))
                            .arg((m_elapsed.elapsed() / 1000) % 60, 2, 10, QLatin1Char('0')));
            });
    if (!m_capture)
    {
        for (const QString &id : m_settings->value(QStringLiteral("driverpack/pendingReview")).toStringList())
            m_wanted.insert(id);
        for (const QString &id :
             m_settings->value(QStringLiteral("driverpack/pendingSoftwareReview")).toStringList())
            m_programSelection.insert(id);
        const QVariantMap versions = m_settings->value(QStringLiteral("driverpack/pendingVersions")).toMap();
        for (auto it = versions.begin(); it != versions.end(); ++it)
            m_wantedVersions.insert(it.key(), it.value().toString());
        m_resumeReview = !m_wanted.isEmpty();
        clearPendingReview();
    }
    UiLanguage::setLanguage(m_language);
    UiFont::applyLanguage(m_language);
    rebuild();
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(winId());
    SetWindowLongW(hwnd, GWL_STYLE,
                   (GetWindowLongW(hwnd, GWL_STYLE) & ~WS_CAPTION) | WS_THICKFRAME | WS_MINIMIZEBOX |
                       WS_MAXIMIZEBOX | WS_SYSMENU);
    SetWindowPos(hwnd, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (dwm)
    {
        typedef HRESULT(WINAPI * SetAttribute)(HWND, DWORD, LPCVOID, DWORD);
        auto set = reinterpret_cast<SetAttribute>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
        const int rounded = 2;
        if (set)
        {
            set(hwnd, 33, &rounded, sizeof(rounded));
            const DWORD noBorder = 0xfffffffe;
            set(hwnd, 34, &noBorder, sizeof(noBorder));
        }
        FreeLibrary(dwm);
    }
#endif
}

bool DriverPackShell::busy() const { return m_engine->isBusy() || m_installing || m_softwareActive || m_cleaning; }
#ifdef Q_OS_WIN
bool DriverPackShell::nativeEvent(const QByteArray &, void *message, long *result)
{
    const MSG *event = static_cast<MSG *>(message);
    if (event->message == WM_NCCALCSIZE)
    {
        *result = 0;
        return true;
    }
    // Keep the system resize/minimize behavior, but never let activation or
    // restoration repaint a native frame over our custom client/title bar.
    if (event->message == WM_NCACTIVATE || event->message == WM_NCPAINT)
    {
        *result = event->message == WM_NCACTIVATE ? TRUE : 0;
        return true;
    }
    if (event->message == WM_NCHITTEST && !isMaximized())
    {
        RECT frame = {};
        POINT point = {};
        GetWindowRect(reinterpret_cast<HWND>(winId()), &frame);
        GetCursorPos(&point);
        const bool left = point.x < frame.left + 7, right = point.x >= frame.right - 7,
                   top = point.y < frame.top + 7, bottom = point.y >= frame.bottom - 7;
        if (top && (left || right))
        {
            *result = left ? HTTOPLEFT : HTTOPRIGHT;
            return true;
        }
        if (bottom && (left || right))
        {
            *result = left ? HTBOTTOMLEFT : HTBOTTOMRIGHT;
            return true;
        }
        if (left || right || top || bottom)
        {
            *result = left ? HTLEFT : right ? HTRIGHT : top ? HTTOP : HTBOTTOM;
            return true;
        }
    }
    if (event->message == WM_GETMINMAXINFO)
    {
        MONITORINFO monitor = {};
        monitor.cbSize = sizeof(monitor);
        if (GetMonitorInfoW(MonitorFromWindow(reinterpret_cast<HWND>(winId()), MONITOR_DEFAULTTONEAREST),
                            &monitor))
        {
            auto info = reinterpret_cast<MINMAXINFO *>(event->lParam);
            info->ptMaxPosition.x = monitor.rcWork.left - monitor.rcMonitor.left;
            info->ptMaxPosition.y = monitor.rcWork.top - monitor.rcMonitor.top;
            info->ptMaxSize.x = monitor.rcWork.right - monitor.rcWork.left;
            info->ptMaxSize.y = monitor.rcWork.bottom - monitor.rcWork.top;
            RECT client = {};
            GetClientRect(reinterpret_cast<HWND>(winId()), &client);
            const double scale = width() > 0 && client.right > 0 ? double(client.right) / width() : 1.0;
            info->ptMinTrackSize.x = minimumWidth() * scale;
            info->ptMinTrackSize.y = minimumHeight() * scale;
            *result = 0;
            return true;
        }
    }
    if (event->message == WM_SETTINGCHANGE || event->message == WM_POWERBROADCAST)
        QTimer::singleShot(0, this, [this]() { applyMotion(); });
    if (event->message == WM_SETTINGCHANGE && m_themeMode == QStringLiteral("system"))
        QTimer::singleShot(0, this,
                           [this]()
                           {
                               const bool before = m_dark;
                               appearance();
                               if (before != m_dark)
                                   refreshThemedPages();
                           });
    return false;
}
#endif
void DriverPackShell::closeEvent(QCloseEvent *e)
{
    if (busy())
    {
        showMessage(t("An operation is running", "هناك عملية جارية"),
                    t("Finish the active operation or stop the remaining queue before closing.",
                      "أكمل العملية الحالية أو أوقف باقي القائمة قبل الإغلاق."));
        e->ignore();
        return;
    }
    e->accept();
}
void DriverPackShell::appearance()
{
    m_dark = m_themeMode == QStringLiteral("dark") || m_themeMode == QStringLiteral("modern-dark");
    if (m_themeMode == QStringLiteral("system"))
    {
#ifdef Q_OS_WIN
        if (QSysInfo::windowsVersion() >= QSysInfo::WV_WINDOWS10)
        {
            QSettings r(
                QStringLiteral(
                    "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"),
                QSettings::NativeFormat);
            m_dark = r.value(QStringLiteral("AppsUseLightTheme"), 1).toInt() == 0;
        }
#endif
    }
    setProperty("darkMode", m_dark);
    Theme::setModern(m_themeMode.startsWith(QStringLiteral("modern")));
    loadColors();
    const bool custom = Theme::customColors();
    setProperty("nativeCustomTheme", custom);
    const QColor pageColor = Theme::color("background", m_dark), cardColor = Theme::color("surface", m_dark),
                 raised = Theme::color("elevated", m_dark), link = Theme::color("link", m_dark);
    const QString surface = cardColor.name(), row = cardColor.name(), ink = Theme::color("text", m_dark).name(),
                  muted = Theme::color("muted", m_dark).name(), line = Theme::color("border", m_dark).name(),
                  hover = Theme::mix(raised, link, .05).name(), button = Theme::mix(raised, link, .04).name(),
                  ground = pageColor.name(), idle = raised.name(),
                  chosen = Theme::mix(cardColor, Theme::color("accent"), m_dark ? .34 : .13).name(),
                  passing = Theme::mix(cardColor, raised, .6).name();
    QString sheet =
        QStringLiteral(
            "QWidget#driverPackShell,QWidget#drpStart,QWidget#drpLoading,QWidget#drpFinal,QWidget#drpPage "
            "{background:%9;color:%2;}"
            "QWidget {color:%2;font-size:15px;} QLabel {background:transparent;} QLabel#title "
            "{font-size:27px;font-weight:700;} QLabel#startTitle {font-size:38px;font-weight:400;} "
            "QLabel#section {font-size:21px;font-weight:700;} QLabel#caption {color:%3;font-size:14px;} "
            "QLabel#largeCaption {color:%3;font-size:17px;} QLabel#settingTitle {font-size:15px;font-weight:700;} "
            "QLabel#heading {font-size:20px;font-weight:700;}"
            "QPushButton#drpPrimary{border:0;border-radius:12px;background:qlineargradient(x1:0,y1:0,x2:1,y2:"
            "0,stop:0 @fillA@,stop:1 @fillB@);color:@fillInk@;padding:8px 24px;font-size:15px;font-weight:700;} "
            "QPushButton#drpPrimary:disabled{background:%7;color:%3;}"
            "QPushButton#loadingRecovery{border:0;border-radius:12px;padding:8px "
            "16px;background:%8;color:%2;} "
            "QPushButton{outline:0;} "
            "QPushButton#drpAction{border:0;border-radius:12px;background:%8;color:%2;padding:8px "
            "17px;} "
            "QPushButton#drpAction:disabled{color:%3;background:%7;} "
            "QPushButton#link{background:transparent;border:0;color:#21a9c5;text-align:left;padding:0;} "
            "QPushButton#link:hover{color:#00b9b0;}"
            "QWidget#drpStartReview{background:%6;border:1px solid %4;border-radius:22px;} "
            "QFrame#drpRow{background:%1;border:1px solid %4;border-radius:16px;} "
            "QWidget#drpGroup{background:transparent;border:0;} "
            "QLabel#sectionCount{background:%8;color:%2;border-radius:10px;padding:0 10px;font-size:13px;font-"
            "weight:700;} "
            "QWidget#drpSetting,QWidget#drpCard{background:%1;border:1px solid "
            "%4;border-radius:14px;} "
            "QScrollArea,QScrollArea>QWidget>QWidget{background:%1;border:0;}"
            "QCheckBox{background:transparent;spacing:10px;} "
            "QCheckBox::indicator{width:19px;height:19px;border:1px solid "
            "%3;border-radius:6px;background:@box@;} QCheckBox::indicator:checked{background:#00aaa9;border:1px "
            "solid #00aaa9;image:url(:/sdio/assets/icons/check.svg);} "
            "QCheckBox::indicator:disabled{border-color:%4;background:%7;}"
            "QCheckBox[oneOnly=\"true\"]::indicator{border-radius:10px;}"
            "QRadioButton{background:transparent;} "
            "QRadioButton::indicator{width:18px;height:18px;border:1px solid %3;border-radius:10px;background:@box@;} "
            "QRadioButton::indicator:checked{width:8px;height:8px;border:6px solid #00aaa9;border-radius:10px;background:white;} "
            "QRadioButton::indicator:disabled{border-color:%4;background:%7;}"
            "QTreeView::indicator{width:18px;height:18px;border:1px solid %3;border-radius:6px;background:@box@;} "
            "QTreeView::indicator:checked{background:#00aaa9;border:1px solid "
            "#00aaa9;image:url(:/sdio/assets/icons/check.svg);} "
            "QProgressBar{border:0;border-radius:9px;background:%7;min-height:12px;text-align:center;} "
            "QProgressBar::chunk{border-radius:9px;background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 "
            "#008aab,stop:1 #00baa5);}"
            "QLineEdit,QComboBox{background:@field@;color:%2;border:1px solid %4;border-radius:12px;padding:9px;} "
            "QComboBox QAbstractItemView{background:%1;color:%2;selection-background-color:%5;} "
            "QTreeWidget{background:%1;color:%2;border:1px solid "
            "%4;border-radius:16px;padding:10px;alternate-background-color:%6;} "
            "QHeaderView::section{background:%8;color:%3;border:0;padding:12px;font-weight:700;} "
            "QTreeView::item{padding:8px;border-bottom:1px solid %4;}"
            "QHeaderView::section:first{border-top-left-radius:10px;border-bottom-left-radius:10px;} "
            "QHeaderView::section:last{border-top-right-radius:10px;border-bottom-right-radius:10px;}"
            "QScrollBar:vertical{background:transparent;width:9px;margin:0;} "
            "QScrollBar::handle:vertical{background:%3;min-height:32px;border-radius:12px;} "
            "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;} "
            "QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical{background:transparent;}"
            "QDialog{background:%1;} QMenu{background:%1;color:%2;border:0;"
            "border-radius:14px;padding:5px;} QMenu::item{padding:9px 24px;} "
            "QMenu::item:selected{background:%5;} QSlider::groove:horizontal{height:4px;background:%4;} "
            "QSlider::sub-page:horizontal{background:#00b3a2;} "
            "QSlider::handle:horizontal{background:#00b3a2;border:1px solid "
            "%4;width:28px;border-radius:15px;margin:-13px 0;}")
            .arg(surface, ink, muted, line, hover, row, idle, button, ground);
    sheet += QStringLiteral("QScrollArea#drpPageScroll,QScrollArea#drpPageScroll>QWidget>QWidget{background:%1;}").arg(ground);
    sheet += QStringLiteral("QLabel#signature{font-size:17px;font-weight:700;color:#00a99e;padding:12px "
                            "18px;border:1px solid #53b9bd;border-radius:16px;background:%2;} "
                            "QWidget#drpBody{background:transparent;} QWidget#drpRow{background:%2;border:1px solid "
                            "%3;border-radius:14px;} QLabel#section{font-weight:700;} "
                            "QComboBox::drop-down{border:0;width:28px;}")
                 .arg(Theme::color("background", m_dark).name(), row, Theme::color("border", m_dark).name());
    sheet = Theme::styleSheet(m_dark) + sheet;
    sheet +=
        QStringLiteral(
            "QToolTip{color:%1;background:%2;border:1px solid %3;border-radius:9px;padding:9px "
            "10px;font-size:12px;} QScrollBar:vertical{width:9px;margin:0;border:0;background:transparent;} "
            "QScrollBar::handle:vertical{background:%3;min-height:32px;border-radius:4px;margin:1px;} "
            "QScrollBar::handle:vertical:hover,QScrollBar::handle:horizontal:hover{background:#12ada4;} "
            "QScrollBar:horizontal{height:8px;background:transparent;border:0;} "
            "QScrollBar::handle:horizontal{background:%3;border-radius:4px;min-width:35px;} "
            "QScrollBar::add-line:horizontal,QScrollBar::sub-line:horizontal{width:0;} "
            "QTreeWidget[inCard=\"true\"]{background:transparent;border:0;padding:11px;} "
            "QTreeWidget#diagnosticRecordTable{background:transparent;border:0;padding:0;} "
            "QTreeWidget#diagnosticRecordTable::item{min-height:25px;} ")
            .arg(ink, idle, line);
    const QColor frame = Theme::frameInk(m_dark);
    sheet += QStringLiteral("QWidget#customTitleBar QLabel{color:%1;} QWidget#customTitleBar QLabel#headerSub,"
                            "QWidget#customTitleBar QLabel#headerStatus{font-size:12px;color:rgba(%2,%3,%4,190);} ")
                 .arg(frame.name()).arg(frame.red()).arg(frame.green()).arg(frame.blue());
    sheet += QStringLiteral("QTreeView::item:hover{background:%1;color:%2;border-radius:8px;} "
                            "QTreeView::item:selected,QTreeView::item:selected:active,QTreeView::item:"
                            "selected:!active{background:%3;color:%2;border:0;border-radius:8px;} "
                            "QTreeView{outline:0;selection-background-color:%3;selection-color:%2;} "
                            "QTreeView::item:focus{outline:0;border:0;}")
                 .arg(passing, ink, chosen);
    sheet += QStringLiteral("QPlainTextEdit#bugDescription,QPlainTextEdit#bugEnvironment{background:%1;color:"
                            "%2;border:1px solid %3;border-radius:12px;padding:12px;}")
                 .arg(Theme::field(m_dark).name(), ink, line);
    sheet += QStringLiteral("QTreeWidget[projectRecords=\"true\"]::item{background:transparent;border:0;"
                            "border-radius:0;padding:10px 12px;} "
                            "QTreeWidget[projectRecords=\"true\"]::item:selected,QTreeWidget[projectRecords="
                            "\"true\"]::item:hover{background:transparent;border:0;border-radius:0;}");
    sheet += QStringLiteral("QFrame#driverChoiceRow{background:transparent;border:0;border-radius:12px;} "
                            "QFrame#driverChoiceRow[selectedDriver=\"true\"]{background:%1;} "
                            "QFrame#flatRow{background:transparent;border:0;} "
                            "QPushButton#rowIconAction{background:transparent;border:0;border-radius:9px;"
                            "padding:0;font-size:23px;}")
                 .arg(chosen);
    sheet += QStringLiteral(
        "QTabWidget::pane{border:0;background:transparent;top:0;} QTabBar{background:transparent;border:0;} "
        "QTabBar::tab{padding:0;margin:0;border:0;background:transparent;}");
    sheet +=
        QStringLiteral("QScrollArea#driverDetailScroll,QWidget#driverDetailViewport,QWidget#"
                       "driverDetailCanvas,QWidget#addProgramCanvas,QScrollArea#addProgramScroll{background:"
                       "transparent;border:0;} QWidget#settingsPage,QWidget#diagnosticsPage{background:%1;} "
                       "QTabWidget#settingsTabs{background:transparent;border:0;} "
                       "QTabWidget#settingsTabs::pane{background:transparent;border:0;top:0;} "
                       "QScrollBar:vertical{width:12px;} QScrollBar:horizontal{height:12px;}")
            .arg(Theme::color("background", m_dark).name());
    sheet += QStringLiteral("QListWidget#diagnosticNavigation{background:transparent;border:0;padding:4px;} "
                            "QListWidget#diagnosticNavigation::item{background:%1;border:1px solid "
                            "%2;border-radius:12px;padding:9px;color:%3;} "
                            "QListWidget#diagnosticNavigation::item:selected{background:%4;color:%3;} QListWidget#diagnosticNavigation::item:hover{background:%4;}")
                 .arg(Theme::color("surface", m_dark).name(), line, ink,
                      chosen);
    sheet += QStringLiteral("QPushButton[projectAction=\"true\"]{border:0;border-radius:12px;background:%1;color:%2;"
                            "padding:8px 17px;} "
                            "QPushButton[projectAction=\"true\"]:disabled{color:%3;background:%4;}")
                 .arg(button, ink, muted, idle);
    // The one button that finishes a dialog.
    sheet += QStringLiteral(
                 "QPushButton[mainAction=\"true\"]{border:0;border-radius:12px;background:qlineargradient(x1:0,"
                 "y1:0,x2:1,y2:0,stop:0 @fillA@,stop:1 @fillB@);color:@fillInk@;padding:8px 17px;font-weight:700;} "
                 "QPushButton[mainAction=\"true\"]:disabled{background:%1;color:%2;} ")
                 .arg(idle, muted);
    sheet += QStringLiteral("QScrollArea>QWidget>QScrollBar{background:transparent;} ");
    // On the head of a group the counter is a light spot and the empty check box a deeper one.
    sheet += QStringLiteral("QWidget#drpGroup QLabel#sectionCount{background:%1;} QWidget#drpGroup QCheckBox::indicator:unchecked{background:%2;}")
                 .arg(Theme::color("surface", m_dark).name(),
                      Theme::mix(Theme::groupHead(m_dark), Theme::color("link", m_dark), .3).name());
    sheet.replace(QStringLiteral("@box@"), Theme::box(m_dark).name());
    sheet.replace(QStringLiteral("@field@"), Theme::field(m_dark).name());
    sheet = Theme::tinted(sheet);
    // The main buttons carry the same blend everywhere.
    sheet.replace(QStringLiteral("@fillA@"), Theme::flat(m_dark).name());
    sheet.replace(QStringLiteral("@fillB@"), Theme::flat(m_dark).name());
    sheet.replace(QStringLiteral("@fillInk@"), Theme::fillInk(m_dark).name());
    if (sheet != styleSheet())
        setStyleSheet(sheet);
    styleLoading();
    if (m_tools)
        m_tools->restyle();
    styleInstallation();
    refreshChrome();
}
void DriverPackShell::rebuild()
{
    if (m_tools)
    {
        m_tools->hide();
        m_tools->deleteLater();
        m_tools = 0;
    }
    if (layout())
    {
        QLayoutItem *item;
        while ((item = layout()->takeAt(0)))
        {
            if (item->widget())
            {
                item->widget()->hide();
                item->widget()->deleteLater();
            }
            delete item;
        }
        delete layout();
    }
    m_primary = m_footerPrimary = m_softwarePrimary = 0;
    m_elapsedText = m_installText = 0;
    m_installBar = 0;
    m_installItems = 0;
    m_nav.clear();
    setLayoutDirection(UiLanguage::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    setWindowTitle(t("DriverPack Modern", "درايفر باك مودرن"));
    auto all = new QVBoxLayout(this);
    all->setContentsMargins(0, 0, 0, 0);
    all->setSpacing(0);
    auto titlebar = new TitleBar(this);
    m_header = titlebar;
    m_headerLayout = 0;
    m_brand = 0;
    titlebar->setArabic(m_arabic);
    titlebar->setDark(m_dark);
    connect(titlebar, &TitleBar::appearanceRequested, this, [this](QWidget *button) { lookMenu(button); });
    connect(titlebar, &TitleBar::sidebarRequested, this, [this]() { toggleSidebar(); });
    connect(titlebar, &TitleBar::menuRequested, this, [this]() { tools(); });
    connect(titlebar, &TitleBar::minimizeRequested, this, [this]() { showMinimized(); });
    connect(titlebar, &TitleBar::maximizeRequested, this,
            [this, titlebar]()
            {
                isMaximized() ? showNormal() : showMaximized();
                titlebar->setMaximized(isMaximized());
            });
    connect(titlebar, &TitleBar::closeRequested, this, [this]() { close(); });
    all->addWidget(m_header);
    m_header->show();
    m_root = new QStackedWidget(this);
    all->addWidget(m_root, 1);
    m_loading = buildOpening();
    m_root->addWidget(m_loading);
    m_expert = new ShellFrame;
    auto side = new Sidebar(m_expert);
    m_side = side;
    side->setArabic(m_arabic);
    m_narrow = width() < 1100;
    side->setCollapsed(m_narrow || m_settings->value(QStringLiteral("driverpack/compactMenu"), false).toBool());
    for (auto button : side->findChildren<SidebarItem *>())
        m_nav.insert(button->property("pageIndex").toInt(), button);
    if (m_nav.contains(2))
        m_nav[2]->setVisible(m_settings->value(QStringLiteral("driverpack/showProtection"), true).toBool());
    if (m_nav.contains(3))
        m_nav[3]->setVisible(
            m_settings->value(QStringLiteral("driverpack/enableDiagnostics"), true).toBool());
    connect(side, &Sidebar::pageRequested, this, [this](int page) { expert(page); });
    connect(side, &Sidebar::startRequested, this,
            [this]()
            {
                // The computer itself is described on the diagnostics page.
                expert(m_settings->value(QStringLiteral("driverpack/enableDiagnostics"), true).toBool() ? 3 : 0);
            });
    m_pages = new QStackedWidget(m_expert);
    for (int i = 0; i < 7; ++i)
        m_pages->addWidget(new QWidget);
    m_expert->setParts(side, m_pages);
    m_root->addWidget(m_expert);
    m_install = new QWidget;
    m_final = new QWidget;
    m_final->setObjectName(QStringLiteral("drpFinal"));
    m_root->addWidget(m_install);
    m_root->addWidget(m_final);
    connect(m_root, &QStackedWidget::currentChanged, this, [this](int) { refreshChrome(); });
    m_tools = new ToolsDrawer(this);
    m_tools->setLayoutDirection(UiLanguage::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    m_tools->setArabic(m_arabic);
    m_tools->setMotionEnabled(true);
    m_tools->setGeometry(0, m_header->height(), width(), height() - m_header->height());
    const QString unsupported =
        t("This tool needs SDIO indexes or snapshots. DriverPack uses its own SQLite library.",
          "هذه الأداة تحتاج فهارس أو لقطات SDIO. يستخدم درايفر باك مكتبة SQLite الخاصة به.");
    for (const QString &id :
         {QStringLiteral("load-snapshot"), QStringLiteral("reindex"), QStringLiteral("index-report")})
        m_tools->setActionAvailable(id, false, unsupported);
    connect(m_tools, &ToolsDrawer::actionRequested, this, [this](const QString &id) { toolAction(id); });
    appearance();
    if (!m_initial)
    {
        showSummary();
        expert(m_page);
        return;
    }
    m_root->setCurrentWidget(m_loading);
    if (m_askingClutter)
        askClutter();
}
void DriverPackShell::loadSoftware()
{
    try
    {
        m_programs = DriverPackSoftware::load(m_library, false, !DriverPackLibrary::readOnly(m_library));
        if(m_demo)for(auto &program:m_programs){program.installed=false;program.localPath.clear();}
        QSet<QString> eligible;
        for (const auto &p : m_programs)
            if (!p.excluded && !p.installed)
                eligible.insert(p.id);
        m_programSelection.intersect(eligible);
    }
    catch (const std::exception &e)
    {
        m_programs.clear();
        m_error = QString::fromUtf8(e.what());
    }
    countPrograms();
}
void DriverPackShell::countPrograms()
{
    int programs = 0;
    for (const auto &p : m_programs)
        programs += !p.excluded && !p.toolkit;
    if (auto side = qobject_cast<Sidebar *>(m_side))
        side->setCount(1, programs);
}
void DriverPackShell::applyOptions()
{
    CrashDiagnostics::checkpoint(QStringLiteral("configure-library %1").arg(m_library));
    sdiomodern::Paths p;
    p.drivers = QDir(m_library).filePath(QStringLiteral("drivers")).toStdWString();
    p.indexes = QDir(m_library).filePath(QStringLiteral("index")).toStdWString();
    p.logDirectory = (CrashDiagnostics::directory().isEmpty()?DriverPackLibrary::logDirectory(m_library):CrashDiagnostics::directory()).toStdWString();
    setProperty("resolvedLibrary",m_library);
    setProperty("libraryReadOnly",DriverPackLibrary::readOnly(m_library));
    setProperty("operationLogDirectory",QString::fromStdWString(p.logDirectory));
    p.noLog = !m_settings->value(QStringLiteral("driverpack/enableLogging"), true).toBool();
    p.keepTempFiles = !m_settings->value(QStringLiteral("driverpack/removeTemp"), false).toBool();
    m_engine->setSessionOptions(p);
}
void DriverPackShell::lookForLibrary()
{
    m_root->setCurrentWidget(m_loading);
    m_loadArt->run();
    openingWords(t("Looking for your driver library", "جارٍ البحث عن مكتبة التعريفات"),
                 t("Checking the disks and USB drives of this computer…", "جارٍ مراجعة أقراص الجهاز وفلاشات USB…"));
    if (findChild<QObject *>(QStringLiteral("libraryFinder"), Qt::FindDirectChildrenOnly))
        return;
    auto finder = new LibraryFinder(this);
    finder->setObjectName(QStringLiteral("libraryFinder"));
    connect(finder, &QThread::finished, this,
            [this, finder]()
            {
                finder->setObjectName(QString());
                finder->deleteLater();
                showMissingLibrary(finder->found);
            });
    finder->start();
}
void DriverPackShell::showMissingLibrary(const QString &found)
{
    m_loading->setProperty("foundLibrary", found);
    if (found.isEmpty())
    {
        m_loadArt->mark(QStringLiteral("folder"), QColor("#f2b04c"));
        openingWords(t("Choose your driver library", "اختر مكتبة التعريفات"),
                     t("No driver library was found on this computer. Connect the disk or USB drive that holds it, "
                       "or choose its folder. It has two folders inside: drivers and index.",
                       "لم نعثر على مكتبة تعريفات على هذا الجهاز. وصّل القرص أو الفلاشة التي تحتويها، أو اختر مجلدها. "
                       "بداخلها مجلدان: drivers وindex."));
        recoveryButtons(QStringList() << QStringLiteral("choose") << QStringLiteral("scan"));
    }
    else
    {
        m_loadArt->finish(true);
        openingWords(t("Driver library found", "عثرنا على مكتبة تعريفات"),
                     t("It is in this folder:\n%1", "موجودة في هذا المجلد:\n%1").arg(ltr(QDir::toNativeSeparators(found))));
        recoveryButtons(QStringList() << QStringLiteral("use") << QStringLiteral("choose"));
    }
    emit workspaceReady();
}
void DriverPackShell::beginScan()
{
    if (busy())
        return;
    m_error.clear();
    if (!m_openingClock.isValid())
        m_openingClock.start();
    if (!QFileInfo(QDir(m_library).filePath(QStringLiteral("index/db.sqlite"))).isFile())
    {
        lookForLibrary();
        return;
    }
    if (m_initial && lookForClutter())
        return;
    m_catalog->invalidateNative();
    applyOptions();
    if (!m_initial)
    {
        expert(0);
        new ContentLoader(m_pages, t("Matching driver packages", "مطابقة حزم التعريفات"),
                          t("Please wait while the offline library is matched to this computer.",
                            "يرجى الانتظار أثناء مطابقة المكتبة الأوفلاين مع جهازك."));
    }
    else
    {
        m_root->setCurrentWidget(m_loading);
        m_finds->clear();
        openingWords(t("Getting to know your computer", "جارٍ التعرّف على جهازك"), t("Reading Windows devices…", "جارٍ قراءة أجهزة ويندوز…"));
        m_loadArt->run();
    }
    m_engine->requestInventory(m_demo);
}
// Identifies a package version across two scans; engine tokens are per scan.
void DriverPackShell::snapshot(const sdiomodern::Snapshot &s)
{
    for (auto overlay :
         m_pages->findChildren<QWidget *>(QStringLiteral("contentLoader"), Qt::FindDirectChildrenOnly))
    {
        overlay->hide();
        overlay->deleteLater();
    }
    m_remote.clear();
    m_remoteChoices.clear();
    m_catalog->replaceNative(s);
    m_driverFilter = m_deviceFilter = -1;
    QVector<DeviceInfo> devices;
    for (const auto &e : m_catalog->entries())
        devices << e.device;
    const auto profile = SystemProfile::collect(devices, false);
    m_model = profile.value(QStringLiteral("model"));
    if (m_model.isEmpty())
        m_model = profile.value(QStringLiteral("computer"));
    // Some makers write the model code twice: "F16 FX608JMR_FX608JMR".
    m_model.replace(QRegularExpression(QStringLiteral("\\b([^\\s_]{4,})_\\1$")), QStringLiteral("\\1"));
    loadSoftware();
    if (m_settings->value(QStringLiteral("driverpack/defaultRecommendations"), false).toBool())
        selectRecommended();
    for (int i = 0; i < m_catalog->size(); ++i)
    {
        const QString id = m_catalog->entryRef(i).device.instanceId;
        if (!m_wanted.contains(id))
            continue;
        m_catalog->setSelected(i, true);
        const QString version = m_wantedVersions.value(id);
        const auto candidates = m_catalog->entryRef(i).candidates;
        for (int c = 1; !version.isEmpty() && c < candidates.size(); ++c)
            if (candidateKey(candidates.at(c)) == version)
            {
                m_catalog->chooseCandidate(i, c);
                break;
            }
    }
    m_wanted.clear();
    m_wantedVersions.clear();
    if (m_catalog->selectedDrivers() || !m_programSelection.isEmpty())
        m_mode = 1;
    const bool first = m_initial, resume = m_resumeReview;
    m_initial = m_resumeReview = false;
    showSummary();
    // A selection from before the restart as Administrator waits on the page of the drivers.
    if (first)
        finishOpening();
    else
        expert(resume ? 0 : m_page);
}
QString DriverPackShell::readyText(int updates, int missing) const
{
    if (missing)
        return t("Drivers ready to review: %1", "تعريفات جاهزة للمراجعة: %1").arg(updates + missing);
    if (m_arabic && updates == 1)
        return QString::fromUtf8("تحديث واحد جاهز");
    if (m_arabic && updates == 2)
        return QString::fromUtf8("تحديثان جاهزان");
    if (m_arabic && updates % 100 >= 3 && updates % 100 <= 10)
        return QString::fromUtf8("%1 تحديثات جاهزة").arg(updates);
    return t("Updates ready: %1", "%1 تحديث جاهز").arg(updates);
}
void DriverPackShell::expert(int page)
{
    CrashDiagnostics::checkpoint(QStringLiteral("ui-navigate page=%1 installing=%2").arg(page).arg(m_installing));
    if (m_installing || m_softwareActive)
        return;
    const bool inside = m_root->currentWidget() == m_expert, moved = m_page != qBound(0, page, 6);
    Curtain *before = curtain();
    m_page = qBound(0, page, 6);
    m_primary = m_footerPrimary = m_softwarePrimary = 0;
    QWidget *old = m_pages->widget(m_page);
    int scroll = 0;
    if (auto area = old->findChild<QScrollArea *>())
        scroll = area->verticalScrollBar()->value();
    m_pages->removeWidget(old);
    old->hide();
    old->deleteLater();
    auto body = new QWidget;
    m_pages->insertWidget(m_page, body);
    switch (m_page)
    {
    case 0:
        buildDrivers(body);
        break;
    case 1:
        buildSoftware(body);
        break;
    case 2:
        buildProtection(body);
        break;
    case 3:
        buildDiagnostics(body);
        break;
    case 4:
        buildOffline(body);
        break;
    case 5:
        buildSettings(body);
        break;
    default:
        buildAbout(body);
        break;
    }
    for (auto button : body->findChildren<QAbstractButton *>())
        if (button->toolTip().isEmpty() && !button->text().isEmpty())
            button->setToolTip(button->text());
    m_pages->setCurrentIndex(m_page);
    if (auto side = qobject_cast<Sidebar *>(m_side))
        side->setCurrentPage(m_page);
    m_root->setCurrentWidget(m_expert);
    if (auto area = body->findChild<QScrollArea *>())
        QTimer::singleShot(0, area, [area, scroll]() { area->verticalScrollBar()->setValue(scroll); });
    updateCounts();
    // The diagnostics page should have its answers by the time somebody opens it.
    if (!m_capture && !m_demo && m_page != 3 && m_hardwareData.isEmpty() && m_hardware->error.isEmpty() &&
        !m_hardware->isRunning() && m_settings->value(QStringLiteral("driverpack/enableDiagnostics"), true).toBool())
        QTimer::singleShot(900, this,
                           [this]()
                           {
                               if (m_hardwareData.isEmpty() && !busy())
                                   refreshHardware();
                           });
    if (before)
        before->reveal(inside ? static_cast<QWidget *>(m_pages) : m_root, inside && !moved ? 0 : 16);
}
Curtain *DriverPackShell::curtain(QWidget *whole)
{
    // Pictures of pages in the visual checks show the pages themselves, not the way to them.
    if (m_initial || m_covered || (m_capture && !property("pageMotion").toBool()))
        return 0;
    if (!whole && m_root->currentWidget() == m_expert)
        return m_expert->cover();
    return Curtain::over(this, whole == this ? rect() : m_root->geometry());
}
// A narrow window shows only the icons of the menu; the saved choice returns with the space.
void DriverPackShell::fitSidebar()
{
    auto side = qobject_cast<Sidebar *>(m_side);
    const bool narrow = width() < 1100;
    if (!side || narrow == m_narrow)
        return;
    m_narrow = narrow;
    m_expert->setCollapsed(narrow || m_settings->value(QStringLiteral("driverpack/compactMenu"), false).toBool(), false);
}
void DriverPackShell::toggleSidebar()
{
    auto side = qobject_cast<Sidebar *>(m_side);
    if (!side)
        return;
    const bool collapse = !side->isCollapsed();
    if (!m_narrow)
        m_settings->setValue(QStringLiteral("driverpack/compactMenu"), collapse);
    m_expert->setCollapsed(collapse, true);
}
void DriverPackShell::updateCounts()
{
    if (m_batchSelecting)
        return;
    const int count = m_catalog->selectedDrivers() + m_remote.size() + m_programSelection.size();
    if (m_mode == 1 && count == 0)
        m_mode = 0;
    else if (m_mode == 0 && count > 0)
        m_mode = 1;
    if (m_pages)
        for (auto tick : m_pages->findChildren<QAbstractButton *>())
        {
            if (!tick->property("driverRowIndex").isValid())
                continue;
            const auto entry = m_catalog->entry(tick->property("driverRowIndex").toInt());
            const int candidate = tick->property("driverCandidateIndex").toInt();
            const bool local = entry.checked && (candidate < 0 || entry.chosenCandidate == candidate);
            const bool remote =
                m_remote.contains(entry.device.instanceId) &&
                (candidate < 0 || m_remoteChoices.value(entry.device.instanceId, -1) == candidate);
            const QSignalBlocker blocker(tick);
            tick->setChecked(local || remote);
            auto face = tick->parentWidget();
            if (face && face->objectName() == QStringLiteral("driverChoiceRow") &&
                face->property("selectedDriver").toBool() != (local || remote))
            {
                face->setProperty("selectedDriver", local || remote);
                face->style()->unpolish(face);
                face->style()->polish(face);
                face->update();
            }
        }
    if (m_pages)
        for (auto group : m_pages->findChildren<QCheckBox *>(QStringLiteral("driverGroupToggle")))
        {
            int available = 0, selected = 0;
            for (const auto &value : group->property("groupRows").toList())
            {
                const int row = value.toInt();
                if (groupCandidate(m_catalog, row) < 0)
                    continue;
                ++available;
                const auto &entry = m_catalog->entryRef(row);
                if (entry.checked || m_remote.contains(entry.device.instanceId))
                    ++selected;
            }
            const QSignalBlocker blocker(group);
            group->setCheckState(selected == 0           ? Qt::Unchecked
                                 : selected == available ? Qt::Checked
                                                         : Qt::PartiallyChecked);
            group->setEnabled(available > 0 && !busy());
            group->setToolTip(
                selected == available && available > 0
                    ? t("Clear this group", "إلغاء تحديد المجموعة")
                    : t("Select available drivers in this group", "تحديد التعريفات المتاحة في المجموعة"));
        }
    if (m_pages)
        for (auto tick : m_pages->findChildren<QCheckBox *>())
        {
            const QString id = tick->property("softwareId").toString();
            if (!id.isEmpty())
            {
                const QSignalBlocker blocker(tick);
                tick->setChecked(m_programSelection.contains(id));
            }
            if (tick->objectName() == QStringLiteral("softwareGroupToggle"))
            {
                const auto ids = tick->property("softwareIds").toStringList();
                int selected = 0;
                for (const auto &key : ids)
                    selected += m_programSelection.contains(key);
                // Of programs that exclude each other, one is everything there is to choose.
                const int full = tick->property("oneOnly").toBool() ? 1 : ids.size();
                const QSignalBlocker blocker(tick);
                tick->setCheckState(!selected        ? Qt::Unchecked
                                    : selected == full ? Qt::Checked
                                                             : Qt::PartiallyChecked);
                tick->setEnabled(!ids.isEmpty() && !busy());
            }
        }
    if (m_primary)
        m_primary->setEnabled(!busy());
    if (m_footerPrimary)
    {
        m_footerPrimary->setText(t("Review and install  (%1)", "مراجعة وتثبيت  (%1)").arg(count));
        m_footerPrimary->setEnabled(!busy());
    }
    if (m_pages)
        for (auto bar : m_pages->findChildren<QWidget *>(QStringLiteral("selectionBar")))
        {
            const bool softwareOnly = bar->property("softwareOnly").toBool();
            const int programs = m_programSelection.size(), drivers = count - programs;
            if (auto label = bar->findChild<QLabel *>(QStringLiteral("selectionText")))
                label->setText(softwareOnly ? t("Selected programs: %1", "البرامج المحددة: %1").arg(programs)
                                            : t("Selected drivers: %1 · programs: %2", "التعريفات المحددة: %1 · البرامج: %2")
                                                  .arg(drivers)
                                                  .arg(programs));
            const bool chosen = (softwareOnly ? programs : count) > 0;
            bar->setVisible(chosen);
            bar->parentWidget()->setVisible(chosen);
        }
    if (m_pages)
        if (auto hero = m_pages->widget(0)->findChild<QWidget *>(QStringLiteral("pageHero")))
        {
            auto note = hero->findChild<QLabel *>(QStringLiteral("caption"));
            note->setText(t("%1 · selected: %2", "%1 · المحدد: %2")
                              .arg(m_model.isEmpty() ? t("This computer", "هذا الكمبيوتر") : ltr(m_model))
                              .arg(count - m_programSelection.size()));
        }
    if (m_softwarePrimary)
    {
        m_softwarePrimary->setText(t("Install selected  (%1)", "تثبيت البرامج المحددة  (%1)")
                                       .arg(m_programSelection.size()));
        m_softwarePrimary->setEnabled(!busy());
        m_softwarePrimary->setToolTip(m_programSelection.isEmpty()
                                          ? t("Select programs first", "حدد البرامج أولًا")
                                          : t("Review selected programs", "مراجعة البرامج المحددة"));
    }
}
void DriverPackShell::selectRecommended()
{
    CrashDiagnostics::checkpoint(QStringLiteral("ui-select-recommended"));
    m_remote.clear();
    m_remoteChoices.clear();
    m_catalog->selectAll(true);
    for (int i = 0; i < m_catalog->size(); ++i)
    {
        const auto e = m_catalog->entry(i);
        for (int j = 1; j < e.candidates.size(); ++j)
            if (e.candidates[j].valid && e.candidates[j].recommended && !e.candidates[j].local &&
                (e.candidates[j].statusBits & (0x10u | 0x20u)))
            {
                m_remoteChoices[e.device.instanceId] = j;
                setDriver(i, true);
                break;
            }
    }
    updateCounts();
}
void DriverPackShell::setDriver(int row, bool checked)
{
    CrashDiagnostics::checkpoint(QStringLiteral("ui-select-driver row=%1 checked=%2").arg(row).arg(checked));
    const auto e = m_catalog->entry(row);
    if (checked && m_mode == 0)
        m_mode = 1;
    if (!checked)
    {
        m_remote.remove(e.device.instanceId);
        m_catalog->setSelected(row, false);
        updateCounts();
        return;
    }
    const int chosen =
        groupCandidate(m_catalog, row, m_remoteChoices.value(e.device.instanceId, e.chosenCandidate));
    if (chosen > 0 && chosen < e.candidates.size() && e.candidates[chosen].valid)
    {
        const bool downgrade = (e.candidates[chosen].statusBits & 0x80u) != 0;
        const bool reinstall = isReinstallCandidate(e, chosen);
        if (!m_capture && !m_batchSelecting && (downgrade || reinstall) &&
            (!e.checked || chosen != e.chosenCandidate))
        {
            const QString title =
                downgrade ? t("Downgrade", "الرجوع لإصدار أقدم") : t("Reinstall", "إعادة تثبيت");
            const QString message =
                downgrade
                    ? t("This replaces the installed driver with an older version.\n\n%1\n%2 → %3\n\nSelect "
                        "it for manual installation?",
                        "سيستبدل هذا الاختيار التعريف المثبت بإصدار أقدم.\n\n%1\n%2 ← %3\n\nهل تريد تحديده "
                        "للتثبيت اليدوي؟")
                          .arg(e.device.name, e.device.driverVersion, e.candidates[chosen].version)
                    : t("The selected package matches your installed driver. Select it for "
                        "reinstallation?\n\n%1 · %2",
                        "الحزمة المختارة تطابق التعريف المثبت. هل تريد تحديدها لإعادة التثبيت؟\n\n%1 · %2")
                          .arg(e.device.name, e.candidates[chosen].version);
            if (!confirm(title, message))
            {
                m_remoteChoices.remove(e.device.instanceId);
                m_remote.remove(e.device.instanceId);
                updateCounts();
                return;
            }
        }
        if (!e.candidates[chosen].local)
        {
            m_remoteChoices[e.device.instanceId] = chosen;
            m_remote.insert(e.device.instanceId);
            m_catalog->setSelected(row, false);
        }
        else
        {
            m_remote.remove(e.device.instanceId);
            m_catalog->chooseCandidate(row, chosen);
            m_catalog->setSelected(row, true);
        }
    }
    updateCounts();
}
DriverPackShell::~DriverPackShell()
{
    m_hardware->stop.store(true);
    m_hardware->wait();
    if (m_fetch)
    {
        m_fetch->stop.store(true);
        m_fetch->wait();
    }
#ifdef Q_OS_WIN
    if (m_setup)
        CloseHandle(static_cast<HANDLE>(m_setup));
#endif
}
