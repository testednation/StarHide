#include "store.h"
#include "json.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <fstream>
#include <set>
#include <sstream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace sh {

namespace {

uint64_t splitmix64(uint64_t& x) {
    uint64_t z = (x += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

uint64_t fnv1a_64(const std::string& s) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

bool read_file_bytes(const std::wstring& path, std::string& out) {
#ifdef _WIN32
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz{};
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart < 0 || sz.QuadPart > 64 * 1024 * 1024) {
        CloseHandle(h);
        return false;
    }
    out.resize((size_t)sz.QuadPart);
    DWORD total = 0;
    while (total < (DWORD)sz.QuadPart) {
        DWORD got = 0;
        if (!ReadFile(h, &out[total], (DWORD)sz.QuadPart - total, &got, nullptr) || got == 0) break;
        total += got;
    }
    CloseHandle(h);
    out.resize(total);
    return true;
#else
    std::string p = wide_to_utf8(path);
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return false;
    std::ostringstream oss;
    oss << ifs.rdbuf();
    out = oss.str();
    return true;
#endif
}

bool write_file_bytes(const std::wstring& path, const std::string& data) {
#ifdef _WIN32
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    bool ok = WriteFile(h, data.data(), (DWORD)data.size(), &written, nullptr) && written == data.size();
    CloseHandle(h);
    return ok;
#else
    std::string p = wide_to_utf8(path);
    std::ofstream ofs(p, std::ios::binary | std::ios::trunc);
    if (!ofs) return false;
    ofs.write(data.data(), (std::streamsize)data.size());
    return ofs.good();
#endif
}

bool file_exists(const std::wstring& path) {
#ifdef _WIN32
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
#else
    std::ifstream f(wide_to_utf8(path));
    return f.good();
#endif
}

std::wstring get_env_w(const wchar_t* name) {
#ifdef _WIN32
    DWORD n = GetEnvironmentVariableW(name, nullptr, 0);
    if (n == 0) return L"";
    std::wstring buf(n, L'\0');
    DWORD got = GetEnvironmentVariableW(name, &buf[0], n);
    buf.resize(got);
    return buf;
#else
    std::string k = wide_to_utf8(name);
    const char* v = std::getenv(k.c_str());
    return v ? utf8_to_wide(v) : L"";
#endif
}

} // namespace

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return L"";
#ifdef _WIN32
    int len = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (len <= 0) return L"";
    std::wstring w((size_t)len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], len);
    return w;
#else
    std::wstring w;
    w.reserve(s.size());
    for (unsigned char c : s) w.push_back((wchar_t)c);
    return w;
#endif
}

std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return "";
#ifdef _WIN32
    int len = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    if (len <= 0) return "";
    std::string s((size_t)len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], len, nullptr, nullptr);
    return s;
#else
    std::string s;
    s.reserve(w.size());
    for (wchar_t c : w) s.push_back((char)(c & 0xFF));
    return s;
#endif
}

std::wstring to_lower_w(const std::wstring& s) {
    std::wstring r = s;
    for (auto& c : r) {
        if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
    }
    return r;
}

std::string to_lower_a(const std::string& s) {
    std::string r = s;
    for (auto& c : r) {
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
    }
    return r;
}

bool wildcard_match_ci(const std::wstring& pattern, const std::wstring& text) {
    std::wstring p = to_lower_w(pattern);
    std::wstring t = to_lower_w(text);
    size_t pi = 0, ti = 0, star = std::wstring::npos, match = 0;
    while (ti < t.size()) {
        if (pi < p.size() && (p[pi] == L'?' || p[pi] == t[ti])) {
            pi++; ti++;
        } else if (pi < p.size() && p[pi] == L'*') {
            star = pi++;
            match = ti;
        } else if (star != std::wstring::npos) {
            pi = star + 1;
            ti = ++match;
        } else {
            return false;
        }
    }
    while (pi < p.size() && p[pi] == L'*') pi++;
    return pi == p.size();
}

std::wstring get_exe_dir() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH * 4]{};
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
    std::wstring s(buf, n);
    size_t sl = s.find_last_of(L"\\/");
    return (sl != std::wstring::npos) ? s.substr(0, sl) : L".";
