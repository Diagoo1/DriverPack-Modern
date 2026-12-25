# Beta validation

Version **0.23.0**. Ten fixture suites pass **445 checks**, plus a loopback-only peer transport suite and three thread/retry scenarios: catalog/selection 125, transfer data 34, independence 52, software adapter 68, cleanup 42, activity-log parser 7, mocked exact-device installer 28, session/cache policy 36, secure connections 31, colours 22. Fixture tests do not install software or modify a production library.

The x86 executable links Qt and transport statically. PE auditing found only Windows system DLLs and no known post-XP imports among 684 imported functions. The embedded x64 installation helper is generated from included source.

Native UI capture verifies selection, toggles, alternatives, navigation, scrolling, languages and themes on the development machine. The public gallery uses illustrative data, in English and Arabic, in Modern Color, light and dark. Its installation view is explicitly a preview.

Secure connections: Windows 7 and later use WinINet. Windows XP and Vista have no TLS 1.2 there, so `src/web_request.cpp` uses the built-in Mbed TLS client with Mozilla's root certificates. `tests/secure_connection_tests.cpp` runs it against a loopback server and refuses wrong hosts, unknown issuers, expired and future certificates, redirects to plain HTTP and incomplete responses. It was also tried against the live DriverPack and GitHub hosts from Windows 11, not from Windows XP. It does not check certificate revocation or use a proxy.

Colors: `tests/theme_tests.cpp` builds the palette for 1,620 single colors and blends and checks the text contrast of each one, and that clearing the choice restores the original palette exactly. The UI capture also picks a blend, a single color and the original palette through the Settings panel, and checks that keyboard focus never draws a frame.

Pages: the UI capture opens every page at the smallest window size and fails if a main page needs sideways scrolling or a device name is squeezed out. It also checks that the selection bar appears and leaves with the selection, that the number cards filter the list, and that each group check box lines up with its rows. It also opens and closes the view options. Set `DRIVERPACK_MODERN_TEST_PART` to `en`, `ar` or one look such as `ar-dark` to run the parts side by side.

**Unverified:** a complete XP–11 x86/x64 device/VM matrix; broad driver/software installation coverage and reboot; restore behavior across all target systems (one authorized creation test succeeded on Windows 11); compatibility across all public networks/ISPs; every original DriverPack matching exception. This Beta should not be described as production-ready or fully equivalent to DriverPack. No actual installation was performed to produce screenshots.

## Earlier field evidence

Before 0.23.0, one user-authorized restore-point test succeeded on Windows 11 after System Protection had been enabled for the Windows drive, and logs supplied by a user recorded driver batches of 1, 2 and 13 items that Windows confirmed on one computer. Two public driver packages were downloaded and their blocks and archives checked. The installation code has changed since then, so this does not prove the current version on any device.

## Page structure

Every page scrolls as a whole: its header band and tabs leave with the content (224). Driver information never opens empty while a version is known (225), short tables show all their rows without scrolling (226) and tables open with nothing selected (227). Choosing a program releases its other editions, and only one antivirus stays selected (228).

With `DRIVERPACK_MODERN_TEST_PART=layout-<language>` (for example `layout-french`) the capture opens every page and settings tab in that language, at the usual and at the smallest window size, then every dialog, and lists every cut text, cut tile, cut tab, cut button and page that scrolls sideways in `layout.txt` (229). It checks that texts fit, not that translations are right. Drivers are listed by device type and programs by purpose, each type in one card under its own title. The screen checks cover choosing one device type (220, 221), diagnostics cards that end with their table (222) and cards that start directly under their title in the smallest window (223), beside the existing selection, alignment and overflow checks. Status 231 means that an error message carrying another one inside was not fully Arabic.
