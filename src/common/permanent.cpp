#include "permanent.h"
#include "json.hpp"
#include "system_integration.h"

#include <cstdio>
#include <ctime>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace sh {

namespace {

std::string utc_now_iso() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
                  tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                  tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
}

bool read_file_str(const std::wstring& path, std::string& out) {
#ifdef _WIN32
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 0 || sz.QuadPart > 16 * 1024 * 1024) {
        CloseHandle(h);
        return false;
    }
    out.resize((size_t)sz.QuadPart);
    DWORD got = 0;
    ReadFile(h, &out[0], (DWORD)sz.QuadPart, &got, nullptr);
    CloseHandle(h);
    out.resize(got);
    return true;
#else
    std::ifstream ifs(wide_to_utf8(path), std::ios::binary);
    if (!ifs) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
#endif
}

bool write_file_str(const std::wstring& path, const std::string& data) {
#ifdef _WIN32
    std::wstring dir = get_program_data_spoof_dir();
    CreateDirectoryW(dir.c_str(), nullptr);
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD w = 0;
    bool ok = WriteFile(h, data.data(), (DWORD)data.size(), &w, nullptr) && w == data.size();
    CloseHandle(h);
    return ok;
#else
    std::ofstream ofs(wide_to_utf8(path), std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    ofs.write(data.data(), (std::streamsize)data.size());
    return ofs.good();
#endif
}

bool file_exists_p(const std::wstring& path) {
#ifdef _WIN32
    DWORD a = GetFileAttributesW(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
#else
    std::ifstream f(wide_to_utf8(path));
    return f.good();
#endif
}

struct TargetRegSpec {
    const char* area;
    const char* keyPath;
    const char* valueName;
    bool isDword;
};

static const TargetRegSpec kTrackedKeys[] = {
    // BIOS / SystemInformation
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "SystemManufacturer", false },
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "SystemProductName", false },
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "SystemFamily", false },
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "SystemSKU", false },
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "SystemVersion", false },
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "BaseBoardManufacturer", false },
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "BaseBoardProduct", false },
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "BaseBoardVersion", false },
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "BIOSVendor", false },
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "BIOSVersion", false },
    { "BIOS",   "HARDWARE\\DESCRIPTION\\System\\BIOS", "BIOSReleaseDate", false },

    { "SysInfo","SYSTEM\\CurrentControlSet\\Control\\SystemInformation", "SystemManufacturer", false },
    { "SysInfo","SYSTEM\\CurrentControlSet\\Control\\SystemInformation", "SystemProductName", false },
    { "SysInfo","SYSTEM\\CurrentControlSet\\Control\\SystemInformation", "SystemFamily", false },
    { "SysInfo","SYSTEM\\CurrentControlSet\\Control\\SystemInformation", "SystemSKU", false },
    { "SysInfo","SYSTEM\\CurrentControlSet\\Control\\SystemInformation", "SystemVersion", false },
    { "SysInfo","SYSTEM\\CurrentControlSet\\Control\\SystemInformation", "BIOSVersion", false },
    { "SysInfo","SYSTEM\\CurrentControlSet\\Control\\SystemInformation", "BIOSReleaseDate", false },
    { "SysInfo","SYSTEM\\CurrentControlSet\\Control\\SystemInformation", "ComputerHardwareId", false },

    { "OEM",    "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\OEMInformation", "Manufacturer", false },
    { "OEM",    "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\OEMInformation", "Model", false },
    { "OEM",    "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\OEMInformation", "SupportURL", false },

    { "CPU",    "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "ProcessorNameString", false },
    { "CPU",    "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", "VendorIdentifier", false },

    { "ID",     "SOFTWARE\\Microsoft\\Cryptography", "MachineGuid", false },
    { "ID",     "SOFTWARE\\Microsoft\\SQMClient", "MachineId", false },
    { "ID",     "SYSTEM\\CurrentControlSet\\Control\\IDConfigDB\\Hardware Profiles\\0001", "HwProfileGuid", false },

    { "OS",     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "ProductName", false },
    { "OS",     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "EditionID", false },
    { "OS",     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "DisplayVersion", false },
    { "OS",     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "ReleaseId", false },
    { "OS",     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "CurrentBuildNumber", false },
    { "OS",     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "CurrentBuild", false },
    { "OS",     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "InstallationType", false },
    { "OS",     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "BuildLabEx", false },
    { "OS",     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "CSDVersion", false },
    { "OS",     "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "UBR", true },
};

#ifdef _WIN32
bool reg_read_entry(const std::string& keyPath, const std::string& valName, RegBackupEntry& out) {
    out.keyPath = keyPath;
    out.valueName = valName;
    out.existed = false;
    out.strVal.clear();
    out.dwordVal = 0;

    HKEY hk = nullptr;
    std::wstring kp = utf8_to_wide(keyPath);
    std::wstring vn = utf8_to_wide(valName);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kp.c_str(), 0, KEY_READ | KEY_WOW64_64KEY, &hk) != ERROR_SUCCESS)
        return false;

    DWORD type = 0, cb = 0;
    LONG rc = RegQueryValueExW(hk, vn.c_str(), nullptr, &type, nullptr, &cb);
    if (rc != ERROR_SUCCESS) {
        RegCloseKey(hk);
        return false;
    }
    out.existed = true;
    out.regType = type;
    if (type == REG_DWORD && cb >= sizeof(DWORD)) {
        DWORD dw = 0;
        RegQueryValueExW(hk, vn.c_str(), nullptr, &type, reinterpret_cast<BYTE*>(&dw), &cb);
        out.dwordVal = dw;
    } else if ((type == REG_SZ || type == REG_EXPAND_SZ) && cb > 0) {
        std::wstring buf(cb / sizeof(wchar_t) + 1, L'\0');
        if (RegQueryValueExW(hk, vn.c_str(), nullptr, &type, reinterpret_cast<BYTE*>(&buf[0]), &cb) == ERROR_SUCCESS) {
            while (!buf.empty() && buf.back() == L'\0') buf.pop_back();
            out.strVal = wide_to_utf8(buf);
        }
    }
    RegCloseKey(hk);
    return true;
}

