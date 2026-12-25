// SPDX-License-Identifier: GPL-3.0-or-later
// Fixed read-only WMI queries, isolated from the UI process. No original JS/driver is run.
#include "hardware_report.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonArray>
#include <QSaveFile>
#include <QFile>
#include <QDir>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QProcess>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTreeWidget>
#include <QHeaderView>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QFileDialog>
#include <QDateTime>
#include <QMap>
#include <QSettings>
#include <QRunnable>
#include <QThreadPool>
#include <cstdio>
#include <functional>
#include <stdexcept>
#ifdef Q_OS_WIN
#include <windows.h>
#include <wbemidl.h>
#include <oleauto.h>
#endif
namespace
{
struct Query
{
    const char *section, *arabic, *klass, *fields;
};
static const Query queries[] = {
    {"Computer", "الكمبيوتر", "Win32_ComputerSystem",
     "Manufacturer,Model,SystemType,Name,UserName,Domain,TotalPhysicalMemory,NumberOfLogicalProcessors"},
    {"System identity", "هوية الجهاز", "Win32_ComputerSystemProduct",
     "Vendor,Name,Version,IdentifyingNumber,UUID"},
    {"Operating system", "نظام التشغيل", "Win32_OperatingSystem",
     "Caption,Version,BuildNumber,CSDVersion,OSArchitecture,InstallDate,LastBootUpTime,LocalDateTime"},
    {"Motherboard", "اللوحة الأم", "Win32_BaseBoard", "Manufacturer,Product,Version,SerialNumber"},
    {"BIOS", "BIOS", "Win32_BIOS", "Manufacturer,Name,SMBIOSBIOSVersion,ReleaseDate,SerialNumber"},
    {"Processor", "المعالج", "Win32_Processor",
     "Name,Manufacturer,SocketDesignation,NumberOfCores,NumberOfLogicalProcessors,MaxClockSpeed,"
     "CurrentClockSpeed"},
    {"Memory modules", "شرائح الذاكرة", "Win32_PhysicalMemory",
     "Manufacturer,PartNumber,BankLabel,DeviceLocator,Capacity,Speed,ConfiguredClockSpeed"},
    {"Video cards", "كروت الشاشة", "Win32_VideoController",
     "Name,VideoProcessor,AdapterRAM,DriverVersion,DriverDate,CurrentHorizontalResolution,"
     "CurrentVerticalResolution,CurrentRefreshRate,PNPDeviceID"},
    {"Monitors", "الشاشات", "Win32_DesktopMonitor",
     "Name,MonitorManufacturer,MonitorType,ScreenWidth,ScreenHeight,PNPDeviceID"},
    {"Sound devices", "أجهزة الصوت", "Win32_SoundDevice", "Name,Manufacturer,Status,PNPDeviceID"},
    {"Disk drives", "أقراص التخزين", "Win32_DiskDrive",
     "Model,Manufacturer,InterfaceType,MediaType,Size,SerialNumber,FirmwareRevision,PNPDeviceID"},
    {"Volumes", "أقسام الأقراص", "Win32_LogicalDisk", "Name,VolumeName,FileSystem,Size,FreeSpace,DriveType"},
    {"Optical drives", "محركات الأقراص الضوئية", "Win32_CDROMDrive",
     "Name,Manufacturer,Drive,Status,PNPDeviceID"},
    {"Network adapters", "محولات الشبكة", "Win32_NetworkAdapter",
     "Name,Manufacturer,MACAddress,Speed,NetConnectionID,NetConnectionStatus,PNPDeviceID"},
    {"Network configuration", "إعداد الشبكة", "Win32_NetworkAdapterConfiguration",
     "Description,IPEnabled,IPAddress,DefaultIPGateway,DHCPEnabled,DNSServerSearchOrder,MACAddress"},
    {"Keyboards", "لوحات المفاتيح", "Win32_Keyboard", "Name,Description,Status,PNPDeviceID"},
    {"Pointing devices", "أجهزة التأشير", "Win32_PointingDevice", "Name,Manufacturer,Status,PNPDeviceID"},
    {"Printers", "الطابعات", "Win32_Printer", "Name,DriverName,PortName,Default,WorkOffline,Status"},
    {"USB controllers", "متحكمات USB", "Win32_USBController", "Name,Manufacturer,Status,PNPDeviceID"},
    {"Battery", "البطارية", "Win32_Battery",
     "Name,Status,BatteryStatus,EstimatedChargeRemaining,EstimatedRunTime,DesignVoltage"},
    {"Enclosure", "هيكل الجهاز", "Win32_SystemEnclosure", "Manufacturer,Model,Version,ChassisTypes"},
    {"Processes", "العمليات", "Win32_Process", "Name,ProcessId,Priority,ThreadCount,WorkingSetSize"},
    {"Services", "الخدمات", "Win32_Service", "Name,DisplayName,State,StartMode,PathName"},
    {"IDE controllers", "متحكمات IDE", "Win32_IDEController", "Name,Manufacturer,Status,PNPDeviceID"},
    {"Portable battery", "البطارية المحمولة", "Win32_PortableBattery",
     "Name,Manufacturer,Status,DesignCapacity,FullChargeCapacity,EstimatedChargeRemaining"}};
static QString propertyLabel(const QString &key, bool arabic)
{
    const QMap<QString, QString> extra = {
        {QStringLiteral("ProcessId"), QString::fromUtf8("معرّف العملية")},
        {QStringLiteral("DisplayName"), QString::fromUtf8("الاسم المعروض")},
        {QStringLiteral("State"), QString::fromUtf8("الحالة")},
        {QStringLiteral("StartMode"), QString::fromUtf8("نوع بدء التشغيل")},
        {QStringLiteral("PathName"), QString::fromUtf8("المسار")},
        {QStringLiteral("WorkingSetSize"), QString::fromUtf8("الذاكرة المستخدمة")},
        {QStringLiteral("Priority"), QString::fromUtf8("الأولوية")},
        {QStringLiteral("ThreadCount"), QString::fromUtf8("عدد سلاسل التنفيذ")},
        {QStringLiteral("DesignCapacity"), QString::fromUtf8("السعة التصميمية")},
        {QStringLiteral("FullChargeCapacity"), QString::fromUtf8("سعة الشحن الكامل")}};
    if (arabic && extra.contains(key))
        return extra.value(key);
    if (!arabic)
    {
        static const QMap<QString, QString> english = {
            {QStringLiteral("Caption"), QStringLiteral("Description")},
            {QStringLiteral("SystemType"), QStringLiteral("System type")},
            {QStringLiteral("UserName"), QStringLiteral("User name")},
            {QStringLiteral("TotalPhysicalMemory"), QStringLiteral("Installed memory")},
            {QStringLiteral("NumberOfLogicalProcessors"), QStringLiteral("Logical processors")},
            {QStringLiteral("NumberOfCores"), QStringLiteral("Cores")},
            {QStringLiteral("IdentifyingNumber"), QStringLiteral("Identifying number")},
            {QStringLiteral("SerialNumber"), QStringLiteral("Serial number")},
            {QStringLiteral("BuildNumber"), QStringLiteral("Build number")},
            {QStringLiteral("CSDVersion"), QStringLiteral("Service pack")},
            {QStringLiteral("OSArchitecture"), QStringLiteral("Architecture")},
            {QStringLiteral("InstallDate"), QStringLiteral("Installed on")},
            {QStringLiteral("LastBootUpTime"), QStringLiteral("Last started")},
            {QStringLiteral("LocalDateTime"), QStringLiteral("Date and time")},
            {QStringLiteral("SMBIOSBIOSVersion"), QStringLiteral("BIOS version")},
            {QStringLiteral("ReleaseDate"), QStringLiteral("Release date")},
            {QStringLiteral("SocketDesignation"), QStringLiteral("Processor socket")},
            {QStringLiteral("MaxClockSpeed"), QStringLiteral("Maximum speed")},
            {QStringLiteral("CurrentClockSpeed"), QStringLiteral("Current speed")},
            {QStringLiteral("ConfiguredClockSpeed"), QStringLiteral("Configured speed")},
            {QStringLiteral("PartNumber"), QStringLiteral("Part number")},
            {QStringLiteral("BankLabel"), QStringLiteral("Memory bank")},
            {QStringLiteral("DeviceLocator"), QStringLiteral("Memory slot")},
            {QStringLiteral("VideoProcessor"), QStringLiteral("Graphics processor")},
            {QStringLiteral("AdapterRAM"), QStringLiteral("Graphics memory")},
            {QStringLiteral("DriverVersion"), QStringLiteral("Driver version")},
            {QStringLiteral("DriverDate"), QStringLiteral("Driver date")},
            {QStringLiteral("DriverName"), QStringLiteral("Driver name")},
            {QStringLiteral("PNPDeviceID"), QStringLiteral("Device ID")},
            {QStringLiteral("CurrentHorizontalResolution"), QStringLiteral("Current width")},
            {QStringLiteral("CurrentVerticalResolution"), QStringLiteral("Current height")},
            {QStringLiteral("CurrentRefreshRate"), QStringLiteral("Refresh rate")},
            {QStringLiteral("MonitorManufacturer"), QStringLiteral("Display manufacturer")},
            {QStringLiteral("MonitorType"), QStringLiteral("Display type")},
            {QStringLiteral("ScreenWidth"), QStringLiteral("Screen width")},
            {QStringLiteral("ScreenHeight"), QStringLiteral("Screen height")},
            {QStringLiteral("InterfaceType"), QStringLiteral("Connection type")},
            {QStringLiteral("MediaType"), QStringLiteral("Media type")},
            {QStringLiteral("FirmwareRevision"), QStringLiteral("Firmware")},
            {QStringLiteral("FreeSpace"), QStringLiteral("Free space")},
            {QStringLiteral("VolumeName"), QStringLiteral("Volume name")},
            {QStringLiteral("FileSystem"), QStringLiteral("File system")},
            {QStringLiteral("DriveType"), QStringLiteral("Drive type")},
            {QStringLiteral("MACAddress"), QStringLiteral("MAC address")},
            {QStringLiteral("NetConnectionID"), QStringLiteral("Connection name")},
            {QStringLiteral("NetConnectionStatus"), QStringLiteral("Connection status")},
            {QStringLiteral("IPEnabled"), QStringLiteral("IP enabled")},
            {QStringLiteral("IPAddress"), QStringLiteral("IP addresses")},
            {QStringLiteral("DefaultIPGateway"), QStringLiteral("Default gateway")},
            {QStringLiteral("DHCPEnabled"), QStringLiteral("DHCP enabled")},
            {QStringLiteral("DNSServerSearchOrder"), QStringLiteral("DNS servers")},
            {QStringLiteral("PortName"), QStringLiteral("Port")},
            {QStringLiteral("WorkOffline"), QStringLiteral("Work offline")},
            {QStringLiteral("BatteryStatus"), QStringLiteral("Battery status")},
            {QStringLiteral("EstimatedChargeRemaining"), QStringLiteral("Charge remaining")},
            {QStringLiteral("EstimatedRunTime"), QStringLiteral("Time remaining")},
            {QStringLiteral("DesignVoltage"), QStringLiteral("Design voltage")},
            {QStringLiteral("ChassisTypes"), QStringLiteral("Case type")},
            {QStringLiteral("DisplayName"), QStringLiteral("Display name")},
            {QStringLiteral("StartMode"), QStringLiteral("Startup type")},
            {QStringLiteral("PathName"), QStringLiteral("Path")},
            {QStringLiteral("WorkingSetSize"), QStringLiteral("Memory in use")},
            {QStringLiteral("ThreadCount"), QStringLiteral("Threads")},
            {QStringLiteral("DesignCapacity"), QStringLiteral("Design capacity")},
            {QStringLiteral("FullChargeCapacity"), QStringLiteral("Full charge capacity")}};
        return english.value(key, key);
    }
    static const QMap<QString, QString> labels = {
        {QStringLiteral("Name"), QString::fromUtf8("الاسم")},
        {QStringLiteral("Manufacturer"), QString::fromUtf8("الشركة المصنّعة")},
        {QStringLiteral("Vendor"), QString::fromUtf8("الشركة")},
        {QStringLiteral("Model"), QString::fromUtf8("الطراز")},
        {QStringLiteral("Version"), QString::fromUtf8("الإصدار")},
        {QStringLiteral("SystemType"), QString::fromUtf8("نوع النظام")},
        {QStringLiteral("UserName"), QString::fromUtf8("اسم المستخدم")},
        {QStringLiteral("Domain"), QString::fromUtf8("النطاق")},
        {QStringLiteral("Caption"), QString::fromUtf8("الوصف")},
        {QStringLiteral("TotalPhysicalMemory"), QString::fromUtf8("إجمالي الذاكرة")},
        {QStringLiteral("Capacity"), QString::fromUtf8("السعة")},
        {QStringLiteral("NumberOfLogicalProcessors"), QString::fromUtf8("المعالجات المنطقية")},
        {QStringLiteral("NumberOfCores"), QString::fromUtf8("عدد الأنوية")},
        {QStringLiteral("IdentifyingNumber"), QString::fromUtf8("رقم التعريف")},
        {QStringLiteral("SerialNumber"), QString::fromUtf8("الرقم التسلسلي")},
        {QStringLiteral("UUID"), QString::fromUtf8("المعرّف الثابت")},
        {QStringLiteral("BuildNumber"), QString::fromUtf8("رقم البناء")},
        {QStringLiteral("CSDVersion"), QString::fromUtf8("حزمة الخدمة")},
        {QStringLiteral("OSArchitecture"), QString::fromUtf8("معمارية النظام")},
        {QStringLiteral("InstallDate"), QString::fromUtf8("تاريخ التثبيت")},
        {QStringLiteral("LastBootUpTime"), QString::fromUtf8("آخر تشغيل")},
        {QStringLiteral("LocalDateTime"), QString::fromUtf8("التاريخ والوقت")},
        {QStringLiteral("Product"), QString::fromUtf8("المنتج")},
        {QStringLiteral("SMBIOSBIOSVersion"), QString::fromUtf8("إصدار BIOS")},
        {QStringLiteral("ReleaseDate"), QString::fromUtf8("تاريخ الإصدار")},
        {QStringLiteral("SocketDesignation"), QString::fromUtf8("مقبس المعالج")},
        {QStringLiteral("MaxClockSpeed"), QString::fromUtf8("أقصى تردد مُبلغ")},
        {QStringLiteral("CurrentClockSpeed"), QString::fromUtf8("التردد المُبلغ")},
        {QStringLiteral("ConfiguredClockSpeed"), QString::fromUtf8("تردد الذاكرة المضبوط")},
        {QStringLiteral("PartNumber"), QString::fromUtf8("رقم القطعة")},
        {QStringLiteral("BankLabel"), QString::fromUtf8("بنك الذاكرة")},
        {QStringLiteral("DeviceLocator"), QString::fromUtf8("مكان الشريحة")},
        {QStringLiteral("VideoProcessor"), QString::fromUtf8("معالج الرسوم")},
        {QStringLiteral("AdapterRAM"), QString::fromUtf8("ذاكرة الشاشة")},
        {QStringLiteral("DriverVersion"), QString::fromUtf8("إصدار التعريف")},
        {QStringLiteral("DriverDate"), QString::fromUtf8("تاريخ التعريف")},
        {QStringLiteral("PNPDeviceID"), QString::fromUtf8("معرّف الجهاز")},
        {QStringLiteral("CurrentHorizontalResolution"), QString::fromUtf8("العرض الحالي")},
        {QStringLiteral("CurrentVerticalResolution"), QString::fromUtf8("الارتفاع الحالي")},
        {QStringLiteral("CurrentRefreshRate"), QString::fromUtf8("معدل التحديث")},
        {QStringLiteral("MonitorManufacturer"), QString::fromUtf8("مصنّع الشاشة")},
        {QStringLiteral("MonitorType"), QString::fromUtf8("نوع الشاشة")},
        {QStringLiteral("ScreenWidth"), QString::fromUtf8("عرض الشاشة")},
        {QStringLiteral("ScreenHeight"), QString::fromUtf8("ارتفاع الشاشة")},
        {QStringLiteral("Status"), QString::fromUtf8("الحالة")},
        {QStringLiteral("InterfaceType"), QString::fromUtf8("نوع الاتصال")},
        {QStringLiteral("MediaType"), QString::fromUtf8("نوع الوسيط")},
        {QStringLiteral("Size"), QString::fromUtf8("الحجم")},
        {QStringLiteral("FirmwareRevision"), QString::fromUtf8("البرنامج الثابت")},
        {QStringLiteral("FreeSpace"), QString::fromUtf8("المساحة الحرة")},
        {QStringLiteral("VolumeName"), QString::fromUtf8("اسم القسم")},
        {QStringLiteral("FileSystem"), QString::fromUtf8("نظام الملفات")},
        {QStringLiteral("DriveType"), QString::fromUtf8("نوع القرص")},
        {QStringLiteral("Drive"), QString::fromUtf8("القرص")},
        {QStringLiteral("Description"), QString::fromUtf8("الوصف")},
        {QStringLiteral("MACAddress"), QString::fromUtf8("عنوان MAC")},
        {QStringLiteral("Speed"), QString::fromUtf8("السرعة المُبلغة")},
        {QStringLiteral("NetConnectionID"), QString::fromUtf8("اسم الاتصال")},
        {QStringLiteral("NetConnectionStatus"), QString::fromUtf8("حالة الاتصال المُبلغة")},
        {QStringLiteral("IPEnabled"), QString::fromUtf8("تفعيل IP")},
        {QStringLiteral("IPAddress"), QString::fromUtf8("عناوين IP")},
        {QStringLiteral("DefaultIPGateway"), QString::fromUtf8("البوابة الافتراضية")},
        {QStringLiteral("DHCPEnabled"), QString::fromUtf8("تفعيل DHCP")},
        {QStringLiteral("DNSServerSearchOrder"), QString::fromUtf8("خوادم DNS")},
        {QStringLiteral("DriverName"), QString::fromUtf8("اسم التعريف")},
        {QStringLiteral("PortName"), QString::fromUtf8("المنفذ")},
        {QStringLiteral("Default"), QString::fromUtf8("افتراضي")},
        {QStringLiteral("WorkOffline"), QString::fromUtf8("العمل دون اتصال")},
        {QStringLiteral("BatteryStatus"), QString::fromUtf8("حالة البطارية")},
        {QStringLiteral("EstimatedChargeRemaining"), QString::fromUtf8("الشحن المتبقي المُبلغ")},
        {QStringLiteral("EstimatedRunTime"), QString::fromUtf8("الوقت المتبقي المُبلغ")},
        {QStringLiteral("DesignVoltage"), QString::fromUtf8("الجهد التصميمي")},
        {QStringLiteral("ChassisTypes"), QString::fromUtf8("نوع الهيكل")}};
    return labels.value(key, key);
}
#ifdef Q_OS_WIN
struct Bstr
{
    BSTR value;
    explicit Bstr(const QString &s) : value(SysAllocString(reinterpret_cast<const OLECHAR *>(s.utf16()))) {}
    ~Bstr() { SysFreeString(value); }
};
template <class T> struct Com
{
    T *value = 0;
    ~Com()
    {
        if (value)
            value->Release();
    }
};
static QString variantText(VARIANT &v)
{
    if (v.vt == VT_EMPTY || v.vt == VT_NULL)
        return QString();
    if (v.vt & VT_ARRAY)
    {
        if (!v.parray || SafeArrayGetDim(v.parray) != 1)
            return QString();
        LONG first = 0, last = -1;
        SafeArrayGetLBound(v.parray, 1, &first);
        SafeArrayGetUBound(v.parray, 1, &last);
        QStringList values;
        for (LONG i = first; i <= last && i < first + 64; ++i)
        {
            const VARTYPE type = v.vt & VT_TYPEMASK;
            if (type == VT_BSTR)
            {
                BSTR text = 0;
                if (SUCCEEDED(SafeArrayGetElement(v.parray, &i, &text)) && text)
                {
                    values << QString::fromWCharArray(text);
                    SysFreeString(text);
                }
            }
            else if (type == VT_VARIANT)
            {
                VARIANT item;
                VariantInit(&item);
                if (SUCCEEDED(SafeArrayGetElement(v.parray, &i, &item)))
                    values << variantText(item);
                VariantClear(&item);
            }
            else if (type == VT_UI2)
            {
                USHORT item = 0;
                if (SUCCEEDED(SafeArrayGetElement(v.parray, &i, &item)))
                    values << QString::number(item);
            }
            else if (type == VT_I4 || type == VT_UI4)
            {
                LONG item = 0;
                if (SUCCEEDED(SafeArrayGetElement(v.parray, &i, &item)))
                    values << QString::number(item);
            }
        }
        return values.join(QStringLiteral(" · ")).left(4096);
    }
    if (v.vt == VT_BOOL)
        return v.boolVal ? QStringLiteral("True") : QStringLiteral("False");
    VARIANT text;
    VariantInit(&text);
    QString result;
    if (SUCCEEDED(VariantChangeType(&text, &v, 0, VT_BSTR)) && text.bstrVal)
        result = QString::fromWCharArray(text.bstrVal).left(4096);
    VariantClear(&text);
    return result;
}
// WMI counts graphics memory in 32 bits, so a card of 4 GB or more is reported wrongly or not at all.
// Its driver writes the real size in the registry.
static quint64 graphicsMemory(const QString &instance)
{
    auto open = [](const QString &path, HKEY *key)
    {
        return RegOpenKeyExW(HKEY_LOCAL_MACHINE, reinterpret_cast<LPCWSTR>(path.utf16()), 0, KEY_QUERY_VALUE, key) ==
               ERROR_SUCCESS;
    };
    HKEY key = 0;
    if (instance.isEmpty() || !open(QStringLiteral("SYSTEM\\CurrentControlSet\\Enum\\") + instance, &key))
        return 0;
    WCHAR driver[128] = {};
    DWORD size = sizeof(driver) - sizeof(WCHAR), type = 0;
    const LONG found = RegQueryValueExW(key, L"Driver", 0, &type, reinterpret_cast<BYTE *>(driver), &size);
    RegCloseKey(key);
    if (found != ERROR_SUCCESS || type != REG_SZ ||
        !open(QStringLiteral("SYSTEM\\CurrentControlSet\\Control\\Class\\") + QString::fromWCharArray(driver), &key))
        return 0;
    quint64 bytes = 0;
    size = sizeof(bytes);
    if (RegQueryValueExW(key, L"HardwareInformation.qwMemorySize", 0, &type, reinterpret_cast<BYTE *>(&bytes), &size) !=
            ERROR_SUCCESS || size != sizeof(bytes))
        bytes = 0;
    RegCloseKey(key);
    return bytes;
}
// Windows reports many facts as numbers of a list; this gives their meaning.
static QString codeMeaning(const QString &key, int code)
{
    struct Meaning { const char *key; int code; const char *text; };
    static const Meaning meanings[] = {
        {"DriveType", 2, "Removable disk"}, {"DriveType", 3, "Local disk"}, {"DriveType", 4, "Network drive"},
        {"DriveType", 5, "CD or DVD drive"}, {"DriveType", 6, "RAM disk"},
        {"NetConnectionStatus", 0, "Not connected"}, {"NetConnectionStatus", 1, "Connecting"},
        {"NetConnectionStatus", 2, "Connected"}, {"NetConnectionStatus", 3, "Disconnecting"},
        {"NetConnectionStatus", 4, "Adapter not present"}, {"NetConnectionStatus", 5, "Turned off"},
        {"NetConnectionStatus", 6, "Adapter fault"}, {"NetConnectionStatus", 7, "Not connected"},
        {"NetConnectionStatus", 8, "Signing in"}, {"NetConnectionStatus", 9, "Connected"},
        {"BatteryStatus", 1, "On battery"}, {"BatteryStatus", 2, "Plugged in"}, {"BatteryStatus", 3, "Fully charged"},
        {"BatteryStatus", 4, "Low"}, {"BatteryStatus", 5, "Very low"}, {"BatteryStatus", 6, "Charging"},
        {"BatteryStatus", 7, "Charging"}, {"BatteryStatus", 8, "Charging"}, {"BatteryStatus", 9, "Charging"},
        {"BatteryStatus", 11, "Partly charged"},
        {"ChassisTypes", 3, "Desktop computer"}, {"ChassisTypes", 4, "Desktop computer"},
        {"ChassisTypes", 6, "Desktop computer"}, {"ChassisTypes", 7, "Desktop computer"},
        {"ChassisTypes", 8, "Laptop"}, {"ChassisTypes", 9, "Laptop"}, {"ChassisTypes", 10, "Laptop"},
        {"ChassisTypes", 14, "Laptop"}, {"ChassisTypes", 13, "All-in-one computer"}, {"ChassisTypes", 30, "Tablet"},
        {"ChassisTypes", 31, "Laptop"}, {"ChassisTypes", 32, "Tablet"}, {"ChassisTypes", 35, "Mini computer"}};
    for (const Meaning &meaning : meanings)
        if (meaning.code == code && key == QLatin1String(meaning.key))
            return QString::fromLatin1(meaning.text);
    return QString();
}
static QString display(const QString &key, QString value, bool network = false)
{
    value = value.trimmed();
    bool number = false;
    const double amount = value.toDouble(&number);
    if (number)
    {
        const QString meaning = codeMeaning(key, int(qBound(-1.0, amount, 1000.0)));
        if (!meaning.isEmpty())
            return meaning;
        if (key == QStringLiteral("Speed"))
        {
            if (!network)
                return amount > 0 ? value + QStringLiteral(" MHz") : QString();
            // An adapter without a connection reports the largest number there is.
            if (amount <= 0 || amount > 1e13)
                return QString();
            return amount >= 1e9 ? QString::number(amount / 1e9, 'g', 3) + QStringLiteral(" Gbps")
                                 : QString::number(amount / 1e6, 'g', 4) + QStringLiteral(" Mbps");
        }
        if (key == QStringLiteral("EstimatedChargeRemaining"))
            return value + QLatin1Char('%');
        if (key == QStringLiteral("DesignVoltage"))
            return amount > 0 ? QString::number(amount / 1000, 'f', 1) + QStringLiteral(" V") : QString();
        // 71582788 minutes stands for "not known while plugged in".
        if (key == QStringLiteral("EstimatedRunTime"))
            return amount > 0 && amount < 6000
                       ? QStringLiteral("%1:%2").arg(int(amount) / 60).arg(int(amount) % 60, 2, 10, QLatin1Char('0'))
                       : QString();
        if (key == QStringLiteral("CurrentHorizontalResolution") || key == QStringLiteral("CurrentVerticalResolution"))
            return value + QStringLiteral(" px");
    }
    if (value == QStringLiteral("GenuineIntel"))
        return QStringLiteral("Intel");
    if (value == QStringLiteral("AuthenticAMD"))
        return QStringLiteral("AMD");
    if (key == QStringLiteral("WorkingSetSize"))
    {
        bool ok = false;
        const double size = value.toDouble(&ok);
        if (ok)
            return QStringLiteral("%1 MB").arg(size / 1048576, 0, 'f', 1);
    }
    if ((key.contains(QStringLiteral("Date")) || key == QStringLiteral("LastBootUpTime")) &&
        value.size() >= 14)
    {
        const auto date = QDateTime::fromString(value.left(14), QStringLiteral("yyyyMMddHHmmss"));
        if (date.isValid())
            return date.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    }
    const QStringList bytes = QStringList() << QStringLiteral("TotalPhysicalMemory")
                                            << QStringLiteral("Capacity") << QStringLiteral("AdapterRAM")
                                            << QStringLiteral("Size") << QStringLiteral("FreeSpace");
    if (bytes.contains(key))
    {
        bool ok = false;
        const double size = value.toDouble(&ok);
        if (ok && size > 0)
            return QStringLiteral("%1 GB").arg(size / 1024 / 1024 / 1024, 0, 'f', 2);
        if (key == QStringLiteral("AdapterRAM"))
            return QString();
    }
    if (key == QStringLiteral("CurrentClockSpeed") || key == QStringLiteral("MaxClockSpeed") ||
        key == QStringLiteral("ConfiguredClockSpeed"))
        return value + QStringLiteral(" MHz");
    if (key == QStringLiteral("CurrentRefreshRate") && value.toInt() > 1)
        return value + QStringLiteral(" Hz");
    return value;
}
static QJsonObject readSystemErrors()
{
    QJsonObject result;
    QJsonArray errors;
    HANDLE log = OpenEventLogW(0, L"System");
    if (!log)
    {
        result.insert(QStringLiteral("error"), int(GetLastError()));
        return result;
    }
    struct CloseLog
    {
        HANDLE value;
        ~CloseLog() { CloseEventLog(value); }
    } closed{log};
    QByteArray data(65536, 0);
    const qint64 now = QDateTime::currentDateTimeUtc().toMSecsSinceEpoch() / 1000;
    int day = 0, week = 0, readBytes = 0;
    bool finished = false;
    while (readBytes < 8 * 1024 * 1024 && !finished)
    {
        DWORD actual = 0, needed = 0;
        if (!ReadEventLogW(log, EVENTLOG_BACKWARDS_READ | EVENTLOG_SEQUENTIAL_READ, 0, data.data(),
                           data.size(), &actual, &needed))
            break;
        readBytes += actual;
        DWORD offset = 0;
        while (offset + sizeof(EVENTLOGRECORD) <= actual)
        {
            const auto record = reinterpret_cast<const EVENTLOGRECORD *>(data.constData() + offset);
            if (record->Length < sizeof(EVENTLOGRECORD) || record->Length > actual - offset)
            {
                finished = true;
                break;
            }
            if (qint64(record->TimeGenerated) < now - 7 * 86400)
            {
                finished = true;
                break;
            }
            if (record->EventType == EVENTLOG_ERROR_TYPE)
            {
                ++week;
                if (qint64(record->TimeGenerated) >= now - 86400)
                    ++day;
                if (errors.size() < 30)
                {
                    QJsonObject item;
                    const WCHAR *source = reinterpret_cast<const WCHAR *>(
                        reinterpret_cast<const char *>(record) + sizeof(EVENTLOGRECORD));
                    int count = 0, limit = (record->Length - sizeof(EVENTLOGRECORD)) / sizeof(WCHAR);
                    while (count < limit && source[count])
                        ++count;
                    item.insert(QStringLiteral("source"), QString::fromWCharArray(source, count));
                    item.insert(QStringLiteral("eventId"), int(record->EventID & 0xffff));
                    item.insert(QStringLiteral("time"),
                                QDateTime::fromMSecsSinceEpoch(qint64(record->TimeGenerated) * 1000)
                                    .toString(Qt::ISODate));
                    errors.append(item);
                }
            }
            offset += record->Length;
        }
    }
    result.insert(QStringLiteral("last24Hours"), day);
    result.insert(QStringLiteral("last7Days"), week);
    result.insert(QStringLiteral("boundedRead"), !finished);
    result.insert(QStringLiteral("errors"), errors);
    return result;
}
static QJsonObject securityQuery(IWbemLocator *locator, const QString &space, const QString &klass,
                                 const QStringList &fields)
{
    QJsonObject result;
    QJsonArray rows;
    Com<IWbemServices> service;
    Bstr root(space);
    HRESULT status =
        locator->ConnectServer(root.value, 0, 0, 0, WBEM_FLAG_CONNECT_USE_MAX_WAIT, 0, 0, &service.value);
    if (SUCCEEDED(status))
    {
        CoSetProxyBlanket(service.value, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, 0, RPC_C_AUTHN_LEVEL_CALL,
                          RPC_C_IMP_LEVEL_IMPERSONATE, 0, EOAC_NONE);
        Bstr language(QStringLiteral("WQL"));
        Bstr query(QStringLiteral("SELECT %1 FROM %2").arg(fields.join(QLatin1Char(',')), klass));
        Com<IEnumWbemClassObject> enumeration;
        status = service.value->ExecQuery(language.value, query.value,
                                          WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, 0,
                                          &enumeration.value);
        if (SUCCEEDED(status))
        {
            QElapsedTimer limit;
            limit.start();
            while (rows.size() < 32 && limit.elapsed() < 1500)
            {
                Com<IWbemClassObject> item;
                ULONG returned = 0;
                status = enumeration.value->Next(400, 1, &item.value, &returned);
                if (status == WBEM_S_TIMEDOUT || FAILED(status) || !returned)
                    break;
                QJsonObject values;
                for (const auto &field : fields)
                {
                    VARIANT value;
                    VariantInit(&value);
                    if (SUCCEEDED(item.value->Get(reinterpret_cast<LPCWSTR>(field.utf16()), 0, &value, 0, 0)))
                    {
                        if (value.vt == VT_BOOL)
                            values.insert(field, value.boolVal != VARIANT_FALSE);
                        else if (value.vt != VT_EMPTY && value.vt != VT_NULL)
                            values.insert(field, variantText(value));
                    }
                    VariantClear(&value);
                }
                rows.append(values);
            }
        }
    }
    result.insert(QStringLiteral("available"), !rows.isEmpty());
    result.insert(QStringLiteral("status"),
                  QStringLiteral("0x%1").arg(quint32(status), 8, 16, QLatin1Char('0')));
    result.insert(QStringLiteral("items"), rows);
    return result;
}
static QJsonObject readSecurity(IWbemLocator *locator, bool allowWmi)
{
    QJsonObject result;
    if (allowWmi)
    {
        result.insert(QStringLiteral("defender"),
                      securityQuery(locator, QStringLiteral("ROOT\\Microsoft\\Windows\\Defender"),
                                    QStringLiteral("MSFT_MpComputerStatus"),
                                    QStringList() << QStringLiteral("AntivirusEnabled")
                                                  << QStringLiteral("RealTimeProtectionEnabled")
                                                  << QStringLiteral("AntivirusSignatureLastUpdated")
                                                  << QStringLiteral("QuickScanEndTime")));
        result.insert(QStringLiteral("antivirus"),
                      securityQuery(locator, QStringLiteral("ROOT\\SecurityCenter2"),
                                    QStringLiteral("AntiVirusProduct"),
                                    QStringList() << QStringLiteral("displayName")));
    }
    CLSID policyClass = {};
    Com<IDispatch> policy;
    if (SUCCEEDED(
            CLSIDFromString(const_cast<LPOLESTR>(L"{E2B3C97F-6AE1-41AC-817A-F6F92166D7DD}"), &policyClass)) &&
        SUCCEEDED(CoCreateInstance(policyClass, 0, CLSCTX_INPROC_SERVER, IID_IDispatch,
                                   reinterpret_cast<void **>(&policy.value))))
    {
        LPOLESTR name = const_cast<LPOLESTR>(L"FirewallEnabled");
        DISPID id = 0;
        if (SUCCEEDED(policy.value->GetIDsOfNames(IID_NULL, &name, 1, LOCALE_SYSTEM_DEFAULT, &id)))
            for (int profile : {1, 2, 4})
            {
                VARIANT argument, value;
                VariantInit(&argument);
                VariantInit(&value);
                argument.vt = VT_I4;
                argument.lVal = profile;
                DISPPARAMS arguments = {&argument, 0, 1, 0};
                if (SUCCEEDED(policy.value->Invoke(id, IID_NULL, LOCALE_SYSTEM_DEFAULT, DISPATCH_PROPERTYGET,
                                                   &arguments, &value, 0, 0)) &&
                    value.vt == VT_BOOL)
                    result.insert(QStringLiteral("firewall%1").arg(profile), value.boolVal != VARIANT_FALSE);
                VariantClear(&value);
            }
    }
    QSettings uac(
        QStringLiteral("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System"),
        QSettings::NativeFormat);
    if (uac.contains(QStringLiteral("EnableLUA")))
        result.insert(QStringLiteral("uacConfigured"), uac.value(QStringLiteral("EnableLUA")).toUInt() != 0);
    QSettings boot(
        QStringLiteral("HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\SecureBoot\\State"),
        QSettings::NativeFormat);
    if (boot.contains(QStringLiteral("UEFISecureBootEnabled")))
        result.insert(QStringLiteral("secureBoot"),
                      boot.value(QStringLiteral("UEFISecureBootEnabled")).toUInt() != 0);
    result.insert(QStringLiteral("readOnly"), true);
    return result;
}
// One connection to WMI, for the thread that makes it.
struct Wmi
{
    struct Apartment
    {
        const HRESULT status;
        Apartment() : status(CoInitializeEx(0, COINIT_MULTITHREADED)) {}
        ~Apartment()
        {
            if (SUCCEEDED(status))
                CoUninitialize();
        }
    } apartment;
    Com<IWbemLocator> locator;
    Com<IWbemServices> service;
    bool connect()
    {
        const CLSID locatorClass = {0x4590f811, 0x1d3a, 0x11d0, {0x89, 0x1f, 0x00, 0xaa, 0x00, 0x4b, 0x2e, 0x24}};
        if (FAILED(apartment.status) || FAILED(CoCreateInstance(locatorClass, 0, CLSCTX_INPROC_SERVER, IID_IWbemLocator,
                                                                reinterpret_cast<void **>(&locator.value))))
            return false;
        Bstr root(QStringLiteral("ROOT\\CIMV2"));
        if (FAILED(locator.value->ConnectServer(root.value, 0, 0, 0, WBEM_FLAG_CONNECT_USE_MAX_WAIT, 0, 0,
                                                &service.value)))
            return false;
        CoSetProxyBlanket(service.value, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, 0, RPC_C_AUTHN_LEVEL_CALL,
                          RPC_C_IMP_LEVEL_IMPERSONATE, 0, EOAC_NONE);
        return true;
    }
};
static QJsonObject readSection(const Query &query, const QElapsedTimer &total)
{
    const QString klass = QString::fromLatin1(query.klass);
    // Asking these classes for every property can take seconds. An old Windows lacks some of the
    // names, and one missing name rejects the whole query; then everything is asked for.
    static const char *slowClasses[] = {"Win32_VideoController", "Win32_OperatingSystem", "Win32_Processor", "Win32_Service",
                                        "Win32_Process", "Win32_NetworkAdapter", "Win32_Printer"};
    bool named = false;
    for (const char *slow : slowClasses)
        named = named || qstrcmp(slow, query.klass) == 0;
    QJsonObject section;
    QJsonArray items;
    HRESULT status = E_FAIL;
    Wmi wmi;
    for (int pass = named ? 0 : 1; pass < 2 && items.isEmpty(); ++pass)
    {
        if (!wmi.service.value && !wmi.connect())
            break;
        Bstr language(QStringLiteral("WQL")),
            command(QStringLiteral("SELECT %1 FROM %2").arg(pass ? QStringLiteral("*") : QString::fromLatin1(query.fields), klass));
        Com<IEnumWbemClassObject> enumerator;
        status = wmi.service.value->ExecQuery(language.value, command.value,
                                              WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, 0, &enumerator.value);
        if (FAILED(status))
            continue;
        QElapsedTimer clock;
        clock.start();
        HRESULT next = WBEM_S_NO_ERROR;
        while (clock.elapsed() < 6000 && total.elapsed() < 14000 && items.size() < 1024)
        {
            Com<IWbemClassObject> item;
            ULONG returned = 0;
            next = enumerator.value->Next(200, 1, &item.value, &returned);
            section.insert(QStringLiteral("nextStatus"),
                           QStringLiteral("0x%1").arg(static_cast<quint32>(next), 8, 16, QLatin1Char('0')));
            if (next == WBEM_S_TIMEDOUT)
                continue;
            if (FAILED(next) || returned == 0)
                break;
            QJsonObject values;
            for (const QString &property : QString::fromLatin1(query.fields).split(QLatin1Char(',')))
            {
                VARIANT v;
                VariantInit(&v);
                if (SUCCEEDED(item.value->Get(reinterpret_cast<LPCWSTR>(property.utf16()), 0, &v, 0, 0)))
                {
                    const QString text =
                        display(property, variantText(v), klass == QStringLiteral("Win32_NetworkAdapter"));
                    if (!text.isEmpty())
                        values.insert(property, text);
                }
                VariantClear(&v);
            }
            if (klass == QStringLiteral("Win32_VideoController"))
            {
                const quint64 bytes = graphicsMemory(values.value(QStringLiteral("PNPDeviceID")).toString());
                if (bytes)
                    values.insert(QStringLiteral("AdapterRAM"),
                                  QStringLiteral("%1 GB").arg(bytes / 1073741824.0, 0, 'f', 2));
            }
            if (!values.isEmpty())
                items.append(values);
        }
        // An empty answer is an answer; only a refused query is asked again.
        if (SUCCEEDED(next))
            break;
    }
    section.insert(QStringLiteral("name"), QString::fromLatin1(query.section));
    section.insert(QStringLiteral("arabic"), QString::fromUtf8(query.arabic));
    section.insert(QStringLiteral("class"), klass);
    section.insert(QStringLiteral("queryStatus"),
                   QStringLiteral("0x%1").arg(static_cast<quint32>(status), 8, 16, QLatin1Char('0')));
    section.insert(QStringLiteral("truncated"), items.size() >= 1024);
    section.insert(QStringLiteral("items"), items);
    section.insert(QStringLiteral("available"), !items.isEmpty());
    return section;
}
class Task : public QRunnable
{
    std::function<void()> work;

