// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_FILE_SIGNATURE_H
#define DRIVERPACK_FILE_SIGNATURE_H
#include <QDir>
#include <QString>
#include <windows.h>
#include <wincrypt.h>
#include <wintrust.h>
namespace driverpack
{
// Zero when Windows trusts the digital signature inside the file, otherwise its error code.
// Works offline: it does not ask the network whether a certificate was withdrawn.
inline DWORD signatureError(const QString &path)
{
    const HMODULE library = LoadLibraryW(L"wintrust.dll");
    if (!library)
        return GetLastError() ? GetLastError() : ERROR_MOD_NOT_FOUND;
    typedef LONG(WINAPI * Verify)(HWND, GUID *, LPVOID);
    const Verify verify = reinterpret_cast<Verify>(GetProcAddress(library, "WinVerifyTrust"));
    LONG status = ERROR_PROC_NOT_FOUND;
    if (verify)
    {
        const QString native = QDir::toNativeSeparators(path);
        WINTRUST_FILE_INFO file = {};
        file.cbStruct = sizeof(file);
        file.pcwszFilePath = reinterpret_cast<LPCWSTR>(native.utf16());
        WINTRUST_DATA data = {};
        data.cbStruct = sizeof(data);
        data.dwUIChoice = WTD_UI_NONE;
        data.fdwRevocationChecks = WTD_REVOKE_NONE;
        data.dwUnionChoice = WTD_CHOICE_FILE;
        data.pFile = &file;
        data.dwStateAction = WTD_STATEACTION_VERIFY;
        data.dwProvFlags = WTD_CACHE_ONLY_URL_RETRIEVAL;
        GUID action = {0xaac56b, 0xcd44, 0x11d0, {0x8c, 0xc2, 0x0, 0xc0, 0x4f, 0xc2, 0x95, 0xee}};
        status = verify(static_cast<HWND>(INVALID_HANDLE_VALUE), &action, &data);
        data.dwStateAction = WTD_STATEACTION_CLOSE;
        verify(static_cast<HWND>(INVALID_HANDLE_VALUE), &action, &data);
    }
    FreeLibrary(library);
    return static_cast<DWORD>(status);
}
}
#endif