bool reg_write_sz_hklm(const std::string& keyPath, const std::string& valName, const std::string& val) {
    HKEY hk = nullptr;
    std::wstring kp = utf8_to_wide(keyPath);
    std::wstring vn = utf8_to_wide(valName);
    std::wstring wv = utf8_to_wide(val);
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, kp.c_str(), 0, nullptr, 0,
                        KEY_WRITE | KEY_WOW64_64KEY, nullptr, &hk, nullptr) != ERROR_SUCCESS)
        return false;
    LONG rc = RegSetValueExW(hk, vn.c_str(), 0, REG_SZ,
                             reinterpret_cast<const BYTE*>(wv.c_str()),
                             (DWORD)((wv.size() + 1) * sizeof(wchar_t)));
    RegCloseKey(hk);
    return rc == ERROR_SUCCESS;
}

bool reg_write_dw_hklm(const std::string& keyPath, const std::string& valName, uint32_t val) {
    HKEY hk = nullptr;
    std::wstring kp = utf8_to_wide(keyPath);
    std::wstring vn = utf8_to_wide(valName);
    if (RegCreateKeyExW(HKEY_LOCAL_MACHINE, kp.c_str(), 0, nullptr, 0,
                        KEY_WRITE | KEY_WOW64_64KEY, nullptr, &hk, nullptr) != ERROR_SUCCESS)
        return false;
    DWORD dw = val;
    LONG rc = RegSetValueExW(hk, vn.c_str(), 0, REG_DWORD, reinterpret_cast<const BYTE*>(&dw), sizeof(dw));
    RegCloseKey(hk);
    return rc == ERROR_SUCCESS;
}

bool reg_delete_val_hklm(const std::string& keyPath, const std::string& valName) {
    HKEY hk = nullptr;
    std::wstring kp = utf8_to_wide(keyPath);
    std::wstring vn = utf8_to_wide(valName);
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, kp.c_str(), 0, KEY_WRITE | KEY_WOW64_64KEY, &hk) != ERROR_SUCCESS)
        return false;
    LONG rc = RegDeleteValueW(hk, vn.c_str());
    RegCloseKey(hk);
    return rc == ERROR_SUCCESS || rc == ERROR_FILE_NOT_FOUND;
}

