#include "system_integration.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdio>

namespace sh {

namespace {

bool file_exists_w(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring extract_basename(const std::wstring& p) {
    size_t sl = p.find_last_of(L"\\/");
    return (sl != std::wstring::npos) ? p.substr(sl + 1) : p;
}

bool reg_set_sz(HKEY root, const wchar_t* subkey, const wchar_t* name, const std::wstring& val, REGSAM extra = 0) {
    HKEY hk = nullptr;
    if (RegCreateKeyExW(root, subkey, 0, nullptr, 0, KEY_WRITE | extra, nullptr, &hk, nullptr) != ERROR_SUCCESS)
        return false;
    LONG rc = RegSetValueExW(hk, name, 0, REG_SZ,
                             reinterpret_cast<const BYTE*>(val.c_str()),
                             (DWORD)((val.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hk);
    return rc == ERROR_SUCCESS;
}

bool reg_set_dword(HKEY root, const wchar_t* subkey, const wchar_t* name, DWORD val, REGSAM extra = 0) {
    HKEY hk = nullptr;
    if (RegCreateKeyExW(root, subkey, 0, nullptr, 0, KEY_WRITE | extra, nullptr, &hk, nullptr) != ERROR_SUCCESS)
        return false;
    LONG rc = RegSetValueExW(hk, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&val), sizeof(val));
    RegCloseKey(hk);
    return rc == ERROR_SUCCESS;
}

bool reg_get_sz(HKEY root, const wchar_t* subkey, const wchar_t* name, std::wstring& out, REGSAM extra = 0) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ | extra, &hk) != ERROR_SUCCESS) return false;
    DWORD type = 0, cb = 0;
    if (RegQueryValueExW(hk, name, nullptr, &type, nullptr, &cb) != ERROR_SUCCESS ||
        (type != REG_SZ && type != REG_EXPAND_SZ) || cb == 0) {
        RegCloseKey(hk);
        return false;
    }
    std::wstring buf(cb / sizeof(wchar_t), L'\0');
    LONG rc = RegQueryValueExW(hk, name, nullptr, &type, reinterpret_cast<BYTE*>(&buf[0]), &cb);
    RegCloseKey(hk);
    if (rc != ERROR_SUCCESS) return false;
    while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
    out = std::move(buf);
    return true;
}

DWORD reg_get_dword(HKEY root, const wchar_t* subkey, const wchar_t* name, DWORD def = 0, REGSAM extra = 0) {
    HKEY hk = nullptr;
    if (RegOpenKeyExW(root, subkey, 0, KEY_READ | extra, &hk) != ERROR_SUCCESS) return def;
    DWORD type = 0, val = def, cb = sizeof(val);
    if (RegQueryValueExW(hk, name, nullptr, &type, reinterpret_cast<BYTE*>(&val), &cb) != ERROR_SUCCESS ||
        type != REG_DWORD) {
        val = def;
    }
    RegCloseKey(hk);
    return val;
}

std::wstring remove_token_from_list(const std::wstring& list, const std::wstring& needleLower) {
    std::wstring res;
    size_t i = 0;
    while (i < list.size()) {
        while (i < list.size() && (list[i] == L' ' || list[i] == L',')) i++;
        if (i >= list.size()) break;
        size_t j = i;
        while (j < list.size() && list[j] != L' ' && list[j] != L',') j++;
        std::wstring tok = list.substr(i, j - i);
        if (to_lower_w(tok).find(needleLower) == std::wstring::npos) {
            if (!res.empty()) res.push_back(L' ');
            res += tok;
        }
        i = j;
    }
    return res;
}

bool is_our_debugger_str(const std::wstring& dbg) {
    std::wstring low = to_lower_w(dbg);
    return low.find(L"spoofrun") != std::wstring::npos && low.find(L"--ifeo") != std::wstring::npos;
}

} // namespace

bool is_elevated() {
    BOOL admin = FALSE;
    PSID sid = nullptr;
    SID_IDENTIFIER_AUTHORITY ntAuth = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&ntAuth, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &sid)) {
        CheckTokenMembership(nullptr, sid, &admin);
        FreeSid(sid);
    }
    return admin != FALSE;
}

std::wstring find_tool_binary(const wchar_t* name) {
    std::wstring dir = get_exe_dir();
    std::vector<std::wstring> cands = {
        dir + L"\\" + name,
        dir + L"\\..\\x64\\" + name,
        dir + L"\\..\\x86\\" + name,
        dir + L"\\..\\..\\build\\x64\\" + name,
        dir + L"\\..\\..\\build\\x86\\" + name,
    };
    for (const auto& c : cands) {
        if (file_exists_w(c)) return c;
    }
    return L"";
}

