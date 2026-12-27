#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <windows.h>
#include <winternl.h>
#include <iphlpapi.h>
#include <wbemidl.h>
#include <oleauto.h>
#include <setupapi.h>

#include "../common/store.h"
#include "../common/smbios_builder.h"
#include "../hook/minihook.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

// NTSTATUS helpers
#ifndef STATUS_SUCCESS
#define STATUS_SUCCESS ((NTSTATUS)0x00000000L)
#endif
#ifndef STATUS_BUFFER_OVERFLOW
#define STATUS_BUFFER_OVERFLOW ((NTSTATUS)0x80000005L)
#endif
#ifndef STATUS_BUFFER_TOO_SMALL
#define STATUS_BUFFER_TOO_SMALL ((NTSTATUS)0xC0000023L)
#endif

// Key value information classes
enum {
    SH_KeyValueBasicInformation = 0,
    SH_KeyValueFullInformation = 1,
    SH_KeyValuePartialInformation = 2,
    SH_KeyValuePartialInformationAlign64 = 4
};

struct SH_KEY_VALUE_FULL_INFORMATION {
    ULONG TitleIndex;
    ULONG Type;
    ULONG DataOffset;
    ULONG DataLength;
    ULONG NameLength;
    WCHAR Name[1];
};

struct SH_KEY_VALUE_PARTIAL_INFORMATION {
    ULONG TitleIndex;
    ULONG Type;
    ULONG DataLength;
    UCHAR Data[1];
};

struct SH_KEY_VALUE_PARTIAL_INFORMATION_ALIGN64 {
    ULONG Type;
    ULONG DataLength;
    UCHAR Data[1];
};

struct SH_OBJECT_NAME_INFORMATION {
    UNICODE_STRING Name;
};

// SystemFirmwareTableInformation (class 76 / 0x4C)
enum { SH_SystemFirmwareTableInformation = 76 };

struct SH_SYSTEM_FIRMWARE_TABLE_INFORMATION {
    ULONG ProviderSignature;
    ULONG Action; // 0 = Enumerate, 1 = Get
    ULONG TableID;
    ULONG TableBufferLength;
    UCHAR TableBuffer[1];
};

// Global state for this injected process
sh::Store g_store;
sh::ResolvedSpoof g_spoof;
std::vector<uint8_t> g_smbiosBlob;
bool g_debug = false;
wchar_t g_logPath[MAX_PATH]{};
HMODULE g_selfMod = nullptr;
volatile LONG g_shuttingDown = 0;

// Thread-local reentrancy guard so our own queries don't recurse
thread_local int tl_inHook = 0;

void dbg_log(const char* fmt, ...) {
    if (!g_debug || !g_logPath[0]) return;
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    int n = std::vsnprintf(buf, sizeof(buf) - 2, fmt, ap);
    va_end(ap);
    if (n <= 0) return;
    buf[n++] = '\r';
    buf[n++] = '\n';
    HANDLE h = CreateFileW(g_logPath, FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD w = 0;
        WriteFile(h, buf, (DWORD)n, &w, nullptr);
        CloseHandle(h);
    }
}

std::wstring to_upper_w(const std::wstring& s) {
    std::wstring r = s;
    for (auto& c : r) {
        if (c >= L'a' && c <= L'z') c = (wchar_t)(c - L'a' + L'A');
    }
    return r;
}

// =========================================================================
// Original function pointers
// =========================================================================
typedef NTSTATUS (NTAPI* PFN_RtlGetVersion)(PRTL_OSVERSIONINFOW);
typedef VOID     (NTAPI* PFN_RtlGetNtVersionNumbers)(PULONG, PULONG, PULONG);
typedef NTSTATUS (NTAPI* PFN_RtlVerifyVersionInfo)(PRTL_OSVERSIONINFOEXW, ULONG, ULONGLONG);
typedef ULONG    (NTAPI* PFN_RtlGetSuiteMask)(VOID);
typedef NTSTATUS (NTAPI* PFN_NtQueryValueKey)(HANDLE, PUNICODE_STRING, ULONG, PVOID, ULONG, PULONG);
typedef NTSTATUS (NTAPI* PFN_NtQueryObject)(HANDLE, ULONG, PVOID, ULONG, PULONG);
typedef NTSTATUS (NTAPI* PFN_NtQuerySystemInformation)(ULONG, PVOID, ULONG, PULONG);

typedef DWORD    (WINAPI* PFN_GetVersion)(VOID);
typedef BOOL     (WINAPI* PFN_GetVersionExW)(LPOSVERSIONINFOW);
typedef BOOL     (WINAPI* PFN_GetVersionExA)(LPOSVERSIONINFOA);
typedef BOOL     (WINAPI* PFN_VerifyVersionInfoW)(LPOSVERSIONINFOEXW, DWORD, DWORDLONG);
typedef BOOL     (WINAPI* PFN_VerifyVersionInfoA)(LPOSVERSIONINFOEXA, DWORD, DWORDLONG);
typedef BOOL     (WINAPI* PFN_GetProductInfo)(DWORD, DWORD, DWORD, DWORD, PDWORD);
typedef int      (WINAPI* PFN_GetSystemMetrics)(int);

typedef UINT     (WINAPI* PFN_GetSystemFirmwareTable)(DWORD, DWORD, PVOID, DWORD);
typedef BOOL     (WINAPI* PFN_GetComputerNameW)(LPWSTR, LPDWORD);
typedef BOOL     (WINAPI* PFN_GetComputerNameA)(LPSTR, LPDWORD);
typedef BOOL     (WINAPI* PFN_GetComputerNameExW)(COMPUTER_NAME_FORMAT, LPWSTR, LPDWORD);
typedef BOOL     (WINAPI* PFN_GetComputerNameExA)(COMPUTER_NAME_FORMAT, LPSTR, LPDWORD);

typedef ULONG    (WINAPI* PFN_GetAdaptersAddresses)(ULONG, ULONG, PVOID, PIP_ADAPTER_ADDRESSES, PULONG);
typedef DWORD    (WINAPI* PFN_GetAdaptersInfo)(PIP_ADAPTER_INFO, PULONG);
typedef BOOL     (WINAPI* PFN_EnumDisplayDevicesW)(LPCWSTR, DWORD, PDISPLAY_DEVICEW, DWORD);
typedef BOOL     (WINAPI* PFN_EnumDisplayDevicesA)(LPCSTR, DWORD, PDISPLAY_DEVICEA, DWORD);
typedef BOOL     (WINAPI* PFN_SetupDiGetDeviceRegistryPropertyW)(HDEVINFO, PSP_DEVINFO_DATA, DWORD, PDWORD, PBYTE, DWORD, PDWORD);
typedef HRESULT  (WINAPI* PFN_CoCreateInstance)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
typedef BOOL     (WINAPI* PFN_GetFileVersionInfoW)(LPCWSTR, DWORD, DWORD, LPVOID);
typedef BOOL     (WINAPI* PFN_GetFileVersionInfoExW)(DWORD, LPCWSTR, DWORD, DWORD, LPVOID);

PFN_RtlGetVersion               orig_RtlGetVersion = nullptr;
PFN_RtlGetNtVersionNumbers      orig_RtlGetNtVersionNumbers = nullptr;
PFN_RtlVerifyVersionInfo        orig_RtlVerifyVersionInfo = nullptr;
PFN_RtlGetSuiteMask             orig_RtlGetSuiteMask = nullptr;
PFN_NtQueryValueKey             orig_NtQueryValueKey = nullptr;
PFN_NtQueryObject               pfn_NtQueryObject = nullptr;
PFN_NtQuerySystemInformation    orig_NtQuerySystemInformation = nullptr;

PFN_GetVersion                  orig_GetVersion = nullptr;
PFN_GetVersionExW               orig_GetVersionExW = nullptr;
PFN_GetVersionExA               orig_GetVersionExA = nullptr;
PFN_VerifyVersionInfoW          orig_VerifyVersionInfoW = nullptr;
PFN_VerifyVersionInfoA          orig_VerifyVersionInfoA = nullptr;
PFN_GetProductInfo              orig_GetProductInfo = nullptr;
PFN_GetSystemMetrics            orig_GetSystemMetrics = nullptr;

PFN_GetSystemFirmwareTable      orig_GetSystemFirmwareTable = nullptr;
PFN_GetComputerNameW            orig_GetComputerNameW = nullptr;
PFN_GetComputerNameA            orig_GetComputerNameA = nullptr;
PFN_GetComputerNameExW          orig_GetComputerNameExW = nullptr;
PFN_GetComputerNameExA          orig_GetComputerNameExA = nullptr;

