// SPDX-License-Identifier: GPL-3.0-or-later
// Independent native screen implementation. The DriverPack distribution is the
// screen/workflow reference; no original JavaScript or HTA is executed here.
// This file holds the window, start page and navigation; the pages are in shell_*.cpp.
#include "shell_fetch.h"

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
    auto b = !primary && dynamic_cast<AccentCard *>(p) ? static_cast<QPushButton *>(new HeroButton(s, p))
                                                       : static_cast<QPushButton *>(new IconTextButton(s, p));
    b->setObjectName(primary ? QStringLiteral("drpPrimary") : QStringLiteral("drpAction"));
    b->setProperty("projectAction", !primary);
    b->setCursor(Qt::PointingHandCursor);
    b->setToolTip(s);
    b->setAccessibleName(s);
    b->setMinimumHeight(primary ? 54 : 40);
    return b;
}
QWidget *DriverPackShell::pageBody(QWidget *page, QVBoxLayout **layout)
{
    auto host = new QVBoxLayout(page);
    host->setContentsMargins(0, 0, 0, 0);
    auto scroll = new QScrollArea(page);
    scroll->setObjectName(QStringLiteral("drpPageScroll"));
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto body = new QWidget(scroll);
    body->setObjectName(QStringLiteral("drpBody"));
    *layout = new QVBoxLayout(body);
    (*layout)->setContentsMargins(28, 22, 28, 30);
    (*layout)->setSpacing(16);
    scroll->setWidget(body);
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
    m_themeMode = m_settings->value(QStringLiteral("theme/mode"), QStringLiteral("system")).toString();
    Theme::setAccent(m_settings->value(QStringLiteral("theme/accent")).toString());
    const QString pack = m_settings->value(QStringLiteral("theme/nativePack")).toString();
    if (!pack.isEmpty())
        try
        {
            Theme::setDocument(Theme::readPack(pack));
        }
        catch (...)
        {
        }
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
                    for (auto button :
                         m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery")))
                        button->show();
                    m_root->setCurrentWidget(m_loading);
                    emit workspaceReady();
                    m_header->show();
                    m_loadHeading->setText(t("We couldn't read this library", "تعذّرت قراءة المكتبة"));
                    m_loadText->setText(t("Check that the index and driver folders are available, then retry. The technical details below can be copied for a bug report.", "تأكد من توفر الفهرس ومجلد التعريفات ثم أعد المحاولة. يمكنك نسخ التفاصيل التقنية بالأسفل لإرفاقها ببلاغ."));
                    m_loadDetail->setPlainText(e);m_loadDetail->show();
                    m_loadBar->hide();
                }
            });
    connect(m_engine, &EngineBridge::toolFinished, this,
            [this](const QString &s)
            {
                closeToolProgress();
                showMessage(t("Windows operation", "عملية ويندوز"), s);
            });
    connect(m_engine, &EngineBridge::toolFailed, this,
            [this](const QString &e)
            {
                closeToolProgress();
                showMessage(t("The operation did not complete", "لم تكتمل العملية"),
                            t("Your library and selections were not changed.\n\n%1",
                              "لم تتغير المكتبة أو العناصر المحددة.\n\n%1").arg(e));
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
                        ->setText(2, QStringLiteral("%1 s").arg(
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
    m_dark = m_themeMode == QStringLiteral("dark");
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
    const bool custom = !m_settings->value(QStringLiteral("theme/nativePack")).toString().isEmpty();
    setProperty("nativeCustomTheme", custom);
    const QString surface = custom   ? Theme::color("surface", m_dark).name()
                            : m_dark ? QStringLiteral("#182d3b")
                                     : QStringLiteral("#ffffff"),
                  row = custom   ? Theme::color("elevated", m_dark).name()
                        : m_dark ? QStringLiteral("#1d3646")
                                 : QStringLiteral("#ffffff"),
                  ink = custom   ? Theme::color("text", m_dark).name()
                        : m_dark ? QStringLiteral("#ecf5fa")
                                 : QStringLiteral("#163e59"),
                  muted = custom   ? Theme::color("muted", m_dark).name()
                          : m_dark ? QStringLiteral("#adc2cf")
                                   : QStringLiteral("#5f7280"),
                  line = custom   ? Theme::color("border", m_dark).name()
                         : m_dark ? QStringLiteral("#3a5260")
                                  : QStringLiteral("#d9dbdd"),
                  hover = custom   ? Theme::color("elevated", m_dark).name()
                          : m_dark ? QStringLiteral("#284f61")
                                   : QStringLiteral("#edf7f8"),
                  button = custom   ? Theme::color("elevated", m_dark).name()
                           : m_dark ? QStringLiteral("#2a4a5b")
                                    : QStringLiteral("#e3eef0"),
                  buttonHover = custom   ? Theme::color("border", m_dark).name()
                                : m_dark ? QStringLiteral("#375f73")
                                         : QStringLiteral("#d0e4e6");
    QString sheet =
        QStringLiteral(
            "QWidget#driverPackShell,QWidget#drpBody,QWidget#drpStart,QWidget#drpLoading,QWidget#drpFinal "
            "{background:%1;color:%2;}"
            "QWidget {color:%2;font-size:15px;} QLabel {background:transparent;} QLabel#title "
            "{font-size:27px;font-weight:600;} QLabel#startTitle {font-size:38px;font-weight:300;} "
            "QLabel#section {font-size:21px;font-weight:600;} QLabel#caption {color:%3;font-size:13px;} "
            "QLabel#largeCaption {color:%3;font-size:17px;} QLabel#settingTitle {font-size:17px;} "
            "QLabel#heading {font-size:20px;font-weight:600;}"
            "QWidget#drpHeader {background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #075080,stop:1 "
            "#075953);} QWidget#drpHeader QLabel{color:white;} "
            "QPushButton#windowControl{border:0;border-radius:12px;margin:4px;color:white;background:"
            "transparent;font-size:20px;min-width:42px;min-"
            "height:48px;} QPushButton#windowControl:hover{background:rgba(255,255,255,36);}"
            "QWidget#drpSidebar{background:#07517e;} "
            "QPushButton#drpNav{border:0;border-radius:0;text-align:left;padding:22px "
            "18px;color:#bad2e0;background:transparent;font-size:17px;} "
            "QPushButton#drpNav:checked{color:white;background:rgba(255,255,255,18);font-weight:600;} "
            "QPushButton#drpNav:hover{background:rgba(255,255,255,24);color:white;} "
            "QPushButton#drpBottom{border:0;border-top:1px solid "
            "rgba(255,255,255,36);background:transparent;color:#c3d6e1;text-align:left;padding:17px;font-"
            "size:14px;} QPushButton#drpBottom:hover{background:rgba(255,255,255,24);color:white;}"
            "QPushButton#drpPrimary{border:0;border-radius:12px;background:qlineargradient(x1:0,y1:0,x2:1,y2:"
            "0,stop:0 #00849b,stop:1 #00b5a6);color:white;padding:10px 24px;font-size:18px;font-weight:600;} "
            "QPushButton#drpPrimary:hover{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 "
            "#00768d,stop:1 #00a596);} QPushButton#drpPrimary:disabled{background:%7;color:%3;}"
            "QPushButton#loadingRecovery{border:0;border-radius:12px;padding:8px "
            "16px;background:%8;color:%2;} "
            "QPushButton{outline:0;} "
            "QPushButton#drpAction{border:0;border-radius:12px;background:%8;color:%2;padding:8px "
            "17px;} QPushButton#drpAction:hover{background:%9;} "
            "QPushButton#drpAction:disabled{color:%3;background:%7;} "
            "QPushButton#link{background:transparent;border:0;color:#21a9c5;text-align:left;padding:0;} "
            "QPushButton#link:hover{color:#00b9b0;}"
            "QWidget#drpStartReview{background:%6;border:1px solid %4;border-radius:22px;} "
            "QFrame#drpRow{background:%1;border:1px solid %4;border-radius:16px;} "
            "QFrame#drpRow:hover{background:%5;} "
            "QWidget#drpGroup{background:transparent;border:0;} "
            "QLabel#sectionCount{background:%8;color:%2;border-radius:10px;padding:0 10px;font-size:13px;font-"
            "weight:600;} "
            "QWidget#drpSetting,QWidget#drpCard{background:%1;border:1px solid %4;border-bottom:2px solid "
            "%4;border-radius:18px;} "
            "QScrollArea,QScrollArea>QWidget>QWidget{background:%1;border:0;}"
            "QCheckBox{background:transparent;spacing:10px;} "
            "QCheckBox::indicator{width:19px;height:19px;border:1px solid "
            "%3;border-radius:5px;background:%1;} QCheckBox::indicator:checked{background:#00aaa9;border:1px "
            "solid #00aaa9;image:url(:/sdio/assets/icons/check.svg);} "
            "QCheckBox::indicator:disabled{border-color:%4;background:%7;}"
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
            "QHeaderView::section{background:#075c71;color:white;border:0;padding:14px;font-weight:600;} "
            "QTreeView::item{padding:8px;border-bottom:1px solid %4;}"
            "QHeaderView::section:first{border-top-left-radius:10px;border-bottom-left-radius:10px;} "
            "QHeaderView::section:last{border-top-right-radius:10px;border-bottom-right-radius:10px;}"
            "QScrollBar:vertical{background:transparent;width:9px;margin:0;} "
            "QScrollBar::handle:vertical{background:%3;min-height:32px;border-radius:12px;} "
            "QScrollBar::add-line:vertical,QScrollBar::sub-line:vertical{height:0;} "
            "QScrollBar::add-page:vertical,QScrollBar::sub-page:vertical{background:transparent;}"
            "QDialog{background:%1;} QMenu{background:%1;color:%2;border:1px solid "
            "%4;border-radius:14px;padding:5px;} QMenu::item{padding:9px 24px;} "
            "QMenu::item:selected{background:%5;} QSlider::groove:horizontal{height:4px;background:%4;} "
            "QSlider::sub-page:horizontal{background:#00b3a2;} "
            "QSlider::handle:horizontal{background:%1;border:1px solid "
            "%4;width:28px;border-radius:15px;margin:-13px 0;}")
            .arg(surface, ink, muted, line, hover, row,
                 m_dark ? QStringLiteral("#294653") : QStringLiteral("#edf0f1"))
            .arg(button, buttonHover);
    if (custom)
    {
        sheet.replace(QStringLiteral("#075080"), Theme::color("headerStart").name());
        sheet.replace(QStringLiteral("#075953"), Theme::color("headerEnd").name());
        sheet.replace(QStringLiteral("#07517e"), Theme::color("sidebarStart").name());
        sheet.replace(QStringLiteral("#00849b"), Theme::color("accent").name());
        sheet.replace(QStringLiteral("#00b5a6"), Theme::color("accent").name());
    }
    if (m_arabic)
        sheet += QStringLiteral("QPushButton#drpNav,QPushButton#drpBottom{text-align:right;}");
    sheet += QStringLiteral("QLabel#signature{font-size:17px;font-weight:600;color:#00a99e;padding:12px "
                            "18px;border:1px solid #53b9bd;border-radius:16px;background:%2;} "
                            "QWidget#drpBody{background:%1;} QWidget#drpRow{background:%2;border:1px solid "
                            "%3;border-radius:18px;} QLabel#section{font-weight:600;} "
                            "QComboBox::drop-down{border:0;width:28px;}")
                 .arg(m_dark ? QStringLiteral("#132c3b") : QStringLiteral("#f4f7f8"), row, line);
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
            "QWidget#customTitleBar QLabel{color:#e8fafa;} "
            "QLabel#headerSub,QLabel#headerStatus{font-size:12px;color:#b9e1e6;} "
            "QTreeWidget#diagnosticRecordTable{background:transparent;border:0;padding:0;} "
            "QTreeWidget#diagnosticRecordTable::item{min-height:25px;} ")
            .arg(ink, row, line);
    sheet += QStringLiteral("QTreeView::item:hover{background:%1;color:%2;border-radius:8px;} "
                            "QTreeView::item:selected,QTreeView::item:selected:active,QTreeView::item:"
                            "selected:!active{background:%3;color:%2;border:0;border-radius:8px;} "
                            "QTreeView{outline:0;selection-background-color:%3;selection-color:%2;} "
                            "QTreeView::item:focus{outline:0;border:0;}")
                 .arg(m_dark ? QStringLiteral("#294e60") : QStringLiteral("#eff8f8"), ink,
                      m_dark ? QStringLiteral("#175c72") : QStringLiteral("#cdece8"));
    sheet += QStringLiteral("QPlainTextEdit#bugDescription,QPlainTextEdit#bugEnvironment{background:%1;color:"
                            "%2;border:1px solid %3;border-radius:12px;padding:12px;}")
                 .arg(row, ink, line);
    sheet += QStringLiteral("QTreeWidget[projectRecords=\"true\"]::item{background:transparent;border:0;"
                            "border-radius:0;padding:10px 12px;} "
                            "QTreeWidget[projectRecords=\"true\"]::item:selected,QTreeWidget[projectRecords="
                            "\"true\"]::item:hover{background:transparent;border:0;border-radius:0;}");
    sheet += QStringLiteral("QFrame#driverChoiceRow{background:transparent;border:0;border-radius:12px;} "
                            "QFrame#driverChoiceRow:hover{background:%1;} "
                            "QFrame#driverChoiceRow[selectedDriver=\"true\"]{background:%2;} "
                            "QPushButton#rowIconAction{background:transparent;border:0;border-radius:9px;"
                            "padding:0;font-size:23px;} QPushButton#rowIconAction:hover{background:%1;}")
                 .arg(m_dark ? QStringLiteral("#294e60") : QStringLiteral("#edf7f8"),
                      m_dark ? QStringLiteral("#175c72") : QStringLiteral("#dcefeb"));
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
                      m_dark ? QStringLiteral("#225261") : QStringLiteral("#def1ee"));
    sheet += QStringLiteral("QPushButton[projectAction=\"true\"]{border:0;border-radius:12px;background:%1;color:%2;"
                            "padding:8px 17px;} "
                            "QPushButton[projectAction=\"true\"]:hover{background:%3;} "
                            "QPushButton[projectAction=\"true\"]:pressed{background:%4;} "
                            "QPushButton[projectAction=\"true\"]:disabled{color:%5;background:%6;}")
                 .arg(button, ink, buttonHover, m_dark ? QStringLiteral("#41708a") : QStringLiteral("#bfdadd"),
                      muted, m_dark ? QStringLiteral("#223d4b") : QStringLiteral("#edf0f1"));
    // The one button that finishes a dialog.
    sheet += QStringLiteral(
                 "QPushButton[mainAction=\"true\"]{border:0;border-radius:12px;background:qlineargradient(x1:0,"
                 "y1:0,x2:1,y2:0,stop:0 #00849b,stop:1 #00b5a6);color:white;padding:8px 17px;font-weight:600;} "
                 "QPushButton[mainAction=\"true\"]:hover{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,"
                 "stop:0 #00768d,stop:1 #00a596);} "
                 "QPushButton[mainAction=\"true\"]:disabled{background:%1;color:%2;} ")
                 .arg(m_dark ? QStringLiteral("#223d4b") : QStringLiteral("#edf0f1"), muted);
    sheet += QStringLiteral("QScrollArea>QWidget>QScrollBar{background:transparent;} ");
    // On the gradient page header the main button is white.
    sheet += QStringLiteral("QWidget#pageHero QPushButton#drpPrimary{background:#ffffff;color:#0b5c66;} "
                            "QWidget#pageHero QPushButton#drpPrimary:hover{background:#d9f3f1;} "
                            "QWidget#pageHero QPushButton#drpPrimary:pressed{background:#bfe7e4;} "
                            "QWidget#pageHero QPushButton#drpPrimary:disabled{background:rgba(255,255,255,70);"
                            "color:rgba(255,255,255,170);}");
    setStyleSheet(Theme::tinted(sheet));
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
    connect(titlebar, &TitleBar::themeRequested, this,
            [this](bool dark) { setDark(dark ? QStringLiteral("dark") : QStringLiteral("light")); });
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
    m_loading = new LibraryLoadingPage;
    m_loading->setObjectName(QStringLiteral("drpLoading"));
    auto loading = new QVBoxLayout(m_loading);
    loading->setContentsMargins(38,28,38,24);loading->setSpacing(18);loading->addStretch(2);
    // Layout-only container: one full-window canvas, without a second painted card.
    auto content = new QWidget(m_loading);content->setObjectName(QStringLiteral("libraryLoadContent"));
    content->setMaximumWidth(740);content->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Preferred);
    auto body = new QVBoxLayout(content);body->setContentsMargins(12,0,12,0);body->setSpacing(20);body->setSizeConstraint(QLayout::SetMinimumSize);
    auto icon = new QLabel(content);icon->setAlignment(Qt::AlignCenter);
    icon->setPixmap(QIcon(QStringLiteral(":/sdio/assets/driverpack-emblem.png")).pixmap(80,80));
    body->addWidget(icon);
    m_loadHeading = copy(t("Preparing your library", "جارٍ تجهيز المكتبة"),content);
    m_loadHeading->setAlignment(Qt::AlignCenter);m_loadHeading->setWordWrap(true);
    m_loadHeading->setStyleSheet(Theme::tinted(QStringLiteral("font-size:32px;font-weight:600;color:#f1ffff;background:transparent;")));
    body->addWidget(m_loadHeading);
    m_loadText = copy(t("Reading your computer and matching driver packages…", "جارٍ قراءة جهازك ومطابقة حزم التعريفات…"),content);
    m_loadText->setAlignment(Qt::AlignCenter);m_loadText->setWordWrap(true);
    m_loadText->setStyleSheet(Theme::tinted(QStringLiteral("font-size:17px;color:#c8e8ed;background:transparent;")));body->addWidget(m_loadText);
    m_loadBar = new RoundedActivityBar(content);m_loadBar->setRange(0,0);
    m_loadBar->setTextVisible(false);m_loadBar->setFixedHeight(12);body->addWidget(m_loadBar);
    m_loadDetail = new QPlainTextEdit(content);m_loadDetail->setReadOnly(true);
    m_loadDetail->setFixedHeight(100);
    m_loadDetail->setStyleSheet(Theme::tinted(QStringLiteral("QPlainTextEdit{background:rgba(4,30,43,100);color:#d9f3f4;border:1px solid rgba(156,225,226,55);border-radius:14px;padding:14px;font-size:14px;selection-background-color:#087f84;selection-color:white;}")));
    m_loadDetail->hide();body->addWidget(m_loadDetail);
    auto commands = new QHBoxLayout;commands->setSpacing(16);
    auto retry = action(t("Scan again", "إعادة الفحص"),content);
    auto browse = action(t("Choose library…", "اختيار المكتبة…"),content);
    for(auto button:{retry,browse}) {
        button->setObjectName(QStringLiteral("loadingRecovery"));button->setProperty("projectAction",false);
        button->setMinimumHeight(48);button->setMinimumWidth(190);button->hide();
        button->setStyleSheet(Theme::tinted(button==retry
            ? QStringLiteral("QPushButton{background:#00aaa4;color:white;border:0;border-radius:14px;padding:10px 24px;font-size:16px;font-weight:600;} QPushButton:hover{background:#09b8ad;} QPushButton:pressed{background:#008b87;}")
            : QStringLiteral("QPushButton{background:rgba(255,255,255,24);color:#e8ffff;border:0;border-radius:14px;padding:10px 24px;font-size:16px;} QPushButton:hover{background:rgba(255,255,255,38);} QPushButton:pressed{background:rgba(255,255,255,40);}")));
        commands->addWidget(button,1);
    }
    connect(retry,&QPushButton::clicked,this,[this](){beginScan();});
    connect(browse,&QPushButton::clicked,this,[this](){chooseLibrary();});body->addSpacing(12);body->addLayout(commands);
    auto centered = new QHBoxLayout;centered->addStretch(1);centered->addWidget(content,100);centered->addStretch(1);
    loading->addLayout(centered);loading->addStretch(2);
    auto credit = copy(t("Design & development · Tarek Sadek  |  0.22.9 Beta", "تصميم وتطوير · طارق صادق  |  0.22.9 بيتا"),m_loading);
    credit->setObjectName(QStringLiteral("loadingCredit"));credit->setAlignment(Qt::AlignCenter);
    credit->setStyleSheet(Theme::tinted(QStringLiteral("font-size:13px;color:#b9e2e6;background:transparent;padding:8px;")));
    loading->addWidget(credit);
    m_root->addWidget(m_loading);
    m_start = new QWidget;
    m_start->setObjectName(QStringLiteral("drpStart"));
    m_root->addWidget(m_start);
    m_expert = new QWidget;
    auto expertLayout = new QHBoxLayout(m_expert);
    expertLayout->setContentsMargins(0, 0, 0, 0);
    expertLayout->setSpacing(0);
    auto side = new Sidebar(m_expert);
    m_side = side;
    side->setArabic(m_arabic);
    side->setAnimations(false);
    if (m_settings->value(QStringLiteral("driverpack/compactMenu"), false).toBool())
        side->toggleCollapsed();
    side->setAnimations(true);
    for (auto button : side->findChildren<SidebarItem *>())
        m_nav.insert(button->property("pageIndex").toInt(), button);
    if (m_nav.contains(2))
        m_nav[2]->setVisible(m_settings->value(QStringLiteral("driverpack/showProtection"), true).toBool());
    if (m_nav.contains(3))
        m_nav[3]->setVisible(
            m_settings->value(QStringLiteral("driverpack/enableDiagnostics"), true).toBool());
    connect(side, &Sidebar::pageRequested, this, [this](int page) { expert(page); });
    expertLayout->addWidget(m_side);
    m_pages = new QStackedWidget(m_expert);
    for (int i = 0; i < 7; ++i)
        m_pages->addWidget(new QWidget);
    expertLayout->addWidget(m_pages, 1);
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
void DriverPackShell::beginScan()
{
    if (busy())
        return;
    m_error.clear();
    m_loadHeading->setText(t("Preparing your library", "جارٍ تجهيز المكتبة"));
    m_loadDetail->clear();m_loadDetail->hide();m_loadBar->show();
    if (!QFileInfo(QDir(m_library).filePath(QStringLiteral("index/db.sqlite"))).isFile())
    {
        for (auto button : m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery")))
            button->show();
        m_root->setCurrentWidget(m_loading);
        emit workspaceReady();
        m_header->show();
        m_loadBar->hide();
        m_loadHeading->setText(t("Choose your offline library", "اختر مكتبتك الأوفلاين"));
        m_loadText->setText(t("Choose a DriverPack offline library containing index/db.sqlite and "
                              "drivers.\nNo library is bundled inside this executable.",
                              "اختر مكتبة درايفر باك أوفلاين التي تحتوي index/db.sqlite ومجلد drivers.\nملف "
                              "التشغيل لا يحتوي حزم التعريفات الكبيرة."));
        return;
    }
    m_catalog->invalidateNative();
    applyOptions();
    for (auto button : m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery")))
        button->hide();
    m_loadBar->setRange(0, 0);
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
    QVector<DeviceInfo> devices;
    for (const auto &e : m_catalog->entries())
        devices << e.device;
    const auto profile = SystemProfile::collect(devices, false);
    m_model = profile.value(QStringLiteral("model"));
    if (m_model.isEmpty())
        m_model = profile.value(QStringLiteral("computer"));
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
void DriverPackShell::startPage()
{
    if (m_start->layout())
    {
        qDeleteAll(m_start->findChildren<QWidget *>(QString(), Qt::FindDirectChildrenOnly));
        delete m_start->layout();
    }
    auto whole = new QVBoxLayout(m_start);
    whole->setContentsMargins(28, 24, 28, 26);
    auto card = new WelcomeCard(m_start);
    card->setObjectName(QStringLiteral("welcomeCard"));
    whole->addWidget(card, 1);
    auto outer = new QVBoxLayout(card);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto banner = new QWidget(card);
    banner->setFixedHeight(218);
    auto hero = new QVBoxLayout(banner);
    hero->setContentsMargins(34, 22, 34, 22);
    hero->setSpacing(8);
    auto identity = new QHBoxLayout;
    identity->addStretch();
    auto emblem = new QLabel(banner);
    emblem->setPixmap(QIcon(QStringLiteral(":/sdio/assets/driverpack-emblem.png")).pixmap(32, 32));
    identity->addWidget(emblem);
    auto brand = copy(QStringLiteral("DRIVERPACK MODERN"), banner);
    brand->setStyleSheet(Theme::tinted(QStringLiteral("color:#ccf5f0;font-size:13px;font-weight:600;letter-spacing:2px;")));
    identity->addWidget(brand);
    identity->addStretch();
    hero->addLayout(identity);
    auto title = copy(t("Automatic configuring of", "الإعداد التلقائي لجهاز"), banner);
    title->setAlignment(Qt::AlignCenter);
    title->setStyleSheet(Theme::tinted(QStringLiteral("color:#ceebee;font-size:19px;")));
    hero->addWidget(title);
    auto device = copy(m_model.isEmpty() ? t("This computer", "هذا الكمبيوتر") : m_model, banner);
    device->setAlignment(Qt::AlignCenter);
    device->setStyleSheet(Theme::tinted(QStringLiteral("color:white;font-size:29px;font-weight:600;")));
    hero->addWidget(device);
    auto subtitle = copy(t("A clearer view of your drivers. You choose what happens next.",
                           "صورة أوضح لتعريفات جهازك، والقرار لك في الخطوة التالية."),
                         banner);
    subtitle->setAlignment(Qt::AlignCenter);
    subtitle->setStyleSheet(Theme::tinted(QStringLiteral("color:#c9e8e8;font-size:13px;")));
    hero->addWidget(subtitle);
    outer->addWidget(banner);
    auto body = new QWidget(card);
    auto content = new QVBoxLayout(body);
    content->setContentsMargins(36, 24, 36, 20);
    content->setSpacing(14);
    outer->addWidget(body, 1);
    content->addStretch(1);
    auto install = action(m_mode == 0 ? t("PC diagnostics and configuring", "تشخيص الكمبيوتر وإعداده")
                                      : t("Review selected items", "مراجعة العناصر المحددة"),
                          body, true);
    install->setMinimumSize(470, 62);
    install->setMaximumWidth(680);
    install->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    install->setIcon(VectorIcons::icon(QStringLiteral("spark"), Qt::white, 28));
    install->setIconSize(QSize(28, 28));
    auto primaryRow = new QHBoxLayout;
    primaryRow->addStretch(1);
    primaryRow->addWidget(install, 5);
    primaryRow->addStretch(1);
    content->addLayout(primaryRow);
    connect(install, &QPushButton::clicked, this,
            [this]()
            {
                if (m_mode == 0 && m_programSelection.isEmpty())
                {
                    expert(3);
                    return;
                }
                if (m_mode == 2 && !m_catalog->selectedDrivers())
                    selectRecommended();
                startInstall();
            });
    auto note =
        copy(m_mode == 0 ? t("Diagnostics only. Drivers and programs are installed after your confirmation.",
                             "فحص فقط. يتم تثبيت التعريفات والبرامج بعد تأكيدك.")
                         : t("Your selected items will be reviewed before installation.",
                             "ستتم مراجعة العناصر التي اخترتها قبل التثبيت."),
             body, "caption");
    note->setAlignment(Qt::AlignCenter);
    content->addWidget(note);
    auto expertButton = action(t("Expert mode", "وضع الخبير"), body);
    expertButton->setFixedSize(200, 44);
    expertButton->setStyleSheet(Theme::tinted(QStringLiteral("font-size:16px;font-weight:600;padding:0 12px;")));
    expertButton->setIcon(VectorIcons::icon(QStringLiteral("sliders"), Theme::tint(QColor(QStringLiteral("#00aaa9"))), 21));
    expertButton->setIconSize(QSize(21, 21));
    connect(expertButton, &QPushButton::clicked, this, [this]() { expert(0); });
    content->addWidget(expertButton, 0, Qt::AlignHCenter);
    content->addStretch(1);
    auto included = copy(t("ONE CHECK. A COMPLETE PICTURE.", "فحص واحد، صورة متكاملة."), body);
    included->setAlignment(Qt::AlignCenter);
    included->setStyleSheet(Theme::tinted(
        QStringLiteral("font-size:12px;font-weight:600;color:%1;").arg(Theme::color("muted", m_dark).name())));
    content->addWidget(included);
    auto features = new QHBoxLayout;
    features->setSpacing(12);
    const char *en[] = {"Network", "Display & sound", "Windows devices", "System information"};
    const char *ar[] = {"الشبكة", "العرض والصوت", "أجهزة ويندوز", "معلومات النظام"};
    const char *icons[] = {"network", "audio", "chip", "computer"};
    for (int i = 0; i < 4; ++i)
    {
        auto feature = new QWidget(body);
        feature->setAttribute(Qt::WA_StyledBackground);
        auto box = new QVBoxLayout(feature);
        box->setContentsMargins(14, 14, 14, 14);
        box->setSpacing(8);
        auto icon = new QLabel(feature);
        icon->setPixmap(
            VectorIcons::icon(QString::fromLatin1(icons[i]), Theme::tint(QColor("#00aaa9")), 24).pixmap(24, 24));
        icon->setAlignment(Qt::AlignCenter);
        box->addWidget(icon);
        auto text = copy(t(en[i], ar[i]), feature);
        text->setAlignment(Qt::AlignCenter);
        text->setStyleSheet(Theme::tinted(QStringLiteral("font-size:13px;font-weight:500;")));
        box->addWidget(text);
        feature->setStyleSheet(Theme::tinted(
            QStringLiteral(
                "QWidget{background:%1;border-radius:16px;} QLabel{background:transparent;border:0;}")
                .arg(Theme::color("elevated", m_dark).name())));
        features->addWidget(feature, 1);
    }
    content->addLayout(features);
    const int drivers = m_catalog->selectedDrivers();
    if (drivers || !m_programSelection.isEmpty())
    {
        auto selected = copy(t("Selected: %1 drivers · %2 programs", "المحدد: %1 تعريف · %2 برنامج")
                                 .arg(drivers)
                                 .arg(m_programSelection.size()),
                             body, "caption");
        selected->setAlignment(Qt::AlignCenter);
        content->addWidget(selected);
    }
    content->addStretch(1);
    auto designer = new QWidget(body);
    designer->setObjectName(QStringLiteral("designerCapsule"));
    designer->setFixedHeight(48);
    designer->setStyleSheet(Theme::tinted(
        QStringLiteral(
            "QWidget#designerCapsule{background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 %1,stop:1 "
            "%2);border:1px solid %3;border-radius:23px;} QLabel{background:transparent;border:0;padding:0;}")
            .arg(m_dark ? QStringLiteral("#173e50") : QStringLiteral("#edf8fa"),
                 m_dark ? QStringLiteral("#17463f") : QStringLiteral("#eaf6f1"),
                 m_dark ? QStringLiteral("#346b70") : QStringLiteral("#c3e3df"))));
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
        QStringLiteral("font-size:14px;font-weight:600;color:%1;").arg(Theme::color("link", m_dark).name())));
    signature->addWidget(name);
    content->addWidget(designer, 0, Qt::AlignHCenter);
}
void DriverPackShell::expert(int page)
{
    CrashDiagnostics::checkpoint(QStringLiteral("ui-navigate page=%1 installing=%2").arg(page).arg(m_installing));
    if (m_installing || m_softwareActive)
        return;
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
}
void DriverPackShell::toggleSidebar()
{
    if (auto side = qobject_cast<Sidebar *>(m_side))
    {
        m_settings->setValue(QStringLiteral("driverpack/compactMenu"),
                             !m_settings->value(QStringLiteral("driverpack/compactMenu"), false).toBool());
        side->toggleCollapsed();
    }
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
                const QSignalBlocker blocker(tick);
                tick->setCheckState(!selected                ? Qt::Unchecked
                                    : selected == ids.size() ? Qt::Checked
                                                             : Qt::PartiallyChecked);
                tick->setEnabled(!ids.isEmpty() && !busy());
            }
        }
    for (auto b : {m_primary, m_footerPrimary})
        if (b)
        {
            b->setText(count > 0 ? t("Install all  (%1)", "تثبيت الكل  (%1)").arg(count)
                                 : t("Scan this computer", "فحص هذا الكمبيوتر"));
            b->setIcon(VectorIcons::icon(count > 0 ? QStringLiteral("install") : QStringLiteral("scan"),
                                         b == m_primary ? Theme::tint(QColor("#0b5c66")) : QColor(Qt::white),
                                         24));
            b->setToolTip(count > 0 ? t("Review selected drivers and software before installation",
                                        "مراجعة التعريفات والبرامج المحددة قبل التثبيت")
                                    : t("Scan the computer for matching drivers",
                                        "فحص الكمبيوتر والبحث عن التعريفات المطابقة"));
            b->setEnabled(!busy());
        }
    if (m_softwarePrimary)
    {
        m_softwarePrimary->setText(t("Install the software programs  (%1)", "تثبيت البرامج المحددة  (%1)")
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