void write_all_cpus_reg(const std::string& cpuName, const std::string& vendorId) {
    HKEY hRoot = nullptr;
    const wchar_t* rootPath = L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor";
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, rootPath, 0, KEY_READ | KEY_WOW64_64KEY, &hRoot) != ERROR_SUCCESS)
        return;
    DWORD idx = 0;
    wchar_t sub[64];
    while (true) {
        DWORD n = 64;
        if (RegEnumKeyExW(hRoot, idx++, sub, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        std::string kp = "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\" + wide_to_utf8(sub);
        if (!cpuName.empty()) reg_write_sz_hklm(kp, "ProcessorNameString", cpuName);
        if (!vendorId.empty()) reg_write_sz_hklm(kp, "VendorIdentifier", vendorId);
    }
    RegCloseKey(hRoot);
}

int write_nic_mac_reg(const uint8_t mac[6], bool clearOnly) {
    int updated = 0;
    const wchar_t* nicClass = L"SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e972-e325-11ce-bfc1-08002be10318}";
    HKEY hRoot = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, nicClass, 0, KEY_READ | KEY_WOW64_64KEY, &hRoot) != ERROR_SUCCESS)
        return 0;
    DWORD idx = 0;
    wchar_t sub[64];
    while (true) {
        DWORD n = 64;
        if (RegEnumKeyExW(hRoot, idx++, sub, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS) break;
        if (wcslen(sub) != 4) continue; // 0000, 0001, ...
        std::string kp = "SYSTEM\\CurrentControlSet\\Control\\Class\\{4d36e972-e325-11ce-bfc1-08002be10318}\\" + wide_to_utf8(sub);
        RegBackupEntry drvDesc;
        if (!reg_read_entry(kp, "DriverDesc", drvDesc) || !drvDesc.existed) continue;
        std::string low = to_lower_a(drvDesc.strVal);
        if (low.find("wan miniport") != std::string::npos ||
            low.find("kernel debug") != std::string::npos ||
            low.find("loopback") != std::string::npos) continue;

        if (clearOnly) {
            reg_delete_val_hklm(kp, "NetworkAddress");
            updated++;
        } else {
            char macHex[16];
            // Windows NetworkAddress requires 12 uppercase hex chars without colons
            uint8_t m5 = (uint8_t)((mac[5] + updated) & 0xFF);
            std::snprintf(macHex, sizeof(macHex), "%02X%02X%02X%02X%02X%02X",
                          mac[0], mac[1], mac[2], mac[3], mac[4], m5);
            if (reg_write_sz_hklm(kp, "NetworkAddress", macHex)) updated++;
        }
    }
    RegCloseKey(hRoot);
    return updated;
}

void set_boot_reapply_entry(bool enable) {
    const std::string runKey = "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run";
    if (!enable) {
        reg_delete_val_hklm(runKey, "StarHidePermReapply");
        return;
    }
    std::wstring ctl = find_tool_binary(L"spoofctl.exe");
    if (!ctl.empty()) {
        std::string cmd = "\"" + wide_to_utf8(ctl) + "\" perm reapply --quiet";
        reg_write_sz_hklm(runKey, "StarHidePermReapply", cmd);
    }
}
#endif

} // namespace

std::wstring get_perm_state_path() {
    return get_program_data_spoof_dir() + L"\\permanent.json";
}

std::wstring get_perm_backup_path() {
    return get_program_data_spoof_dir() + L"\\backup_original.json";
}

bool load_perm_state(PermState& out) {
    out = PermState{};
    std::string raw;
    if (!read_file_str(get_perm_state_path(), raw)) return false;
    JsonValue root;
    std::string err;
    JsonParser p(raw);
    if (!p.parse(root, err) || !root.is_object()) return false;
    out.active = root.boolean("active", false);
    out.deviceId = root.str("deviceId");
    out.osId = root.str("osId");
    out.appliedAtUtc = root.str("appliedAtUtc");
    out.effectiveSerial = root.str("effectiveSerial");
    out.effectiveUuid = root.str("effectiveUuid");
    out.effectiveMachineGuid = root.str("effectiveMachineGuid");
    out.effectiveMac = root.str("effectiveMac");
    out.effectiveHostname = root.str("effectiveHostname");
    if (const JsonValue* o = root.find("options"); o && o->is_object()) {
        out.options.applyBiosReg = o->boolean("applyBiosReg", true);
        out.options.applyCpuReg = o->boolean("applyCpuReg", true);
        out.options.applyMachineIds = o->boolean("applyMachineIds", true);
        out.options.applyMacReg = o->boolean("applyMacReg", false);
        out.options.applyHostname = o->boolean("applyHostname", false);
        out.options.applyOsReg = o->boolean("applyOsReg", false);
        out.options.installBootReapply = o->boolean("installBootReapply", true);
        out.options.randomizeSerials = o->boolean("randomizeSerials", false);
        if (const JsonValue* sd = o->find("serialSeed"); sd && sd->is_number())
            out.options.serialSeed = (uint64_t)sd->ival;
    }
    return true;
}