PFN_GetAdaptersAddresses        orig_GetAdaptersAddresses = nullptr;
PFN_GetAdaptersInfo             orig_GetAdaptersInfo = nullptr;
PFN_EnumDisplayDevicesW         orig_EnumDisplayDevicesW = nullptr;
PFN_EnumDisplayDevicesA         orig_EnumDisplayDevicesA = nullptr;
PFN_SetupDiGetDeviceRegistryPropertyW orig_SetupDiGetDeviceRegistryPropertyW = nullptr;
PFN_CoCreateInstance            orig_CoCreateInstance = nullptr;
PFN_GetFileVersionInfoW         orig_GetFileVersionInfoW = nullptr;
PFN_GetFileVersionInfoExW       orig_GetFileVersionInfoExW = nullptr;

// =========================================================================
// 1. OS Version & Edition Hooks
// =========================================================================
void fill_os_ver_w(LPOSVERSIONINFOW info) {
    if (!info) return;
    const auto& p = g_spoof.os;
    info->dwMajorVersion = p.major;
    info->dwMinorVersion = p.minor;
    info->dwBuildNumber  = p.build;
    info->dwPlatformId   = p.platformId;
    std::wstring csd = sh::utf8_to_wide(p.csdVersion);
    std::memset(info->szCSDVersion, 0, sizeof(info->szCSDVersion));
    if (!csd.empty()) {
        wcsncpy(info->szCSDVersion, csd.c_str(), 127);
    }
    if (info->dwOSVersionInfoSize >= sizeof(OSVERSIONINFOEXW)) {
        auto* ex = reinterpret_cast<LPOSVERSIONINFOEXW>(info);
        ex->wServicePackMajor = (WORD)p.spMajor;
        ex->wServicePackMinor = (WORD)p.spMinor;
        ex->wSuiteMask        = (WORD)p.suiteMask;
        ex->wProductType      = (BYTE)p.productType;
        ex->wReserved         = 0;
    }
}

void fill_os_ver_a(LPOSVERSIONINFOA info) {
    if (!info) return;
    const auto& p = g_spoof.os;
    info->dwMajorVersion = p.major;
    info->dwMinorVersion = p.minor;
    info->dwBuildNumber  = p.build;
    info->dwPlatformId   = p.platformId;
    std::memset(info->szCSDVersion, 0, sizeof(info->szCSDVersion));
    if (!p.csdVersion.empty()) {
        std::strncpy(info->szCSDVersion, p.csdVersion.c_str(), 127);
    }
    if (info->dwOSVersionInfoSize >= sizeof(OSVERSIONINFOEXA)) {
        auto* ex = reinterpret_cast<LPOSVERSIONINFOEXA>(info);
        ex->wServicePackMajor = (WORD)p.spMajor;
        ex->wServicePackMinor = (WORD)p.spMinor;
        ex->wSuiteMask        = (WORD)p.suiteMask;
        ex->wProductType      = (BYTE)p.productType;
        ex->wReserved         = 0;
    }
}

bool check_ver_cond(uint64_t actual, uint64_t target, uint8_t cond) {
    switch (cond) {
        case VER_EQUAL:         return actual == target;
        case VER_GREATER:       return actual > target;
        case VER_GREATER_EQUAL: return actual >= target;
        case VER_LESS:          return actual < target;
        case VER_LESS_EQUAL:    return actual <= target;
        case VER_AND:           return (actual & target) == target;
        case VER_OR:            return (actual & target) != 0;
        default:                return true;
    }
}

bool eval_verify_version(const OSVERSIONINFOEXW* req, DWORD typeMask, DWORDLONG condMask) {
    if (!req) return false;
    const auto& p = g_spoof.os;
    auto get_cond = [&](DWORD bit) -> uint8_t {
        // VerSetConditionMask packs 3-bit condition codes at 3 * log2(bit)
        int shift = 0;
        DWORD b = bit;
        while (b > 1) { b >>= 1; shift += 3; }
        return (uint8_t)((condMask >> shift) & 7);
    };

    // Major/Minor/SP comparison behaves hierarchically on Windows
    if (typeMask & (VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR | VER_SERVICEPACKMINOR)) {
        uint8_t cMaj = (typeMask & VER_MAJORVERSION) ? get_cond(VER_MAJORVERSION) : VER_EQUAL;
        uint8_t cMin = (typeMask & VER_MINORVERSION) ? get_cond(VER_MINORVERSION) : cMaj;
        uint8_t cSpM = (typeMask & VER_SERVICEPACKMAJOR) ? get_cond(VER_SERVICEPACKMAJOR) : cMaj;
        uint8_t cSpm = (typeMask & VER_SERVICEPACKMINOR) ? get_cond(VER_SERVICEPACKMINOR) : cMaj;

        auto cmp_hier = [&](uint32_t a, uint32_t t, uint8_t c) -> int {
            if (a == t) return 0; // tie -> check next field
            if (c == VER_GREATER_EQUAL || c == VER_GREATER) return (a > t) ? 1 : -1;
            if (c == VER_LESS_EQUAL || c == VER_LESS) return (a < t) ? 1 : -1;
            return -1; // VER_EQUAL mismatch
        };

        int decided = 0;
        if (typeMask & VER_MAJORVERSION) {
            decided = cmp_hier(p.major, req->dwMajorVersion, cMaj);
            if (decided < 0) return false;
        }
        if (decided == 0 && (typeMask & VER_MINORVERSION)) {
            decided = cmp_hier(p.minor, req->dwMinorVersion, cMin);
            if (decided < 0) return false;
        }
        if (decided == 0 && (typeMask & VER_SERVICEPACKMAJOR)) {
            decided = cmp_hier(p.spMajor, req->wServicePackMajor, cSpM);
            if (decided < 0) return false;
        }
        if (decided == 0 && (typeMask & VER_SERVICEPACKMINOR)) {
            decided = cmp_hier(p.spMinor, req->wServicePackMinor, cSpm);
            if (decided < 0) return false;
        }
        if (decided == 0) {
            // Exact tie: only passes if condition allows equality
            uint8_t c = (typeMask & VER_MAJORVERSION) ? cMaj :
                        (typeMask & VER_MINORVERSION) ? cMin :
                        (typeMask & VER_SERVICEPACKMAJOR) ? cSpM : cSpm;
            if (c == VER_GREATER || c == VER_LESS) return false;
        }
    }

    if (typeMask & VER_BUILDNUMBER) {
        if (!check_ver_cond(p.build, req->dwBuildNumber, get_cond(VER_BUILDNUMBER))) return false;
    }
    if (typeMask & VER_PLATFORMID) {
        if (!check_ver_cond(p.platformId, req->dwPlatformId, get_cond(VER_PLATFORMID))) return false;
    }
    if (typeMask & VER_PRODUCT_TYPE) {
        if (!check_ver_cond(p.productType, req->wProductType, get_cond(VER_PRODUCT_TYPE))) return false;
    }
    if (typeMask & VER_SUITENAME) {
        if (!check_ver_cond(p.suiteMask, req->wSuiteMask, get_cond(VER_SUITENAME))) return false;
    }
    return true;
}

NTSTATUS NTAPI hook_RtlGetVersion(PRTL_OSVERSIONINFOW info) {
    if (g_spoof.hasOs && info) {
        fill_os_ver_w(info);
        return STATUS_SUCCESS;
    }
    return orig_RtlGetVersion(info);
}

VOID NTAPI hook_RtlGetNtVersionNumbers(PULONG maj, PULONG min, PULONG bld) {
    if (g_spoof.hasOs) {
        if (maj) *maj = g_spoof.os.major;
        if (min) *min = g_spoof.os.minor;
        if (bld) *bld = g_spoof.os.build | 0xF0000000UL;
        return;
    }
    orig_RtlGetNtVersionNumbers(maj, min, bld);
}

NTSTATUS NTAPI hook_RtlVerifyVersionInfo(PRTL_OSVERSIONINFOEXW req, ULONG typeMask, ULONGLONG condMask) {
    if (g_spoof.hasOs && req) {
        return eval_verify_version(req, typeMask, condMask) ? STATUS_SUCCESS : (NTSTATUS)0xC0000229L; // STATUS_REVISION_MISMATCH
    }
    return orig_RtlVerifyVersionInfo(req, typeMask, condMask);
}

ULONG NTAPI hook_RtlGetSuiteMask(VOID) {
    if (g_spoof.hasOs) return g_spoof.os.suiteMask;
    return orig_RtlGetSuiteMask();
}

