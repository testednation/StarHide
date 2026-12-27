#include "../src/common/store.h"
#include "../src/common/smbios_builder.h"
#include "../src/common/permanent.h"
#include <sys/stat.h>

#include <cassert>
#include <cstdio>
#include <cstring>
#include <iostream>

int main() {
    sh::Store st;
    bool ok = sh::load_store(st, L"config/profiles.json", L"config/devices.json");
    assert(ok);
    std::printf("[TEST] Loaded %zu OS profiles, %zu device profiles across %zu manufacturers\n",
                st.osProfiles.size(), st.deviceProfiles.size(), st.list_manufacturers().size());
    assert(st.osProfiles.size() >= 120);
    assert(st.deviceProfiles.size() >= 120);
    assert(st.list_manufacturers().size() >= 80);

    // Verify key manufacturers exist
    const char* mustHave[] = {
        "dell-xps-13-9340", "lenovo-thinkpad-x1-carbon-g12", "hp-elitebook-840-g11",
        "asus-rog-zephyrus-g16", "apple-macbook-pro-16-1", "ms-surface-laptop-studio-2",
        "acer-swift-go-14", "msi-raider-ge78-hx", "samsung-galaxy-book4-ultra",
        "lg-gram-17-2024", "gigabyte-aorus-17x", "razer-blade-16-2024",
        "framework-13-amd-7040", "huawei-matebook-x-pro-2024", "xiaomi-book-pro-16",
        "valve-steam-deck-oled", "stealth-baremetal-desktop", "supermicro-x13sae-f"
    };
    for (const char* id : mustHave) {
        assert(st.find_device(id) != nullptr);
    }

    // Test SMBIOS round-trip for EVERY SINGLE device in the catalog!
    int tested = 0;
    for (const auto& id : st.deviceOrder) {
        sh::ResolvedSpoof r;
        r.hasDevice = true;
        r.device = st.deviceProfiles.at(id);
        r.features.spoofSmbios = true;
        sh::populate_effective_device_ids(r);

        auto blob = sh::build_raw_smbios_table(r);
        assert(blob.size() > 64);

        auto parsed = sh::parse_raw_smbios_table(blob.data(), blob.size());
        assert(parsed.valid);
        assert(parsed.majorVer == 3 && parsed.minorVer == 3);
        assert(parsed.sysManufacturer == r.device.systemManufacturer);
        assert(parsed.sysProduct == r.device.systemProductName);
        assert(parsed.sysSerial == r.effectiveSerial);
        assert(parsed.sysUuid == r.effectiveUuid);
        assert(parsed.boardManufacturer == r.device.boardManufacturer);
        assert(parsed.boardProduct == r.device.boardProduct);
        assert(parsed.biosVendor == r.device.biosVendor);
        assert(parsed.biosVersion == r.device.biosVersion);
        assert(parsed.chassisType == (uint8_t)r.device.chassisType);
        assert(parsed.cpuVersion == r.device.processorName);

        // Verify ACPI OEMID patch and 8-bit checksum == 0
        uint8_t acpi[64];
        std::memset(acpi, 0x42, sizeof(acpi));
        std::memcpy(acpi, "FACP", 4);
        uint32_t alen = sizeof(acpi);
        std::memcpy(acpi + 4, &alen, 4);
        assert(sh::patch_acpi_table_oem(acpi, sizeof(acpi), r.device.acpiOemId, r.device.acpiOemTableId));
        uint8_t sum = 0;
        for (uint8_t b : acpi) sum = (uint8_t)(sum + b);
        assert(sum == 0);
        tested++;
    }
    std::printf("[TEST] Verified SMBIOS 3.3 round-trip & ACPI OEM checksum for all %d devices!\n", tested);

    // Test serial randomization and MAC OUI preservation
    sh::ResolvedSpoof r1, r2;
    r1.hasDevice = r2.hasDevice = true;
    r1.device = r2.device = *st.find_device("apple-macbook-pro-16-1");
    r1.features.randomizeSerials = r2.features.randomizeSerials = true;
    r1.features.serialSeed = 0x1111222233334444ULL;
    r2.features.serialSeed = 0x9999888877776666ULL;
    sh::populate_effective_device_ids(r1);
    sh::populate_effective_device_ids(r2);
    assert(r1.effectiveSerial != r2.effectiveSerial);
    assert(r1.effectiveUuid != r2.effectiveUuid);
    assert(r1.effectiveMac[0] == 0xA4 && r1.effectiveMac[1] == 0x83 && r1.effectiveMac[2] == 0xE7); // Apple OUI
    assert(r2.effectiveMac[0] == 0xA4 && r2.effectiveMac[1] == 0x83 && r2.effectiveMac[2] == 0xE7);
    std::printf("[TEST] Apple randomized SN1=%s SN2=%s MAC1=%s\n",
                r1.effectiveSerial.c_str(), r2.effectiveSerial.c_str(),
                sh::format_mac_string(r1.effectiveMac).c_str());

    // Test wildcard rule resolution (OS + Device combined)
    st.globalOs = "win10-22h2-pro";
    st.globalDevice = "dell-xps-13-9340";
    sh::AppRule rule;
    rule.match = "*\\mytool.exe";
    rule.profile = "win7-sp1-pro";
    rule.device = "lenovo-thinkpad-x1-carbon-g12";
    rule.enabled = true;
    st.apps.push_back(rule);

    auto resMatch = sh::resolve_for_process(st, L"C:\\Program Files\\Test\\MYTOOL.EXE");
    assert(resMatch.hasOs && resMatch.os.id == "win7-sp1-pro");
    assert(resMatch.hasDevice && resMatch.device.id == "lenovo-thinkpad-x1-carbon-g12");

    auto resGlobal = sh::resolve_for_process(st, L"C:\\Windows\\notepad.exe");
    assert(resGlobal.hasOs && resGlobal.os.id == "win10-22h2-pro");
    assert(resGlobal.hasDevice && resGlobal.device.id == "dell-xps-13-9340");

    // Test permanent persistence & backup serialization
    mkdir("/tmp/StarHideProgramData", 0755);
    std::wstring pmsg;
    assert(sh::perm_create_backup(true, pmsg));
    assert(sh::perm_backup_exists());
    sh::PermOptions popts;
    popts.applyBiosReg = true;
    popts.applyMacReg = true;
    popts.installBootReapply = true;
    popts.randomizeSerials = true;
    popts.serialSeed = 0xCAFEBABE12345678ULL;
    assert(sh::perm_apply_device(st, "asus-rog-zephyrus-g16", popts, pmsg));
    sh::PermState loadedPerm;
    assert(sh::load_perm_state(loadedPerm));
    assert(loadedPerm.active && loadedPerm.deviceId == "asus-rog-zephyrus-g16");
    assert(loadedPerm.options.applyMacReg && loadedPerm.options.installBootReapply);
    assert(loadedPerm.effectiveMac.rfind("2C:FD:A1", 0) == 0);
    auto diffRows = sh::perm_get_diff();
    assert(diffRows.size() >= 30);
    assert(sh::perm_restore_backup(pmsg));
    assert(sh::load_perm_state(loadedPerm) && !loadedPerm.active);
    std::printf("[TEST] Verified permanent state, backup, diff (%zu rows), and restore!\n", diffRows.size());

    std::printf("[TEST] ALL CORE TESTS PASSED!\n");
    return 0;
}