bool appinit_set(bool enable, std::wstring& msgOut) {
    const wchar_t* key64 = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Windows";
    const wchar_t* key32 = L"SOFTWARE\\Wow6432Node\\Microsoft\\Windows NT\\CurrentVersion\\Windows";

    std::wstring dll64 = find_tool_binary(L"spoofer64.dll");
    std::wstring dll32 = find_tool_binary(L"spoofer32.dll");
    if (enable && dll64.empty() && dll32.empty()) {
        msgOut = L"spoofer64.dll / spoofer32.dll not found next to this tool";
        return false;
    }

    // Use short 8.3 paths because AppInit_DLLs is space-delimited
    auto to_short = [](const std::wstring& p) -> std::wstring {
        if (p.empty()) return p;
        wchar_t buf[MAX_PATH * 2]{};
        DWORD n = GetShortPathNameW(p.c_str(), buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
        return (n > 0) ? std::wstring(buf, n) : p;
    };

    auto apply_view = [&](const wchar_t* subkey, const std::wstring& dllPath, const wchar_t* needle, REGSAM view) -> bool {
        std::wstring cur;
        reg_get_sz(HKEY_LOCAL_MACHINE, subkey, L"AppInit_DLLs", cur, view);
        std::wstring cleaned = remove_token_from_list(cur, needle);
        if (enable && !dllPath.empty()) {
            std::wstring sp = to_short(dllPath);
            if (!cleaned.empty()) cleaned += L" ";
            cleaned += sp;
            if (!reg_set_sz(HKEY_LOCAL_MACHINE, subkey, L"AppInit_DLLs", cleaned, view)) return false;
            if (!reg_set_dword(HKEY_LOCAL_MACHINE, subkey, L"LoadAppInit_DLLs", 1, view)) return false;
            reg_set_dword(HKEY_LOCAL_MACHINE, subkey, L"RequireSignedAppInit_DLLs", 0, view);
        } else {
            if (!reg_set_sz(HKEY_LOCAL_MACHINE, subkey, L"AppInit_DLLs", cleaned, view)) return false;
            if (cleaned.empty()) {
                reg_set_dword(HKEY_LOCAL_MACHINE, subkey, L"LoadAppInit_DLLs", 0, view);
            }
        }
        return true;
    };

    bool ok64 = apply_view(key64, dll64, L"spoofer64.dll", KEY_WOW64_64KEY);
    bool ok32 = apply_view(key32, dll32, L"spoofer32.dll", KEY_WOW64_64KEY);
    if (!ok64 && !ok32) {
        msgOut = L"cannot open the AppInit registry key (elevation?)";
        return false;
    }
    msgOut = enable ? L"AppInit_DLLs installed in both registry views"
                    : L"AppInit_DLLs cleared in both registry views";
    return true;
}

AppInitStatus appinit_status() {
    AppInitStatus st;
    const wchar_t* key64 = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Windows";
    const wchar_t* key32 = L"SOFTWARE\\Wow6432Node\\Microsoft\\Windows NT\\CurrentVersion\\Windows";
    reg_get_sz(HKEY_LOCAL_MACHINE, key64, L"AppInit_DLLs", st.dlls64, KEY_WOW64_64KEY);
    reg_get_sz(HKEY_LOCAL_MACHINE, key32, L"AppInit_DLLs", st.dlls32, KEY_WOW64_64KEY);
    DWORD l64 = reg_get_dword(HKEY_LOCAL_MACHINE, key64, L"LoadAppInit_DLLs", 0, KEY_WOW64_64KEY);
    DWORD l32 = reg_get_dword(HKEY_LOCAL_MACHINE, key32, L"LoadAppInit_DLLs", 0, KEY_WOW64_64KEY);
    st.enabled64 = (l64 != 0) && (to_lower_w(st.dlls64).find(L"spoofer") != std::wstring::npos);
    st.enabled32 = (l32 != 0) && (to_lower_w(st.dlls32).find(L"spoofer") != std::wstring::npos);
    return st;
}

bool menu_install(const Store& store, std::wstring& msgOut) {
    std::wstring runner = find_tool_binary(L"spoofrun.exe");
    if (runner.empty()) {
        msgOut = L"spoofrun.exe not found next to this tool";
        return false;
    }

    // 1. OS Spoofing context menu (HKLM\SOFTWARE\Classes\exefile\shell\SpoofAs)
    const wchar_t* osBase = L"SOFTWARE\\Classes\\exefile\\shell\\SpoofAs";
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, osBase);
    if (!reg_set_sz(HKEY_LOCAL_MACHINE, osBase, L"MUIVerb", L"Run with spoofed Windows (StarHide)")) {
        msgOut = L"cannot write the context menu key (elevation?)";
        return false;
    }
    reg_set_sz(HKEY_LOCAL_MACHINE, osBase, L"SubCommands", L"");
    reg_set_sz(HKEY_LOCAL_MACHINE, osBase, L"ExtendedSubCommandsKey", L"exefile\\shell\\SpoofAs");
    std::wstring gui = find_tool_binary(L"StarHide.exe");
    if (!gui.empty()) reg_set_sz(HKEY_LOCAL_MACHINE, osBase, L"Icon", gui);

    // Windows Explorer cascading menu supports up to 16 entries cleanly; pick popular presets
    static const char* kMenuOs[] = {
        "winxp-sp3", "win7-sp1-pro", "win8.1-pro", "win10-22h2-pro",
        "win11-23h2-pro", "win11-24h2-pro", "win11-25h2-pro",
        "srv2019-std", "srv2022-std", "srv2025-std",
        "srv-as-win10-22h2-pro", "srv-as-win11-23h2-pro"
    };
    int count = 0;
    for (const char* pid : kMenuOs) {
        const OsProfile* p = store.find_os(pid);
        if (!p) continue;
        wchar_t sub[256];
        swprintf(sub, 256, L"%ls\\shell\\%02d", osBase, count);
        wchar_t label[256];
        swprintf(label, 256, L"%ls  (%lu.%lu.%lu)",
                 utf8_to_wide(p->label).c_str(),
                 (unsigned long)p->major, (unsigned long)p->minor, (unsigned long)p->build);
        reg_set_sz(HKEY_LOCAL_MACHINE, sub, L"MUIVerb", label);
        std::wstring cmdKey = std::wstring(sub) + L"\\command";
        std::wstring cmd = L"\"" + runner + L"\" --profile " + utf8_to_wide(p->id) + L" -- \"%1\"";
        reg_set_sz(HKEY_LOCAL_MACHINE, cmdKey.c_str(), nullptr, cmd);
        count++;
    }

    // 2. Device Spoofing context menu (HKLM\SOFTWARE\Classes\exefile\shell\SpoofDeviceAs)
    const wchar_t* devBase = L"SOFTWARE\\Classes\\exefile\\shell\\SpoofDeviceAs";
    RegDeleteTreeW(HKEY_LOCAL_MACHINE, devBase);
    reg_set_sz(HKEY_LOCAL_MACHINE, devBase, L"MUIVerb", L"Run with spoofed Device (StarHide)");
    reg_set_sz(HKEY_LOCAL_MACHINE, devBase, L"SubCommands", L"");
    reg_set_sz(HKEY_LOCAL_MACHINE, devBase, L"ExtendedSubCommandsKey", L"exefile\\shell\\SpoofDeviceAs");
    if (!gui.empty()) reg_set_sz(HKEY_LOCAL_MACHINE, devBase, L"Icon", gui);

    static const char* kMenuDev[] = {
        "dell-xps-13-9340", "lenovo-thinkpad-x1-carbon-g12", "hp-elitebook-840-g11",
        "asus-rog-zephyrus-g16", "apple-macbook-pro-16-1", "ms-surface-laptop-studio-2",
        "acer-swift-go-14", "msi-raider-ge78-hx", "samsung-galaxy-book4-ultra",
        "razer-blade-16-2024", "gigabyte-aorus-17x", "framework-13-amd-7040",
        "valve-steam-deck-oled", "stealth-baremetal-desktop", "stealth-baremetal-laptop"
    };
    int dcount = 0;
    for (const char* did : kMenuDev) {
        const DeviceProfile* d = store.find_device(did);
        if (!d) continue;
        wchar_t sub[256];
        swprintf(sub, 256, L"%ls\\shell\\%02d", devBase, dcount);
        reg_set_sz(HKEY_LOCAL_MACHINE, sub, L"MUIVerb", utf8_to_wide(d->label));
        std::wstring cmdKey = std::wstring(sub) + L"\\command";
        std::wstring cmd = L"\"" + runner + L"\" --device " + utf8_to_wide(d->id) + L" -- \"%1\"";
        reg_set_sz(HKEY_LOCAL_MACHINE, cmdKey.c_str(), nullptr, cmd);
        dcount++;
    }

    wchar_t buf[128];
    swprintf(buf, 128, L"%d OS + %d Device menu entries installed", count, dcount);
    msgOut = buf;
    return true;
}

