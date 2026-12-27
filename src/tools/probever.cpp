#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>
#include <cstdio>
#include <string>
#include <vector>

#include "../common/store.h"
#include "../common/smbios_builder.h"

namespace {

std::wstring reg_read_sz(HKEY root, const wchar_t* sub, const wchar_t* name) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ, &hk) != ERROR_SUCCESS) return L"";
    wchar_t buf[512]{};
    DWORD cb = sizeof(buf) - sizeof(wchar_t), type = 0;
    LONG rc = RegQueryValueExW(hk, name, nullptr, &type, reinterpret_cast<BYTE*>(buf), &cb);
    RegCloseKey(hk);
    if (rc != ERROR_SUCCESS || (type != REG_SZ && type != REG_EXPAND_SZ)) return L"";
    return std::wstring(buf);
}

DWORD reg_read_dw(HKEY root, const wchar_t* sub, const wchar_t* name, DWORD def = 0) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, sub, 0, KEY_READ, &hk) != ERROR_SUCCESS) return def;
    DWORD val = def, cb = sizeof(val), type = 0;
    if (RegQueryValueExW(hk, name, nullptr, &type, reinterpret_cast<BYTE*>(&val), &cb) != ERROR_SUCCESS || type != REG_DWORD)
        val = def;
    RegCloseKey(hk);
    return val;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    bool kv = false;
    for (int i = 1; i < argc; ++i) {
        if (wcscmp(argv[i], L"--kv") == 0) kv = true;
    }

    // 1. OS Version APIs
    OSVERSIONINFOEXW rtlVer{};
    rtlVer.dwOSVersionInfoSize = sizeof(rtlVer);
    typedef LONG (NTAPI* PFN_RtlGetVersion)(PRTL_OSVERSIONINFOW);
    auto pRtlGetVersion = (PFN_RtlGetVersion)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetVersion");
    if (pRtlGetVersion) pRtlGetVersion(reinterpret_cast<PRTL_OSVERSIONINFOW>(&rtlVer));

    DWORD prodInfo = 0;
    GetProductInfo(rtlVer.dwMajorVersion, rtlVer.dwMinorVersion, rtlVer.wServicePackMajor, rtlVer.wServicePackMinor, &prodInfo);

    std::wstring regProdName = reg_read_sz(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"ProductName");
    std::wstring regEdition  = reg_read_sz(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"EditionID");
    std::wstring regDisplay  = reg_read_sz(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"DisplayVersion");
    std::wstring regBuild    = reg_read_sz(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"CurrentBuildNumber");
    DWORD regUbr             = reg_read_dw(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", L"UBR", 0);

    // 2. SMBIOS ('RSMB')
    sh::SmbiosSummary smbios{};
    UINT smSize = GetSystemFirmwareTable(0x52534D42 /*RSMB*/, 0, nullptr, 0);
    if (smSize > 0 && smSize < 4 * 1024 * 1024) {
        std::vector<uint8_t> buf(smSize);
        if (GetSystemFirmwareTable(0x52534D42, 0, buf.data(), smSize) == smSize) {
            smbios = sh::parse_raw_smbios_table(buf.data(), buf.size());
        }
    }

    // 3. Hardware / BIOS / OEM Registry
    std::wstring regMfg     = reg_read_sz(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"SystemManufacturer");
    std::wstring regModel   = reg_read_sz(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"SystemProductName");
    std::wstring regBoard   = reg_read_sz(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BaseBoardProduct");
    std::wstring regBiosVer = reg_read_sz(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\BIOS", L"BIOSVersion");
    std::wstring regCpu     = reg_read_sz(HKEY_LOCAL_MACHINE, L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString");
    std::wstring regMachId  = reg_read_sz(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Cryptography", L"MachineGuid");

    // 4. Hostname
    wchar_t host[256]{};
    DWORD hostLen = 256;
    GetComputerNameExW(ComputerNameDnsHostname, host, &hostLen);

    // 5. First MAC address
    std::string macStr = "(none)";
    ULONG aaLen = 16384;
    std::vector<uint8_t> aaBuf(aaLen);
    if (GetAdaptersAddresses(AF_UNSPEC, 0, nullptr, reinterpret_cast<PIP_ADAPTER_ADDRESSES>(aaBuf.data()), &aaLen) == NO_ERROR) {
        for (auto* a = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(aaBuf.data()); a; a = a->Next) {
            if (a->PhysicalAddressLength == 6) {
                macStr = sh::format_mac_string(a->PhysicalAddress, ':');
                break;
            }
        }
    }

    // 6. Display adapter
    DISPLAY_DEVICEW dd{};
    dd.cb = sizeof(dd);
    std::wstring gpuStr = L"(none)";
    if (EnumDisplayDevicesW(nullptr, 0, &dd, 0)) {
        gpuStr = dd.DeviceString;
    }

    if (kv) {
        wprintf(L"os.version=%lu.%lu.%lu\n", (unsigned long)rtlVer.dwMajorVersion, (unsigned long)rtlVer.dwMinorVersion, (unsigned long)rtlVer.dwBuildNumber);
        wprintf(L"os.productType=%u\n", (unsigned)rtlVer.wProductType);
        wprintf(L"os.productInfo=%lu\n", (unsigned long)prodInfo);
        wprintf(L"os.productName=%ls\n", regProdName.c_str());
        wprintf(L"os.edition=%ls\n", regEdition.c_str());
        wprintf(L"os.displayVersion=%ls\n", regDisplay.c_str());
        wprintf(L"os.ubr=%lu\n", (unsigned long)regUbr);
        wprintf(L"device.smbios.manufacturer=%hs\n", smbios.sysManufacturer.c_str());
        wprintf(L"device.smbios.product=%hs\n", smbios.sysProduct.c_str());
        wprintf(L"device.smbios.serial=%hs\n", smbios.sysSerial.c_str());
        wprintf(L"device.smbios.uuid=%hs\n", smbios.sysUuid.c_str());
        wprintf(L"device.smbios.board=%hs / %hs\n", smbios.boardManufacturer.c_str(), smbios.boardProduct.c_str());
        wprintf(L"device.smbios.bios=%hs %hs (%hs)\n", smbios.biosVendor.c_str(), smbios.biosVersion.c_str(), smbios.biosReleaseDate.c_str());
        wprintf(L"device.reg.manufacturer=%ls\n", regMfg.c_str());
        wprintf(L"device.reg.model=%ls\n", regModel.c_str());
        wprintf(L"device.reg.board=%ls\n", regBoard.c_str());
        wprintf(L"device.reg.bios=%ls\n", regBiosVer.c_str());
        wprintf(L"device.reg.cpu=%ls\n", regCpu.c_str());
        wprintf(L"device.reg.machineGuid=%ls\n", regMachId.c_str());
        wprintf(L"device.hostname=%ls\n", host);
        wprintf(L"device.mac=%hs\n", macStr.c_str());
        wprintf(L"device.gpu=%ls\n", gpuStr.c_str());
    } else {
        wprintf(L"=== StarHide Live Identity Probe ===\n");
        wprintf(L"[OS Identity]\n");
        wprintf(L"  RtlGetVersion  : %lu.%lu.%lu (Platform=%lu, Type=%u, Suite=0x%X, SP=%u.%u)\n",
                (unsigned long)rtlVer.dwMajorVersion, (unsigned long)rtlVer.dwMinorVersion,
                (unsigned long)rtlVer.dwBuildNumber, (unsigned long)rtlVer.dwPlatformId,
                (unsigned)rtlVer.wProductType, (unsigned)rtlVer.wSuiteMask,
                (unsigned)rtlVer.wServicePackMajor, (unsigned)rtlVer.wServicePackMinor);
        wprintf(L"  GetProductInfo : 0x%lX (%lu)\n", (unsigned long)prodInfo, (unsigned long)prodInfo);
        wprintf(L"  Registry OS    : %ls | Edition=%ls | Display=%ls | Build=%ls.%lu\n",
                regProdName.c_str(), regEdition.c_str(), regDisplay.c_str(), regBuild.c_str(), (unsigned long)regUbr);
        wprintf(L"\n[Device & Manufacturer Identity]\n");
        wprintf(L"  SMBIOS System  : %hs | %hs (v%hs)\n",
                smbios.sysManufacturer.c_str(), smbios.sysProduct.c_str(), smbios.sysVersion.c_str());
        wprintf(L"  SMBIOS Serial  : %hs | UUID: %hs\n", smbios.sysSerial.c_str(), smbios.sysUuid.c_str());
        wprintf(L"  SMBIOS SKU/Fam : %hs | %hs\n", smbios.sysSku.c_str(), smbios.sysFamily.c_str());
        wprintf(L"  SMBIOS Board   : %hs | %hs (SN: %hs)\n",
                smbios.boardManufacturer.c_str(), smbios.boardProduct.c_str(), smbios.boardSerial.c_str());
        wprintf(L"  SMBIOS BIOS    : %hs | %hs (%hs)\n",
                smbios.biosVendor.c_str(), smbios.biosVersion.c_str(), smbios.biosReleaseDate.c_str());
        wprintf(L"  SMBIOS Chassis : %hs (Type=%u)\n", smbios.chassisManufacturer.c_str(), (unsigned)smbios.chassisType);
        wprintf(L"  Registry BIOS  : %ls | %ls | Board=%ls | BIOS=%ls\n",
                regMfg.c_str(), regModel.c_str(), regBoard.c_str(), regBiosVer.c_str());
        wprintf(L"  Processor      : %ls\n", regCpu.c_str());
        wprintf(L"  MachineGuid    : %ls\n", regMachId.c_str());
        wprintf(L"  Hostname       : %ls\n", host);
        wprintf(L"  Primary MAC    : %hs\n", macStr.c_str());
        wprintf(L"  Primary GPU    : %ls\n", gpuStr.c_str());
    }
    return 0;
}