DWORD WINAPI hook_GetVersion(VOID) {
    if (g_spoof.hasOs) {
        const auto& p = g_spoof.os;
        DWORD low = (p.major & 0xFF) | ((p.minor & 0xFF) << 8);
        DWORD high = (p.build & 0x7FFF);
        if (p.platformId == 1) high |= 0x8000;
        return low | (high << 16);
    }
    return orig_GetVersion();
}

BOOL WINAPI hook_GetVersionExW(LPOSVERSIONINFOW info) {
    if (g_spoof.hasOs && info) {
        fill_os_ver_w(info);
        return TRUE;
    }
    return orig_GetVersionExW(info);
}

BOOL WINAPI hook_GetVersionExA(LPOSVERSIONINFOA info) {
    if (g_spoof.hasOs && info) {
        fill_os_ver_a(info);
        return TRUE;
    }
    return orig_GetVersionExA(info);
}

BOOL WINAPI hook_VerifyVersionInfoW(LPOSVERSIONINFOEXW req, DWORD typeMask, DWORDLONG condMask) {
    if (g_spoof.hasOs && req) {
        if (eval_verify_version(req, typeMask, condMask)) return TRUE;
        SetLastError(ERROR_OLD_WIN_VERSION);
        return FALSE;
    }
    return orig_VerifyVersionInfoW(req, typeMask, condMask);
}

BOOL WINAPI hook_VerifyVersionInfoA(LPOSVERSIONINFOEXA req, DWORD typeMask, DWORDLONG condMask) {
    if (g_spoof.hasOs && req) {
        OSVERSIONINFOEXW w{};
        w.dwOSVersionInfoSize = sizeof(w);
        w.dwMajorVersion = req->dwMajorVersion;
        w.dwMinorVersion = req->dwMinorVersion;
        w.dwBuildNumber  = req->dwBuildNumber;
        w.dwPlatformId   = req->dwPlatformId;
        w.wServicePackMajor = req->wServicePackMajor;
        w.wServicePackMinor = req->wServicePackMinor;
        w.wSuiteMask     = req->wSuiteMask;
        w.wProductType   = req->wProductType;
        if (eval_verify_version(&w, typeMask, condMask)) return TRUE;
        SetLastError(ERROR_OLD_WIN_VERSION);
        return FALSE;
    }
    return orig_VerifyVersionInfoA(req, typeMask, condMask);
}

BOOL WINAPI hook_GetProductInfo(DWORD maj, DWORD min, DWORD spMaj, DWORD spMin, PDWORD outType) {
    if (g_spoof.hasOs && g_spoof.os.fakeProductApi && outType) {
        *outType = g_spoof.os.productInfo;
        return TRUE;
    }
    return orig_GetProductInfo(maj, min, spMaj, spMin, outType);
}

int WINAPI hook_GetSystemMetrics(int idx) {
    if (g_spoof.hasOs && idx == SM_SERVERR2) {
        return (g_spoof.os.major == 5 && g_spoof.os.minor == 2 && g_spoof.os.productType != 1) ? 1 : 0;
    }
    return orig_GetSystemMetrics(idx);
}

void patch_fixed_file_info_in_ver_block(LPVOID buf, DWORD len) {
    if (!buf || len < sizeof(VS_FIXEDFILEINFO)) return;
    const auto& p = g_spoof.os;
    uint8_t* b = reinterpret_cast<uint8_t*>(buf);
    for (DWORD i = 0; i + sizeof(VS_FIXEDFILEINFO) <= len; i += 4) {
        auto* ffi = reinterpret_cast<VS_FIXEDFILEINFO*>(b + i);
        if (ffi->dwSignature == 0xFEEF04BD) {
            ffi->dwFileVersionMS = MAKELONG(p.minor, p.major);
            ffi->dwFileVersionLS = MAKELONG(p.ubr, p.build);
            ffi->dwProductVersionMS = MAKELONG(p.minor, p.major);
            ffi->dwProductVersionLS = MAKELONG(p.ubr, p.build);
            break;
        }
    }
}

bool is_os_core_dll_path(LPCWSTR path) {
    if (!path) return false;
    std::wstring low = sh::to_lower_w(path);
    return low.find(L"kernel32.dll") != std::wstring::npos ||
           low.find(L"ntdll.dll") != std::wstring::npos ||
           low.find(L"kernelbase.dll") != std::wstring::npos;
}

BOOL WINAPI hook_GetFileVersionInfoW(LPCWSTR file, DWORD handle, DWORD len, LPVOID data) {
    BOOL ok = orig_GetFileVersionInfoW(file, handle, len, data);
    if (ok && g_spoof.hasOs && g_spoof.os.fakeVersionApi && is_os_core_dll_path(file)) {
        patch_fixed_file_info_in_ver_block(data, len);
    }
    return ok;
}

BOOL WINAPI hook_GetFileVersionInfoExW(DWORD flags, LPCWSTR file, DWORD handle, DWORD len, LPVOID data) {
    BOOL ok = orig_GetFileVersionInfoExW(flags, file, handle, len, data);
    if (ok && g_spoof.hasOs && g_spoof.os.fakeVersionApi && is_os_core_dll_path(file)) {
        patch_fixed_file_info_in_ver_block(data, len);
    }
    return ok;
}

void try_patch_peb() {
    if (!g_spoof.hasOs || !g_spoof.os.fakePEB) return;
    ULONG realMaj = 0, realMin = 0, realBld = 0;
    if (orig_RtlGetNtVersionNumbers) {
        orig_RtlGetNtVersionNumbers(&realMaj, &realMin, &realBld);
    } else {
        auto fn = (PFN_RtlGetNtVersionNumbers)GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "RtlGetNtVersionNumbers");
        if (fn) fn(&realMaj, &realMin, &realBld);
    }
    realBld &= 0xFFFF;

#if defined(_M_X64) || defined(__x86_64__)
    uint8_t* peb = reinterpret_cast<uint8_t*>(__readgsqword(0x60));
    constexpr size_t offMaj = 0x118, offMin = 0x11C, offBld = 0x120, offPlat = 0x124;
#else
    uint8_t* peb = reinterpret_cast<uint8_t*>(__readfsdword(0x30));
    constexpr size_t offMaj = 0xA4, offMin = 0xA8, offBld = 0xAC, offPlat = 0xB0;
#endif
    if (!peb) return;
    ULONG curMaj = *reinterpret_cast<ULONG*>(peb + offMaj);
    ULONG curMin = *reinterpret_cast<ULONG*>(peb + offMin);
    USHORT curBld = *reinterpret_cast<USHORT*>(peb + offBld);
    if (realMaj != 0 && (curMaj != realMaj || curMin != realMin || curBld != (USHORT)realBld)) {
        dbg_log("peb layout check failed (%lu.%lu.%u vs real %lu.%lu.%lu) - not patching",
                curMaj, curMin, (unsigned)curBld, realMaj, realMin, realBld);
        return;
    }
    *reinterpret_cast<ULONG*>(peb + offMaj)  = g_spoof.os.major;
    *reinterpret_cast<ULONG*>(peb + offMin)  = g_spoof.os.minor;
    *reinterpret_cast<USHORT*>(peb + offBld) = (USHORT)g_spoof.os.build;
    *reinterpret_cast<ULONG*>(peb + offPlat) = g_spoof.os.platformId;
    dbg_log("peb patched -> %lu.%lu.%lu", (unsigned long)g_spoof.os.major,
            (unsigned long)g_spoof.os.minor, (unsigned long)g_spoof.os.build);
}