bool menu_remove(std::wstring& msgOut) {
    LONG r1 = RegDeleteTreeW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Classes\\exefile\\shell\\SpoofAs");
    LONG r2 = RegDeleteTreeW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Classes\\exefile\\shell\\SpoofDeviceAs");
    if (r1 != ERROR_SUCCESS && r1 != ERROR_FILE_NOT_FOUND &&
        r2 != ERROR_SUCCESS && r2 != ERROR_FILE_NOT_FOUND) {
        msgOut = L"cannot remove the context menu key (elevation?)";
        return false;
    }
    msgOut = L"context menu removed";
    return true;
}

int menu_status_count() {
    HKEY hk = nullptr;
    int total = 0;
    const wchar_t* keys[2] = {
        L"SOFTWARE\\Classes\\exefile\\shell\\SpoofAs\\shell",
        L"SOFTWARE\\Classes\\exefile\\shell\\SpoofDeviceAs\\shell"
    };
    for (auto k : keys) {
        if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, k, 0, KEY_READ, &hk) == ERROR_SUCCESS) {
            DWORD subs = 0;
            RegQueryInfoKeyW(hk, nullptr, nullptr, nullptr, &subs, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
            total += (int)subs;
            RegCloseKey(hk);
        }
    }
    return total;
}

bool ifeo_add(const std::wstring& exePathOrName, std::wstring& msgOut) {
    std::wstring base = extract_basename(exePathOrName);
    if (base.empty()) {
        msgOut = L"no executable name given";
        return false;
    }
    std::wstring shim = find_tool_binary(L"spoofrunw.exe");
    if (shim.empty()) shim = find_tool_binary(L"spoofrun.exe");
    if (shim.empty()) {
        msgOut = L"spoofrunw.exe was not found next to this tool";
        return false;
    }
    std::wstring subkey = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\" + base;
    std::wstring existing;
    if (reg_get_sz(HKEY_LOCAL_MACHINE, subkey.c_str(), L"Debugger", existing) && !existing.empty()) {
        if (!is_our_debugger_str(existing)) {
            msgOut = L"'" + base + L"' already has a Debugger entry from another tool; not touching it: " + existing;
            return false;
        }
    }
    std::wstring val = L"\"" + shim + L"\" --ifeo";
    if (!reg_set_sz(HKEY_LOCAL_MACHINE, subkey.c_str(), L"Debugger", val)) {
        msgOut = L"cannot write the IFEO key (elevation?)";
        return false;
    }
    msgOut = L"IFEO entry installed for " + base;
    return true;
}