bool save_perm_state(const PermState& st, std::wstring* errOut) {
    JsonValue root = JsonValue::make_object();
    root.set("abi", JsonValue::make_int(2));
    root.set("active", JsonValue::make_bool(st.active));
    root.set("deviceId", JsonValue::make_str(st.deviceId));
    root.set("osId", JsonValue::make_str(st.osId));
    root.set("appliedAtUtc", JsonValue::make_str(st.appliedAtUtc));
    root.set("effectiveSerial", JsonValue::make_str(st.effectiveSerial));
    root.set("effectiveUuid", JsonValue::make_str(st.effectiveUuid));
    root.set("effectiveMachineGuid", JsonValue::make_str(st.effectiveMachineGuid));
    root.set("effectiveMac", JsonValue::make_str(st.effectiveMac));
    root.set("effectiveHostname", JsonValue::make_str(st.effectiveHostname));

    JsonValue o = JsonValue::make_object();
    o.set("applyBiosReg", JsonValue::make_bool(st.options.applyBiosReg));
    o.set("applyCpuReg", JsonValue::make_bool(st.options.applyCpuReg));
    o.set("applyMachineIds", JsonValue::make_bool(st.options.applyMachineIds));
    o.set("applyMacReg", JsonValue::make_bool(st.options.applyMacReg));
    o.set("applyHostname", JsonValue::make_bool(st.options.applyHostname));
    o.set("applyOsReg", JsonValue::make_bool(st.options.applyOsReg));
    o.set("installBootReapply", JsonValue::make_bool(st.options.installBootReapply));
    o.set("randomizeSerials", JsonValue::make_bool(st.options.randomizeSerials));
    o.set("serialSeed", JsonValue::make_int((int64_t)st.options.serialSeed));
    root.set("options", std::move(o));

    if (!write_file_str(get_perm_state_path(), json_dump(root))) {
        if (errOut) *errOut = L"Cannot write permanent.json (run as Administrator)";
        return false;
    }
    return true;
}

bool perm_backup_exists() {
    return file_exists_p(get_perm_backup_path());
}

bool load_perm_backup(PermSnapshot& out) {
    out = PermSnapshot{};
    std::string raw;
    if (!read_file_str(get_perm_backup_path(), raw)) return false;
    JsonValue root;
    std::string err;
    JsonParser p(raw);
    if (!p.parse(root, err) || !root.is_object()) return false;
    out.createdAtUtc = root.str("createdAtUtc");
    out.originalHostname = root.str("originalHostname");
    if (const JsonValue* arr = root.find("entries"); arr && arr->is_array()) {
        for (const auto& item : arr->arr) {
            if (!item.is_object()) continue;
            RegBackupEntry e;
            e.keyPath = item.str("keyPath");
            e.valueName = item.str("valueName");
            e.regType = item.u32("regType", 1);
            e.existed = item.boolean("existed", false);
            e.strVal = item.str("strVal");
            e.dwordVal = item.u32("dwordVal", 0);
            out.entries.push_back(std::move(e));
        }
    }
    return true;
}