// =========================================================================
// 2. Unified Registry Hook (OS Version + Hardware/BIOS/OEM/SMBIOS/MachineIDs)
// =========================================================================
NTSTATUS write_reg_value_result(ULONG infoClass, PVOID outBuf, ULONG outLen, PULONG resLen,
                                const std::wstring& valName, DWORD regType,
                                const void* data, ULONG dataLen) {
    if (infoClass == SH_KeyValuePartialInformation) {
        ULONG needed = (ULONG)(offsetof(SH_KEY_VALUE_PARTIAL_INFORMATION, Data) + dataLen);
        if (resLen) *resLen = needed;
        if (!outBuf || outLen < offsetof(SH_KEY_VALUE_PARTIAL_INFORMATION, Data)) return STATUS_BUFFER_TOO_SMALL;
        auto* p = reinterpret_cast<SH_KEY_VALUE_PARTIAL_INFORMATION*>(outBuf);
        p->TitleIndex = 0;
        p->Type = regType;
        p->DataLength = dataLen;
        if (outLen < needed) return STATUS_BUFFER_OVERFLOW;
        if (dataLen > 0) std::memcpy(p->Data, data, dataLen);
        return STATUS_SUCCESS;
    }
    if (infoClass == SH_KeyValuePartialInformationAlign64) {
        ULONG needed = (ULONG)(offsetof(SH_KEY_VALUE_PARTIAL_INFORMATION_ALIGN64, Data) + dataLen);
        if (resLen) *resLen = needed;
        if (!outBuf || outLen < offsetof(SH_KEY_VALUE_PARTIAL_INFORMATION_ALIGN64, Data)) return STATUS_BUFFER_TOO_SMALL;
        auto* p = reinterpret_cast<SH_KEY_VALUE_PARTIAL_INFORMATION_ALIGN64*>(outBuf);
        p->Type = regType;
        p->DataLength = dataLen;
        if (outLen < needed) return STATUS_BUFFER_OVERFLOW;
        if (dataLen > 0) std::memcpy(p->Data, data, dataLen);
        return STATUS_SUCCESS;
    }
    if (infoClass == SH_KeyValueFullInformation) {
        ULONG nameBytes = (ULONG)(valName.size() * sizeof(WCHAR));
        ULONG dataOff = (ULONG)((offsetof(SH_KEY_VALUE_FULL_INFORMATION, Name) + nameBytes + 7) & ~7UL);
        ULONG needed = dataOff + dataLen;
        if (resLen) *resLen = needed;
        if (!outBuf || outLen < offsetof(SH_KEY_VALUE_FULL_INFORMATION, Name)) return STATUS_BUFFER_TOO_SMALL;
        auto* p = reinterpret_cast<SH_KEY_VALUE_FULL_INFORMATION*>(outBuf);
        p->TitleIndex = 0;
        p->Type = regType;
        p->DataOffset = dataOff;
        p->DataLength = dataLen;
        p->NameLength = nameBytes;
        if (outLen < needed) return STATUS_BUFFER_OVERFLOW;
        if (nameBytes > 0) std::memcpy(p->Name, valName.data(), nameBytes);
        if (dataLen > 0) std::memcpy(reinterpret_cast<uint8_t*>(outBuf) + dataOff, data, dataLen);
        return STATUS_SUCCESS;
    }
    return (NTSTATUS)0xC000000DL; // fall through
}

NTSTATUS emit_reg_sz(ULONG ic, PVOID buf, ULONG len, PULONG rl, const std::wstring& vn, const std::string& val) {
    std::wstring w = sh::utf8_to_wide(val);
    return write_reg_value_result(ic, buf, len, rl, vn, REG_SZ, w.c_str(), (ULONG)((w.size() + 1) * sizeof(WCHAR)));
}

NTSTATUS emit_reg_dword(ULONG ic, PVOID buf, ULONG len, PULONG rl, const std::wstring& vn, uint32_t val) {
    return write_reg_value_result(ic, buf, len, rl, vn, REG_DWORD, &val, sizeof(val));
}

NTSTATUS emit_reg_bin(ULONG ic, PVOID buf, ULONG len, PULONG rl, const std::wstring& vn, const void* data, size_t sz) {
    return write_reg_value_result(ic, buf, len, rl, vn, REG_BINARY, data, (ULONG)sz);
}

bool get_key_path_upper(HANDLE hKey, std::wstring& out) {
    if (!pfn_NtQueryObject || !hKey) return false;
    uint8_t stackBuf[1024];
    ULONG ret = 0;
    NTSTATUS st = pfn_NtQueryObject(hKey, 1 /*ObjectNameInformation*/, stackBuf, sizeof(stackBuf), &ret);
    if (st != STATUS_SUCCESS) return false;
    auto* oni = reinterpret_cast<SH_OBJECT_NAME_INFORMATION*>(stackBuf);
    if (!oni->Name.Buffer || oni->Name.Length == 0) return false;
    out.assign(oni->Name.Buffer, oni->Name.Length / sizeof(WCHAR));
    out = to_upper_w(out);
    return true;
}

NTSTATUS NTAPI hook_NtQueryValueKey(HANDLE keyHandle, PUNICODE_STRING valueName,
                                    ULONG infoClass, PVOID outBuf, ULONG outLen, PULONG resLen) {
    if (tl_inHook > 0 || !valueName || !valueName->Buffer || valueName->Length == 0 ||
        (infoClass != SH_KeyValueFullInformation &&
         infoClass != SH_KeyValuePartialInformation &&
         infoClass != SH_KeyValuePartialInformationAlign64)) {
        return orig_NtQueryValueKey(keyHandle, valueName, infoClass, outBuf, outLen, resLen);
    }

    tl_inHook++;
    std::wstring vname(valueName->Buffer, valueName->Length / sizeof(WCHAR));
    std::wstring vup = to_upper_w(vname);
    std::wstring kpath;
    bool gotPath = get_key_path_upper(keyHandle, kpath);

    if (gotPath) {
        // ---- A. OS Version & Edition Registry Keys ----
        if (g_spoof.hasOs) {
            const auto& p = g_spoof.os;
            if (kpath.find(L"\\MICROSOFT\\WINDOWS NT\\CURRENTVERSION") != std::wstring::npos ||
                kpath.find(L"\\MICROSOFT\\WINDOWS\\CURRENTVERSION") != std::wstring::npos) {
                if (kpath.find(L"\\OEMINFORMATION") == std::wstring::npos) {
                    if (vup == L"CURRENTMAJORVERSIONNUMBER") {
                        tl_inHook--; return emit_reg_dword(infoClass, outBuf, outLen, resLen, vname, p.major);
                    }
                    if (vup == L"CURRENTMINORVERSIONNUMBER") {
                        tl_inHook--; return emit_reg_dword(infoClass, outBuf, outLen, resLen, vname, p.minor);
                    }
                    if (vup == L"UBR") {
                        tl_inHook--; return emit_reg_dword(infoClass, outBuf, outLen, resLen, vname, p.ubr);
                    }
                    if (vup == L"CURRENTBUILDNUMBER" || vup == L"CURRENTBUILD") {
                        tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, std::to_string(p.build));
                    }
                    if (vup == L"CURRENTVERSION") {
                        char cv[32];
                        std::snprintf(cv, sizeof(cv), "%u.%u", p.major >= 10 ? 6 : p.major, p.major >= 10 ? 3 : p.minor);
                        tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, cv);
                    }
                    if (vup == L"PRODUCTNAME") {
                        tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, p.productName);
                    }
                    if (vup == L"EDITIONID" || vup == L"COMPOSITIONEDITIONID") {
                        tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, p.editionId);
                    }
                    if (vup == L"DISPLAYVERSION" || vup == L"RELEASEID") {
                        tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, p.displayVersion);
                    }
                    if (vup == L"INSTALLATIONTYPE") {
                        tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, p.installationType);
                    }
                    if (vup == L"BUILDLABEX" || vup == L"BUILDLAB") {
                        if (!p.buildLabEx.empty()) {
                            tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, p.buildLabEx);
                        }
                    }
                    if (vup == L"CSDVERSION") {
                        tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, p.csdVersion);
                    }
                }
            }
            if (kpath.find(L"\\CONTROL\\PRODUCTOPTIONS") != std::wstring::npos && vup == L"PRODUCTTYPE") {
                const char* pt = (p.productType == 1) ? "WinNT" : (p.productType == 2 ? "LanmanNT" : "ServerNT");
                tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, pt);
            }
        }

        // ---- B. Device / Manufacturer / Hardware / BIOS / OEM Registry Keys ----
        if (g_spoof.hasDevice && g_spoof.features.spoofRegistry) {
            const auto& d = g_spoof.device;

            // HKLM\HARDWARE\DESCRIPTION\System\BIOS
            // HKLM\SYSTEM\CurrentControlSet\Control\SystemInformation
            if (kpath.find(L"\\HARDWARE\\DESCRIPTION\\SYSTEM\\BIOS") != std::wstring::npos ||
                kpath.find(L"\\CONTROL\\SYSTEMINFORMATION") != std::wstring::npos) {
                if (vup == L"SYSTEMMANUFACTURER") { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.systemManufacturer); }
                if (vup == L"SYSTEMPRODUCTNAME")  { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.systemProductName); }
                if (vup == L"SYSTEMFAMILY")       { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.systemFamily); }
                if (vup == L"SYSTEMSKU")          { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.systemSku); }
                if (vup == L"SYSTEMVERSION")      { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.systemVersion); }
                if (vup == L"BASEBOARDMANUFACTURER") { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.boardManufacturer); }
                if (vup == L"BASEBOARDPRODUCT")   { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.boardProduct); }
                if (vup == L"BASEBOARDVERSION")   { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.boardVersion); }
                if (vup == L"BIOSVENDOR")         { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.biosVendor); }
                if (vup == L"BIOSVERSION")        { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.biosVersion); }
                if (vup == L"BIOSRELEASEDATE")    { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.biosReleaseDate); }
                if (vup == L"BIOSMAJORRELEASE")   { tl_inHook--; return emit_reg_dword(infoClass, outBuf, outLen, resLen, vname, d.biosMajor); }
                if (vup == L"BIOSMINORRELEASE")   { tl_inHook--; return emit_reg_dword(infoClass, outBuf, outLen, resLen, vname, d.biosMinor); }
                if (vup == L"COMPUTERHARDWAREID") {
                    tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, "{" + sh::to_lower_a(g_spoof.effectiveUuid) + "}");
                }
            }

            // HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\OEMInformation
            if (kpath.find(L"\\OEMINFORMATION") != std::wstring::npos) {
                if (vup == L"MANUFACTURER") { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.systemManufacturer); }
                if (vup == L"MODEL")        { tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.systemProductName); }
                if (vup == L"SUPPORTURL" && !d.oemSupportUrl.empty()) {
                    tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.oemSupportUrl);
                }
            }

            // HKLM\HARDWARE\DESCRIPTION\System\CentralProcessor\*
            if (kpath.find(L"\\CENTRALPROCESSOR\\") != std::wstring::npos) {
                if (vup == L"PROCESSORNAMESTRING" && !d.processorName.empty()) {
                    tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.processorName);
                }
                if (vup == L"VENDORIDENTIFIER" && !d.processorManufacturer.empty()) {
                    std::string vid = (d.processorManufacturer.find("AMD") != std::string::npos ||
                                       d.processorManufacturer.find("Advanced Micro") != std::string::npos)
                                      ? "AuthenticAMD" : "GenuineIntel";
                    tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, vid);
                }
            }

            // HKLM\SYSTEM\CurrentControlSet\Services\mssmbios\Data -> SMBiosData
            if (g_spoof.features.spoofSmbios && !g_smbiosBlob.empty() &&
                kpath.find(L"\\SERVICES\\MSSMBIOS\\DATA") != std::wstring::npos &&
                vup == L"SMBIOSDATA") {
                tl_inHook--; return emit_reg_bin(infoClass, outBuf, outLen, resLen, vname,
                                                 g_smbiosBlob.data(), g_smbiosBlob.size());
            }

            // Disk model/serial in DEVICEMAP\Scsi
            if (kpath.find(L"\\DEVICEMAP\\SCSI\\") != std::wstring::npos) {
                if (vup == L"IDENTIFIER" && !d.diskModel.empty()) {
                    tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.diskModel);
                }
                if (vup == L"SERIALNUMBER" && !d.diskSerial.empty()) {
                    tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, d.diskSerial);
                }
            }

            // Machine GUID / Hardware Profile GUID / SQM MachineId
            if (g_spoof.features.spoofMachineIds) {
                if (kpath.find(L"\\SOFTWARE\\MICROSOFT\\CRYPTOGRAPHY") != std::wstring::npos && vup == L"MACHINEGUID") {
                    tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, g_spoof.effectiveMachineGuid);
                }
                if (kpath.find(L"\\SOFTWARE\\MICROSOFT\\SQMCLIENT") != std::wstring::npos && vup == L"MACHINEID") {
                    tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, "{" + g_spoof.effectiveUuid + "}");
                }
                if (kpath.find(L"\\IDCONFIGDB\\HARDWARE PROFILES\\") != std::wstring::npos && vup == L"HWPROFILEGUID") {
                    tl_inHook--; return emit_reg_sz(infoClass, outBuf, outLen, resLen, vname, g_spoof.effectiveHwProfileGuid);
                }
            }
        }
    }

    tl_inHook--;
    return orig_NtQueryValueKey(keyHandle, valueName, infoClass, outBuf, outLen, resLen);
}

