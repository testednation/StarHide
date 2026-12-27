#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "../common/store.h"
#include "../common/system_integration.h"

namespace {

void print_usage() {
    wprintf(
        L"StarHide v2.0 CLI (OS Version/Edition + All-Manufacturers Device Spoofer)\n"
        L"spoofctl <command>\n"
        L"  list                          list OS profile ids in the catalog\n"
        L"  manufacturers                 list all supported device manufacturers\n"
        L"  devices [manufacturer]        list device profiles (optionally filtered by manufacturer)\n"
        L"  status                        active OS + device config & injection state\n"
        L"  check <image-path>            show what OS & device a given exe resolves to\n"
        L"  global <os-id|off>            default OS profile for every process\n"
        L"  device <dev-id|off>           default device/manufacturer profile for every process\n"
        L"  randomize on|off|reseed       randomize serials, UUID, MachineGuid & MAC\n"
        L"  app add <match> <os|-> [dev]  per-app rule (wildcards allowed: *\\foo.exe)\n"
        L"  app del <match>               remove per-app rule\n"
        L"  app list                      list per-app rules\n"
        L"  appinit on|off|status         machine-wide injection via AppInit_DLLs (admin)\n"
        L"  menu install|remove|status    Explorer right-click OS & Device menus (admin)\n"
        L"  ifeo add <exe> <os|-> [dev]   auto-spoof a program at every launch (admin)\n"
        L"  ifeo del <exe>                remove IFEO entry (admin)\n"
        L"  ifeo list|stale|status        show IFEO entries / broken shim paths\n"
        L"  kill on|off                   toggle emergency kill switch (%%ProgramData%%\\Spoof\\DISABLE)\n"
        L"  where                         print catalog, active config, and binary paths\n");
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) { print_usage(); return 0; }

    sh::Store st;
    sh::load_store(st);
    if (!st.warning.empty()) {
        fwprintf(stderr, L"(store warning: %ls)\n", st.warning.c_str());
    }

    std::wstring cmd = sh::to_lower_w(argv[1]);

    if (cmd == L"list") {
        wprintf(L"%-34ls %-16ls %ls\n", L"ID", L"VERSION", L"NAME");
        for (const auto& id : st.osOrder) {
            const auto& p = st.osProfiles.at(id);
            wchar_t v[32];
            swprintf(v, 32, L"%lu.%lu.%lu", (unsigned long)p.major, (unsigned long)p.minor, (unsigned long)p.build);
            wprintf(L"%-34hs %-16ls %ls\n", id.c_str(), v, sh::utf8_to_wide(p.label).c_str());
        }
        return 0;
    }

    if (cmd == L"manufacturers") {
        auto mfgs = st.list_manufacturers();
        wprintf(L"Supported manufacturers (%zu):\n", mfgs.size());
        for (const auto& m : mfgs) {
            int cnt = 0;
            for (const auto& kv : st.deviceProfiles) {
                if (kv.second.manufacturer == m) cnt++;
            }
            wprintf(L"  %-28ls (%d profile%ls)\n", sh::utf8_to_wide(m).c_str(), cnt, cnt == 1 ? L"" : L"s");
        }
        return 0;
    }

    if (cmd == L"devices") {
        std::string filter = (argc >= 3) ? sh::to_lower_a(sh::wide_to_utf8(argv[2])) : "";
        wprintf(L"%-34ls %-22ls %-12ls %ls\n", L"ID", L"MANUFACTURER", L"CATEGORY", L"MODEL");
        int shown = 0;
        for (const auto& id : st.deviceOrder) {
            const auto& d = st.deviceProfiles.at(id);
            if (!filter.empty()) {
                std::string hay = sh::to_lower_a(d.manufacturer + " " + d.label + " " + d.id + " " + d.category);
                if (hay.find(filter) == std::string::npos) continue;
            }
            wprintf(L"%-34hs %-22ls %-12ls %ls\n", id.c_str(),
                    sh::utf8_to_wide(d.manufacturer).c_str(),
                    sh::utf8_to_wide(d.category).c_str(),
                    sh::utf8_to_wide(d.label).c_str());
            shown++;
        }
        wprintf(L"Total: %d device profile(s)\n", shown);
        return 0;
    }

