# DriverPack Modern 0.23.0 Beta

This release replaces every earlier one. Earlier builds had faults in matching and installation; please use only this file.

**One file:** `DriverPackModern.exe`. No installer and no extra DLLs. Put it beside a compatible DriverPack library.

## Drivers and installation

- Matching follows the vendor and Windows sections more closely, no longer offers the installed version as an update, and compares drivers built into Windows by version.
- Each driver version is listed once, updates first; drivers with their own signed installer are offered for a manual choice.
- Shared driver folders are extracted once, a stopped extraction leaves no half drivers, and elevation and disabled System Restore are handled with a clear question.
- The previous driver can be restored from the program.
- The library is found automatically, and problems with it are explained in plain words.

## Interface

- A new calm look on every page: a soft header with its own drawing, tabs that stand on the page, device types in one row, and no outlines.
- Modern Color (light and dark), light, dark and system looks, with your own colour or blend.
- One opening scene that turns into the program, and a smooth side menu.
- Ten finished languages, with Arabic from right to left.

## Windows XP, connections and cleaning

- The program needs only functions that exist in Windows XP, and has its own TLS 1.2 client for XP and Vista. It has **not yet been run on a real XP computer**.
- The old interface and advertising of an original library can be removed from inside the program, after showing the list.

**Validation:** 445 fixture checks, a loopback transfer test, and interface checks in four looks and nine languages on one Windows 11 computer. No driver was installed for these checks. See [validation and limits](https://github.com/Diagoo1/DriverPack-Modern/blob/main/docs/VALIDATION.md). Create a restore point before installing drivers.

---

**العربية:** هذا الإصدار يحل محل كل ما قبله. كانت في النسخ السابقة أخطاء في المطابقة والتثبيت، فاستخدم هذا الملف فقط. ملف واحد `DriverPackModern.exe` دون تثبيت أو ملفات إضافية. فيه مطابقة أدق للتعريفات، وتثبيت أكثر أمانًا، واسترجاع التعريف السابق، وتصميم جديد هادئ لكل الصفحات بمظهر مودرن كلر الفاتح والداكن، وعشر لغات، وتنظيف مكتبة DriverPack الأصلية من داخل البرنامج. جُرّب على جهاز واحد بويندوز 11، ولم يُجرّب بعد على جهاز XP فعلي. أنشئ نقطة استعادة قبل تثبيت التعريفات.

Original DriverPack and third-party components retain their owners' rights. Interface, development and emblem: Tarek Sadek · Diagoo1. Public Beta; no universal compatibility or full original-engine equivalence is claimed.