// =========================================================================
// 3. SMBIOS ('RSMB') & ACPI ('ACPI') Firmware Table Hooks
// =========================================================================
constexpr DWORD SIG_RSMB = 0x52534D42; // 'RSMB'
constexpr DWORD SIG_ACPI = 0x41435049; // 'ACPI'

UINT WINAPI hook_GetSystemFirmwareTable(DWORD providerSig, DWORD tableID, PVOID buffer, DWORD bufferSize) {
    if (g_spoof.hasDevice) {
        if (providerSig == SIG_RSMB && g_spoof.features.spoofSmbios && !g_smbiosBlob.empty()) {
            UINT needed = (UINT)g_smbiosBlob.size();
            if (!buffer || bufferSize < needed) {
                SetLastError(ERROR_INSUFFICIENT_BUFFER);
                return needed;
            }
            std::memcpy(buffer, g_smbiosBlob.data(), needed);
            return needed;
        }
        if (providerSig == SIG_ACPI && g_spoof.features.spoofAcpi) {
            UINT got = orig_GetSystemFirmwareTable(providerSig, tableID, buffer, bufferSize);
            if (got >= 36 && buffer && got <= bufferSize) {
                sh::patch_acpi_table_oem(reinterpret_cast<uint8_t*>(buffer), got,
                                         g_spoof.device.acpiOemId, g_spoof.device.acpiOemTableId);
            }
            return got;
        }
    }
    return orig_GetSystemFirmwareTable(providerSig, tableID, buffer, bufferSize);
}

NTSTATUS NTAPI hook_NtQuerySystemInformation(ULONG infoClass, PVOID info, ULONG infoLen, PULONG retLen) {
    if (g_spoof.hasDevice && infoClass == SH_SystemFirmwareTableInformation &&
        info && infoLen >= offsetof(SH_SYSTEM_FIRMWARE_TABLE_INFORMATION, TableBuffer)) {
        auto* ft = reinterpret_cast<SH_SYSTEM_FIRMWARE_TABLE_INFORMATION*>(info);
        if (ft->ProviderSignature == SIG_RSMB && ft->Action == 1 &&
            g_spoof.features.spoofSmbios && !g_smbiosBlob.empty()) {
            ULONG hdrSz = (ULONG)offsetof(SH_SYSTEM_FIRMWARE_TABLE_INFORMATION, TableBuffer);
            ULONG dataSz = (ULONG)g_smbiosBlob.size();
            ULONG totalNeeded = hdrSz + dataSz;
            ft->TableBufferLength = dataSz;
            if (retLen) *retLen = totalNeeded;
            if (infoLen < totalNeeded) return STATUS_BUFFER_TOO_SMALL;
            std::memcpy(ft->TableBuffer, g_smbiosBlob.data(), dataSz);
            return STATUS_SUCCESS;
        }
        if (ft->ProviderSignature == SIG_ACPI && ft->Action == 1 && g_spoof.features.spoofAcpi) {
            NTSTATUS st = orig_NtQuerySystemInformation(infoClass, info, infoLen, retLen);
            if (st == STATUS_SUCCESS && ft->TableBufferLength >= 36) {
                sh::patch_acpi_table_oem(ft->TableBuffer, ft->TableBufferLength,
                                         g_spoof.device.acpiOemId, g_spoof.device.acpiOemTableId);
            }
            return st;
        }
    }
    return orig_NtQuerySystemInformation(infoClass, info, infoLen, retLen);
}

// =========================================================================
// 4. Hostname, MAC Address (OUI), GPU / Display, and SetupAPI Hooks
// =========================================================================
BOOL WINAPI hook_GetComputerNameW(LPWSTR buf, LPDWORD sz) {
    if (g_spoof.hasDevice && g_spoof.features.spoofHostname && sz) {
        std::wstring host = sh::utf8_to_wide(g_spoof.effectiveHostname);
        if (*sz < host.size() + 1 || !buf) {
            *sz = (DWORD)(host.size() + 1);
            SetLastError(ERROR_BUFFER_OVERFLOW);
            return FALSE;
        }
        std::memcpy(buf, host.c_str(), (host.size() + 1) * sizeof(WCHAR));
        *sz = (DWORD)host.size();
        return TRUE;
    }
    return orig_GetComputerNameW(buf, sz);
}

BOOL WINAPI hook_GetComputerNameA(LPSTR buf, LPDWORD sz) {
    if (g_spoof.hasDevice && g_spoof.features.spoofHostname && sz) {
        const std::string& host = g_spoof.effectiveHostname;
        if (*sz < host.size() + 1 || !buf) {
            *sz = (DWORD)(host.size() + 1);
            SetLastError(ERROR_BUFFER_OVERFLOW);
            return FALSE;
        }
        std::memcpy(buf, host.c_str(), host.size() + 1);
        *sz = (DWORD)host.size();
        return TRUE;
    }
    return orig_GetComputerNameA(buf, sz);
}