    if (cmd == L"status") {
        wprintf(L"os catalog    : %ls (%zu profiles)\n", st.osCatalogPath.empty() ? L"<none>" : st.osCatalogPath.c_str(), st.osProfiles.size());
        wprintf(L"device catalog: %ls (%zu devices, %zu manufacturers)\n",
                st.deviceCatalogPath.empty() ? L"<none>" : st.deviceCatalogPath.c_str(),
                st.deviceProfiles.size(), st.list_manufacturers().size());
        wprintf(L"active config : %ls\n", st.activePath.c_str());
        wprintf(L"global OS     : %hs\n", st.globalOs.empty() ? "off" : st.globalOs.c_str());
        wprintf(L"global Device : %hs\n", st.globalDevice.empty() ? "off" : st.globalDevice.c_str());
        wprintf(L"device hooks  : smbios=%d acpi=%d reg=%d wmi=%d mac=%d gpu=%d host=%d machId=%d rand=%d\n",
                (int)st.features.spoofSmbios, (int)st.features.spoofAcpi, (int)st.features.spoofRegistry,
                (int)st.features.spoofWmi, (int)st.features.spoofMac, (int)st.features.spoofGpu,
                (int)st.features.spoofHostname, (int)st.features.spoofMachineIds, (int)st.features.randomizeSerials);
        wprintf(L"kill switch   : %ls\n", sh::is_kill_switch_active() ? L"ACTIVE (disabled)" : L"off");
        wprintf(L"apps          : %zu rule(s)\n", st.apps.size());
        for (const auto& r : st.apps) {
            wprintf(L"                %-36ls -> OS=%-22hs DEV=%-26hs %ls\n",
                    sh::utf8_to_wide(r.match).c_str(),
                    r.profile.empty() ? "-" : r.profile.c_str(),
                    r.device.empty() ? "-" : r.device.c_str(),
                    r.enabled ? L"" : L"(disabled)");
        }
        int mc = sh::menu_status_count();
        wprintf(L"menu          : %ls\n", mc > 0 ? (std::to_wstring(mc) + L" entries").c_str() : L"not installed");
        auto ai = sh::appinit_status();
        wprintf(L"appinit       : 64-bit=%ls  32-bit=%ls\n", ai.enabled64 ? L"ON" : L"off", ai.enabled32 ? L"ON" : L"off");
        return 0;
    }

    if (cmd == L"check") {
        if (argc < 3) { fwprintf(stderr, L"check needs an image path\n"); return 2; }
        auto r = sh::resolve_for_process(st, argv[2]);
        wprintf(L"Image  : %ls\n", argv[2]);
        wprintf(L"OS     : %hs (%hs)\n", r.hasOs ? r.os.id.c_str() : "not spoofed", r.osSource.c_str());
        wprintf(L"Device : %hs (%hs)\n", r.hasDevice ? r.device.id.c_str() : "not spoofed", r.deviceSource.c_str());
        if (r.hasDevice) {
            wprintf(L"  Manufacturer : %hs\n", r.device.systemManufacturer.c_str());
            wprintf(L"  Model        : %hs\n", r.device.systemProductName.c_str());
            wprintf(L"  Serial / UUID: %hs / %hs\n", r.effectiveSerial.c_str(), r.effectiveUuid.c_str());
            wprintf(L"  MAC (OUI)    : %hs\n", sh::format_mac_string(r.effectiveMac, ':').c_str());
        }
        return 0;
    }

    if (cmd == L"global") {
        if (argc < 3) { fwprintf(stderr, L"global needs an OS profile id or 'off'\n"); return 2; }
        std::string id = sh::wide_to_utf8(argv[2]);
        if (sh::to_lower_a(id) == "off") {
            st.globalOs.clear();
        } else {
            if (!st.find_os(id)) { fwprintf(stderr, L"unknown OS profile id: %hs\n", id.c_str()); return 1; }
            st.globalOs = id;
        }
        std::wstring err;
        if (!sh::save_active_state(st, &err)) { fwprintf(stderr, L"%ls\n", err.c_str()); return 1; }
        wprintf(L"global OS set to %hs\n", st.globalOs.empty() ? "off" : st.globalOs.c_str());
        return 0;
    }

    if (cmd == L"device") {
        if (argc < 3) { fwprintf(stderr, L"device needs a device id or 'off'\n"); return 2; }
        std::string id = sh::wide_to_utf8(argv[2]);
        if (sh::to_lower_a(id) == "off") {
            st.globalDevice.clear();
        } else {
            if (!st.find_device(id)) { fwprintf(stderr, L"unknown device profile id: %hs\n", id.c_str()); return 1; }
            st.globalDevice = id;
        }
        std::wstring err;
        if (!sh::save_active_state(st, &err)) { fwprintf(stderr, L"%ls\n", err.c_str()); return 1; }
        wprintf(L"global Device set to %hs\n", st.globalDevice.empty() ? "off" : st.globalDevice.c_str());
        return 0;
    }