#else
    return L".";
#endif
}

std::wstring get_program_data_spoof_dir() {
#ifdef _WIN32
    std::wstring pd = get_env_w(L"ProgramData");
    if (pd.empty()) pd = L"C:\\ProgramData";
    return pd + L"\\Spoof";
#else
    return L"/tmp/StarHideProgramData";
#endif
}

std::wstring get_kill_switch_path() {
    return get_program_data_spoof_dir() + L"\\DISABLE";
}

bool is_kill_switch_active() {
    return file_exists(get_kill_switch_path());
}

bool set_kill_switch(bool enable) {
    std::wstring dir = get_program_data_spoof_dir();
    std::wstring p = get_kill_switch_path();
#ifdef _WIN32
    if (enable) {
        CreateDirectoryW(dir.c_str(), nullptr);
        HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        CloseHandle(h);
        return true;
    } else {
        if (!file_exists(p)) return true;
        return DeleteFileW(p.c_str()) != 0;
    }
#else
    if (enable) return write_file_bytes(p, "");
    std::remove(wide_to_utf8(p).c_str());
    return true;
#endif
}

const OsProfile* Store::find_os(const std::string& id) const {
    auto it = osProfiles.find(id);
    return it == osProfiles.end() ? nullptr : &it->second;
}

const DeviceProfile* Store::find_device(const std::string& id) const {
    auto it = deviceProfiles.find(id);
    return it == deviceProfiles.end() ? nullptr : &it->second;
}

std::vector<std::string> Store::list_manufacturers() const {
    std::set<std::string> s;
    for (const auto& kv : deviceProfiles) {
        if (!kv.second.manufacturer.empty()) s.insert(kv.second.manufacturer);
    }
    return std::vector<std::string>(s.begin(), s.end());
}

bool validate_os_profile(const OsProfile& p, std::wstring& err) {
    if (p.platformId != 1 && p.platformId != 2) {
        err = L"platformId must be 2 (VER_PLATFORM_WIN32_NT) or 1 (VER_PLATFORM_WIN32_WINDOWS)";
        return false;
    }
    if (p.productType < 1 || p.productType > 3) {
        err = L"productType must be 1..3";
        return false;
    }
    if (p.spMajor > 0 && p.csdVersion.empty()) {
        err = L"service pack major is set but csdVersion is empty";
        return false;
    }
    return true;
}

static std::wstring locate_catalog_file(const std::wstring& overridePath,
                                        const wchar_t* envVar,
                                        const wchar_t* fileName) {
    if (!overridePath.empty() && file_exists(overridePath)) return overridePath;
    std::wstring env = get_env_w(envVar);
    if (!env.empty() && file_exists(env)) return env;

    std::wstring dir = get_exe_dir();
    std::vector<std::wstring> candidates = {
        dir + L"\\config\\" + fileName,
        dir + L"\\..\\config\\" + fileName,
        dir + L"\\..\\..\\config\\" + fileName,
        get_program_data_spoof_dir() + L"\\" + fileName,
        dir + L"\\" + fileName,
    };
    for (const auto& c : candidates) {
        if (file_exists(c)) return c;
    }
    return L"";
}