BOOL WINAPI hook_GetComputerNameExW(COMPUTER_NAME_FORMAT fmt, LPWSTR buf, LPDWORD sz) {
    if (g_spoof.hasDevice && g_spoof.features.spoofHostname && sz &&
        (fmt == ComputerNameNetBIOS || fmt == ComputerNameDnsHostname ||
         fmt == ComputerNamePhysicalNetBIOS || fmt == ComputerNamePhysicalDnsHostname)) {
        std::wstring host = sh::utf8_to_wide(g_spoof.effectiveHostname);
        if (*sz < host.size() + 1 || !buf) {
            *sz = (DWORD)(host.size() + 1);
            SetLastError(ERROR_MORE_DATA);
            return FALSE;
        }
        std::memcpy(buf, host.c_str(), (host.size() + 1) * sizeof(WCHAR));
        *sz = (DWORD)host.size();
        return TRUE;
    }
    return orig_GetComputerNameExW(fmt, buf, sz);
}

BOOL WINAPI hook_GetComputerNameExA(COMPUTER_NAME_FORMAT fmt, LPSTR buf, LPDWORD sz) {
    if (g_spoof.hasDevice && g_spoof.features.spoofHostname && sz &&
        (fmt == ComputerNameNetBIOS || fmt == ComputerNameDnsHostname ||
         fmt == ComputerNamePhysicalNetBIOS || fmt == ComputerNamePhysicalDnsHostname)) {
        const std::string& host = g_spoof.effectiveHostname;
        if (*sz < host.size() + 1 || !buf) {
            *sz = (DWORD)(host.size() + 1);
            SetLastError(ERROR_MORE_DATA);
            return FALSE;
        }
        std::memcpy(buf, host.c_str(), host.size() + 1);
        *sz = (DWORD)host.size();
        return TRUE;
    }
    return orig_GetComputerNameExA(fmt, buf, sz);
}

ULONG WINAPI hook_GetAdaptersAddresses(ULONG family, ULONG flags, PVOID reserved,
                                       PIP_ADAPTER_ADDRESSES addrs, PULONG sizePtr) {
    ULONG rc = orig_GetAdaptersAddresses(family, flags, reserved, addrs, sizePtr);
    if (rc == NO_ERROR && g_spoof.hasDevice && g_spoof.features.spoofMac && addrs) {
        uint8_t idx = 0;
        for (PIP_ADAPTER_ADDRESSES cur = addrs; cur; cur = cur->Next) {
            if (cur->PhysicalAddressLength == 6) {
                std::memcpy(cur->PhysicalAddress, g_spoof.effectiveMac, 6);
                cur->PhysicalAddress[5] = (BYTE)((cur->PhysicalAddress[5] + idx) & 0xFF);
                idx++;
            }
        }
    }
    return rc;
}

DWORD WINAPI hook_GetAdaptersInfo(PIP_ADAPTER_INFO info, PULONG sizePtr) {
    DWORD rc = orig_GetAdaptersInfo(info, sizePtr);
    if (rc == NO_ERROR && g_spoof.hasDevice && g_spoof.features.spoofMac && info) {
        uint8_t idx = 0;
        for (PIP_ADAPTER_INFO cur = info; cur; cur = cur->Next) {
            if (cur->AddressLength == 6) {
                std::memcpy(cur->Address, g_spoof.effectiveMac, 6);
                cur->Address[5] = (BYTE)((cur->Address[5] + idx) & 0xFF);
                idx++;
            }
        }
    }
    return rc;
}

BOOL WINAPI hook_EnumDisplayDevicesW(LPCWSTR dev, DWORD idx, PDISPLAY_DEVICEW dd, DWORD flags) {
    BOOL ok = orig_EnumDisplayDevicesW(dev, idx, dd, flags);
    if (ok && g_spoof.hasDevice && g_spoof.features.spoofGpu && dd && !dev) {
        std::wstring gname = sh::utf8_to_wide(g_spoof.device.gpuName);
        if (!gname.empty()) {
            wcsncpy(dd->DeviceString, gname.c_str(), 127);
            dd->DeviceString[127] = L'\0';
        }
        wchar_t idbuf[128];
        swprintf(idbuf, 128, L"PCI\\VEN_%04X&DEV_%04X&SUBSYS_00000000&REV_A1",
                 (unsigned)g_spoof.device.gpuVendorId, (unsigned)g_spoof.device.gpuDeviceId);
        wcsncpy(dd->DeviceID, idbuf, 127);
        dd->DeviceID[127] = L'\0';
    }
    return ok;
}

BOOL WINAPI hook_EnumDisplayDevicesA(LPCSTR dev, DWORD idx, PDISPLAY_DEVICEA dd, DWORD flags) {
    BOOL ok = orig_EnumDisplayDevicesA(dev, idx, dd, flags);
    if (ok && g_spoof.hasDevice && g_spoof.features.spoofGpu && dd && !dev) {
        if (!g_spoof.device.gpuName.empty()) {
            std::strncpy(dd->DeviceString, g_spoof.device.gpuName.c_str(), 127);
            dd->DeviceString[127] = '\0';
        }
        char idbuf[128];
        std::snprintf(idbuf, sizeof(idbuf), "PCI\\VEN_%04X&DEV_%04X&SUBSYS_00000000&REV_A1",
                      (unsigned)g_spoof.device.gpuVendorId, (unsigned)g_spoof.device.gpuDeviceId);
        std::strncpy(dd->DeviceID, idbuf, 127);
        dd->DeviceID[127] = '\0';
    }
    return ok;
}

BOOL WINAPI hook_SetupDiGetDeviceRegistryPropertyW(HDEVINFO devInfo, PSP_DEVINFO_DATA data,
                                                   DWORD prop, PDWORD regType,
                                                   PBYTE buf, DWORD bufSize, PDWORD reqSize) {
    BOOL ok = orig_SetupDiGetDeviceRegistryPropertyW(devInfo, data, prop, regType, buf, bufSize, reqSize);
    if (ok && g_spoof.hasDevice && g_spoof.features.spoofGpu && buf && bufSize > 4 &&
        (prop == SPDRP_DEVICEDESC || prop == SPDRP_FRIENDLYNAME)) {
        std::wstring cur(reinterpret_cast<const wchar_t*>(buf));
        std::wstring low = sh::to_lower_w(cur);
        // Hide hypervisor/VM display adapters behind the spoofed GPU
        if (low.find(L"vmware") != std::wstring::npos ||
            low.find(L"virtualbox") != std::wstring::npos ||
            low.find(L"qemu") != std::wstring::npos ||
            low.find(L"microsoft basic display") != std::wstring::npos ||
            low.find(L"red hat") != std::wstring::npos ||
            low.find(L"parallels") != std::wstring::npos) {
            std::wstring rep = sh::utf8_to_wide(g_spoof.device.gpuName);
            DWORD need = (DWORD)((rep.size() + 1) * sizeof(WCHAR));
            if (reqSize) *reqSize = need;
            if (bufSize >= need) {
                std::memcpy(buf, rep.c_str(), need);
            }
        }
    }
    return ok;
}

// =========================================================================
// 5. WMI COM Interception (IWbemClassObject::Get vtable hook)
// =========================================================================
typedef HRESULT (STDMETHODCALLTYPE* PFN_WbemGet)(IWbemClassObject*, LPCWSTR, LONG, VARIANT*, CIMTYPE*, LONG*);
PFN_WbemGet orig_WbemGet = nullptr;
bool g_wbemGetHooked = false;

bool set_variant_bstr(VARIANT* v, const std::string& s) {
    if (!v) return false;
    VariantClear(v);
    std::wstring w = sh::utf8_to_wide(s);
    v->vt = VT_BSTR;
    v->bstrVal = SysAllocString(w.c_str());
    return v->bstrVal != nullptr;
}

