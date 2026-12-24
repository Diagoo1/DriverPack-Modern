// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_WINDOWS_TLS_H
#define DRIVERPACK_WINDOWS_TLS_H
#include <QSysInfo>
#include <windows.h>
#include <wininet.h>
// Windows 7 and 8 support TLS 1.1 and 1.2 but leave them off for WinINet programs.
// Later versions already choose the best protocol, so their defaults are not touched.
// Only this session is changed; Windows settings and certificate checks stay as they are.
inline void enableModernTls(HINTERNET session) {
    const QSysInfo::WinVersion version = QSysInfo::windowsVersion();
    if (version < QSysInfo::WV_WINDOWS7 || version >= QSysInfo::WV_WINDOWS8_1)
        return;
    DWORD protocols = 0x80 | 0x200 | 0x800; // TLS 1.0, 1.1 and 1.2.
    InternetSetOptionW(session, 31 /* INTERNET_OPTION_SECURE_PROTOCOLS */, &protocols, sizeof(protocols));
}
#endif
