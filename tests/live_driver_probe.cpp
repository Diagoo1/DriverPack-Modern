// SPDX-License-Identifier: GPL-3.0-or-later
// Not part of the automatic tests. Installs one other version of a driver that has
// no Windows service (name-only, such as Intel chipset entries), then restores the
// previous one. Without --apply it validates only and changes nothing.
#include "../native/origin_api.h"
#include <QCoreApplication>
#include <QFile>
#include <QStringList>
#include <windows.h>
#include <setupapi.h>
#include <atomic>
#include <cstdio>
#include <stdexcept>
using namespace sdiomodern;
static FILE *report = 0;
static void say(const QString &text) {
    const QByteArray line = text.toUtf8() + '\n';
    fputs(line.constData(), stdout);
    fflush(stdout);
    if (report) {
        fputs(line.constData(), report);
        fflush(report);
    }
}
static bool hasService(const std::wstring &id) {
    HDEVINFO set = SetupDiCreateDeviceInfoList(0, 0);
    SP_DEVINFO_DATA device;
    ZeroMemory(&device, sizeof(device));
    device.cbSize = sizeof(device);
    bool result = true; // Unknown counts as unsafe.
    if (SetupDiOpenDeviceInfoW(set, id.c_str(), 0, 0, &device)) {
        wchar_t text[256] = {};
        if (SetupDiGetDeviceRegistryPropertyW(set, &device, SPDRP_SERVICE, 0, reinterpret_cast<BYTE *>(text),
                                              sizeof(text) - 2, 0))
            result = text[0] != 0;
        else
            result = GetLastError() != ERROR_INVALID_DATA;
    }
    SetupDiDestroyDeviceInfoList(set);
    return result;
}
static const Device &find(const Snapshot &snapshot, const std::wstring &id) {
    for (const auto &d : snapshot.devices)
        if (!lstrcmpiW(d.instanceId.c_str(), id.c_str()))
            return d;
    throw std::runtime_error("The device is not present.");
}
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    const QStringList args = app.arguments();
    const auto value = [&args](const QString &key) {
        const int i = args.indexOf(key);
        return i >= 0 && i + 1 < args.size() ? args.at(i + 1) : QString();
    };
    const QString library = value(QStringLiteral("--library")), version = value(QStringLiteral("--version"));
    const std::wstring id = value(QStringLiteral("--device")).toStdWString();
    if (library.isEmpty() || version.isEmpty() || id.empty()) {
        fprintf(stderr, "Required: --library folder --device instance-id --version x.y [--apply] [--report file]\n");
        return 2;
    }
    if (!value(QStringLiteral("--report")).isEmpty())
        report = _wfopen(reinterpret_cast<const wchar_t *>(value(QStringLiteral("--report")).utf16()), L"wb");
    const std::atomic<bool> stop(false);
    const EventSink quiet = [](const Event &e) {
        if (e.outcome != Outcome::Running || e.stage == Stage::Install)
            say(QStringLiteral("  event: ") + QString::fromStdWString(e.message));
    };
    try {
        OriginCore core;
        Paths paths;
        paths.drivers = (library + QStringLiteral("/drivers")).toStdWString();
        paths.indexes = (library + QStringLiteral("/index")).toStdWString();
        const Snapshot before = core.scan(paths, EventSink());
        const Device device = find(before, id);
        if (hasService(id))
            throw std::runtime_error("Refused: this device has a driver service. Only name-only drivers are allowed.");
        if (device.installed.version == version.toStdWString())
            throw std::runtime_error("Refused: that version is already installed.");
        say(QStringLiteral("device: %1, installed %2 from %3")
                .arg(QString::fromStdWString(device.name), QString::fromStdWString(device.installed.version),
                     QString::fromStdWString(device.installed.inf)));
        InstallPlan plan;
        plan.generation = before.generation;
        plan.confirmed = plan.allowAlternatives = true;
        plan.createRestorePoint = false;
        for (const auto &c : device.candidates)
            if (plan.selections.empty() && c.valid && c.local && c.version == version.toStdWString())
                plan.selections.push_back(Selection{device.instanceId, c.token});
        if (plan.selections.empty())
            throw std::runtime_error("The library has no valid local driver of that version.");
        const InstallReport checked = core.preflight(plan, quiet, stop);
        if (checked.items.size() != 1 || checked.items[0].outcome != Outcome::Success)
            throw std::runtime_error("Validation failed; nothing was installed.");
        if (!args.contains(QStringLiteral("--apply"))) {
            say(QStringLiteral("RESULT: validated only, nothing changed"));
            return 0;
        }
        const InstallReport installed = core.install(plan, quiet, stop);
        const std::wstring now = find(core.scan(paths, EventSink()), id).installed.version;
        say(QStringLiteral("after install: %1, restart needed: %2")
                .arg(QString::fromStdWString(now)).arg(installed.rebootRequired));
        if (now == device.installed.version)
            throw std::runtime_error("The new version was not installed; the old one is still in use.");
        RestoreRequest back;
        back.deviceInstanceId = device.instanceId;
        back.name = device.name;
        back.inf = device.installed.inf;
        back.version = device.installed.version;
        back.hardwareId = device.installed.hardwareId;
        back.createRestorePoint = false;
        const InstallReport restored = core.restorePrevious(back, quiet);
        const Device last = find(core.scan(paths, EventSink()), id);
        say(QStringLiteral("after restore: %1 from %2, restart needed: %3")
                .arg(QString::fromStdWString(last.installed.version), QString::fromStdWString(last.installed.inf))
                .arg(restored.rebootRequired));
        const bool ok = now == version.toStdWString() && last.installed.version == device.installed.version &&
                        restored.items.size() == 1 && restored.items[0].outcome == Outcome::Success;
        say(ok ? QStringLiteral("RESULT: install and restore both confirmed") : QStringLiteral("RESULT: FAILED"));
        return ok ? 0 : 1;
    } catch (const std::exception &e) {
        say(QStringLiteral("RESULT: stopped: ") + QString::fromUtf8(e.what()));
        return 1;
    }
}
