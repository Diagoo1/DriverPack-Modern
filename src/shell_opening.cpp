// SPDX-License-Identifier: GPL-3.0-or-later
// DriverPackShell: the opening scene, the way from it to the pages, and the cleaning of an original library.
#include "library_maintenance.h"
#include "offline_paths.h"
#include "opening_scene.h"
#include "shell_common.h"
#include "shell_frame.h"
#include "title_bar.h"
#include <QThread>

namespace
{
QSize wanted(const QRect &usable, const QSize &size) { return QSize(qMin(size.width(), usable.width()), qMin(size.height(), usable.height())); }
// Looks through a library or cleans it, away from the window.
class LibraryCare : public QThread
{
  public:
    LibraryCare(const QString &library, bool cleaning, const QStringList &reviewed, QObject *parent)
        : QThread(parent), m_library(library), m_cleaning(cleaning), m_reviewed(reviewed)
    {
    }
    ~LibraryCare() { wait(); }
    QStringList found, others;
    qint64 bytes = 0;
    QString error;

  protected:
    void run() Q_DECL_OVERRIDE
    {
        try
        {
            if (m_cleaning)
                LibraryMaintenance::clean(m_library, m_reviewed);
            else
            {
                found = LibraryMaintenance::preview(m_library, &others);
                for (const QString &name : found)
                    bytes += QFileInfo(QDir(m_library).filePath(name)).size();
            }
        }
        catch (const std::exception &e)
        {
            error = QString::fromUtf8(e.what());
        }
    }