bool perm_create_backup(bool forceOverwrite, std::wstring& msgOut) {
    if (perm_backup_exists() && !forceOverwrite) {
        msgOut = L"Original registry backup already exists at " + get_perm_backup_path();
        return true;
    }

    PermSnapshot snap;
    snap.createdAtUtc = utc_now_iso();
#ifdef _WIN32
    wchar_t host[256]{};
    DWORD hlen = 256;
    if (GetComputerNameExW(ComputerNamePhysicalDnsHostname, host, &hlen)) {
        snap.originalHostname = wide_to_utf8(host);
    }
    for (const auto& spec : kTrackedKeys) {
        RegBackupEntry e;
        reg_read_entry(spec.keyPath, spec.valueName, e);
        snap.entries.push_back(std::move(e));
    }
#endif

    JsonValue root = JsonValue::make_object();
    root.set("abi", JsonValue::make_int(2));
    root.set("createdAtUtc", JsonValue::make_str(snap.createdAtUtc));
    root.set("originalHostname", JsonValue::make_str(snap.originalHostname));
    JsonValue arr = JsonValue::make_array();
    for (const auto& e : snap.entries) {
        JsonValue item = JsonValue::make_object();
        item.set("keyPath", JsonValue::make_str(e.keyPath));
        item.set("valueName", JsonValue::make_str(e.valueName));
        item.set("regType", JsonValue::make_int(e.regType));
        item.set("existed", JsonValue::make_bool(e.existed));
        item.set("strVal", JsonValue::make_str(e.strVal));
        item.set("dwordVal", JsonValue::make_int(e.dwordVal));
        arr.arr.push_back(std::move(item));
    }
    root.set("entries", std::move(arr));

    if (!write_file_str(get_perm_backup_path(), json_dump(root))) {
        msgOut = L"Failed to write backup file (run as Administrator)";
        return false;
    }
    msgOut = L"Original registry snapshot saved (" + std::to_wstring(snap.entries.size()) + L" values) -> " + get_perm_backup_path();
    return true;
}

