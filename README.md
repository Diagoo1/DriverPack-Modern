<div align="center">

<img src="docs/images/banner.png" alt="DriverPack Modern" width="460">

# DriverPack Modern · درايفر باك مودرن

**Your DriverPack library, in a calmer program.**
It reads the library on your disk, shows which drivers are newer than yours, and installs only what you choose.

**[Before and after: the website →](https://diagoo1.github.io/DriverPack-Modern/?lang=en)**

<p><a href="README.md"><img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/lang-en-on.png" alt="English" height="32"></a><a href="README.ar.md"><img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/lang-ar-off.png" alt="العربية" height="32"></a></p>

<p>
  <a href="https://github.com/Diagoo1/DriverPack-Modern/releases/latest/download/DriverPackModern.exe"><img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/get-setup-en.png" alt="Download the EXE" height="58"></a>
  <a href="https://diagoo1.github.io/DriverPack-Modern/?lang=en"><img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/website-en.png" alt="Website" height="58"></a>
</p>
<p>
  <img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/windows-en.png" alt="Windows XP – 11" height="32">
  <a href="https://github.com/Diagoo1/DriverPack-Modern/releases/latest"><img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/release-en.png" alt="Latest release" height="32"></a>
  <a href="https://github.com/Diagoo1/DriverPack-Modern/releases"><img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/downloads-en.png" alt="Downloads" height="32"></a>
  <br>
  <img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/languages-en.png" alt="10 languages" height="32">
  <a href="LICENSE-GPL-3.0.txt"><img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/license-en.png" alt="GPL-3.0" height="32"></a>
</p>

</div>

<p align="center"><img src="docs/images/hero-en.jpg" alt="DriverPack Modern" width="900"></p>

> **Public Beta, version 0.23.0.** An independent program, not the official DriverPack. Real driver installation and older Windows versions still need testing: see [what was tested](docs/VALIDATION.md). Versions before 0.23.0 had faults and should not be used.

## What you get

| | |
|---|---|
| 🧩 **Drivers** | Devices grouped by type, with your version beside the one in the library. Upgrade, reinstall or choose another version. |
| ✅ **Review first** | Nothing is ticked for you, and nothing is installed before you confirm the list. |
| ↩️ **Way back** | Offers a restore point first, and can bring back the previous driver. |
| 📦 **Software** | One catalog of optional programs that you can edit, with folders by category. |
| 🩺 **Diagnostics** | Processor, memory, board, disks and network on cards. Copy any value or save a report. |
| 🛡️ **Security** | Windows protection tools and the state Windows itself reports. |
| 🧲 **DriverPack Offline** | Choose driver packages from a torrent, with progress, pause and resume. |
| 🧹 **Clean the old library** | Lists the old interface and advertising files it knows, then removes them if you agree. |
| 🎨 **Your look** | Modern Color, light, dark or automatic, with any colour or blend. |
| 🌍 **Ten languages** | English, Arabic (right to left) and eight more. |

## Install

1. Download **[DriverPackModern.exe](https://github.com/Diagoo1/DriverPack-Modern/releases/latest/download/DriverPackModern.exe)**. It is one file, with no setup and no extra DLLs.
2. Put it in your DriverPack library:

```text
DriverPackModern.exe
drivers/                driver archives
index/db.sqlite         the DriverPack catalog
programs/               optional installers
```

3. Open it, scan, and review before you confirm. Windows asks for administrator rights when something is installed.

| You need | |
|---|---|
| **Windows** | Built for XP to 11, 32 and 64-bit. Tested on Windows 11 only so far |
| **A library** | A compatible DriverPack library. Drivers and programs are not inside the EXE |

> **Windows may say "Windows protected your PC"**, because the file is not signed with a paid certificate. Check that you downloaded it from this page and compare its SHA-256 with the one on the release page.

## A look inside

| | |
|---|---|
| <img src="docs/screenshots/en-modern/02-drivers.png" alt="Drivers" width="100%"> | <img src="docs/screenshots/en-modern/03-software.png" alt="Software" width="100%"> |
| **Drivers**: your version and the library's | **Software**: optional, and nothing ticked |
| <img src="docs/screenshots/en-light/05-diagnostics.png" alt="Diagnostics" width="100%"> | <img src="docs/screenshots/ar-dark/07-settings.png" alt="Settings" width="100%"> |
| **Diagnostics**, in the light look | **Settings**, in Arabic and dark |

The pictures use sample data. **[Every screen →](docs/GALLERY.md)**

## Good to know

- **Matching** does not follow every rule of the original engine yet. A driver it cannot judge stays unavailable, with the reason.
- **Drivers with their own installer** (mostly USB controllers) are only offered by hand, after a signature check and a separate question.
- **Newer archives do not update the catalog.** `db.sqlite` stays as it came with your library.
- **Not included:** the original cloud service, accounts, and matching another computer from a saved report.
- **Your data stays on your computer.** Settings are under `HKCU\Software\TarekSadek\DriverPackModern`, and logs can be cleared from Settings. Nothing is uploaded by itself.

## More

[Software catalog](docs/SOFTWARE.md) · [Cleaning and logs](docs/CLEANUP-AND-LOGS.md) · [Crash reports](docs/CRASH_DIAGNOSTICS.md) · [Build from source](docs/BUILDING.md) · [What was tested](docs/VALIDATION.md) · [Report a problem](https://github.com/Diagoo1/DriverPack-Modern/issues/new?template=bug_report.yml)

## Support

If DriverPack Modern is useful to you, a ⭐ on GitHub or a coffee keeps it going.

<p align="center">
  <a href="https://paypal.me/Diagoo1"><img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/paypal-en.png" alt="PayPal" height="58"></a>
  <a href="https://ko-fi.com/diagoo1"><img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/kofi-en.png" alt="Ko-fi" height="58"></a>
</p>

## Credits

- Design, development and emblem: **Tarek Sadek · Diagoo1**
- DriverPack Solution, its name and its library belong to Artur Kuzyakov and its authors. This project is not affiliated with them.
- Shared parts: [Snappy Driver Installer Modern](https://github.com/Diagoo1/Snappy-Driver-Installer-Modern)
- Font: [Sidra Pro](https://github.com/Orvana-Hotels/sidra-pro) (SIL OFL 1.1)
- License: [GPL-3.0](LICENSE-GPL-3.0.txt). Other parts keep their own: [notices](THIRD_PARTY_NOTICES.md)

---
<p align="center"><a href="https://github.com/Diagoo1"><img src="https://raw.githubusercontent.com/Diagoo1/DriverPack-Modern/badges/signature-en.png" alt="Tarek Sadek" height="58"></a></p>
