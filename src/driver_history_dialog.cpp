// SPDX-License-Identifier: GPL-3.0-or-later
#include "driver_history_dialog.h"
#include "appearance.h"
#include "theme.h"
#include "ui_language.h"
#include <QtWidgets>
#ifdef Q_OS_WIN
#include <windows.h>
#include <setupapi.h>
#endif
namespace DriverHistory {
static QString tr2(const char *en, const char *ar) {
    return UiLanguage::text(QString::fromUtf8(en), QString::fromUtf8(ar));
}
#ifdef Q_OS_WIN
static QString installedVersion(const QString &deviceId) {
    QString version;
    HDEVINFO set = SetupDiCreateDeviceInfoList(0, 0);
    if (set == INVALID_HANDLE_VALUE)
        return version;
    SP_DEVINFO_DATA device;
    ZeroMemory(&device, sizeof(device));
    device.cbSize = sizeof(device);
    if (SetupDiOpenDeviceInfoW(set, reinterpret_cast<LPCWSTR>(deviceId.utf16()), 0, 0, &device)) {
        HKEY key = SetupDiOpenDevRegKey(set, &device, DICS_FLAG_GLOBAL, 0, DIREG_DRV, KEY_READ);
        if (key != INVALID_HANDLE_VALUE) {
            wchar_t text[256] = {};
            DWORD type = 0, bytes = sizeof(text) - sizeof(wchar_t);
            if (RegQueryValueExW(key, L"DriverVersion", 0, &type, reinterpret_cast<LPBYTE>(text), &bytes) ==
                    ERROR_SUCCESS &&
                type == REG_SZ)
                version = QString::fromWCharArray(text);
            RegCloseKey(key);
        }
    }
    SetupDiDestroyDeviceInfoList(set);
    return version;
}
#endif
QVector<Entry> restorableNow() {
#ifdef Q_OS_WIN
    // DiInstallDevice, which targets one exact device, starts with Windows Vista.
    if (QSysInfo::windowsVersion() < QSysInfo::WV_VISTA)
        return QVector<Entry>();
    wchar_t windows[MAX_PATH] = {};
    if (!GetSystemWindowsDirectoryW(windows, MAX_PATH))
        return QVector<Entry>();
    const auto entries = load(defaultFile());
    QMap<QString, QString> current;
    for (const auto &e : entries)
        if (!current.contains(e.deviceId))
            current.insert(e.deviceId, installedVersion(e.deviceId));
    return restorable(entries, QDir(QString::fromWCharArray(windows)).filePath(QStringLiteral("INF")), current);
#else
    return QVector<Entry>();
#endif
}
bool choose(QWidget *parent, const QVector<Entry> &entries, Entry *chosen, const QString &captureFile) {
    RoundedDialog dialog(parent);
    dialog.setObjectName(QStringLiteral("driverHistoryDialog"));
    dialog.setLayoutDirection(UiLanguage::isRtl() ? Qt::RightToLeft : Qt::LeftToRight);
    // As tall as its list, up to a comfortable size.
    dialog.resize(qMin(entries.isEmpty() ? 560 : 700, parent->width() - 40),
                  qMin(entries.isEmpty() ? 220 : qMin(560, 270 + entries.size() * 78), parent->height() - 40));
    auto frame = new QVBoxLayout(&dialog);
    frame->setContentsMargins(0, 0, 0, 0);
    frame->setSpacing(0);
    frame->addWidget(new DialogHeader(tr2("Restore a previous driver", "الرجوع لتعريف سابق"),
                                      QStringLiteral("restore"), &dialog, UiLanguage::isRtl()));
    auto body = new QWidget(&dialog);
    auto box = new QVBoxLayout(body);
    box->setContentsMargins(22, 18, 22, 22);
    box->setSpacing(14);
    frame->addWidget(body, 1);
    auto caption = new QLabel(entries.isEmpty()
                                  ? tr2("No driver changed by this program can be restored right now.",
                                        "لا يوجد الآن تعريف غيّره البرنامج ويمكن الرجوع عنه.")
                                  : tr2("Choose a driver to return to the version used before this program "
                                        "changed it.",
                                        "اختر تعريفًا للرجوع إلى الإصدار المستخدم قبل أن يغيّره البرنامج."),
                              body);
    caption->setWordWrap(true);
    box->addWidget(caption);
    auto list = new QListWidget(body);
    list->setObjectName(QStringLiteral("driverHistoryList"));
    list->setSpacing(4);
    // Keeps versions and dates in reading order inside right-to-left text.
    const auto ltr = [](const QString &text) { return QChar(0x200E) + text + QChar(0x200E); };
    for (const auto &e : entries) {
        const QString detail =
                tr2("Return to %1 · changed on %2", "الرجوع إلى %1 · تغيّر في %2")
                    .arg(ltr(e.previousVersion), ltr(e.time.toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"))));
        // One label per line: Qt joins the lines of a mixed-direction item.
        auto item = new QListWidgetItem(list);
        item->setData(Qt::AccessibleTextRole, QString(e.name + QStringLiteral(", ") + detail));
        auto row = new QWidget(list);
        row->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto lines = new QVBoxLayout(row);
        lines->setContentsMargins(14, 6, 14, 6);
        lines->setSpacing(2);
        auto name = new QLabel(e.name, row);
        name->setTextFormat(Qt::PlainText);
        name->setObjectName(QStringLiteral("settingTitle"));
        lines->addWidget(name);
        auto info = new QLabel(detail, row);
        info->setTextFormat(Qt::PlainText);
        info->setObjectName(QStringLiteral("caption"));
        lines->addWidget(info);
        item->setSizeHint(QSize(0, 68));
        list->setItemWidget(item, row);
        item->setToolTip(e.previousProvider + QStringLiteral(" · ") + e.previousInf);
    }
    list->setVisible(!entries.isEmpty());
    box->addWidget(list, 1);
    if (entries.isEmpty())
        box->addStretch(1);
    auto buttons = new QHBoxLayout;
    buttons->setSpacing(12);
    auto cancel = new ActionButton(tr2("Close", "إغلاق"), body);
    auto restore = new ActionButton(tr2("Restore this driver…", "الرجوع لهذا التعريف…"), body);
    restore->setObjectName(QStringLiteral("primaryButton"));
    restore->setEnabled(false);
    cancel->setDefault(true);
    for (auto button : {cancel, restore})
    {
        button->setFixedHeight(46);
        button->setStyleSheet(QStringLiteral("font-size:14px;font-weight:700;"));
    }
    buttons->addWidget(cancel, 1);
    buttons->addWidget(restore, 1);
    restore->setVisible(!entries.isEmpty());
    box->addLayout(buttons);
    QObject::connect(list, &QListWidget::currentRowChanged, restore,
                     [restore](int row) { restore->setEnabled(row >= 0); });
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(restore, &QPushButton::clicked, &dialog, &QDialog::accept);
    if (!captureFile.isEmpty())
        QTimer::singleShot(80, &dialog, [&dialog, captureFile, list]() {
            list->setCurrentRow(0);
            dialog.grab().save(captureFile);
            dialog.reject();
        });
    if (dialog.exec() != QDialog::Accepted || list->currentRow() < 0)
        return false;
    *chosen = entries.at(list->currentRow());
    return true;
}
}