bool load_store(Store& out, const std::wstring& overrideOsPath, const std::wstring& overrideDevPath) {
    out = Store{};
    out.activePath = get_program_data_spoof_dir() + L"\\active.json";

    // 1. Load OS catalog (profiles.json)
    out.osCatalogPath = locate_catalog_file(overrideOsPath, L"SPOOF_STORE", L"profiles.json");
    if (!out.osCatalogPath.empty()) {
        std::string raw;
        if (read_file_bytes(out.osCatalogPath, raw)) {
            JsonValue root;
            std::string jerr;
            JsonParser parser(raw);
            if (parser.parse(root, jerr) && root.is_object()) {
                if (const JsonValue* g = root.find("global")) {
                    if (g->is_string()) out.globalOs = g->sval;
                }
                if (const JsonValue* apps = root.find("apps"); apps && apps->is_array()) {
                    for (const auto& a : apps->arr) {
                        if (!a.is_object()) continue;
                        AppRule r;
                        r.match = a.str("match");
                        r.profile = a.str("profile");
                        r.device = a.str("device");
                        r.enabled = a.boolean("enabled", true);
                        r.comment = a.str("comment");
                        if (!r.match.empty()) out.apps.push_back(std::move(r));
                    }
                }
                if (const JsonValue* profs = root.find("profiles"); profs && profs->is_object()) {
                    for (const auto& kv : profs->obj) {
                        if (!kv.second.is_object()) continue;
                        const JsonValue& pv = kv.second;
                        OsProfile p;
                        p.id = kv.first;
                        p.label = pv.str("label", kv.first);
                        p.comment = pv.str("comment");
                        p.major = pv.u32("major", 10);
                        p.minor = pv.u32("minor", 0);
                        p.build = pv.u32("build", 19045);
                        p.ubr = pv.u32("ubr", 0);
                        p.spMajor = pv.u32("spMajor", 0);
                        p.spMinor = pv.u32("spMinor", 0);
                        p.csdVersion = pv.str("csdVersion");
                        p.platformId = pv.u32("platformId", 2);
                        p.productType = pv.u32("productType", 1);
                        p.productInfo = pv.u32("productInfo", 48);
                        p.suiteMask = pv.u32("suiteMask", 256);
                        p.productName = pv.str("productName", p.label);
                        p.editionId = pv.str("editionId");
                        p.displayVersion = pv.str("displayVersion");
                        p.installationType = pv.str("installationType", p.productType == 1 ? "Client" : "Server");
                        p.buildLabEx = pv.str("buildLabEx");
                        p.fakePEB = pv.boolean("fakePEB", true);
                        p.fakeProductApi = pv.boolean("fakeProductApi", true);
                        p.fakeVersionApi = pv.boolean("fakeVersionApi", true);
                        std::wstring verr;
                        if (validate_os_profile(p, verr)) {
                            out.osOrder.push_back(p.id);
                            out.osProfiles[p.id] = std::move(p);
                        }
                    }
                }
            } else {
                out.warning = L"profiles.json parse error: " + utf8_to_wide(jerr);
            }
        }
    }

    // 2. Load Device catalog (devices.json)
    out.deviceCatalogPath = locate_catalog_file(overrideDevPath, L"SPOOF_DEVICE_STORE", L"devices.json");
    if (out.deviceCatalogPath.empty() && !out.osCatalogPath.empty()) {
        size_t sl = out.osCatalogPath.find_last_of(L"\\/");
        if (sl != std::wstring::npos) {
            std::wstring sibling = out.osCatalogPath.substr(0, sl + 1) + L"devices.json";
            if (file_exists(sibling)) out.deviceCatalogPath = sibling;
        }
    }
    if (!out.deviceCatalogPath.empty()) {
        std::string raw;
        if (read_file_bytes(out.deviceCatalogPath, raw)) {
            JsonValue root;
            std::string jerr;
            JsonParser parser(raw);
            if (parser.parse(root, jerr) && root.is_object()) {
                if (const JsonValue* gd = root.find("globalDevice")) {
                    if (gd->is_string()) out.globalDevice = gd->sval;
                }
                if (const JsonValue* devs = root.find("devices"); devs && devs->is_object()) {
                    for (const auto& kv : devs->obj) {
                        if (!kv.second.is_object()) continue;
                        const JsonValue& dv = kv.second;
                        DeviceProfile d;
                        d.id = kv.first;
                        d.label = dv.str("label", kv.first);
                        d.manufacturer = dv.str("manufacturer", "Generic");
                        d.category = dv.str("category", "Desktop");
                        d.systemManufacturer = dv.str("systemManufacturer", d.manufacturer);
                        d.systemProductName = dv.str("systemProductName", d.label);
                        d.systemVersion = dv.str("systemVersion", "1.0");
                        d.systemFamily = dv.str("systemFamily", d.manufacturer);
                        d.systemSku = dv.str("systemSku", "SKU");
                        d.systemSerial = dv.str("systemSerial", "SN00000001");
                        d.systemUuid = dv.str("systemUuid");
                        d.boardManufacturer = dv.str("boardManufacturer", d.systemManufacturer);
                        d.boardProduct = dv.str("boardProduct", d.systemProductName);
                        d.boardVersion = dv.str("boardVersion", "1.0");
                        d.boardSerial = dv.str("boardSerial", d.systemSerial);
                        d.biosVendor = dv.str("biosVendor", d.systemManufacturer);
                        d.biosVersion = dv.str("biosVersion", "1.0.0");
                        d.biosReleaseDate = dv.str("biosReleaseDate", "08/01/2024");
                        d.biosMajor = dv.u32("biosMajor", 1);
                        d.biosMinor = dv.u32("biosMinor", 0);
                        d.chassisManufacturer = dv.str("chassisManufacturer", d.systemManufacturer);
                        d.chassisType = dv.u32("chassisType", 3);
                        d.chassisVersion = dv.str("chassisVersion", d.systemVersion);
                        d.chassisSerial = dv.str("chassisSerial", d.systemSerial);
                        d.chassisAssetTag = dv.str("chassisAssetTag", "Default");
                        d.acpiOemId = dv.str("acpiOemId", "ALASKA");
                        d.acpiOemTableId = dv.str("acpiOemTableId", "A M I   ");
                        d.processorManufacturer = dv.str("processorManufacturer", "Intel(R) Corporation");
                        d.processorName = dv.str("processorName", "Intel(R) Core(TM) i7-13700K");
                        d.processorSocket = dv.str("processorSocket", "LGA1700");
                        d.gpuName = dv.str("gpuName", "Intel(R) UHD Graphics");
                        d.gpuVendorId = dv.u32("gpuVendorId", 0x8086);
                        d.gpuDeviceId = dv.u32("gpuDeviceId", 0xA780);
                        d.diskModel = dv.str("diskModel", "Samsung SSD 990 PRO 1TB");
                        d.diskSerial = dv.str("diskSerial", "S6Z2NX0T123456");
                        d.macOui = dv.str("macOui", "00:E0:4C");
                        d.serialPattern = dv.str("serialPattern", "AAAAAAAAAA");
                        d.oemSupportUrl = dv.str("oemSupportUrl");
                        d.hostnamePrefix = dv.str("hostnamePrefix", "DESKTOP");
                        out.deviceOrder.push_back(d.id);
                        out.deviceProfiles[d.id] = std::move(d);
                    }
                }
            } else {
                if (!out.warning.empty()) out.warning += L"; ";
                out.warning += L"devices.json parse error: " + utf8_to_wide(jerr);
            }
        }
    }

    // 3. Load active state (%ProgramData%\Spoof\active.json) - overrides catalog defaults
    if (file_exists(out.activePath)) {
        std::string raw;
        if (read_file_bytes(out.activePath, raw)) {
            JsonValue root;
            std::string jerr;
            JsonParser parser(raw);
            if (parser.parse(root, jerr) && root.is_object()) {
                if (const JsonValue* g = root.find("global")) {
                    out.globalOs = g->is_string() ? g->sval : "";
                }
                if (const JsonValue* gd = root.find("globalDevice")) {
                    out.globalDevice = gd->is_string() ? gd->sval : "";
                }
                if (const JsonValue* f = root.find("features"); f && f->is_object()) {
                    out.features.spoofSmbios = f->boolean("spoofSmbios", true);
                    out.features.spoofAcpi = f->boolean("spoofAcpi", true);
                    out.features.spoofRegistry = f->boolean("spoofRegistry", true);
                    out.features.spoofWmi = f->boolean("spoofWmi", true);
                    out.features.spoofMac = f->boolean("spoofMac", true);
                    out.features.spoofGpu = f->boolean("spoofGpu", false);
                    out.features.spoofHostname = f->boolean("spoofHostname", false);
                    out.features.spoofMachineIds = f->boolean("spoofMachineIds", true);
                    out.features.randomizeSerials = f->boolean("randomizeSerials", false);
                    if (const JsonValue* sd = f->find("serialSeed"); sd && sd->is_number()) {
                        out.features.serialSeed = (uint64_t)sd->ival;
                    }
                }
                if (const JsonValue* apps = root.find("apps"); apps && apps->is_array()) {
                    out.apps.clear();
                    for (const auto& a : apps->arr) {
                        if (!a.is_object()) continue;
                        AppRule r;
                        r.match = a.str("match");
                        r.profile = a.str("profile");
                        r.device = a.str("device");
                        r.enabled = a.boolean("enabled", true);
                        r.comment = a.str("comment");
                        if (!r.match.empty()) out.apps.push_back(std::move(r));
                    }
                }
            }
        }
    }

    return !out.osProfiles.empty() || !out.deviceProfiles.empty();
}

