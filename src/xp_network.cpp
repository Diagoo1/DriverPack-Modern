// SPDX-License-Identifier: GPL-3.0-or-later
// The download library asks Windows to report address changes through two functions that exist
// only since Vista. Linked the usual way they stop the whole program from starting on XP, so
// they are looked up here while running. Without them the library works without that report.
#include <winsock2.h>
#include <windows.h>
namespace
{
#ifdef DRIVERPACK_TEST_WITHOUT_ADDRESS_REPORTS
FARPROC lookUp(const char *) { return 0; }
#else
FARPROC lookUp(const char *name)
{
    static const HMODULE library = LoadLibraryW(L"iphlpapi.dll");
    return library ? GetProcAddress(library, name) : 0;
}
#endif
typedef LONG(WINAPI *Notify)(USHORT, void *, void *, BOOLEAN, HANDLE *);
typedef LONG(WINAPI *Cancel)(HANDLE);
} // namespace
// Defined here, these names never reach the linker as functions of the system library.
extern "C" LONG WINAPI NotifyUnicastIpAddressChange(USHORT family, void *callback, void *context, BOOLEAN initial, HANDLE *handle)
{
    const Notify function = reinterpret_cast<Notify>(lookUp("NotifyUnicastIpAddressChange"));
    if (function)
        return function(family, callback, context, initial, handle);
    *handle = 0; // The library reads an empty handle as "not supported".
    return ERROR_CALL_NOT_IMPLEMENTED;
}
extern "C" LONG WINAPI CancelMibChangeNotify2(HANDLE handle)
{
    const Cancel function = reinterpret_cast<Cancel>(lookUp("CancelMibChangeNotify2"));
    return function ? function(handle) : ERROR_CALL_NOT_IMPLEMENTED;
}