bool perm_apply_device(const Store& store, const std::string& deviceId,
                       const PermOptions& opts, std::wstring& msgOut) {
    const DeviceProfile* d = store.find_device(deviceId);
    if (!d) {
        msgOut = L"Unknown device profile id: " + utf8_to_wide(deviceId);
        return false;
    }

    // Always ensure original registry backup exists before first permanent write!
    std::wstring bkMsg;
    if (!perm_backup_exists()) {
        perm_create_backup(false, bkMsg);
    }

    ResolvedSpoof r;
    r.hasDevice = true;
    r.device = *d;
    r.features.randomizeSerials = opts.randomizeSerials;
    r.features.serialSeed = opts.serialSeed;
    if (r.features.randomizeSerials && r.features.serialSeed == 0) {
        r.features.serialSeed = generate_random_seed();
    }
    populate_effective_device_ids(r);

    int written = 0;
#ifdef _WIN32
    if (opts.applyBiosReg) {
        const std::string biosKeys[2] = {
            "HARDWARE\\DESCRIPTION\\System\\BIOS",
            "SYSTEM\\CurrentControlSet\\Control\\SystemInformation"
        };
        for (const auto& kp : biosKeys) {
            if (reg_write_sz_hklm(kp, "SystemManufacturer", d->systemManufacturer)) written++;
            if (reg_write_sz_hklm(kp, "SystemProductName", d->systemProductName)) written++;
            if (reg_write_sz_hklm(kp, "SystemFamily", d->systemFamily)) written++;
            if (reg_write_sz_hklm(kp, "SystemSKU", d->systemSku)) written++;
            if (reg_write_sz_hklm(kp, "SystemVersion", d->systemVersion)) written++;
            if (reg_write_sz_hklm(kp, "BIOSVersion", d->biosVersion)) written++;
            if (reg_write_sz_hklm(kp, "BIOSReleaseDate", d->biosReleaseDate)) written++;
        }
        reg_write_sz_hklm("HARDWARE\\DESCRIPTION\\System\\BIOS", "BaseBoardManufacturer", d->boardManufacturer);
        reg_write_sz_hklm("HARDWARE\\DESCRIPTION\\System\\BIOS", "BaseBoardProduct", d->boardProduct);
        reg_write_sz_hklm("HARDWARE\\DESCRIPTION\\System\\BIOS", "BaseBoardVersion", d->boardVersion);
        reg_write_sz_hklm("HARDWARE\\DESCRIPTION\\System\\BIOS", "BIOSVendor", d->biosVendor);
        reg_write_sz_hklm("SYSTEM\\CurrentControlSet\\Control\\SystemInformation", "ComputerHardwareId",
                          "{" + to_lower_a(r.effectiveUuid) + "}");

        const std::string oem = "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\OEMInformation";
        reg_write_sz_hklm(oem, "Manufacturer", d->systemManufacturer);
        reg_write_sz_hklm(oem, "Model", d->systemProductName);
        if (!d->oemSupportUrl.empty()) reg_write_sz_hklm(oem, "SupportURL", d->oemSupportUrl);
    }

    if (opts.applyCpuReg && !d->processorName.empty()) {
        std::string vid = (d->processorManufacturer.find("AMD") != std::string::npos ||
                           d->processorManufacturer.find("Advanced Micro") != std::string::npos)
                          ? "AuthenticAMD" : "GenuineIntel";
        write_all_cpus_reg(d->processorName, vid);
        written += 2;
    }

    if (opts.applyMachineIds) {
        if (reg_write_sz_hklm("SOFTWARE\\Microsoft\\Cryptography", "MachineGuid", r.effectiveMachineGuid)) written++;
        if (reg_write_sz_hklm("SOFTWARE\\Microsoft\\SQMClient", "MachineId", "{" + r.effectiveUuid + "}")) written++;
        if (reg_write_sz_hklm("SYSTEM\\CurrentControlSet\\Control\\IDConfigDB\\Hardware Profiles\\0001",
                              "HwProfileGuid", r.effectiveHwProfileGuid)) written++;
    }

    if (opts.applyMacReg) {
        written += write_nic_mac_reg(r.effectiveMac, false);
    }

    if (opts.applyHostname && !r.effectiveHostname.empty()) {
        std::wstring wh = utf8_to_wide(r.effectiveHostname);
        if (SetComputerNameExW(ComputerNamePhysicalDnsHostname, wh.c_str())) written++;
    }

    if (written == 0) {
        msgOut = L"Could not write HKLM registry keys. Please run StarHide as Administrator.";
        return false;
    }
    set_boot_reapply_entry(opts.installBootReapply);
#endif

    // Persist permanent.json (preserving any existing osId)
    PermState st;
    load_perm_state(st);
    st.active = true;
    st.deviceId = deviceId;
    st.options = opts;
    st.options.serialSeed = r.features.serialSeed;
    st.appliedAtUtc = utc_now_iso();
    st.effectiveSerial = r.effectiveSerial;
    st.effectiveUuid = r.effectiveUuid;
    st.effectiveMachineGuid = r.effectiveMachineGuid;
    st.effectiveMac = format_mac_string(r.effectiveMac, ':');
    st.effectiveHostname = r.effectiveHostname;
    save_perm_state(st);

    // Also update globalDevice in active.json so runtime SMBIOS/WMI hooks stay consistent
    Store mutableStore = store;
    mutableStore.globalDevice = deviceId;
    mutableStore.features.randomizeSerials = opts.randomizeSerials;
    mutableStore.features.serialSeed = r.features.serialSeed;
    save_active_state(mutableStore);

    msgOut = L"Permanently applied device '" + utf8_to_wide(d->label) + L"' (" +
             std::to_wstring(written) + L" registry writes" +
             (opts.installBootReapply ? L" + boot auto-reapply enabled" : L"") + L").";
    return true;
}

bool perm_apply_os(const Store& store, const std::string& osId, std::wstring& msgOut) {
    const OsProfile* p = store.find_os(osId);
    if (!p) {
        msgOut = L"Unknown OS profile id: " + utf8_to_wide(osId);
        return false;
    }
    std::wstring bkMsg;
    if (!perm_backup_exists()) perm_create_backup(false, bkMsg);

    int written = 0;
#ifdef _WIN32
    const std::string cv = "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    if (reg_write_sz_hklm(cv, "ProductName", p->productName)) written++;
    if (!p->editionId.empty() && reg_write_sz_hklm(cv, "EditionID", p->editionId)) written++;
    if (!p->displayVersion.empty()) {
        if (reg_write_sz_hklm(cv, "DisplayVersion", p->displayVersion)) written++;
        reg_write_sz_hklm(cv, "ReleaseId", p->displayVersion);
    }
    if (reg_write_sz_hklm(cv, "CurrentBuildNumber", std::to_string(p->build))) written++;
    reg_write_sz_hklm(cv, "CurrentBuild", std::to_string(p->build));
    reg_write_dw_hklm(cv, "UBR", p->ubr);
    if (!p->installationType.empty()) reg_write_sz_hklm(cv, "InstallationType", p->installationType);
    if (!p->buildLabEx.empty()) reg_write_sz_hklm(cv, "BuildLabEx", p->buildLabEx);
    reg_write_sz_hklm(cv, "CSDVersion", p->csdVersion);

    if (written == 0) {
        msgOut = L"Could not write OS CurrentVersion registry keys. Run StarHide as Administrator.";
        return false;
    }
#endif

    PermState st;
    load_perm_state(st);
    st.active = true;
    st.osId = osId;
    st.options.applyOsReg = true;
    st.appliedAtUtc = utc_now_iso();
    save_perm_state(st);

    Store mutableStore = store;
    mutableStore.globalOs = osId;
    save_active_state(mutableStore);

    msgOut = L"Permanently applied OS metadata '" + utf8_to_wide(p->label) + L"' (" +
             std::to_wstring(written) + L" registry writes).";
    return true;
}

