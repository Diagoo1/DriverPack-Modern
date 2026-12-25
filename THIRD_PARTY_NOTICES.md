# Credits and third-party notices

**DriverPack Modern:** interface design, native integration and supplied application emblem by **Tarek Sadek · Diagoo1**. Shared UI components and visual design originate from his [Snappy Driver Installer Modern](https://github.com/Diagoo1/Snappy-Driver-Installer-Modern) project. This project is independent and is not an official DriverPack release.

- DriverPack Solution, created by Artur Kuzyakov and its contributors, and its authors retain rights in their original software, metadata, trademarks and catalog. Driver archives, indexes and third-party installers are not included in this release. Original local notices are preserved by the cleanup workflow. The native adapter reads a compatible DriverPack SQLite catalog and archives; it does not claim to reproduce every original rule or cloud service.
- Project source: GPL-3.0; see [LICENSE-GPL-3.0.txt](LICENSE-GPL-3.0.txt). Third-party files retain their own licenses.
- Qt 5.6.3: [Qt licensing and source](https://download.qt.io/archive/qt/5.6/5.6.3/); this static GPL application is accompanied by corresponding project source. Dependency preparation, patches and exact versions are available through the pinned companion SDK documented in [BUILDING](docs/BUILDING.md).
- SQLite: public domain; notices are included in `native/sqlite`.
- 7-Zip LZMA SDK: public-domain extraction sources with upstream notices in `native/sevenzip`.
- Mbed TLS 2.28.10: Apache-2.0 or GPL-2.0-or-later; used here under GPL-2.0-or-later. Selected sources are in `native/mbedtls`; one line of `library/platform.c` is changed so that Windows XP can load the program.
- Root certificates: Mozilla's list as published by curl.se (3 December 2026), MPL-2.0, in `native/cacert.pem`.
- libtorrent / Boost: upstream BSD / Boost Software License; pinned dependency sources and build patches are referenced in the companion SDK.
- Sidra Pro (https://github.com/Orvana-Hotels/sidra-pro): SIL Open Font License 1.1; included in `assets/fonts/SidraPro-OFL.txt`. Only the internal family name is changed (`Sidra DPM`). Hashes are in `assets/fonts/PROVENANCE.json`.
- Program logos and product names identify their respective applications and belong to their owners. Embedded artwork is used for identification, not endorsement or relicensing.
- Dreams reference material: its MIT notice is retained in `assets/Dreams-reference-MIT.txt`.

No ownership is claimed over the original DriverPack program, third-party drivers, software installers or their trademarks.

Short translated UI labels were adapted from literal data in the supplied DriverPack language files; original project authorship is retained. Existing shared localization metadata/notices remain included. No JavaScript executable code is included or evaluated. Full retained dependency notices are in `docs/licenses`.

The website (`site/public/assets/before`) shows pictures of the original DriverPack Solution next to this program, for comparison only. Version 12: Artur Kuzyakov, GPL, from [Russian Wikipedia](https://ru.wikipedia.org/wiki/%D0%A4%D0%B0%D0%B9%D0%BB:DRP_Su_12.png). Versions 16 and 17: from [MajorGeeks](https://www.majorgeeks.com/files/details/driverpack_solution.html); rights stay with their owners.

The website's icons are [Fluent UI System Icons](https://github.com/microsoft/fluentui-system-icons) by Microsoft, MIT license.