  private:
    QString m_library;
    bool m_cleaning;
    QStringList m_reviewed;
};
} // namespace
void DriverPackShell::openingSize()
{
    const QRect usable = QApplication::desktop()->availableGeometry(this);
    setMinimumSize(wanted(usable, QSize(900, 650)));
    resize(wanted(usable.adjusted(0, 0, -24, -24), QSize(1360, 850)).expandedTo(minimumSize()));
    move(usable.center() - rect().center());
}
QWidget *DriverPackShell::buildOpening()
{
    auto place = new QWidget;
    place->setObjectName(QStringLiteral("drpLoading"));
    auto whole = new QVBoxLayout(place);
    whole->setContentsMargins(0, 0, 0, 0);
    m_stage = new OpeningStage(place);
    m_stage->setObjectName(QStringLiteral("libraryLoadContent"));
    whole->addWidget(m_stage);
    auto body = new QVBoxLayout(m_stage);
    body->setContentsMargins(40, 12, 40, 20);
    body->setSpacing(8);
    body->addStretch(5);
    m_loadArt = new OpeningArt(m_stage);
    m_loadArt->run();
    body->addWidget(m_loadArt, 0, Qt::AlignHCenter);
    body->addSpacing(12);
    auto words = [&](const QString &text, const char *role)
    {
        auto label = copy(text, m_stage, role);
        label->setAlignment(Qt::AlignCenter);
        return label;
    };
    auto name = words(t("DriverPack Modern", "درايفر باك مودرن"), "openingName");
    name->setWordWrap(false);
    body->addWidget(name, 0, Qt::AlignHCenter);
    body->addSpacing(6);
    m_loadHeading = words(t("Getting to know your computer", "جارٍ التعرّف على جهازك"), "openingHeading");
    body->addWidget(m_loadHeading);
    m_loadText = words(t("Reading your computer and matching driver packages…", "جارٍ قراءة جهازك ومطابقة حزم التعريفات…"), "openingText");
    body->addWidget(m_loadText);
    body->addSpacing(16);
    m_finds = new OpeningFinds(m_stage);
    body->addWidget(m_finds);
    m_loadDetail = new QPlainTextEdit(m_stage);
    m_loadDetail->setReadOnly(true);
    m_loadDetail->setFixedHeight(100);
    m_loadDetail->setMaximumWidth(760);
    m_loadDetail->hide();
    auto details = new QHBoxLayout;
    details->addStretch(1);
    details->addWidget(m_loadDetail, 100);
    details->addStretch(1);
    body->addLayout(details);
    auto commands = new QHBoxLayout;
    commands->setSpacing(14);
    commands->addStretch(1);
    for (int i = 0; i < 3; ++i)
    {
        auto button = action(t("Scan again", "إعادة الفحص"), m_stage);
        button->setObjectName(QStringLiteral("loadingRecovery"));
        button->setProperty("projectAction", false);
        button->setMinimumHeight(48);
        button->setMinimumWidth(170);
        button->hide();
        commands->addWidget(button);
        connect(button, &QPushButton::clicked, this,
                [this, button]()
                {
                    const QString purpose = button->property("purpose").toString();
                    if (purpose == QStringLiteral("choose"))
                        chooseLibrary();
                    else if (purpose == QStringLiteral("use"))
                        openLibrary(m_loading->property("foundLibrary").toString());
                    else if (purpose == QStringLiteral("clean"))
                        cleanLibrary();
                    else if (purpose == QStringLiteral("list"))
                        clutterDialog();
                    else if (purpose == QStringLiteral("skip"))
                    {
                        m_settings->setValue(QStringLiteral("driverpack/keptAsIs"), m_library);
                        m_clutterChecked = m_library;
                        m_askingClutter = false;
                        beginScan();
                    }
                    else
                        beginScan();
                });
    }
    commands->addStretch(1);
    body->addLayout(commands);
    body->addStretch(6);
    auto designer = new QWidget(m_stage);
    designer->setObjectName(QStringLiteral("designerCapsule"));
    designer->setFixedHeight(40);
    auto signature = new QHBoxLayout(designer);
    signature->setContentsMargins(18, 5, 18, 5);
    signature->setSpacing(7);
    signature->addWidget(copy(t("Made with", "صُنع بكل"), designer, "openingNote"));
    signature->addWidget(createSignatureHeart(designer));
    signature->addWidget(copy(t("by", "بواسطة"), designer, "openingNote"));
    signature->addWidget(copy(t("Tarek Sadek · Diagoo1", "طارق صادق · Diagoo1"), designer, "openingAuthor"));
    signature->addWidget(copy(QStringLiteral("·"), designer, "openingNote"));
    signature->addWidget(copy(QStringLiteral("0.23.0"), designer, "openingNote"));
    for (auto label : designer->findChildren<QLabel *>())
        label->setWordWrap(false);
    body->addWidget(designer, 0, Qt::AlignHCenter);
    return place;
}
// The words and buttons of the scene stand on the frame colour, which changes with the look.
void DriverPackShell::styleLoading()
{
    if (!m_loading)
        return;
    const bool modern = Theme::modern();
    const QString ink = Theme::frameInk(m_dark).name(), note = Theme::stageNote(m_dark).name();
    m_stage->setStyleSheet(
        QStringLiteral("QLabel{background:transparent;color:%1;} QLabel#openingName{font-size:32px;font-weight:700;} "
                       "QLabel#openingHeading{font-size:20px;font-weight:700;} QLabel#openingText{font-size:15px;color:%2;} "
                       "QLabel#openingNote{font-size:13px;color:%2;} QLabel#openingAuthor{font-size:14px;font-weight:700;}")
            .arg(ink, note));
    m_loadDetail->setStyleSheet(QStringLiteral("QPlainTextEdit{background:%1;color:%2;border:0;border-radius:14px;padding:12px;font-size:14px;"
                                               "selection-background-color:%2;selection-color:%3;}")
                                    .arg(modern ? QStringLiteral("rgba(255,255,255,28)") : Theme::color("surface", m_dark).name(), ink,
                                         Theme::color("background", m_dark).name()));
    const auto buttons = m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery"));
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setStyleSheet(
            (i ? QStringLiteral("QPushButton{background:%1;color:%2;border:0;border-radius:14px;padding:10px 24px;font-size:15px;}")
                     .arg(modern ? QStringLiteral("rgba(255,255,255,44)") : Theme::color("surface", m_dark).name(), ink)
               : QStringLiteral("QPushButton{background:%1;color:%2;border:0;border-radius:14px;padding:10px 24px;font-size:15px;font-weight:700;}")
                     .arg(modern ? Theme::glow().name()
                                 : QStringLiteral("qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 %1,stop:1 %2)")
                                       .arg(Theme::fill(false, m_dark).name(), Theme::fill(true, m_dark).name()),
                          (modern ? Theme::glowInk() : Theme::fillInk(m_dark)).name())));
    m_stage->refresh();
}
// The buttons of the scene; the first one is the prominent one.
void DriverPackShell::recoveryButtons(const QStringList &purposes)
{
    const auto buttons = m_loading->findChildren<QPushButton *>(QStringLiteral("loadingRecovery"));
    for (int i = 0; i < buttons.size(); ++i)
    {
        const QString purpose = purposes.value(i);
        buttons[i]->setProperty("purpose", purpose);
        buttons[i]->setText(purpose == QStringLiteral("use")      ? t("Use this library", "استخدام هذه المكتبة")
                            : purpose == QStringLiteral("choose") ? t("Choose library…", "اختيار المكتبة…")
                            : purpose == QStringLiteral("clean")  ? t("Clean and start", "تنظيف ثم البدء")
                            : purpose == QStringLiteral("list")   ? t("See the list…", "عرض القائمة…")
                            : purpose == QStringLiteral("skip")   ? t("Start without cleaning", "البدء بدون تنظيف")
                                                                  : t("Scan again", "إعادة الفحص"));
        buttons[i]->setToolTip(buttons[i]->text());
        buttons[i]->setAccessibleName(buttons[i]->text());
        buttons[i]->setVisible(!purpose.isEmpty());
    }
    // What needs an answer gets the room of the finds.
    m_finds->setVisible(purposes.isEmpty());
}
void DriverPackShell::openingWords(const QString &heading, const QString &text)
{
    m_loadHeading->setText(heading);
    m_loadText->setText(text);
    m_loadDetail->clear();
    m_loadDetail->hide();
    recoveryButtons(QStringList());
}
// The engine knows the devices of the computer a moment before it has compared them with the library.
void DriverPackShell::showFinds(const QString &classes)
{
    QStringList names;
    for (const QString &name : classes.split(QLatin1Char('\n'), QString::SkipEmptyParts))
        names << name;
    names = deviceFamilyNames(names);
    if (!names.isEmpty() && !m_finds->count())
        m_finds->show(names);
}
// Counts beside the menu and the computer below it.
void DriverPackShell::showSummary()
{
    auto side = qobject_cast<Sidebar *>(m_side);
    if (!side)
        return;
    const auto groups = driverGroups();
    const int updates = groups[UpdateGroup].size(), missing = groups[MissingGroup].size();
    side->setCount(0, updates + missing);
    countPrograms();
    side->setDevice(m_model.isEmpty() ? t("This computer", "هذا الكمبيوتر") : m_model,
                    updates + missing ? readyText(updates, missing) : t("Up to date", "محدّثة"));
}
void DriverPackShell::presentOpening()
{
    const auto groups = driverGroups();
    const int updates = groups[UpdateGroup].size(), missing = groups[MissingGroup].size();
    openingWords(updates + missing ? readyText(updates, missing) : t("No newer matches in this library", "لا توجد مطابقات أحدث في هذه المكتبة"),
                 m_model.isEmpty() ? t("This computer", "هذا الكمبيوتر") : ltr(m_model));
    m_loadArt->finish(true);
}
// The result stands in the scene for a moment, then the scene becomes the program.
void DriverPackShell::finishOpening()
{
    if (!Motion::allowed() || !isVisible() || isMinimized() || (m_capture && !property("pageMotion").toBool()))
    {
        enterWorkspace();
        return;
    }
    // On a fast computer the scene is still seen and not only a flash.
    QTimer::singleShot(qMax(0, 900 - int(m_openingClock.isValid() ? m_openingClock.elapsed() : 900)), this,
                       [this]()
                       {
                           presentOpening();
                           QTimer::singleShot(850, this, [this]() { enterWorkspace(); });
                       });
}
void DriverPackShell::enterWorkspace()
{
    if (m_root->currentWidget() != m_loading)
        return;
    OpeningMove *move = m_capture && !property("pageMotion").toBool()
                            ? 0
                            : OpeningMove::over(this, m_stage, m_loadArt, m_loading->findChild<QLabel *>(QStringLiteral("openingName")));
    {
        QScopedValueRollback<bool> covered(m_covered, true);
        expert(m_page);
    }
    if (move)
    {
        auto bar = static_cast<TitleBar *>(m_header);
        bar->layout()->activate();
        move->done = [this]() { emit workspaceReady(); };
        move->reveal(QRect(m_pages->mapTo(this, QPoint()), m_pages->size()), bar->emblemPlace(), bar->namePlace());
    }
    else
        emit workspaceReady();
}
// A library just copied from the original disc still holds its old interface and its advertising.
bool DriverPackShell::lookForClutter()
{
    if (m_demo || (m_capture && !property("pageMotion").toBool()) || m_clutterChecked == m_library ||
        m_settings->value(QStringLiteral("driverpack/keptAsIs")).toString() == m_library ||
        !LibraryMaintenance::isOriginal(m_library) || DriverPackLibrary::readOnly(m_library))
        return false;
    m_clutterChecked = m_library;
    openingWords(t("Checking your library", "جارٍ مراجعة المكتبة"), QString());
    m_loadArt->run();
    m_cleaning = true;
    auto look = new LibraryCare(m_library, false, QStringList(), this);
    connect(look, &QThread::finished, this,
            [this, look]()
            {
                m_cleaning = false;
                m_clutter = look->found;
                m_strangers = look->others;
                m_clutterBytes = look->bytes;
                look->deleteLater();
                if (look->error.isEmpty() && !m_clutter.isEmpty())
                    askClutter();
                else
                    beginScan();
            });
    look->start();
    return true;
}
void DriverPackShell::askClutter()
{
    m_askingClutter = true;
    m_root->setCurrentWidget(m_loading);
    m_loadArt->finish(false);
    const QString amount = QLocale(QLocale::English).toString(m_clutter.size()), size = QString::number(qMax(1, qRound(m_clutterBytes / 1048576.)));
    openingWords(t("This is an original DriverPack library", "هذه مكتبة DriverPack أصلية"),
                 t("It holds %1 files (%2 MB) of its old interface and advertising. The drivers and programs stay.",
                   "بها %1 ملف (%2 ميجابايت) من الواجهة القديمة والإعلانات. ستبقى التعريفات والبرامج كما هي.")
                         .arg(amount, size) +
                     QLatin1Char('\n') +
                     (LibraryMaintenance::recyclable(m_library) ? t("They go to the Recycle Bin.", "ستُنقل إلى سلة المحذوفات.")
                                                                : t("This disk has no Recycle Bin, so they are deleted for good.",
                                                                    "لا توجد سلة محذوفات لهذا القرص، لذلك سيكون الحذف نهائيًا.")));
    recoveryButtons(QStringList() << QStringLiteral("clean") << QStringLiteral("list") << QStringLiteral("skip"));
    emit workspaceReady();
}
void DriverPackShell::cleanLibrary()
{
    if (busy() || m_clutter.isEmpty())
        return;
    const bool opening = m_initial;
    m_askingClutter = false;
    if (opening)
    {
        openingWords(t("Cleaning your library", "جارٍ تنظيف المكتبة"),
                     t("The programs are checked first, so nothing you need is lost. This can take a minute.",
                       "تُراجَع البرامج أولًا حتى لا يضيع شيء تحتاجه. قد يستغرق ذلك دقيقة."));
        m_loadArt->run();
    }
    else
        showToolProgress(t("Cleaning your library", "جارٍ تنظيف المكتبة"), false);
    m_cleaning = true;
    auto job = new LibraryCare(m_library, true, m_clutter, this);
    connect(job, &QThread::finished, this,
            [this, job, opening]()
            {
                m_cleaning = false;
                const QString error = job->error;
                const int files = m_clutter.size();
                m_clutter.clear();
                job->deleteLater();
                loadSoftware();
                if (!opening)
                {
                    closeToolProgress();
                    showMessage(t("Clean library", "تنظيف المكتبة"),
                                error.isEmpty() ? t("The library is clean. Files removed: %1.", "المكتبة نظيفة. الملفات المحذوفة: %1.").arg(files) : error);
                    return;
                }
                if (error.isEmpty())
                {
                    beginScan();
                    return;
                }
                m_loadArt->mark(QStringLiteral("alert"), QColor("#f2b04c"));
                openingWords(t("The library was not cleaned", "لم تُنظَّف المكتبة"),
                             t("You can start anyway; the drivers are not affected.", "يمكنك البدء على أي حال، فالتعريفات لم تتأثر."));
                m_loadDetail->setPlainText(UiLanguage::message(error));
                m_loadDetail->show();
                recoveryButtons(QStringList() << QStringLiteral("skip") << QStringLiteral("choose"));
            });
    job->start();
}
// Every file that would go, by name.
void DriverPackShell::clutterDialog(const QString &picture)
{
    RoundedDialog panel(this);
    panel.setObjectName(QStringLiteral("clutterDialog"));
    panel.setWindowTitle(t("Clean library", "تنظيف المكتبة"));
    panel.setLayoutDirection(UiLanguage::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    panel.resize(qMin(720, width() - 60), qMin(560, height() - 60));
    auto frame = new QVBoxLayout(&panel);
    frame->setContentsMargins(0, 0, 0, 0);
    frame->setSpacing(0);
    frame->addWidget(new DialogHeader(panel.windowTitle(), QStringLiteral("shield"), &panel, UiLanguage::isRtl()));
    auto content = new QWidget(&panel);
    auto box = new QVBoxLayout(content);
    box->setContentsMargins(24, 18, 24, 22);
    box->setSpacing(12);
    frame->addWidget(content, 1);
    box->addWidget(copy(LibraryMaintenance::recyclable(m_library)
                            ? t("These files belong to the old interface and its advertising. They go to the Recycle Bin.",
                                "هذه ملفات الواجهة القديمة وإعلاناتها. ستُنقل إلى سلة المحذوفات.")
                            : t("These files belong to the old interface and its advertising. They are deleted for good.",
                                "هذه ملفات الواجهة القديمة وإعلاناتها. سيكون الحذف نهائيًا."),
                        content));
    auto list = new QPlainTextEdit(content);
    list->setObjectName(QStringLiteral("clutterList"));
    list->setReadOnly(true);
    list->setProperty("skipTranslation", true);
    list->setLayoutDirection(Qt::LeftToRight);
    list->setLineWrapMode(QPlainTextEdit::NoWrap);
    list->setPlainText(m_clutter.join(QLatin1Char('\n')));
    box->addWidget(list, 1);
    if (!m_strangers.isEmpty())
    {
        auto others = copy(t("Other files that do not belong to DriverPack stay where they are: %1", "ملفات أخرى لا تخص DriverPack ستبقى مكانها: %1")
                               .arg(m_strangers.size()),
                           content, "caption");
        others->setToolTip(m_strangers.mid(0, 20).join(QLatin1Char('\n')));
        box->addWidget(others);
    }
    auto buttons = new QHBoxLayout;
    buttons->addStretch(1);
    auto cancel = action(t("Cancel", "إلغاء"), content);
    auto run = action(m_initial ? t("Clean and start", "تنظيف ثم البدء") : t("Clean library", "تنظيف المكتبة"), content, true);
    cancel->setFixedHeight(48);
    connect(cancel, &QPushButton::clicked, &panel, &QDialog::reject);
    connect(run, &QPushButton::clicked, &panel, &QDialog::accept);
    buttons->addWidget(cancel);
    buttons->addWidget(run);
    box->addLayout(buttons);
    if (!picture.isEmpty())
    {
        QTimer::singleShot(400, &panel,
                           [&panel, picture]()
                           {
                               panel.grab().save(picture);
                               panel.reject();
                           });
        panel.exec();
        return;
    }
    if (panel.exec() == QDialog::Accepted)
        cleanLibrary();
}
// The same from the settings, whenever somebody wants it.
void DriverPackShell::reviewLibrary()
{
    if (busy() || m_capture || m_demo)
        return;
    const QString title = t("Clean library", "تنظيف المكتبة");
    if (DriverPackLibrary::readOnly(m_library))
    {
        showMessage(title, t("This library is on a read-only disc. Copy it to a disk first.", "المكتبة على أسطوانة للقراءة فقط. انسخها إلى القرص أولًا."));
        return;
    }
    m_cleaning = true;
    showToolProgress(t("Checking your library", "جارٍ مراجعة المكتبة"), false);
    auto look = new LibraryCare(m_library, false, QStringList(), this);
    connect(look, &QThread::finished, this,
            [this, look, title]()
            {
                m_cleaning = false;
                closeToolProgress();
                m_clutter = look->found;
                m_strangers = look->others;
                m_clutterBytes = look->bytes;
                const QString error = look->error;
                look->deleteLater();
                if (!error.isEmpty())
                    showMessage(title, error);
                else if (m_clutter.isEmpty())
                    showMessage(title, t("The library is already clean.", "المكتبة نظيفة بالفعل."));
                else
                    clutterDialog();
            });
    look->start();
}