    if (cmd == L"randomize") {
        if (argc < 3) { fwprintf(stderr, L"randomize on|off|reseed\n"); return 2; }
        std::wstring sub = sh::to_lower_w(argv[2]);
        if (sub == L"on") {
            st.features.randomizeSerials = true;
            if (st.features.serialSeed == 0) st.features.serialSeed = sh::generate_random_seed();
        } else if (sub == L"reseed") {
            st.features.randomizeSerials = true;
            st.features.serialSeed = sh::generate_random_seed();
        } else if (sub == L"off") {
            st.features.randomizeSerials = false;
            st.features.serialSeed = 0;
        }
        std::wstring err;
        if (!sh::save_active_state(st, &err)) { fwprintf(stderr, L"%ls\n", err.c_str()); return 1; }
        wprintf(L"randomizeSerials=%d seed=0x%llX\n", (int)st.features.randomizeSerials, (unsigned long long)st.features.serialSeed);
        return 0;
    }

    if (cmd == L"app") {
        if (argc < 3) { fwprintf(stderr, L"app add|del|list\n"); return 2; }
        std::wstring sub = sh::to_lower_w(argv[2]);
        if (sub == L"list") {
            for (const auto& r : st.apps) {
                wprintf(L"%-42ls -> OS=%-22hs DEV=%hs\n",
                        sh::utf8_to_wide(r.match).c_str(),
                        r.profile.empty() ? "-" : r.profile.c_str(),
                        r.device.empty() ? "-" : r.device.c_str());
            }
            return 0;
        }
        if (sub == L"add") {
            if (argc < 5) { fwprintf(stderr, L"app add <match> <os-id|-> [device-id]\n"); return 2; }
            std::string match = sh::wide_to_utf8(argv[3]);
            std::string osId = sh::wide_to_utf8(argv[4]);
            std::string devId = (argc >= 6) ? sh::wide_to_utf8(argv[5]) : "";
            if (osId == "-" || osId == "none") osId.clear();
            if (devId == "-" || devId == "none") devId.clear();
            if (!osId.empty() && osId != "off" && !st.find_os(osId)) {
                fwprintf(stderr, L"unknown OS profile: %hs\n", osId.c_str()); return 1;
            }
            if (!devId.empty() && devId != "off" && !st.find_device(devId)) {
                fwprintf(stderr, L"unknown device profile: %hs\n", devId.c_str()); return 1;
            }
            bool updated = false;
            for (auto& r : st.apps) {
                if (sh::to_lower_a(r.match) == sh::to_lower_a(match)) {
                    r.profile = osId; r.device = devId; r.enabled = true; updated = true; break;
                }
            }
            if (!updated) {
                sh::AppRule r;
                r.match = match; r.profile = osId; r.device = devId; r.enabled = true;
                st.apps.push_back(std::move(r));
            }
            std::wstring err;
            if (!sh::save_active_state(st, &err)) { fwprintf(stderr, L"%ls\n", err.c_str()); return 1; }
            wprintf(L"rule saved\n");
            return 0;
        }
        if (sub == L"del") {
            if (argc < 4) { fwprintf(stderr, L"app del <match>\n"); return 2; }
            std::string m = sh::to_lower_a(sh::wide_to_utf8(argv[3]));
            size_t before = st.apps.size();
            st.apps.erase(std::remove_if(st.apps.begin(), st.apps.end(),
                          [&](const sh::AppRule& r) { return sh::to_lower_a(r.match) == m; }),
                          st.apps.end());
            std::wstring err;
            sh::save_active_state(st, &err);
            wprintf(L"%zu rule(s) removed\n", before - st.apps.size());
            return 0;
        }
    }

    if (cmd == L"appinit") {
        if (argc < 3) { fwprintf(stderr, L"appinit on|off|status\n"); return 2; }
        std::wstring sub = sh::to_lower_w(argv[2]);
        if (sub == L"status") {
            auto ai = sh::appinit_status();
            wprintf(L"64-bit: %ls (%ls)\n32-bit: %ls (%ls)\n",
                    ai.enabled64 ? L"ON" : L"off", ai.dlls64.c_str(),
                    ai.enabled32 ? L"ON" : L"off", ai.dlls32.c_str());
            return 0;
        }
        std::wstring msg;
        bool ok = sh::appinit_set(sub == L"on", msg);
        wprintf(L"%ls\n", msg.c_str());
        return ok ? 0 : 1;
    }

