// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_NATIVE_SHELL_H
#define DRIVERPACK_NATIVE_SHELL_H
#include "driver_catalog.h"
#include "software_catalog.h"
#include <QElapsedTimer>
#include <QJsonObject>
#include <QMap>
#include <QPointer>
#include <QSet>
#include <QWidget>
namespace shellui
{
class LaptopArt;
}
class OpeningStage;
class OpeningArt;
class OpeningFinds;
class ShellFrame;
class Curtain;
class EngineBridge;
class ToolsDrawer;
class QSettings;
class QStackedWidget;
class QVBoxLayout;
class QHBoxLayout;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QAbstractButton;
class QProgressBar;
class QSlider;
class QCheckBox;
class QTimer;
class QScrollArea;
class QTreeWidget;
class QComboBox;
class HardwareWorker;
class QCloseEvent;
class QResizeEvent;
class QDialog;
class DrpTransferDialog;
class DrpSoftwareFetch;
class QTreeWidgetItem;
class DriverPackShell : public QWidget
{
    Q_OBJECT
  public:
    explicit DriverPackShell(bool demo = false, bool capture = false, QWidget *parent = 0);
    ~DriverPackShell();
    void beginScan();
    int capture(const QString &folder);
    int gallery(const QString &folder);

  signals:
    void workspaceReady();