  public:
    explicit Task(const std::function<void()> &what) : work(what) {}
    void run() Q_DECL_OVERRIDE { work(); }
};
static QJsonObject collect()
{
    Wmi::Apartment apartment;
    if (FAILED(apartment.status))
        throw std::runtime_error("WMI COM initialization failed.");
    CoInitializeSecurity(0, -1, 0, 0, RPC_C_AUTHN_LEVEL_DEFAULT, RPC_C_IMP_LEVEL_IMPERSONATE, 0, EOAC_NONE,
                         0);
    {
        Wmi probe;
        if (!probe.connect())
            throw std::runtime_error("Windows WMI service is unavailable.");
    }
    QElapsedTimer total;
    total.start();
    // Windows answers most questions at once but needs up to a second for a few, so they are asked together.
    enum { Count = sizeof(queries) / sizeof(queries[0]) };
    QVector<QJsonObject> parts(Count);
    QJsonObject events, security;
    QJsonObject *into = parts.data();
    QThreadPool pool;
    pool.setMaxThreadCount(6);
    pool.start(new Task(
        [&]()
        {
            Wmi wmi;
            if (wmi.connect())
                security = readSecurity(wmi.locator.value, true);
        }));
    // The slow ones start first.
    for (const char *early : {"Win32_Processor", "Win32_VideoController", "Win32_Service", ""})
        for (int i = 0; i < Count; ++i)
        {
            const bool slow = qstrcmp(queries[i].klass, "Win32_Processor") == 0 ||
                              qstrcmp(queries[i].klass, "Win32_VideoController") == 0 ||
                              qstrcmp(queries[i].klass, "Win32_Service") == 0;
            if (*early ? qstrcmp(queries[i].klass, early) == 0 : !slow)
                pool.start(new Task([into, i, &total]() { into[i] = readSection(queries[i], total); }));
        }
    pool.start(new Task([&]() { events = readSystemErrors(); }));
    pool.waitForDone();
    QJsonArray sections;
    for (const QJsonObject &part : parts)
        sections.append(part);
    QJsonObject result;
    result.insert(QStringLiteral("format"), QStringLiteral("DriverPackModernHardwareReport"));
    result.insert(QStringLiteral("sections"), sections);
    result.insert(QStringLiteral("expectedSections"), int(sizeof(queries) / sizeof(queries[0])));
    bool complete = sections.size() == int(sizeof(queries) / sizeof(queries[0]));
    for (const auto &entry : sections)
    {
        const auto section = entry.toObject();
        const QString query = section.value(QStringLiteral("queryStatus")).toString(),
                      next = section.value(QStringLiteral("nextStatus")).toString();
        if (section.value(QStringLiteral("truncated")).toBool() || query != QStringLiteral("0x00000000") ||
            (next != QStringLiteral("0x00000000") && next != QStringLiteral("0x00000001")))
            complete = false;
    }
    result.insert(QStringLiteral("complete"), complete);
    result.insert(QStringLiteral("eventLog"), events);
    result.insert(QStringLiteral("security"), security);
    result.insert(QStringLiteral("readOnly"), true);
    result.insert(QStringLiteral("milliseconds"), static_cast<double>(total.elapsed()));
    result.insert(
        QStringLiteral("temperature"),
        QStringLiteral(
            "No raw sensor driver was loaded. Temperature requires an existing compatible sensor provider."));
    return result;
}
#endif
} // namespace
QString hardwarePropertyLabel(const QString &key, bool arabic) { return propertyLabel(key, arabic); }
QStringList hardwareFields(const QString &klass)
{
    for (const Query &query : queries)
        if (klass == QLatin1String(query.klass))
            return QString::fromLatin1(query.fields).split(QLatin1Char(','));
    return QStringList();
}
int runHardwareReport(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    try
    {
        const QStringList args = app.arguments();
        const QString output = args.value(args.indexOf(QStringLiteral("--hardware-report")) + 1);
        if (output.isEmpty())
            throw std::runtime_error("Output path required.");
#ifdef Q_OS_WIN
        const QJsonObject report = collect();
        QSaveFile file(output);
        const QByteArray bytes = QJsonDocument(report).toJson();
        if (bytes.size() > 2 * 1024 * 1024 || !file.open(QIODevice::WriteOnly) ||
            file.write(bytes) != bytes.size() || !file.commit())
            throw std::runtime_error("Cannot save the bounded local hardware report.");
        return 0;
#else
        throw std::runtime_error("Windows WMI is required.");
#endif
    }
    catch (const std::exception &e)
    {
        fprintf(stderr, "Hardware diagnostics: %s\n", e.what());
        return 1;
    }
}
void HardwareWorker::run()
{
    result = QJsonObject();
    error.clear();
    QTemporaryDir temp;
    if (!temp.isValid())
    {
        error = QStringLiteral("Cannot create a local diagnostic workspace.");
        return;
    }
    const QString output = QDir(temp.path()).filePath(QStringLiteral("hardware.json"));
    QProcess process;
    process.start(QCoreApplication::applicationFilePath(),
                  QStringList() << QStringLiteral("--hardware-report") << output);
    if (!process.waitForStarted(1000))
    {
        error = QStringLiteral("Cannot start read-only hardware diagnostics.");
        return;
    }
    QElapsedTimer limit;
    limit.start();
    while (!process.waitForFinished(100))
    {
        if (stop.load() || limit.elapsed() > 18000)
        {
            process.kill();
            process.waitForFinished(1000);
            error = stop.load() ? QStringLiteral("Hardware diagnostics cancelled.")
                                : QStringLiteral("WMI timed out. The interface remains available.");
            return;
        }
    }
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0)
    {
        error = QString::fromUtf8(process.readAllStandardError()).left(2048);
        return;
    }
    QFile file(output);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 2 * 1024 * 1024)
    {
        error = QStringLiteral("Invalid hardware report.");
        return;
    }
    result = QJsonDocument::fromJson(file.readAll()).object();
    if (result.value(QStringLiteral("format")).toString() != QStringLiteral("DriverPackModernHardwareReport"))
    {
        result = QJsonObject();
        error = QStringLiteral("Unsupported hardware report format.");
    }
}