bool save_active_state(const Store& store, std::wstring* errOut) {
    std::wstring dir = get_program_data_spoof_dir();
#ifdef _WIN32
    CreateDirectoryW(dir.c_str(), nullptr);
#endif
    JsonValue root = JsonValue::make_object();
    root.set("abi", JsonValue::make_int(2));
    root.set("note", JsonValue::make_str("written by the StarHide front end"));
    root.set("global", store.globalOs.empty() ? JsonValue::make_null() : JsonValue::make_str(store.globalOs));
    root.set("globalDevice", store.globalDevice.empty() ? JsonValue::make_null() : JsonValue::make_str(store.globalDevice));

    JsonValue feats = JsonValue::make_object();
    feats.set("spoofSmbios", JsonValue::make_bool(store.features.spoofSmbios));
    feats.set("spoofAcpi", JsonValue::make_bool(store.features.spoofAcpi));
    feats.set("spoofRegistry", JsonValue::make_bool(store.features.spoofRegistry));
    feats.set("spoofWmi", JsonValue::make_bool(store.features.spoofWmi));
    feats.set("spoofMac", JsonValue::make_bool(store.features.spoofMac));
    feats.set("spoofGpu", JsonValue::make_bool(store.features.spoofGpu));
    feats.set("spoofHostname", JsonValue::make_bool(store.features.spoofHostname));
    feats.set("spoofMachineIds", JsonValue::make_bool(store.features.spoofMachineIds));
    feats.set("randomizeSerials", JsonValue::make_bool(store.features.randomizeSerials));
    feats.set("serialSeed", JsonValue::make_int((int64_t)store.features.serialSeed));
    root.set("features", std::move(feats));

    JsonValue apps = JsonValue::make_array();
    for (const auto& r : store.apps) {
        JsonValue item = JsonValue::make_object();
        item.set("match", JsonValue::make_str(r.match));
        if (!r.profile.empty()) item.set("profile", JsonValue::make_str(r.profile));
        if (!r.device.empty()) item.set("device", JsonValue::make_str(r.device));
        item.set("enabled", JsonValue::make_bool(r.enabled));
        if (!r.comment.empty()) item.set("comment", JsonValue::make_str(r.comment));
        apps.arr.push_back(std::move(item));
    }
    root.set("apps", std::move(apps));

    std::wstring path = store.activePath.empty() ? (dir + L"\\active.json") : store.activePath;
    if (!write_file_bytes(path, json_dump(root))) {
        if (errOut) *errOut = L"cannot write " + path + L" (elevation?)";
        return false;
    }
    return true;
}

