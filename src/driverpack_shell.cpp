// SPDX-License-Identifier: GPL-3.0-or-later
// Independent native screen implementation. The DriverPack distribution is the
// screen/workflow reference; no original JavaScript or HTA is executed here.
// This file holds the window, start page and navigation; the pages are in shell_*.cpp.
#include "page_scroll.h"
#include "shell_fetch.h"
#include "library_finder.h"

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
    auto b = !primary && dynamic_cast<AccentCard *>(p) && Theme::modern() ? static_cast<QPushButton *>(new HeroButton(s, p))
                                                       : static_cast<QPushButton *>(new IconTextButton(s, p));
    b->setObjectName(primary ? QStringLiteral("drpPrimary") : QStringLiteral("drpAction"));
    b->setProperty("projectAction", !primary);
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(s);
    b->setAccessibleName(s);
    b->setMinimumHeight(primary ? 48 : 40);
    return b;
}
// Every page starts the same way: a sign, the title, one line about the page and its buttons.
QWidget *DriverPackShell::pageHero(QWidget *page, const QString &icon, const QString &title, const QString &note,
                                   QHBoxLayout **line)
{
    auto hero = new PageHero(icon, page);
    hero->setStyleSheet(QStringLiteral("QLabel#title{font-size:25px;}"));
    auto stack = new QVBoxLayout(hero);
    stack->setContentsMargins(28, 14, 28, 0);
    stack->setSpacing(12);
    *line = new QHBoxLayout;
    (*line)->setSpacing(12);
    stack->addLayout(*line);
    (*line)->addWidget(hero->emblem(), 0, Qt::AlignVCenter);
    (*line)->addSpacing(4);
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
class PageCanvas : public QWidget
{
  public:
    explicit PageCanvas(QWidget *parent) : QWidget(parent) {}
    QSize minimumSizeHint() const Q_DECL_OVERRIDE
    {
        QSize size = QWidget::minimumSizeHint();
        if (layout() && layout()->hasHeightForWidth())
            size.setHeight(0);
        return size;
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
    (*layout)->setContentsMargins(28, 22, 28, 30);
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
    setMinimumSize(560, 360);
    resize(640, 440);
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
                startPage();
                m_root->setCurrentWidget(m_start);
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
                    recoveryButtons(QStringLiteral("scan"), QStringLiteral("choose"));
                    m_root->setCurrentWidget(m_loading);
                    emit workspaceReady();
                    m_header->show();
                    m_loadHeading->setText(t("We couldn't read this library", "تعذّرت قراءة المكتبة"));
                    m_loadText->setText(t("Check that the index and driver folders are available, then retry. The technical details below can be copied for a bug report.", "تأكد من توفر الفهرس ومجلد التعريفات ثم أعد المحاولة. يمكنك نسخ التفاصيل التقنية بالأسفل لإرفاقها ببلاغ."));
                    m_loadDetail->setPlainText(UiLanguage::message(e));m_loadDetail->show();
                    m_loadArt->finish(0, false);
                    m_loadArt->mark(QStringLiteral("alert"), QColor("#ff7d92"));
                    // The details need the room of a small window.
                    m_loadArt->setVisible(height() >= 600);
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
    loadSoftware();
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

bool DriverPackShell::busy() const { return m_engine->isBusy() || m_installing || m_softwareActive; }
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
            "QWidget#driverPackShell,QWidget#drpBody,QWidget#drpStart,QWidget#drpLoading,QWidget#drpFinal,QWidget#drpPage "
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
            "%3;border-radius:5px;background:%1;} QCheckBox::indicator:checked{background:#00aaa9;border:1px "
            "solid #00aaa9;image:url(:/sdio/assets/icons/check.svg);} "
            "QCheckBox::indicator:disabled{border-color:%4;background:%7;}"
            "QCheckBox[oneOnly=\"true\"]::indicator{border-radius:10px;}"
            "QRadioButton{background:transparent;} "
            "QRadioButton::indicator{width:18px;height:18px;border:1px solid %3;border-radius:10px;background:%1;} "
            "QRadioButton::indicator:checked{width:8px;height:8px;border:6px solid #00aaa9;border-radius:10px;background:white;} "
            "QRadioButton::indicator:disabled{border-color:%4;background:%7;}"
            "QTreeView::indicator{width:18px;height:18px;border:1px solid %3;border-radius:4px;background:%1;} "
            "QTreeView::indicator:checked{background:#00aaa9;border:1px solid "
            "#00aaa9;image:url(:/sdio/assets/icons/check.svg);} "
            "QProgressBar{border:0;border-radius:9px;background:%7;min-height:12px;text-align:center;} "
            "QProgressBar::chunk{border-radius:9px;background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 "
            "#008aab,stop:1 #00baa5);}"
            "QLineEdit,QComboBox{background:%1;color:%2;border:1px solid %4;border-radius:12px;padding:9px;} "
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
            "QSlider::handle:horizontal{background:%1;border:1px solid "
            "%4;width:28px;border-radius:15px;margin:-13px 0;}")
            .arg(surface, ink, muted, line, hover, row, idle, button, ground);
    sheet += QStringLiteral("QScrollArea#drpPageScroll,QScrollArea#drpPageScroll>QWidget>QWidget{background:%1;}").arg(ground);
    sheet += QStringLiteral("QLabel#signature{font-size:17px;font-weight:700;color:#00a99e;padding:12px "
                            "18px;border:1px solid #53b9bd;border-radius:16px;background:%2;} "
                            "QWidget#drpBody{background:%1;} QWidget#drpRow{background:%2;border:1px solid "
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
            .arg(ink, row, line);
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
                 .arg(row, ink, line);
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
    sheet = Theme::tinted(sheet);
    // The main buttons carry the same blend everywhere.
    sheet.replace(QStringLiteral("@fillA@"), Theme::fill(false, m_dark).name());
    sheet.replace(QStringLiteral("@fillB@"), Theme::fill(true, m_dark).name());
    sheet.replace(QStringLiteral("@fillInk@"), Theme::fillInk(m_dark).name());
    if (sheet != styleSheet())
        setStyleSheet(sheet);
    styleLoading();
    if (m_tools)
        m_tools->restyle();
    styleInstallation();
    refreshChrome();
}
// The words and buttons of the loading page stand on a large surface that changes with the look.
void DriverPackShell::styleLoading()
{
    if (!m_loading)
        return;
    const bool modern = Theme::modern();
    const QString ink = Theme::stageInk(m_dark).name(), note = Theme::stageNote(m_dark).name();
    m_loadHeading->setStyleSheet(QStringLiteral("font-size:25px;font-weight:700;color:%1;background:transparent;").arg(ink));
    m_loadText->setStyleSheet(QStringLiteral("font-size:15px;color:%1;background:transparent;").arg(note));
    m_loadDetail->setStyleSheet(QStringLiteral("QPlainTextEdit{background:%1;color:%2;border:0;border-radius:14px;padding:12px;font-size:14px;"
                                               "selection-background-color:%2;selection-color:%3;}")
                                    .arg(modern ? QStringLiteral("rgba(0,0,0,60)") : Theme::color("elevated", m_dark).name(), ink,
                                         modern ? QStringLiteral("black") : Theme::color("surface", m_dark).name()));
    const auto buttons = m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery"));
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setStyleSheet(
            (i ? QStringLiteral("QPushButton{background:%1;color:%2;border:0;border-radius:14px;padding:10px 24px;font-size:16px;}")
                     .arg(modern ? QStringLiteral("rgba(255,255,255,44)") : Theme::color("elevated", m_dark).name(), ink)
               : QStringLiteral("QPushButton{background:%1;color:%2;border:0;border-radius:14px;padding:10px 24px;font-size:16px;font-weight:700;}")
                     .arg(modern ? Theme::glow().name()
                                 : QStringLiteral("qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 %1,stop:1 %2)")
                                       .arg(Theme::fill(false, m_dark).name(), Theme::fill(true, m_dark).name()),
                          (modern ? Theme::glowInk() : Theme::fillInk(m_dark)).name())));
    if (auto credit = m_loading->findChild<QLabel *>(QStringLiteral("loadingCredit")))
        credit->setStyleSheet(QStringLiteral("font-size:12px;color:%1;background:transparent;").arg(Theme::color("muted", m_dark).name()));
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
    m_loading = new QWidget;
    m_loading->setObjectName(QStringLiteral("drpLoading"));
    auto loading = new QVBoxLayout(m_loading);
    loading->setContentsMargins(20, 2, 20, 12);
    loading->setSpacing(6);
    auto content = new HomeTile(m_loading);
    content->setObjectName(QStringLiteral("libraryLoadContent"));
    loading->addWidget(content, 1);
    auto body = new QVBoxLayout(content);
    body->setContentsMargins(32, 22, 32, 22);
    body->setSpacing(10);
    body->addStretch(1);
    m_loadArt = new LaptopArt(content);
    m_loadArt->run();
    body->addWidget(m_loadArt, 6);
    m_loadHeading = copy(t("Preparing your library", "جارٍ تجهيز المكتبة"),content);
    m_loadHeading->setAlignment(Qt::AlignCenter);m_loadHeading->setWordWrap(true);
    body->addWidget(m_loadHeading);
    m_loadText = copy(t("Reading your computer and matching driver packages…", "جارٍ قراءة جهازك ومطابقة حزم التعريفات…"),content);
    m_loadText->setAlignment(Qt::AlignCenter);m_loadText->setWordWrap(true);
    body->addWidget(m_loadText);
    m_loadDetail = new QPlainTextEdit(content);m_loadDetail->setReadOnly(true);
    m_loadDetail->setFixedHeight(100);
    m_loadDetail->hide();body->addWidget(m_loadDetail);
    auto commands = new QHBoxLayout;commands->setSpacing(16);
    commands->addStretch(1);
    auto retry = action(t("Scan again", "إعادة الفحص"),content);
    auto browse = action(t("Choose library…", "اختيار المكتبة…"),content);
    for(auto button:{retry,browse}) {
        button->setObjectName(QStringLiteral("loadingRecovery"));button->setProperty("projectAction",false);
        button->setMinimumHeight(48);button->setMinimumWidth(190);button->setMaximumWidth(320);button->hide();
        commands->addWidget(button,1000);
    }
    commands->addStretch(1);
    for(auto button:{retry,browse})
        connect(button,&QPushButton::clicked,this,[this,button](){
            const QString purpose=button->property("purpose").toString();
            if(purpose==QStringLiteral("choose"))chooseLibrary();
            else if(purpose==QStringLiteral("use"))openLibrary(m_loading->property("foundLibrary").toString());
            else beginScan();
        });
    body->addSpacing(6);
    body->addLayout(commands);
    body->addStretch(1);
    auto credit = copy(t("Design & development · Tarek Sadek  |  0.22.9 Beta", "تصميم وتطوير · طارق صادق  |  0.22.9 بيتا"),m_loading);
    credit->setObjectName(QStringLiteral("loadingCredit"));credit->setAlignment(Qt::AlignCenter);
    loading->addWidget(credit);
    m_root->addWidget(m_loading);
    m_start = new QWidget;
    m_start->setObjectName(QStringLiteral("drpStart"));
    m_root->addWidget(m_start);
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
                if (busy())
                    return;
                Curtain *old = curtain(m_root);
                startPage();
                m_root->setCurrentWidget(m_start);
                if (old)
                    old->reveal(m_root, 16);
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
        startPage();
    if (!m_initial)
    {
        if (m_settings->value(QStringLiteral("driverpack/startExpert"), false).toBool())
            expert(m_page);
        else
            m_root->setCurrentWidget(m_start);
    }
    else
        m_root->setCurrentWidget(m_loading);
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
// The two buttons of the loading page; the first one is the prominent one.
void DriverPackShell::recoveryButtons(const QString &first, const QString &second)
{
    const auto buttons = m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery"));
    for (int i = 0; i < buttons.size(); ++i)
    {
        const QString purpose = i ? second : first;
        buttons.at(i)->setProperty("purpose", purpose);
        buttons.at(i)->setText(purpose == QStringLiteral("use")      ? t("Use this library", "استخدام هذه المكتبة")
                               : purpose == QStringLiteral("choose") ? t("Choose library…", "اختيار المكتبة…")
                                                                     : t("Scan again", "إعادة الفحص"));
        buttons.at(i)->show();
    }
}
void DriverPackShell::lookForLibrary()
{
    for (auto button : m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery")))
        button->hide();
    m_root->setCurrentWidget(m_loading);
    emit workspaceReady();
    m_header->show();
    m_loadArt->run();
    m_loadArt->show();
    m_loadHeading->setText(t("Looking for your driver library", "جارٍ البحث عن مكتبة التعريفات"));
    m_loadText->setText(t("Checking the disks and USB drives of this computer…", "جارٍ مراجعة أقراص الجهاز وفلاشات USB…"));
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
    m_loadArt->finish(0, false);
    if (found.isEmpty())
        m_loadArt->mark(QStringLiteral("folder"), QColor("#f2b04c"));
    m_loadArt->show();
    m_loading->setProperty("foundLibrary", found);
    if (found.isEmpty())
    {
        m_loadHeading->setText(t("Choose your driver library", "اختر مكتبة التعريفات"));
        m_loadText->setText(t("No driver library was found on this computer. Connect the disk or USB drive that holds it, "
                              "or choose its folder. It has two folders inside: drivers and index.",
                              "لم نعثر على مكتبة تعريفات على هذا الجهاز. وصّل القرص أو الفلاشة التي تحتويها، أو اختر مجلدها. "
                              "بداخلها مجلدان: drivers وindex."));
        recoveryButtons(QStringLiteral("choose"), QStringLiteral("scan"));
        return;
    }
    m_loadHeading->setText(t("Driver library found", "عثرنا على مكتبة تعريفات"));
    m_loadText->setText(t("It is in this folder:\n%1", "موجودة في هذا المجلد:\n%1").arg(ltr(QDir::toNativeSeparators(found))));
    recoveryButtons(QStringLiteral("use"), QStringLiteral("choose"));
}
void DriverPackShell::beginScan()
{
    if (busy())
        return;
    m_error.clear();
    m_loadHeading->setText(t("Preparing your library", "جارٍ تجهيز المكتبة"));
    m_loadDetail->clear();
    m_loadDetail->hide();
    m_loadArt->run();
    m_loadArt->show();
    if (!QFileInfo(QDir(m_library).filePath(QStringLiteral("index/db.sqlite"))).isFile())
    {
        lookForLibrary();
        return;
    }
    m_catalog->invalidateNative();
    applyOptions();
    for (auto button : m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery")))
        button->hide();
    if (!m_initial)
    {
        expert(0);
        new ContentLoader(m_pages, t("Matching driver packages", "مطابقة حزم التعريفات"),
                          t("Please wait while the offline library is matched to this computer.",
                            "يرجى الانتظار أثناء مطابقة المكتبة الأوفلاين مع جهازك."));
    }
    else
        m_root->setCurrentWidget(m_loading);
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
    const bool first = m_initial;
    if (first)
    {
        setMinimumSize(900, 650);
        const QRect usable = QApplication::desktop()->availableGeometry(this);
        resize(qMin(1360, usable.width() - 24), qMin(850, usable.height() - 24));
        move(usable.center() - rect().center());
        m_header->show();
    }
    m_initial = false;
    m_justScanned = first && !m_capture;
    startPage();
    const bool resume = m_resumeReview;
    m_resumeReview = false;
    if (first && !resume && !m_settings->value(QStringLiteral("driverpack/startExpert"), false).toBool())
        m_root->setCurrentWidget(m_start);
    else
        expert(m_page);
    if (first)
        emit workspaceReady();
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
void DriverPackShell::startPage()
{
    if (m_start->layout())
    {
        qDeleteAll(m_start->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly));
        delete m_start->layout();
    }
    auto whole = new QVBoxLayout(m_start);
    whole->setContentsMargins(28, 6, 28, 16);
    whole->setSpacing(12);
    auto card = new HomeTile(m_start);
    card->setObjectName(QStringLiteral("welcomeCard"));
    whole->addWidget(card, 1);
    auto body = m_start;
    auto hero = new QVBoxLayout(card);
    hero->setContentsMargins(34, 24, 34, 26);
    hero->setSpacing(6);
    const auto groups = driverGroups();
    const int updates = groups[UpdateGroup].size(), missing = groups[MissingGroup].size(), waiting = updates + missing;
    hero->addStretch(1);
    auto art = new LaptopArt(card);
    art->finish(waiting, m_justScanned);
    m_justScanned = false;
    hero->addWidget(art, 8);
    hero->addSpacing(6);
    auto line = [&](const QString &text, int size, bool strong)
    {
        auto label = copy(text, card);
        label->setAlignment(Qt::AlignCenter);
        label->setStyleSheet(QStringLiteral("color:%1;font-size:%2px;font-weight:%3;")
                                 .arg((strong ? Theme::stageInk(m_dark) : Theme::stageNote(m_dark)).name()).arg(size).arg(strong ? 700 : 400));
        hero->addWidget(label);
        return label;
    };
    line(waiting ? readyText(updates, missing) : t("No newer matches in this library", "لا توجد مطابقات أحدث في هذه المكتبة"),
         30, true);
    line(m_model.isEmpty() ? t("This computer", "هذا الكمبيوتر") : ltr(m_model), 16, false);
    hero->addSpacing(12);
    auto install = action(waiting ? t("Review updates", "مراجعة التحديثات") : t("Review drivers", "مراجعة التعريفات"), card, true);
    connect(install, &QPushButton::clicked, this,
            [this]()
            {
                m_driverFilter = m_deviceFilter = -1;
                expert(0);
            });
    install->setStyleSheet(Theme::modern() ? QStringLiteral("QPushButton{font-size:16px;background:%1;color:%2;}").arg(Theme::glow().name(), Theme::glowInk().name())
                                           : QStringLiteral("QPushButton{font-size:16px;}"));
    install->ensurePolished();
    install->setFixedSize(qMax(270, install->sizeHint().width()), 52);
    hero->addWidget(install, 0, Qt::AlignHCenter);
    hero->addSpacing(2);
    const int chosen = m_catalog->selectedDrivers() + m_remote.size();
    line(chosen + m_programSelection.size()
             ? t("Selected drivers: %1 · programs: %2", "التعريفات المحددة: %1 · البرامج: %2").arg(chosen).arg(m_programSelection.size())
             : t("Nothing is installed before you review and confirm it.", "لن يُثبّت أي شيء قبل أن تراجعه وتؤكده."),
         13, false);
    hero->addStretch(1);
    int programs = 0;
    for (const auto &p : m_programs)
        programs += !p.excluded && !p.toolkit;
    if (auto side = qobject_cast<Sidebar *>(m_side))
    {
        side->setCount(0, waiting);
        side->setCount(1, programs);
        side->setDevice(m_model.isEmpty() ? t("This computer", "هذا الكمبيوتر") : m_model,
                        waiting ? readyText(updates, missing) : t("Up to date", "محدّثة"));
    }
    auto tiles = new QHBoxLayout;
    tiles->setSpacing(12);
    auto tile = [&](const QString &icon, int number, const QString &label, const QColor &tone, int page, int filter)
    {
        auto face = new StatTile(icon, QString::number(number), label, tone, m_start);
        face->setEnabled(number > 0);
        connect(face, &QAbstractButton::clicked, this,
                [this, page, filter]()
                {
                    m_driverFilter = filter;
                    m_deviceFilter = -1;
                    expert(page);
                });
        tiles->addWidget(face, 1);
        return face;
    };
    tile(QStringLiteral("apps"), programs, t("Programs", "البرامج المتاحة"), Tone::update(), 1, -1);
    if (missing)
        tile(QStringLiteral("download"), missing, t("Missing drivers", "تعريفات ناقصة"), Tone::warning(), 0, MissingGroup);
    tile(QStringLiteral("check"), groups[CurrentGroup].size(), t("Up to date", "محدّثة"), Tone::good(), 0, CurrentGroup);
    tile(QStringLiteral("alert"), groups[ProblemGroup].size(), t("Device problems", "أجهزة بها مشكلة"), Tone::bad(), 0, ProblemGroup);
    whole->addLayout(tiles);
    auto designer = new QWidget(body);
    designer->setObjectName(QStringLiteral("designerCapsule"));
    designer->setFixedHeight(40);
    designer->setStyleSheet(QStringLiteral("QWidget#designerCapsule{background:%1;border:0;border-radius:20px;} QLabel{background:transparent;border:0;padding:0;}")
                                .arg(Theme::color("surface", m_dark).name()));
    auto signature = new QHBoxLayout(designer);
    signature->setContentsMargins(18, 5, 18, 5);
    signature->setSpacing(7);
    auto made = copy(t("Made with", "صُنع بكل"), designer);
    made->setStyleSheet(Theme::tinted(QStringLiteral("font-size:13px;color:%1;").arg(Theme::color("muted", m_dark).name())));
    signature->addWidget(made);
    signature->addWidget(createSignatureHeart(designer));
    auto by = copy(t("by", "بواسطة"), designer);
    by->setStyleSheet(Theme::tinted(made->styleSheet()));
    signature->addWidget(by);
    auto name = copy(t("Tarek Sadek · Diagoo1", "طارق صادق · Diagoo1"), designer);
    name->setStyleSheet(Theme::tinted(
        QStringLiteral("font-size:14px;font-weight:700;color:%1;").arg(Theme::color("link", m_dark).name())));
    signature->addWidget(name);
    whole->addWidget(designer, 0, Qt::AlignHCenter);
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
            note->setText(t("Updates: %1 · selected: %2", "التحديثات: %1 · المحدد: %2")
                              .arg(hero->property("updates").toInt())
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