  protected:
    void resizeEvent(QResizeEvent *) Q_DECL_OVERRIDE;
    void closeEvent(QCloseEvent *) Q_DECL_OVERRIDE;
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray &, void *, long *) Q_DECL_OVERRIDE;
#endif
  private:
    QString t(const char *, const char *) const;
    void rebuild();
    void appearance();
    void expert(int page);
    // The opening scene, its result and the way from it into the program.
    void openingSize();
    QWidget *buildOpening();
    void openingWords(const QString &heading, const QString &text);
    void showFinds(const QString &classes);
    QStringList deviceFamilyNames(const QStringList &classes) const;
    void showSummary();
    void presentOpening();
    void finishOpening();
    void enterWorkspace();
    // The old interface and advertising in a library that was just copied from the original disc.
    bool lookForClutter();
    void askClutter();
    void cleanLibrary();
    void clutterDialog(const QString &picture = QString());
    void reviewLibrary();
    int captureOpening(const QString &folder);
    int captureCleaning(const QString &folder);
    void buildDrivers(QWidget *);
    void buildSoftware(QWidget *, bool security = false);
    void addProgramDialog(bool security = false, int editIndex = -1);
    void softwareSection(QVBoxLayout *, const QString &icon, const QString &, const QVector<int> &);
    void buildProtection(QWidget *);
    void buildDiagnostics(QWidget *);
    void fillDiagnostics(QWidget *body, int block);
    void buildOffline(QWidget *);
    void buildSettings(QWidget *);
    void buildAbout(QWidget *);
    void installationPage();
    void styleInstallation();
    void countPrograms();
    void finalPage();
    void presentInstallationResult();
    // Rows of the drivers page by state: updates, missing, devices with a problem, already matched.
    enum DriverGroup { UpdateGroup, MissingGroup, ProblemGroup, CurrentGroup, DriverGroups };
    QVector<QVector<int>> driverGroups() const;
    // The listed rows of each device type; one state, or all of them with -1.
    QVector<QVector<int>> driverFamilies(int state) const;
    void fillDriverList(QWidget *list);
    // Brings the filters and the list up to date; the rest of the page stays as it is.
    void refreshDrivers();
    void markDriverFilters(QWidget *page);
    // The bar under a list that appears once something is selected.
    QPushButton *selectionBar(QWidget *page, bool softwareOnly);
    bool reviewSelection(bool drivers, const QSet<QString> &software, bool restore,
                         const QString &captureFile = QString());
    // 1 finished, -1 failed, 0 neither.
    int resultMark(const QString &state) const;
    void markItem(QTreeWidgetItem *item, const QString &state);
    bool confirmWithoutRestore(const QString &captureFile=QString());
    void loadSoftware();
    void logDialog();
    void cleanupStorage(bool cache);
    void updateCounts();
    void startInstall();
    bool administratorReady(const QString &note);
    void savePendingReview();
    void restorePreviousDriver();
    void showToolProgress(const QString &title, bool cancellable);
    void closeToolProgress();
    void clearPendingReview();
    void beginSoftware();
    void downloadSoftwareOnly();
    void nextSoftware();
    void pollSoftware();
    void nativeFinished(const sdiomodern::InstallReport &);
    void nativeProgress(const sdiomodern::Event &);
    void details(int row, int candidate = -1);
    int captureLayout(const QString &folder, const QString &locale);
    int capturePages(const QString &folder, const QByteArray &part);
    int offeredCandidate(const DriverEntry &) const;
    QDialog *detailDialog(int row, int candidate = -1);
    void tools();
    void downloads(bool builder = false);
    void chooseLibrary();
    void openLibrary(const QString &folder);
    void lookForLibrary();
    void showMissingLibrary(const QString &found);
    void recoveryButtons(const QStringList &purposes);
    void windowsTool(const QString &, const QStringList & = QStringList());
    void setLanguage(bool);
    void applyLanguage(const QString &);
    void toolAction(const QString &);
    void applyMotion();
    void loadColors();
    // Modern Color and the neutral looks each remember their own colour; empty brings the first one back.
    void saveAccent(const QString &start, const QString &end);
    // light, dark, system, or modern and modern-dark (the colours of the program on the frame and the pages).
    void setLook(const QString &);
    QList<QPair<QString, QString>> looks() const;
    void lookMenu(QWidget *button);
    // Under the field that asked for it, or under the button of the title bar.
    void openPalette(QWidget *field = 0);
    void styleLoading();
    // The old page as a picture that fades away; 0 where nothing moves.
    Curtain *curtain(QWidget *whole = 0);
    void refreshThemedPages();
    bool compact() const;
    void refreshHardware();
    void showMessage(const QString &, const QString &);
    void refreshChrome();
    void reportDialog();
    bool confirm(const QString &, const QString &);
    bool busy() const;
    QStringList neededPackages() const;
    void setDriver(int row, bool);
    void selectRecommended();
    void toggleSidebar();
    void fitSidebar();
    void pickProgram(const QString &id);
    void toggleSoftware(const QString &, bool);
    QWidget *pageBody(QWidget *, QVBoxLayout **);
    QPushButton *action(const QString &, QWidget *, bool primary = false);
    // "17 updates ready" in the form the language needs.
    QString readyText(int updates, int missing) const;
    QLabel *copy(const QString &, QWidget *, const char *role = "text");
    void section(QVBoxLayout *, const QString &);
    QWidget *listHeader(QVBoxLayout *, const QString &icon, const QColor &tone, const QString &title, const QString &note, int count);
    QWidget *driverHeader(QVBoxLayout *, int family, const QVector<int> &rows, const QVector<int> &selectable);
    static QVBoxLayout *groupRows(QVBoxLayout *);
    QWidget *pageHero(QWidget *page, const QString &icon, const QString &title, const QString &note, QHBoxLayout **line);
    void programRow(QVBoxLayout *, int, bool toolkit = false);
    void driverRow(QVBoxLayout *, int);
    // One version of an opened driver: a line of a small table.
    void versionRow(QVBoxLayout *, int row, int candidate);
    QPushButton *driverMenu(QWidget *line, int row, int candidate);
    void watchTick(QAbstractButton *tick, int row, int candidate);
    // One flat card: icon, title, a short note and the controls at the end.
    QWidget *settingRow(QVBoxLayout *, const QString &icon, const QString &title, const QString &note,
                        const QList<QWidget *> &controls);
    void setting(QVBoxLayout *, const char *icon, const char *, const char *, const char *, const char *, const QString &,
                 bool);
    void snapshot(const sdiomodern::Snapshot &);
    void applyOptions();
    void restoreDefaults();
    bool m_batchSelecting = false;
    int m_driverFilter = -1;
    int m_deviceFilter = -1;
    bool m_narrow = false;
    bool m_viewOptions = false, m_covered = false, m_recolour = false;
    QTimer *m_recolourTimer = 0;
    QPointer<QWidget> m_palette;
    bool m_downloadOnly = false, m_resultDownloadOnly = false, m_restoreFailed = false, m_restoreSkipped=false;
    sdiomodern::InstallPlan m_activeInstallPlan;
    bool m_cancelSoftware = false, m_softwareOnly = false, m_setupStopped = false;
    QString m_singleSoftware;
    QSet<QString> m_activeSoftware;
    bool m_arabic = false, m_dark = false, m_demo = false, m_capture = false, m_initial = true,
         m_installing = false, m_pendingSoftware = false, m_softwareActive = false, m_showInstalled = true,
         m_additional = false, m_lastReboot = false;
    int m_page = 0, m_mode = 2, m_softwarePosition = 0, m_currentProgram = -1;
    QString m_library, m_error, m_model, m_themeMode, m_language;
    int m_settingsTab = 0, m_diagnosticTab = 0;
    ToolsDrawer *m_tools = 0;
    EngineBridge *m_engine;
    DriverCatalog *m_catalog;
    QSettings *m_settings;
    HardwareWorker *m_hardware;
    QJsonObject m_hardwareData;
    QVector<DriverPackSoftware::Program> m_programs;
    QMap<QString, QString> m_wantedVersions;
    QPointer<QDialog> m_toolDialog;
    QPointer<QLabel> m_toolText;
    QPointer<QProgressBar> m_toolBar;
    bool m_restoringPrevious = false;
    bool m_resumeReview = false, m_restartingElevated = false;
    QSet<QString> m_programSelection, m_expanded, m_remote, m_wanted;
    QVector<int> m_softwareQueue;
    void *m_setup = 0;
    DrpSoftwareFetch *m_fetch = 0;
    QTimer *m_setupTimer, *m_clock;
    QElapsedTimer m_elapsed;
    qint64 m_resultSeconds = -1;
    QMap<QString, int> m_remoteChoices;
    QMap<QString, QString> m_resultStates;
    QMap<QString, QTreeWidgetItem *> m_installItemMap;
    QMap<QString, qint64> m_itemStarted;
    QString m_activeItem;
    QMap<QString, int> m_resultRows;
    QStringList m_resultNames;
    bool m_resultFailed = false;
    ShellFrame *m_expert = 0;
    QStackedWidget *m_root = 0, *m_pages = 0;
    QWidget *m_header = 0, *m_side = 0, *m_loading = 0, *m_install = 0, *m_final = 0;
    QHBoxLayout *m_headerLayout;
    QPlainTextEdit *m_loadDetail;
    QLabel *m_loadHeading;
    QLabel *m_brand, *m_loadText, *m_installText, *m_elapsedText;
    OpeningStage *m_stage = 0;
    OpeningArt *m_loadArt;
    OpeningFinds *m_finds;
    QElapsedTimer m_openingClock;
    QStringList m_clutter, m_strangers;
    QString m_clutterChecked;
    qint64 m_clutterBytes = 0;
    bool m_cleaning = false, m_askingClutter = false;
    QProgressBar *m_installBar;
    QTreeWidget *m_installItems;
    QPushButton *m_primary, *m_footerPrimary, *m_softwarePrimary;
    QMap<int, QAbstractButton *> m_nav;
};
#endif
