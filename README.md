<div align="center">
  <img src="assets/driverpack-emblem.png" width="110" alt="DriverPack Modern emblem designed by Tarek Sadek">
  <h1>DriverPack Modern</h1>
  <p><strong>Your offline library. A clearer Windows experience.</strong></p>
  <p>A native desktop interface for DriverPack libraries — without the original advertising interface.<br>Designed and developed by <strong>Tarek Sadek · Diagoo1</strong></p>
  <p>
    <a href="https://github.com/Diagoo1/DriverPack-Modern/releases/tag/v0.23.0"><img src="https://img.shields.io/badge/Download-0.23.0_Beta-008D86?style=for-the-badge" alt="Download Beta"></a>
    <img src="https://img.shields.io/badge/License-GPL--3.0-075266?style=for-the-badge" alt="GPL 3">
    <img src="https://img.shields.io/badge/Desktop-C%2B%2B_%2F_Qt-075266?style=for-the-badge" alt="C++ and Qt">
  </p>
  <p><a href="README_AR.md">العربية</a> · <a href="docs/GALLERY.md">Screenshot gallery</a> · <a href="docs/BUILDING.md">Build from source</a> · <a href="https://github.com/Diagoo1/DriverPack-Modern/issues/new?template=bug_report.yml">Report a bug</a></p>
</div>

---

## A familiar workflow, rebuilt for the desktop

Browse driver candidates, review local packages and optional applications, inspect hardware and manage downloads through one calm interface: a soft header with a drawing for every page, device types in one row, and no outlines. Preferences stay in the Windows registry. The portable release is **one EXE with no companion runtime DLLs**; driver archives, the SQLite index and software installers remain external.

**Public Beta:** this is an independent native implementation, not the original DriverPack engine wrapped in a new window. Matching exceptions and online index refreshing are still incomplete. It is not yet a drop-in replacement with guaranteed identical results. See [validation and limits](docs/VALIDATION.md).

## Screenshots

Modern Color, light and dark · English and Arabic · **Illustrative sample data**. Installation images are interface previews, not evidence of a real installation.

<table>
<tr><td><img src="docs/screenshots/en-modern/02-drivers.png" alt="Drivers in Modern Color"></td><td><img src="docs/screenshots/ar-modern-dark/02-drivers.png" alt="Arabic drivers page in dark Modern Color"></td></tr>
<tr><td><img src="docs/screenshots/en-light/05-diagnostics.png" alt="Hardware diagnostics in the light look"></td><td><img src="docs/screenshots/ar-dark/07-settings.png" alt="Arabic settings in the dark look"></td></tr>
<tr><td><img src="docs/screenshots/en-modern/01-start.png" alt="Opening scene"></td><td><img src="docs/screenshots/ar-modern-dark/03-software.png" alt="Arabic software catalog"></td></tr>
</table>

[Browse all 48 screenshots →](docs/GALLERY.md)

## What is included

| Area | Available behavior |
| --- | --- |
| Drivers | Compatible local SQLite catalog, hardware-ID candidates, installed/alternative versions, device types in one row, upgrade/downgrade/reinstall review and explicit selection |
| Software | One editable catalog, optional applications, original program artwork when available, category folders and per-program editing |
| Security | Windows protection tools and supported locally reported status; no invented malware verdict |
| Diagnostics | Hardware/system cards, component tables, selectable/copyable values and local reports |
| Offline downloads | Torrent catalog/import, package selection, progress/speed, pause/resume and optional sharing |
| Appearance | Modern Color, dark Modern Color, light, dark and system looks; your own colour or blend; ten languages and Arabic RTL |
| Logs & support | Searchable local activity viewer, readable HTML export and a GitHub issue form opened only on request |
| Cleanup | Beside a freshly copied original library the program offers to remove the old interface and advertising, after showing the list; also under Settings |

No software is selected automatically. Original JavaScript, advertising hooks and unattended bundle arguments are not executed. Software setups are interactive. Torrent hash verification checks consistency with metadata, not publisher identity.

## Get started

1. Download **DriverPackModern.exe** from the [Beta release](https://github.com/Diagoo1/DriverPack-Modern/releases/tag/v0.23.0).
2. Place it beside a compatible DriverPack library, keeping this structure:

```text
DriverPackModern.exe
drivers/                (driver archives)
index/db.sqlite         (compatible DriverPack catalog)
programs/               (optional installers and catalog.json)
```

3. Open the application, scan and review the candidate/version details. Elevated rights are required for actual system changes. Review restore-point and reboot options before confirming.

A library can also be selected explicitly:

```powershell
.\DriverPackModern.exe --library "D:\DriverPack"
```

The release does **not** bundle DriverPack's library or third-party applications. Settings are stored under `HKCU\Software\TarekSadek\DriverPackModern`.

## Know the current limits

- The matching adapter does not yet implement every original rule, dependency ordering or duplicate-device exception. Unsupported candidates remain ineligible with an explanation.
- Drivers that come as their own silent installer (mostly USB controllers) are offered for a manual choice only. The installer needs a valid digital signature and a separate confirmation. Installers that must run after an INF installation are not supported.
- Downloading newer driver archives alone does not update `db.sqlite`. Refreshing an index bundled inside an original application archive is not implemented.
- Original cloud classification, accounts, saved-machine matching and SQLite rebuilding are unavailable.
- Windows XP–11 and x86/x64 are targets, **not a completed compatibility certification**. Actual driver/software installation, reboot and a complete device/VM matrix still need validation. One Windows 11 restore-point test succeeded with explicit user authorization; see validation details.
- Ten finished languages are offered. The other dictionaries stay in the source until they are complete; rare technical messages may still appear in English.

## Documentation

[Software catalog & folders](docs/SOFTWARE.md) · [Cleanup & activity logs](docs/CLEANUP-AND-LOGS.md) · [Build instructions](docs/BUILDING.md) · [Validation](docs/VALIDATION.md) · [Credits & licenses](THIRD_PARTY_NOTICES.md)

## Credits and contributions

Interface design, development and the supplied application emblem: **Tarek Sadek · Diagoo1**. DriverPack Solution and its original authors retain their rights. Program logos, drivers and third-party software belong to their respective owners. This is an independent project, not an official DriverPack product.

Shared visual components come from [Snappy Driver Installer Modern](https://github.com/Diagoo1/Snappy-Driver-Installer-Modern). Project source is GPL-3.0; dependencies keep their own licenses. See [notices](THIRD_PARTY_NOTICES.md).

Reproducible bug reports, compatibility results, translations and pull requests are welcome. Please remove private device details before submitting logs/screenshots.

<div align="center">
  <a href="https://github.com/Diagoo1">GitHub</a> · <a href="https://ko-fi.com/diagoo1">Buy me a coffee</a> · <a href="https://paypal.me/Diagoo1">Support development</a>
</div>