    if (cmd == L"menu") {
        if (argc < 3) { fwprintf(stderr, L"menu install|remove|status\n"); return 2; }
        std::wstring sub = sh::to_lower_w(argv[2]);
        if (sub == L"status") {
            int n = sh::menu_status_count();
            wprintf(L"%ls\n", n > 0 ? (std::to_wstring(n) + L" entries").c_str() : L"not installed");
            return 0;
        }
        std::wstring msg;
        bool ok = (sub == L"install") ? sh::menu_install(st, msg) : sh::menu_remove(msg);
        wprintf(L"%ls\n", msg.c_str());
        return ok ? 0 : 1;
    }

    if (cmd == L"ifeo") {
        if (argc < 3) { fwprintf(stderr, L"ifeo add|del|list|stale|status\n"); return 2; }
        std::wstring sub = sh::to_lower_w(argv[2]);
        if (sub == L"add") {
            if (argc < 5) { fwprintf(stderr, L"ifeo add <exe> <os-id|-> [device-id]\n"); return 2; }
            std::wstring exe = argv[3];
            std::string osId = sh::wide_to_utf8(argv[4]);
            std::string devId = (argc >= 6) ? sh::wide_to_utf8(argv[5]) : "";
            if (osId == "-" || osId == "none") osId.clear();
            if (devId == "-" || devId == "none") devId.clear();
            std::wstring msg;
            if (!sh::ifeo_add(exe, msg)) { fwprintf(stderr, L"%ls\n", msg.c_str()); return 1; }
            // Also save matching rule in active.json
            std::wstring base = exe;
            size_t sl = base.find_last_of(L"\\/");
            if (sl != std::wstring::npos) base = base.substr(sl + 1);
            std::string match = "*\\" + sh::wide_to_utf8(base);
            bool found = false;
            for (auto& r : st.apps) {
                if (sh::to_lower_a(r.match) == sh::to_lower_a(match)) {
                    r.profile = osId; r.device = devId; r.enabled = true; found = true; break;
                }
            }
            if (!found) {
                sh::AppRule r; r.match = match; r.profile = osId; r.device = devId; r.enabled = true;
                st.apps.push_back(std::move(r));
            }
            sh::save_active_state(st);
            wprintf(L"%ls\n", msg.c_str());
            return 0;
        }
        if (sub == L"del") {
            if (argc < 4) { fwprintf(stderr, L"ifeo del <exe>\n"); return 2; }
            std::wstring msg;
            bool ok = sh::ifeo_remove(argv[3], msg);
            wprintf(L"%ls\n", msg.c_str());
            return ok ? 0 : 1;
        }
        auto list = sh::ifeo_list();
        if (sub == L"stale") {
            int stale = 0;
            for (const auto& e : list) {
                if (e.stale) { wprintf(L"STALE: %-30ls %ls\n", e.exeName.c_str(), e.debugger.c_str()); stale++; }
            }
            if (stale == 0) wprintf(L"no stale entries\n");
            return 0;
        }
        wprintf(L"%-32ls %-8ls %ls\n", L"EXECUTABLE", L"OURS", L"DEBUGGER");
        for (const auto& e : list) {
            wprintf(L"%-32ls %-8ls %ls\n", e.exeName.c_str(), e.isOurs ? L"yes" : L"no", e.debugger.c_str());
        }
        return 0;
    }

    if (cmd == L"kill") {
        if (argc < 3) { fwprintf(stderr, L"kill on|off\n"); return 2; }
        bool en = (sh::to_lower_w(argv[2]) == L"on");
        bool ok = sh::set_kill_switch(en);
        wprintf(L"kill switch %ls (%ls)\n", en ? L"ENABLED" : L"disabled", ok ? L"ok" : L"failed");
        return ok ? 0 : 1;
    }

    if (cmd == L"where") {
        wprintf(L"exe dir       : %ls\n", sh::get_exe_dir().c_str());
        wprintf(L"os catalog    : %ls\n", st.osCatalogPath.c_str());
        wprintf(L"device catalog: %ls\n", st.deviceCatalogPath.c_str());
        wprintf(L"active config : %ls\n", st.activePath.c_str());
        wprintf(L"kill switch   : %ls\n", sh::get_kill_switch_path().c_str());
        return 0;
    }

    fwprintf(stderr, L"unknown command: %ls\n", argv[1]);
    print_usage();
    return 2;
}