bool perm_reapply_saved(const Store& store, std::wstring& msgOut) {
    PermState st;
    if (!load_perm_state(st) || !st.active) {
        msgOut = L"No active permanent profile to reapply.";
        return true;
    }
    bool ok = true;
    std::wstring m1, m2;
    if (!st.deviceId.empty()) {
        ok &= perm_apply_device(store, st.deviceId, st.options, m1);
    }
    if (!st.osId.empty() && st.options.applyOsReg) {
        ok &= perm_apply_os(store, st.osId, m2);
    }
    msgOut = m1 + (m1.empty() || m2.empty() ? L"" : L" | ") + m2;
    return ok;
}

bool perm_restore_backup(std::wstring& msgOut) {
    PermSnapshot snap;
    if (!load_perm_backup(snap)) {
        msgOut = L"No original backup found at " + get_perm_backup_path();
        return false;
    }

    int restored = 0;
#ifdef _WIN32
    for (const auto& e : snap.entries) {
        if (e.existed) {
            if (e.regType == REG_DWORD) {
                if (reg_write_dw_hklm(e.keyPath, e.valueName, e.dwordVal)) restored++;
            } else {
                if (reg_write_sz_hklm(e.keyPath, e.valueName, e.strVal)) restored++;
            }
        } else {
            reg_delete_val_hklm(e.keyPath, e.valueName);
        }
    }
    uint8_t zeroMac[6]{};
    write_nic_mac_reg(zeroMac, true);
    if (!snap.originalHostname.empty()) {
        SetComputerNameExW(ComputerNamePhysicalDnsHostname, utf8_to_wide(snap.originalHostname).c_str());
    }
    set_boot_reapply_entry(false);
#endif

    PermState cleared;
    cleared.active = false;
    save_perm_state(cleared);

    msgOut = L"Restored " + std::to_wstring(restored) + L" original registry values and removed boot auto-reapply.";
    return true;
}

std::vector<PermDiffRow> perm_get_diff() {
    std::vector<PermDiffRow> rows;
    PermSnapshot snap;
    bool hasSnap = load_perm_backup(snap);

    auto find_orig = [&](const std::string& kp, const std::string& vn) -> std::string {
        if (!hasSnap) return "(no backup)";
        for (const auto& e : snap.entries) {
            if (e.keyPath == kp && e.valueName == vn) {
                if (!e.existed) return "(absent)";
                return (e.regType == 4) ? std::to_string(e.dwordVal) : e.strVal;
            }
        }
        return "(untracked)";
    };

    for (const auto& spec : kTrackedKeys) {
        PermDiffRow row;
        row.area = spec.area;
        row.field = spec.valueName;
        row.originalVal = find_orig(spec.keyPath, spec.valueName);
#ifdef _WIN32
        RegBackupEntry cur;
        if (reg_read_entry(spec.keyPath, spec.valueName, cur) && cur.existed) {
            row.currentVal = (cur.regType == REG_DWORD) ? std::to_string(cur.dwordVal) : cur.strVal;
        } else {
            row.currentVal = "(absent)";
        }
#else
        row.currentVal = "(linux-test)";
#endif
        rows.push_back(std::move(row));
    }
    return rows;
}

} // namespace sh
