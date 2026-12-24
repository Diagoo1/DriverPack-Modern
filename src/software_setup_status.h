// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef DRIVERPACK_SOFTWARE_SETUP_STATUS_H
#define DRIVERPACK_SOFTWARE_SETUP_STATUS_H
namespace SoftwareSetupStatus {
// 1641 is documented as success with a restart already started by the installer.
inline bool restarting(unsigned long code){return code==1641;}
inline bool restartRequired(unsigned long code){return code==3010 || restarting(code);}
inline bool success(unsigned long code){return code==0 || restartRequired(code);}
// Windows Installer: another version of this product is already installed.
inline bool alreadyInstalled(unsigned long code){return code==1638;}
inline bool cancelled(unsigned long code){return code==1602 || code==1223;}
// Other codes, including 2, are installer-specific and cannot prove cancellation.
}
#endif
