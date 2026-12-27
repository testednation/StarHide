#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace sh {

struct OsProfile {
    std::string id;
    std::string label;
    std::string comment;
    uint32_t major = 10;
    uint32_t minor = 0;
    uint32_t build = 19045;
    uint32_t ubr = 0;
    uint32_t spMajor = 0;
    uint32_t spMinor = 0;
    std::string csdVersion;
    uint32_t platformId = 2; // 2=NT, 1=9x
    uint32_t productType = 1; // 1=Workstation, 2=DC, 3=Server
    uint32_t productInfo = 48; // PRODUCT_PROFESSIONAL
    uint32_t suiteMask = 256;
    std::string productName;
    std::string editionId;
    std::string displayVersion;
    std::string installationType = "Client";
    std::string buildLabEx;
    bool fakePEB = true;
    bool fakeProductApi = true;
    bool fakeVersionApi = true;
};

struct DeviceProfile {
    std::string id;
    std::string label;
    std::string manufacturer; // Canonical filter name (Dell, Lenovo, Apple, etc.)
    std::string category;     // Laptop, Desktop, Workstation, Server, Handheld, Mini-PC, Tablet, All-in-One, Motherboard, Rugged

    // SMBIOS Type 1 (System) & Registry SystemInformation / BIOS
    std::string systemManufacturer;
    std::string systemProductName;
    std::string systemVersion;
    std::string systemFamily;
    std::string systemSku;
    std::string systemSerial;
    std::string systemUuid;

    // SMBIOS Type 2 (Baseboard)
    std::string boardManufacturer;
    std::string boardProduct;
    std::string boardVersion;
    std::string boardSerial;

    // SMBIOS Type 0 (BIOS)
    std::string biosVendor;
    std::string biosVersion;
    std::string biosReleaseDate;
    uint32_t biosMajor = 1;
    uint32_t biosMinor = 0;

    // SMBIOS Type 3 (Chassis)
    std::string chassisManufacturer;
    uint32_t chassisType = 3; // 3=Desktop, 10=Notebook, etc.
    std::string chassisVersion;
    std::string chassisSerial;
    std::string chassisAssetTag;

    // ACPI OEMID / OEM Table ID
    std::string acpiOemId;
    std::string acpiOemTableId;

    // SMBIOS Type 4 / Registry CPU
    std::string processorManufacturer;
    std::string processorName;
    std::string processorSocket;

    // GPU / Display Adapter
    std::string gpuName;
    uint32_t gpuVendorId = 0x8086;
    uint32_t gpuDeviceId = 0x7D55;

    // Disk
    std::string diskModel;
    std::string diskSerial;

    // Network MAC OUI ("XX:XX:XX")
    std::string macOui;
    std::string serialPattern;
    std::string oemSupportUrl;
    std::string hostnamePrefix;
};

struct DeviceFeatureFlags {
    bool spoofSmbios = true;
    bool spoofAcpi = true;
    bool spoofRegistry = true;
    bool spoofWmi = true;
    bool spoofMac = true;
    bool spoofGpu = false;      // Optional: off by default to avoid breaking DXGI apps unless enabled
    bool spoofHostname = false; // Optional: off by default to avoid breaking local networking unless enabled
    bool spoofMachineIds = true; // MachineGuid, HwProfileGuid, SQM MachineId
    bool randomizeSerials = false;
    uint64_t serialSeed = 0;    // Non-zero when user clicks "Randomize Serials & UUID"
};

struct AppRule {
    std::string match;
    std::string profile;       // OS profile id (may be empty if only spoofing device)
    std::string device;        // Device profile id (may be empty if only spoofing OS)
    bool enabled = true;
    std::string comment;
};

struct ResolvedSpoof {
    bool hasOs = false;
    OsProfile os;
    std::string osSource;      // e.g. "env", "app rule ...", "global", "off"

    bool hasDevice = false;
    DeviceProfile device;
    std::string deviceSource;  // e.g. "env", "app rule ...", "global", "off"
    DeviceFeatureFlags features;

    // Derived effective runtime identifiers (either from profile or seed-randomized)
    std::string effectiveSerial;
    std::string effectiveBoardSerial;
    std::string effectiveUuid;
    std::string effectiveMachineGuid;
    std::string effectiveHwProfileGuid;
    uint8_t effectiveMac[6] = {0};
    std::string effectiveHostname;
};

struct Store {
    std::wstring osCatalogPath;
    std::wstring deviceCatalogPath;
    std::wstring activePath;

    std::string globalOs;      // empty = off
    std::string globalDevice;  // empty = off
    DeviceFeatureFlags features;
    std::vector<AppRule> apps;

    std::vector<std::string> osOrder;
    std::map<std::string, OsProfile> osProfiles;

    std::vector<std::string> deviceOrder;
    std::map<std::string, DeviceProfile> deviceProfiles;

    std::wstring warning;

    const OsProfile* find_os(const std::string& id) const;
    const DeviceProfile* find_device(const std::string& id) const;
    std::vector<std::string> list_manufacturers() const;
};

// Path & string helpers
std::wstring utf8_to_wide(const std::string& s);
std::string wide_to_utf8(const std::wstring& w);
std::wstring to_lower_w(const std::wstring& s);
std::string to_lower_a(const std::string& s);
bool wildcard_match_ci(const std::wstring& pattern, const std::wstring& text);

// Standard StarHide paths
std::wstring get_exe_dir();
std::wstring get_program_data_spoof_dir();
std::wstring get_kill_switch_path();
bool is_kill_switch_active();
bool set_kill_switch(bool enable);

// Catalog & active state I/O
bool load_store(Store& out, const std::wstring& overrideOsPath = L"", const std::wstring& overrideDevPath = L"");
bool save_active_state(const Store& store, std::wstring* errOut = nullptr);

// Validation & resolution
bool validate_os_profile(const OsProfile& p, std::wstring& err);
ResolvedSpoof resolve_for_process(const Store& store, const std::wstring& exeFullPath);

// Deterministic / seeded serial, UUID, MAC, GUID generation
void populate_effective_device_ids(ResolvedSpoof& r, uint64_t extraEntropy = 0);
uint64_t generate_random_seed();
std::string generate_serial_from_pattern(const std::string& pattern, uint64_t seed);
std::string generate_uuid_from_seed(uint64_t seed);
void parse_mac_oui(const std::string& oui, uint8_t out[6], uint64_t seed);
std::string format_mac_string(const uint8_t mac[6], char sep = ':');

} // namespace sh