uint64_t generate_random_seed() {
    uint64_t s = (uint64_t)std::time(nullptr);
#ifdef _WIN32
    s ^= ((uint64_t)GetTickCount64() << 17);
    s ^= ((uint64_t)GetCurrentProcessId() << 33);
    LARGE_INTEGER pc{};
    QueryPerformanceCounter(&pc);
    s ^= (uint64_t)pc.QuadPart;
#else
    s ^= ((uint64_t)std::clock() << 21);
#endif
    return splitmix64(s);
}

std::string generate_serial_from_pattern(const std::string& pattern, uint64_t seed) {
    static const char* kAlnum = "0123456789ABCDEFGHJKLMNPQRSTUVWXYZ";
    static const char* kAlpha = "ABCDEFGHJKLMNPQRSTUVWXYZ";
    static const char* kHex   = "0123456789ABCDEF";
    std::string out;
    out.reserve(pattern.size());
    uint64_t st = seed ? seed : 0x5A17C0FFEEULL;
    for (char c : pattern) {
        uint64_t r = splitmix64(st);
        if (c == 'A') out.push_back(kAlnum[r % 34]);
        else if (c == 'D') out.push_back((char)('0' + (r % 10)));
        else if (c == 'L') out.push_back(kAlpha[r % 24]);
        else if (c == 'H') out.push_back(kHex[r % 16]);
        else out.push_back(c);
    }
    return out;
}