HRESULT STDMETHODCALLTYPE hook_WbemGet(IWbemClassObject* self, LPCWSTR name, LONG flags,
                                       VARIANT* val, CIMTYPE* type, LONG* flavor) {
    HRESULT hr = orig_WbemGet(self, name, flags, val, type, flavor);
    if (FAILED(hr) || !g_spoof.hasDevice || !g_spoof.features.spoofWmi || !name || !val || tl_inHook > 0) {
        return hr;
    }
    if (wcscmp(name, L"__CLASS") == 0) return hr;

    tl_inHook++;
    VARIANT clsVar;
    VariantInit(&clsVar);
    if (SUCCEEDED(orig_WbemGet(self, L"__CLASS", 0, &clsVar, nullptr, nullptr)) &&
        clsVar.vt == VT_BSTR && clsVar.bstrVal) {
        std::wstring cls = to_upper_w(clsVar.bstrVal);
        std::wstring prop = to_upper_w(name);
        const auto& d = g_spoof.device;

        if (cls == L"WIN32_COMPUTERSYSTEM") {
            if (prop == L"MANUFACTURER")    set_variant_bstr(val, d.systemManufacturer);
            else if (prop == L"MODEL")      set_variant_bstr(val, d.systemProductName);
            else if (prop == L"SYSTEMFAMILY") set_variant_bstr(val, d.systemFamily);
            else if (prop == L"SYSTEMSKUNUMBER") set_variant_bstr(val, d.systemSku);
            else if (prop == L"NAME" && g_spoof.features.spoofHostname) set_variant_bstr(val, g_spoof.effectiveHostname);
        } else if (cls == L"WIN32_COMPUTERSYSTEMPRODUCT") {
            if (prop == L"VENDOR")          set_variant_bstr(val, d.systemManufacturer);
            else if (prop == L"NAME")       set_variant_bstr(val, d.systemProductName);
            else if (prop == L"VERSION")    set_variant_bstr(val, d.systemVersion);
            else if (prop == L"IDENTIFYINGNUMBER") set_variant_bstr(val, g_spoof.effectiveSerial);
            else if (prop == L"SKUNUMBER")  set_variant_bstr(val, d.systemSku);
            else if (prop == L"UUID")       set_variant_bstr(val, g_spoof.effectiveUuid);
        } else if (cls == L"WIN32_BASEBOARD") {
            if (prop == L"MANUFACTURER")    set_variant_bstr(val, d.boardManufacturer);
            else if (prop == L"PRODUCT")    set_variant_bstr(val, d.boardProduct);
            else if (prop == L"VERSION")    set_variant_bstr(val, d.boardVersion);
            else if (prop == L"SERIALNUMBER") set_variant_bstr(val, g_spoof.effectiveBoardSerial);
        } else if (cls == L"WIN32_BIOS") {
            if (prop == L"MANUFACTURER")    set_variant_bstr(val, d.biosVendor);
            else if (prop == L"SMBIOSBIOSVERSION" || prop == L"VERSION" || prop == L"NAME") set_variant_bstr(val, d.biosVersion);
            else if (prop == L"SERIALNUMBER") set_variant_bstr(val, g_spoof.effectiveSerial);
        } else if (cls == L"WIN32_SYSTEMENCLOSURE") {
            if (prop == L"MANUFACTURER")    set_variant_bstr(val, d.chassisManufacturer);
            else if (prop == L"SERIALNUMBER") set_variant_bstr(val, g_spoof.effectiveSerial);
            else if (prop == L"SMBIOSASSETTAG") set_variant_bstr(val, d.chassisAssetTag);
        } else if (cls == L"WIN32_PROCESSOR") {
            if (prop == L"MANUFACTURER")    set_variant_bstr(val, d.processorManufacturer);
            else if (prop == L"NAME")       set_variant_bstr(val, d.processorName);
        } else if (cls == L"WIN32_VIDEOCONTROLLER" && g_spoof.features.spoofGpu) {
            if (prop == L"NAME" || prop == L"CAPTION" || prop == L"DESCRIPTION") set_variant_bstr(val, d.gpuName);
        } else if (cls == L"WIN32_DISKDRIVE") {
            if (prop == L"MODEL" || prop == L"CAPTION") set_variant_bstr(val, d.diskModel);
            else if (prop == L"SERIALNUMBER") set_variant_bstr(val, d.diskSerial);
        } else if ((cls == L"WIN32_NETWORKADAPTER" || cls == L"WIN32_NETWORKADAPTERCONFIGURATION") &&
                   g_spoof.features.spoofMac) {
            if (prop == L"MACADDRESS" && val->vt == VT_BSTR && val->bstrVal && wcslen(val->bstrVal) >= 17) {
                set_variant_bstr(val, sh::format_mac_string(g_spoof.effectiveMac, ':'));
            }
        }
    }
    VariantClear(&clsVar);
    tl_inHook--;
    return hr;
}

void try_hook_fastprox_wbem() {
    if (g_wbemGetHooked || !g_spoof.hasDevice || !g_spoof.features.spoofWmi) return;
    HMODULE fp = GetModuleHandleW(L"fastprox.dll");
    if (!fp) return;
    // CWbemObject::Get decorated export on x64 and x86 MSVC fastprox.dll
    const char* syms[] = {
        "?Get@CWbemObject@@UEAAJPEBGJPEAUtagVARIANT@@PEAJ2@Z", // x64
        "?Get@CWbemObject@@UAGJPBGJPAUtagVARIANT@@PAJ2@Z",     // x86
        nullptr
    };
    for (int i = 0; syms[i]; ++i) {
        void* fn = (void*)GetProcAddress(fp, syms[i]);
        if (fn) {
            if (sh::hook_install(fn, (void*)&hook_WbemGet, (void**)&orig_WbemGet) == sh::HOOK_OK) {
                g_wbemGetHooked = true;
                dbg_log("hooked fastprox!CWbemObject::Get @ %p", fn);
            }
            break;
        }
    }
}

// =========================================================================
// Deferred hook worker for delay-loaded DLLs (version, user32, iphlpapi, setupapi, fastprox)
// =========================================================================
bool g_hookedVersion = false;
bool g_hookedUser32 = false;
bool g_hookedIphlpapi = false;
bool g_hookedSetupapi = false;

void install_optional_hooks() {
    if (g_spoof.hasOs && g_spoof.os.fakeVersionApi && !g_hookedVersion && GetModuleHandleW(L"version.dll")) {
        sh::hook_install_api(L"version.dll", "GetFileVersionInfoW", (void*)&hook_GetFileVersionInfoW, (void**)&orig_GetFileVersionInfoW);
        sh::hook_install_api(L"version.dll", "GetFileVersionInfoExW", (void*)&hook_GetFileVersionInfoExW, (void**)&orig_GetFileVersionInfoExW);
        g_hookedVersion = true;
    }
    if ((g_spoof.hasOs || (g_spoof.hasDevice && g_spoof.features.spoofGpu)) &&
        !g_hookedUser32 && GetModuleHandleW(L"user32.dll")) {
        if (g_spoof.hasOs) {
            sh::hook_install_api(L"user32.dll", "GetSystemMetrics", (void*)&hook_GetSystemMetrics, (void**)&orig_GetSystemMetrics);
        }
        if (g_spoof.hasDevice && g_spoof.features.spoofGpu) {
            sh::hook_install_api(L"user32.dll", "EnumDisplayDevicesW", (void*)&hook_EnumDisplayDevicesW, (void**)&orig_EnumDisplayDevicesW);
            sh::hook_install_api(L"user32.dll", "EnumDisplayDevicesA", (void*)&hook_EnumDisplayDevicesA, (void**)&orig_EnumDisplayDevicesA);
        }
        g_hookedUser32 = true;
    }
    if (g_spoof.hasDevice && g_spoof.features.spoofMac && !g_hookedIphlpapi && GetModuleHandleW(L"iphlpapi.dll")) {
        sh::hook_install_api(L"iphlpapi.dll", "GetAdaptersAddresses", (void*)&hook_GetAdaptersAddresses, (void**)&orig_GetAdaptersAddresses);
        sh::hook_install_api(L"iphlpapi.dll", "GetAdaptersInfo", (void*)&hook_GetAdaptersInfo, (void**)&orig_GetAdaptersInfo);
        g_hookedIphlpapi = true;
        dbg_log("hooked iphlpapi MAC functions");
    }
    if (g_spoof.hasDevice && g_spoof.features.spoofGpu && !g_hookedSetupapi && GetModuleHandleW(L"setupapi.dll")) {
        sh::hook_install_api(L"setupapi.dll", "SetupDiGetDeviceRegistryPropertyW", (void*)&hook_SetupDiGetDeviceRegistryPropertyW, (void**)&orig_SetupDiGetDeviceRegistryPropertyW);
        g_hookedSetupapi = true;
    }
    if (g_spoof.hasDevice && g_spoof.features.spoofWmi && !g_wbemGetHooked) {
        try_hook_fastprox_wbem();
    }
}

DWORD WINAPI deferred_hook_thread(LPVOID) {
    for (int i = 0; i < 60 && !g_shuttingDown; ++i) {
        install_optional_hooks();
        bool allDone = (!g_spoof.hasOs || g_hookedVersion) &&
                       g_hookedUser32 &&
                       (!g_spoof.hasDevice || !g_spoof.features.spoofMac || g_hookedIphlpapi) &&
                       (!g_spoof.hasDevice || !g_spoof.features.spoofGpu || g_hookedSetupapi) &&
                       (!g_spoof.hasDevice || !g_spoof.features.spoofWmi || g_wbemGetHooked);
        if (allDone) break;
        Sleep(150);
    }
    return 0;
}