bool ifeo_remove(const std::wstring& exePathOrName, std::wstring& msgOut) {
    std::wstring base = extract_basename(exePathOrName);
    if (base.empty()) { msgOut = L"no executable name given"; return false; }
    std::wstring subkey = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\" + base;
    std::wstring existing;
    if (!reg_get_sz(HKEY_LOCAL_MACHINE, subkey.c_str(), L"Debugger", existing) || existing.empty()) {
        msgOut = L"no spoof entry for '" + base + L"'";
        return false;
    }
    if (!is_our_debugger_str(existing)) {
        msgOut = L"'" + base + L"' has a Debugger entry from something else; not touching it.";
        return false;
    }
    HKEY hk = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, subkey.c_str(), 0, KEY_WRITE, &hk) != ERROR_SUCCESS) {
        msgOut = L"cannot write the IFEO key (elevation?)";
        return false;
    }
    RegDeleteValueW(hk, L"Debugger");
    RegCloseKey(hk);
    msgOut = L"IFEO entry removed for " + base;
    return true;
}

std::vector<IfeoEntry> ifeo_list() {
    std::vector<IfeoEntry> out;
    HKEY hk = nullptr;
    const wchar_t* root = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options";
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, root, 0, KEY_READ, &hk) != ERROR_SUCCESS) return out;
    DWORD idx = 0;
    wchar_t name[260];
    while (true) {
        DWORD nlen = 260;
        if (RegEnumKeyExW(hk, idx++, name, &nlen, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        std::wstring sub = std::wstring(root) + L"\\" + name;
        std::wstring dbg;
        if (reg_get_sz(HKEY_LOCAL_MACHINE, sub.c_str(), L"Debugger", dbg) && !dbg.empty()) {
            IfeoEntry e;
            e.exeName = name;
            e.debugger = dbg;
            e.isOurs = is_our_debugger_str(dbg);
            if (e.isOurs) {
                std::wstring path = dbg;
                if (!path.empty() && path.front() == L'"') {
                    size_t q = path.find(L'"', 1);
                    if (q != std::wstring::npos) path = path.substr(1, q - 1);
                } else {
                    size_t sp = path.find(L' ');
                    if (sp != std::wstring::npos) path = path.substr(0, sp);
                }
                e.stale = !file_exists_w(path);
            }
            out.push_back(std::move(e));
        }
    }
    RegCloseKey(hk);
    return out;
}

bool ifeo_is_installed_for(const std::wstring& exeName) {
    std::wstring base = extract_basename(exeName);
    std::wstring sub = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Image File Execution Options\\" + base;
    std::wstring dbg;
    return reg_get_sz(HKEY_LOCAL_MACHINE, sub.c_str(), L"Debugger", dbg) && is_our_debugger_str(dbg);
}

} // namespace sh
#endif