std::string generate_uuid_from_seed(uint64_t seed) {
    uint64_t st = seed ? seed : 0x123456789ABCDEF0ULL;
    uint8_t b[16];
    for (int i = 0; i < 16; ++i) b[i] = (uint8_t)(splitmix64(st) & 0xFF);
    b[6] = (b[6] & 0x0F) | 0x40; // RFC 4122 v4
    b[8] = (b[8] & 0x3F) | 0x80;
    char buf[40];
    std::snprintf(buf, sizeof(buf),
        "%02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X",
        b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7],
        b[8], b[9], b[10], b[11], b[12], b[13], b[14], b[15]);
    return buf;
}

void parse_mac_oui(const std::string& oui, uint8_t out[6], uint64_t seed) {
    unsigned int o0 = 0x00, o1 = 0xE0, o2 = 0x4C;
    std::sscanf(oui.c_str(), "%x:%x:%x", &o0, &o1, &o2);
    out[0] = (uint8_t)(o0 & 0xFE); // unicast
    out[1] = (uint8_t)(o1 & 0xFF);
    out[2] = (uint8_t)(o2 & 0xFF);
    uint64_t st = seed ^ 0x4D41435F53454544ULL;
    out[3] = (uint8_t)(splitmix64(st) & 0xFF);
    out[4] = (uint8_t)(splitmix64(st) & 0xFF);
    out[5] = (uint8_t)(splitmix64(st) & 0xFF);
}

std::string format_mac_string(const uint8_t mac[6], char sep) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%02X%c%02X%c%02X%c%02X%c%02X%c%02X",
                  mac[0], sep, mac[1], sep, mac[2], sep, mac[3], sep, mac[4], sep, mac[5]);
    return buf;
}

void populate_effective_device_ids(ResolvedSpoof& r, uint64_t extraEntropy) {
    if (!r.hasDevice) return;
    const DeviceProfile& d = r.device;
    uint64_t baseSeed = r.features.serialSeed;
    if (r.features.randomizeSerials && baseSeed == 0) {
        baseSeed = fnv1a_64(d.id + ":" + d.systemSerial) ^ extraEntropy;
        if (extraEntropy == 0) baseSeed = generate_random_seed();
    }
    if (baseSeed != 0) {
        r.effectiveSerial = generate_serial_from_pattern(
            d.serialPattern.empty() ? "AAAAAAAAAA" : d.serialPattern, baseSeed);
        r.effectiveBoardSerial = generate_serial_from_pattern(
            d.serialPattern.empty() ? "AAAAAAAAAA" : d.serialPattern, baseSeed ^ 0xB0A2DULL);
        r.effectiveUuid = generate_uuid_from_seed(baseSeed ^ 0x551DULL);
        r.effectiveMachineGuid = to_lower_a(generate_uuid_from_seed(baseSeed ^ 0x9A1DULL));
        r.effectiveHwProfileGuid = "{" + to_lower_a(generate_uuid_from_seed(baseSeed ^ 0x4750ULL)) + "}";
        parse_mac_oui(d.macOui, r.effectiveMac, baseSeed);
        r.effectiveHostname = (d.hostnamePrefix.empty() ? "DESKTOP" : d.hostnamePrefix) + "-" +
                              generate_serial_from_pattern("AAAA", baseSeed ^ 0x484F5354ULL);
    } else {
        uint64_t det = fnv1a_64(d.id + ":" + d.systemSerial);
        r.effectiveSerial = d.systemSerial;
        r.effectiveBoardSerial = d.boardSerial.empty() ? d.systemSerial : d.boardSerial;
        r.effectiveUuid = d.systemUuid.empty() ? generate_uuid_from_seed(det) : d.systemUuid;
        r.effectiveMachineGuid = to_lower_a(generate_uuid_from_seed(det ^ 0x9A1DULL));
        r.effectiveHwProfileGuid = "{" + to_lower_a(generate_uuid_from_seed(det ^ 0x4750ULL)) + "}";
        parse_mac_oui(d.macOui, r.effectiveMac, det);
        r.effectiveHostname = d.hostnamePrefix.empty() ? "DESKTOP-OEM" : d.hostnamePrefix;
    }
}