void signal_ready_event() {
    wchar_t evName[64];
    swprintf(evName, 64, L"Local\\SpoofReady_%lu", (unsigned long)GetCurrentProcessId());
    HANDLE ev = OpenEventW(EVENT_MODIFY_STATE, FALSE, evName);
    if (ev) {
        SetEvent(ev);
        CloseHandle(ev);
    }
}

void init_spoofer() {
    wchar_t dbgVal[16]{};
    if (GetEnvironmentVariableW(L"SPOOF_DEBUG", dbgVal, 16) > 0 && dbgVal[0] != L'0') {
        g_debug = true;
        wchar_t tmp[MAX_PATH]{};
        GetTempPathW(MAX_PATH, tmp);
        swprintf(g_logPath, MAX_PATH, L"%lsspoofer-%lu.log", tmp, (unsigned long)GetCurrentProcessId());
    }

    if (sh::is_kill_switch_active()) {
        dbg_log("kill switch DISABLE present - passthrough");
        signal_ready_event();
        return;
    }

    // Locate catalogs relative to this DLL's directory too!
    wchar_t dllPath[MAX_PATH * 2]{};
    std::wstring dllDir;
    if (GetModuleFileNameW(g_selfMod, dllPath, (DWORD)(sizeof(dllPath) / sizeof(dllPath[0]))) > 0) {
        std::wstring dp(dllPath);
        size_t sl = dp.find_last_of(L"\\/");
        if (sl != std::wstring::npos) dllDir = dp.substr(0, sl);
    }
    std::wstring osCat = dllDir.empty() ? L"" : (dllDir + L"\\config\\profiles.json");
    std::wstring devCat = dllDir.empty() ? L"" : (dllDir + L"\\config\\devices.json");
    if (GetFileAttributesW(osCat.c_str()) == INVALID_FILE_ATTRIBUTES) osCat.clear();
    if (GetFileAttributesW(devCat.c_str()) == INVALID_FILE_ATTRIBUTES) devCat.clear();

    sh::load_store(g_store, osCat, devCat);

    wchar_t exePath[MAX_PATH * 4]{};
    GetModuleFileNameW(nullptr, exePath, (DWORD)(sizeof(exePath) / sizeof(exePath[0])));
    g_spoof = sh::resolve_for_process(g_store, exePath);

    dbg_log("exe=%s hasOs=%d(%s) hasDev=%d(%s)",
            sh::wide_to_utf8(exePath).c_str(),
            (int)g_spoof.hasOs, g_spoof.os.id.c_str(),
            (int)g_spoof.hasDevice, g_spoof.device.id.c_str());

    if (!g_spoof.hasOs && !g_spoof.hasDevice) {
        dbg_log("no OS or Device profile active - passthrough");
        signal_ready_event();
        return;
    }

    if (g_spoof.hasDevice && g_spoof.features.spoofSmbios) {
        g_smbiosBlob = sh::build_raw_smbios_table(g_spoof);
        dbg_log("built SMBIOS blob (%zu bytes) mfg='%s' prod='%s' ser='%s'",
                g_smbiosBlob.size(),
                g_spoof.device.systemManufacturer.c_str(),
                g_spoof.device.systemProductName.c_str(),
                g_spoof.effectiveSerial.c_str());
    }

    sh::hook_init();
    HMODULE hNt = GetModuleHandleW(L"ntdll.dll");
    if (hNt) {
        pfn_NtQueryObject = (PFN_NtQueryObject)GetProcAddress(hNt, "NtQueryObject");
    }

    // Install core OS version hooks
    if (g_spoof.hasOs) {
        try_patch_peb();
        sh::hook_install_api(L"ntdll.dll", "RtlGetVersion", (void*)&hook_RtlGetVersion, (void**)&orig_RtlGetVersion);
        sh::hook_install_api(L"ntdll.dll", "RtlGetNtVersionNumbers", (void*)&hook_RtlGetNtVersionNumbers, (void**)&orig_RtlGetNtVersionNumbers);
        sh::hook_install_api(L"ntdll.dll", "RtlVerifyVersionInfo", (void*)&hook_RtlVerifyVersionInfo, (void**)&orig_RtlVerifyVersionInfo);
        sh::hook_install_api(L"ntdll.dll", "RtlGetSuiteMask", (void*)&hook_RtlGetSuiteMask, (void**)&orig_RtlGetSuiteMask);

        const wchar_t* kMod = GetModuleHandleW(L"kernelbase.dll") ? L"kernelbase.dll" : L"kernel32.dll";
        sh::hook_install_api(kMod, "GetVersion", (void*)&hook_GetVersion, (void**)&orig_GetVersion);
        sh::hook_install_api(kMod, "GetVersionExW", (void*)&hook_GetVersionExW, (void**)&orig_GetVersionExW);
        sh::hook_install_api(kMod, "GetVersionExA", (void*)&hook_GetVersionExA, (void**)&orig_GetVersionExA);
        sh::hook_install_api(L"kernel32.dll", "VerifyVersionInfoW", (void*)&hook_VerifyVersionInfoW, (void**)&orig_VerifyVersionInfoW);
        sh::hook_install_api(L"kernel32.dll", "VerifyVersionInfoA", (void*)&hook_VerifyVersionInfoA, (void**)&orig_VerifyVersionInfoA);
        sh::hook_install_api(kMod, "GetProductInfo", (void*)&hook_GetProductInfo, (void**)&orig_GetProductInfo);
    }

    // Install Registry hook (handles both OS keys and Device/BIOS/OEM/SMBIOS/MachineID keys)
    if (g_spoof.hasOs || (g_spoof.hasDevice && g_spoof.features.spoofRegistry)) {
        sh::hook_install_api(L"ntdll.dll", "NtQueryValueKey", (void*)&hook_NtQueryValueKey, (void**)&orig_NtQueryValueKey);
    }

    // Install SMBIOS / ACPI / Hostname hooks
    if (g_spoof.hasDevice) {
        if (g_spoof.features.spoofSmbios || g_spoof.features.spoofAcpi) {
            const wchar_t* kMod = GetModuleHandleW(L"kernelbase.dll") ? L"kernelbase.dll" : L"kernel32.dll";
            if (sh::hook_install_api(kMod, "GetSystemFirmwareTable", (void*)&hook_GetSystemFirmwareTable, (void**)&orig_GetSystemFirmwareTable) != sh::HOOK_OK) {
                sh::hook_install_api(L"kernel32.dll", "GetSystemFirmwareTable", (void*)&hook_GetSystemFirmwareTable, (void**)&orig_GetSystemFirmwareTable);
            }
            sh::hook_install_api(L"ntdll.dll", "NtQuerySystemInformation", (void*)&hook_NtQuerySystemInformation, (void**)&orig_NtQuerySystemInformation);
        }
        if (g_spoof.features.spoofHostname) {
            const wchar_t* kMod = GetModuleHandleW(L"kernelbase.dll") ? L"kernelbase.dll" : L"kernel32.dll";
            sh::hook_install_api(L"kernel32.dll", "GetComputerNameW", (void*)&hook_GetComputerNameW, (void**)&orig_GetComputerNameW);
            sh::hook_install_api(L"kernel32.dll", "GetComputerNameA", (void*)&hook_GetComputerNameA, (void**)&orig_GetComputerNameA);
            sh::hook_install_api(kMod, "GetComputerNameExW", (void*)&hook_GetComputerNameExW, (void**)&orig_GetComputerNameExW);
            sh::hook_install_api(kMod, "GetComputerNameExA", (void*)&hook_GetComputerNameExA, (void**)&orig_GetComputerNameExA);
        }
    }

    // Install already-loaded optional hooks, then spawn deferred worker for delay-loaded DLLs
    install_optional_hooks();
    HANDLE th = CreateThread(nullptr, 0, deferred_hook_thread, nullptr, 0, nullptr);
    if (th) CloseHandle(th);

    signal_ready_event();
}

} // namespace

BOOL WINAPI DllMain(HINSTANCE hinst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_selfMod = hinst;
        DisableThreadLibraryCalls(hinst);
        init_spoofer();
    } else if (reason == DLL_PROCESS_DETACH) {
        InterlockedExchange(&g_shuttingDown, 1);
        sh::hook_shutdown();
    }
    return TRUE;
}