ResolvedSpoof resolve_for_process(const Store& store, const std::wstring& exeFullPath) {
    ResolvedSpoof res;
    res.features = store.features;

    // Resolve OS profile: SPOOF_PROFILE env -> app rule -> globalOs
    std::string envOs = wide_to_utf8(get_env_w(L"SPOOF_PROFILE"));
    if (!envOs.empty()) {
        if (to_lower_a(envOs) == "off") {
            res.hasOs = false;
            res.osSource = "SPOOF_PROFILE=off";
        } else if (const OsProfile* p = store.find_os(envOs)) {
            res.hasOs = true;
            res.os = *p;
            res.osSource = "env " + envOs;
        } else {
            res.osSource = "env profile not found: " + envOs;
        }
    }

    // Resolve Device profile: SPOOF_DEVICE env -> app rule -> globalDevice
    std::string envDev = wide_to_utf8(get_env_w(L"SPOOF_DEVICE"));
    if (!envDev.empty()) {
        if (to_lower_a(envDev) == "off") {
            res.hasDevice = false;
            res.deviceSource = "SPOOF_DEVICE=off";
        } else if (const DeviceProfile* d = store.find_device(envDev)) {
            res.hasDevice = true;
            res.device = *d;
            res.deviceSource = "env " + envDev;
        } else {
            res.deviceSource = "env device not found: " + envDev;
        }
    }

    std::string envRand = wide_to_utf8(get_env_w(L"SPOOF_RANDOMIZE"));
    if (envRand == "1" || to_lower_a(envRand) == "true") {
        res.features.randomizeSerials = true;
    }

    // Check per-app rules if not set by env
    std::wstring exeBase = exeFullPath;
    size_t sl = exeFullPath.find_last_of(L"\\/");
    if (sl != std::wstring::npos) exeBase = exeFullPath.substr(sl + 1);

    for (const auto& r : store.apps) {
        if (!r.enabled) continue;
        std::wstring pat = utf8_to_wide(r.match);
        bool matched = wildcard_match_ci(pat, exeFullPath) || wildcard_match_ci(pat, exeBase);
        if (!matched) continue;

        if (envOs.empty() && !res.hasOs && !r.profile.empty()) {
            if (to_lower_a(r.profile) == "off") {
                res.osSource = "app rule " + r.match + " (off)";
            } else if (const OsProfile* p = store.find_os(r.profile)) {
                res.hasOs = true;
                res.os = *p;
                res.osSource = "app rule " + r.match;
            }
        }
        if (envDev.empty() && !res.hasDevice && !r.device.empty()) {
            if (to_lower_a(r.device) == "off") {
                res.deviceSource = "app rule " + r.match + " (off)";
            } else if (const DeviceProfile* d = store.find_device(r.device)) {
                res.hasDevice = true;
                res.device = *d;
                res.deviceSource = "app rule " + r.match;
            }
        }
    }

    // Fallback to global settings
    if (envOs.empty() && !res.hasOs && res.osSource.empty() && !store.globalOs.empty()) {
        if (const OsProfile* p = store.find_os(store.globalOs)) {
            res.hasOs = true;
            res.os = *p;
            res.osSource = "global " + store.globalOs;
        }
    }
    if (envDev.empty() && !res.hasDevice && res.deviceSource.empty() && !store.globalDevice.empty()) {
        if (const DeviceProfile* d = store.find_device(store.globalDevice)) {
            res.hasDevice = true;
            res.device = *d;
            res.deviceSource = "global " + store.globalDevice;
        }
    }

    if (res.hasDevice) {
        populate_effective_device_ids(res);
    }
    return res;
}

} // namespace sh
