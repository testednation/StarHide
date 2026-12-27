#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "../common/json.hpp"
#include "../common/permanent.h"
#include "../common/store.h"
#include "../common/system_integration.h"

namespace {

bool g_color = true;
bool g_json = false;

void init_console_ansi() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (hOut != INVALID_HANDLE_VALUE && GetConsoleMode(hOut, &mode)) {
        if (!SetConsoleMode(hOut, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) {
            g_color = false;
        }
    } else {
        g_color = false; // piped output
    }
}

const wchar_t* C_RST()  { return g_color ? L"\x1b[0m" : L""; }
const wchar_t* C_BOLD() { return g_color ? L"\x1b[1m" : L""; }
const wchar_t* C_CYAN() { return g_color ? L"\x1b[36m" : L""; }
const wchar_t* C_GRN()  { return g_color ? L"\x1b[32m" : L""; }
const wchar_t* C_YLW()  { return g_color ? L"\x1b[33m" : L""; }
const wchar_t* C_RED()  { return g_color ? L"\x1b[31m" : L""; }
const wchar_t* C_DIM()  { return g_color ? L"\x1b[90m" : L""; }

void print_usage() {
    wprintf(L"%ls%lsStarHide v2.1.0 CLI%ls — Windows OS Version & All-Manufacturers Device Spoofer\n\n",
            C_BOLD(), C_CYAN(), C_RST());
    wprintf(L"%lsUsage:%ls spoofctl [--json] [--no-color] <command> [args...]\n\n", C_BOLD(), C_RST());
    wprintf(L"%lsCatalog & Discovery:%ls\n"
            L"  list [filter]                     list OS version/edition profiles\n"
            L"  manufacturers                     list all 84+ supported hardware manufacturers\n"
            L"  devices [filter]                  list device profiles (by manufacturer/model/category)\n"
            L"  status                            show active OS, Device, Permanent & Injection status\n"
            L"  check <exe-path>                  show resolved OS + Device identity for an executable\n"
            L"  where                             show catalog, active config, backup & kill switch paths\n\n",
            C_BOLD(), C_RST());
    wprintf(L"%lsRuntime Spoofing (Non-Destructive / Instant Undo):%ls\n"
            L"  global <os-id|off>                set global OS profile\n"
            L"  device <dev-id|off>               set global Device/Manufacturer profile\n"
            L"  randomize on|off|reseed           randomize serials, UUID, MachineGuid & MAC OUI\n"
            L"  app add <match> <os|-> [dev]      add per-app rule (wildcards: *\\target.exe)\n"
            L"  app del <match>                   remove per-app rule\n"
            L"  app list                          list per-app rules\n"
            L"  probe [--profile id] [--device id] run live identity probe via spoofrun + probever\n\n",
            C_BOLD(), C_RST());
    wprintf(L"%lsPermanent Changes (Windows Registry + Boot Auto-Reapply + Safe Backup):%ls\n"
            L"  perm status                       show permanent state & original backup status\n"
            L"  perm backup [--force]             snapshot original Windows Registry hardware/OS keys\n"
            L"  perm apply-device <dev-id> [opts] permanently save device to Registry (auto-backups first)\n"
            L"       opts: --randomize --mac --hostname --no-machine-ids --no-cpu --no-boot\n"
            L"  perm apply-os <os-id>             permanently save OS metadata to Registry (auto-backups)\n"
            L"  perm reapply [--quiet]            re-apply saved permanent volatile keys (boot hook)\n"
            L"  perm diff                         compare Original Backup vs Live Registry\n"
            L"  perm restore                      restore original Registry backup & remove boot hook\n\n",
            C_BOLD(), C_RST());
    wprintf(L"%lsSystem Integration (Admin):%ls\n"
            L"  appinit on|off|status             machine-wide DLL injection (x64 + x86)\n"
            L"  menu install|remove|status        Explorer right-click OS & Device menus\n"
            L"  ifeo add <exe> <os|-> [dev]       auto-spoof program at every launch\n"
            L"  ifeo del <exe> | list | stale     manage IFEO debugger shims\n"
            L"  kill on|off                       toggle emergency kill switch (%%ProgramData%%\\Spoof\\DISABLE)\n",
            C_BOLD(), C_RST());
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    init_console_ansi();

    std::vector<std::wstring> args;
    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"--json") { g_json = true; g_color = false; }
        else if (a == L"--no-color") { g_color = false; }
        else args.push_back(a);
    }

    if (args.empty() || args[0] == L"-h" || args[0] == L"--help" || args[0] == L"help") {
        print_usage();
        return 0;
    }

    sh::Store st;
    sh::load_store(st);

    std::wstring cmd = sh::to_lower_w(args[0]);

    // ---- list ----
    if (cmd == L"list") {
        std::string flt = (args.size() >= 2) ? sh::to_lower_a(sh::wide_to_utf8(args[1])) : "";
        if (g_json) {
            sh::JsonValue arr = sh::JsonValue::make_array();
            for (const auto& id : st.osOrder) {
                const auto& p = st.osProfiles.at(id);
                if (!flt.empty() && sh::to_lower_a(p.id + " " + p.label + " " + p.editionId).find(flt) == std::string::npos) continue;
                sh::JsonValue o = sh::JsonValue::make_object();
                o.set("id", sh::JsonValue::make_str(p.id));
                o.set("label", sh::JsonValue::make_str(p.label));
                o.set("major", sh::JsonValue::make_int(p.major));
                o.set("minor", sh::JsonValue::make_int(p.minor));
                o.set("build", sh::JsonValue::make_int(p.build));
                o.set("editionId", sh::JsonValue::make_str(p.editionId));
                o.set("installationType", sh::JsonValue::make_str(p.installationType));
                arr.arr.push_back(std::move(o));
            }
            printf("%s", sh::json_dump(arr).c_str());
            return 0;
        }
        wprintf(L"%ls%-34ls %-14ls %-12ls %ls%ls\n", C_BOLD(), L"ID", L"VERSION", L"TYPE", L"NAME", C_RST());
        int shown = 0;
        for (const auto& id : st.osOrder) {
            const auto& p = st.osProfiles.at(id);
            if (!flt.empty() && sh::to_lower_a(p.id + " " + p.label + " " + p.editionId).find(flt) == std::string::npos) continue;
            wchar_t v[32];
            swprintf(v, 32, L"%lu.%lu.%lu", (unsigned long)p.major, (unsigned long)p.minor, (unsigned long)p.build);
            wprintf(L"%ls%-34hs%ls %-14ls %-12ls %ls\n",
                    C_CYAN(), id.c_str(), C_RST(), v,
                    p.productType == 1 ? L"Workstation" : L"Server",
                    sh::utf8_to_wide(p.label).c_str());
            shown++;
        }
        wprintf(L"%lsTotal: %d OS profile(s)%ls\n", C_DIM(), shown, C_RST());
        return 0;
    }

    // ---- manufacturers ----
    if (cmd == L"manufacturers") {
        auto mfgs = st.list_manufacturers();
        if (g_json) {
            sh::JsonValue arr = sh::JsonValue::make_array();
            for (const auto& m : mfgs) {
                int cnt = 0;
                for (const auto& kv : st.deviceProfiles) if (kv.second.manufacturer == m) cnt++;
                sh::JsonValue o = sh::JsonValue::make_object();
                o.set("manufacturer", sh::JsonValue::make_str(m));
                o.set("count", sh::JsonValue::make_int(cnt));
                arr.arr.push_back(std::move(o));
            }
            printf("%s", sh::json_dump(arr).c_str());
            return 0;
        }
        wprintf(L"%lsSupported Manufacturers (%zu):%ls\n", C_BOLD(), mfgs.size(), C_RST());
        for (const auto& m : mfgs) {
            int cnt = 0;
            for (const auto& kv : st.deviceProfiles) if (kv.second.manufacturer == m) cnt++;
            wprintf(L"  %ls%-28ls%ls (%d profile%ls)\n", C_CYAN(), sh::utf8_to_wide(m).c_str(), C_RST(), cnt, cnt == 1 ? L"" : L"s");
        }
        return 0;
    }

    // ---- devices ----
    if (cmd == L"devices") {
        std::string flt = (args.size() >= 2) ? sh::to_lower_a(sh::wide_to_utf8(args[1])) : "";
        if (g_json) {
            sh::JsonValue arr = sh::JsonValue::make_array();
            for (const auto& id : st.deviceOrder) {
                const auto& d = st.deviceProfiles.at(id);
                if (!flt.empty() && sh::to_lower_a(d.manufacturer + " " + d.label + " " + d.id + " " + d.category).find(flt) == std::string::npos) continue;
                sh::JsonValue o = sh::JsonValue::make_object();
                o.set("id", sh::JsonValue::make_str(d.id));
                o.set("manufacturer", sh::JsonValue::make_str(d.manufacturer));
                o.set("label", sh::JsonValue::make_str(d.label));
                o.set("category", sh::JsonValue::make_str(d.category));
                o.set("biosVersion", sh::JsonValue::make_str(d.biosVersion));
                o.set("macOui", sh::JsonValue::make_str(d.macOui));
                arr.arr.push_back(std::move(o));
            }
            printf("%s", sh::json_dump(arr).c_str());
            return 0;
        }
        wprintf(L"%ls%-32ls %-20ls %-12ls %-9ls %ls%ls\n",
                C_BOLD(), L"ID", L"MANUFACTURER", L"CATEGORY", L"MAC OUI", L"MODEL", C_RST());
        int shown = 0;
        for (const auto& id : st.deviceOrder) {
            const auto& d = st.deviceProfiles.at(id);
            if (!flt.empty() && sh::to_lower_a(d.manufacturer + " " + d.label + " " + d.id + " " + d.category).find(flt) == std::string::npos) continue;
            wprintf(L"%ls%-32hs%ls %-20ls %-12ls %-9ls %ls\n",
                    C_CYAN(), id.c_str(), C_RST(),
                    sh::utf8_to_wide(d.manufacturer).c_str(),
                    sh::utf8_to_wide(d.category).c_str(),
                    sh::utf8_to_wide(d.macOui).c_str(),
                    sh::utf8_to_wide(d.label).c_str());
            shown++;
        }
        wprintf(L"%lsTotal: %d device profile(s)%ls\n", C_DIM(), shown, C_RST());
        return 0;
    }

    // ---- status ----
    if (cmd == L"status") {
        sh::PermState ps;
        sh::load_perm_state(ps);
        auto ai = sh::appinit_status();
        int mc = sh::menu_status_count();

        if (g_json) {
            sh::JsonValue root = sh::JsonValue::make_object();
            root.set("osProfiles", sh::JsonValue::make_int((int64_t)st.osProfiles.size()));
            root.set("deviceProfiles", sh::JsonValue::make_int((int64_t)st.deviceProfiles.size()));
            root.set("manufacturers", sh::JsonValue::make_int((int64_t)st.list_manufacturers().size()));
            root.set("globalOs", st.globalOs.empty() ? sh::JsonValue::make_null() : sh::JsonValue::make_str(st.globalOs));
            root.set("globalDevice", st.globalDevice.empty() ? sh::JsonValue::make_null() : sh::JsonValue::make_str(st.globalDevice));
            root.set("killSwitch", sh::JsonValue::make_bool(sh::is_kill_switch_active()));
            root.set("permanentActive", sh::JsonValue::make_bool(ps.active));
            root.set("permanentDevice", sh::JsonValue::make_str(ps.deviceId));
            root.set("permanentOs", sh::JsonValue::make_str(ps.osId));
            root.set("backupExists", sh::JsonValue::make_bool(sh::perm_backup_exists()));
            root.set("menuEntries", sh::JsonValue::make_int(mc));
            root.set("appInit64", sh::JsonValue::make_bool(ai.enabled64));
            root.set("appInit32", sh::JsonValue::make_bool(ai.enabled32));
            printf("%s", sh::json_dump(root).c_str());
            return 0;
        }

        wprintf(L"%ls%lsStarHide v2.1.0 Status%ls\n", C_BOLD(), C_CYAN(), C_RST());
        wprintf(L"  OS Catalog     : %zu profiles (%ls)\n", st.osProfiles.size(), st.osCatalogPath.c_str());
        wprintf(L"  Device Catalog : %zu devices across %zu manufacturers\n", st.deviceProfiles.size(), st.list_manufacturers().size());
        wprintf(L"  Global OS      : %ls%hs%ls\n", st.globalOs.empty() ? C_DIM() : C_GRN(), st.globalOs.empty() ? "off" : st.globalOs.c_str(), C_RST());
        wprintf(L"  Global Device  : %ls%hs%ls\n", st.globalDevice.empty() ? C_DIM() : C_GRN(), st.globalDevice.empty() ? "off" : st.globalDevice.c_str(), C_RST());
        wprintf(L"  Permanent Mode : %ls%ls%ls", ps.active ? C_YLW() : C_DIM(), ps.active ? L"ACTIVE" : L"off", C_RST());
        if (ps.active) wprintf(L" (OS=%hs, Device=%hs, BootReapply=%hs)",
                               ps.osId.empty() ? "-" : ps.osId.c_str(),
                               ps.deviceId.empty() ? "-" : ps.deviceId.c_str(),
                               ps.options.installBootReapply ? "on" : "off");
        wprintf(L"\n");
        wprintf(L"  Orig Backup    : %ls%ls%ls\n", sh::perm_backup_exists() ? C_GRN() : C_DIM(),
                sh::perm_backup_exists() ? L"Saved" : L"Not yet created", C_RST());
        wprintf(L"  Kill Switch    : %ls%ls%ls\n", sh::is_kill_switch_active() ? C_RED() : C_GRN(),
                sh::is_kill_switch_active() ? L"ACTIVE (Paused)" : L"off", C_RST());
        wprintf(L"  AppInit_DLLs   : x64=%ls  x86=%ls\n", ai.enabled64 ? L"ON" : L"off", ai.enabled32 ? L"ON" : L"off");
        wprintf(L"  Explorer Menu  : %d entries\n", mc);
        wprintf(L"  Per-App Rules  : %zu rule(s)\n", st.apps.size());
        return 0;
    }

    // ---- perm ----
    if (cmd == L"perm") {
        if (args.size() < 2) {
            fwprintf(stderr, L"usage: spoofctl perm <status|backup|apply-device|apply-os|reapply|diff|restore>\n");
            return 2;
        }
        std::wstring sub = sh::to_lower_w(args[1]);
        if (sub == L"status") {
            sh::PermState ps;
            sh::load_perm_state(ps);
            bool hasBk = sh::perm_backup_exists();
            if (g_json) {
                sh::JsonValue o = sh::JsonValue::make_object();
                o.set("active", sh::JsonValue::make_bool(ps.active));
                o.set("deviceId", sh::JsonValue::make_str(ps.deviceId));
                o.set("osId", sh::JsonValue::make_str(ps.osId));
                o.set("appliedAtUtc", sh::JsonValue::make_str(ps.appliedAtUtc));
                o.set("effectiveSerial", sh::JsonValue::make_str(ps.effectiveSerial));
                o.set("effectiveUuid", sh::JsonValue::make_str(ps.effectiveUuid));
                o.set("effectiveMachineGuid", sh::JsonValue::make_str(ps.effectiveMachineGuid));
                o.set("effectiveMac", sh::JsonValue::make_str(ps.effectiveMac));
                o.set("bootReapply", sh::JsonValue::make_bool(ps.options.installBootReapply));
                o.set("backupExists", sh::JsonValue::make_bool(hasBk));
                printf("%s", sh::json_dump(o).c_str());
                return 0;
            }
            wprintf(L"%lsPermanent Changes Status%ls\n", C_BOLD(), C_RST());
            wprintf(L"  Active         : %ls%ls%ls\n", ps.active ? C_GRN() : C_DIM(), ps.active ? L"YES" : L"no", C_RST());
            wprintf(L"  Device Profile : %hs\n", ps.deviceId.empty() ? "(none)" : ps.deviceId.c_str());
            wprintf(L"  OS Profile     : %hs\n", ps.osId.empty() ? "(none)" : ps.osId.c_str());
            wprintf(L"  Applied At     : %hs\n", ps.appliedAtUtc.empty() ? "-" : ps.appliedAtUtc.c_str());
            wprintf(L"  Boot Reapply   : %ls\n", ps.options.installBootReapply ? L"Enabled (HKLM\\...\\Run + SpoofSvc)" : L"Disabled");
            wprintf(L"  Orig Backup    : %ls (%ls)\n", hasBk ? L"Present" : L"Not created", sh::get_perm_backup_path().c_str());
            if (ps.active && !ps.effectiveSerial.empty()) {
                wprintf(L"  Serial / UUID  : %hs / %hs\n", ps.effectiveSerial.c_str(), ps.effectiveUuid.c_str());
                wprintf(L"  MachineGuid    : %hs\n", ps.effectiveMachineGuid.c_str());
                wprintf(L"  MAC (OUI)      : %hs\n", ps.effectiveMac.c_str());
            }
            return 0;
        }
        if (sub == L"backup") {
            bool force = (args.size() >= 3 && args[2] == L"--force");
            std::wstring msg;
            bool ok = sh::perm_create_backup(force, msg);
            wprintf(L"%ls%ls%ls\n", ok ? C_GRN() : C_RED(), msg.c_str(), C_RST());
            return ok ? 0 : 1;
        }
        if (sub == L"apply-device") {
            if (args.size() < 3) {
                fwprintf(stderr, L"usage: spoofctl perm apply-device <dev-id> [--randomize] [--mac] [--hostname] [--no-machine-ids] [--no-cpu] [--no-boot]\n");
                return 2;
            }
            std::string devId = sh::wide_to_utf8(args[2]);
            sh::PermOptions opts;
            for (size_t i = 3; i < args.size(); ++i) {
                std::wstring f = sh::to_lower_w(args[i]);
                if (f == L"--randomize") opts.randomizeSerials = true;
                else if (f == L"--mac") opts.applyMacReg = true;
                else if (f == L"--hostname") opts.applyHostname = true;
                else if (f == L"--no-machine-ids") opts.applyMachineIds = false;
                else if (f == L"--no-cpu") opts.applyCpuReg = false;
                else if (f == L"--no-boot") opts.installBootReapply = false;
            }
            std::wstring msg;
            bool ok = sh::perm_apply_device(st, devId, opts, msg);
            wprintf(L"%ls%ls%ls\n", ok ? C_GRN() : C_RED(), msg.c_str(), C_RST());
            return ok ? 0 : 1;
        }
        if (sub == L"apply-os") {
            if (args.size() < 3) { fwprintf(stderr, L"usage: spoofctl perm apply-os <os-id>\n"); return 2; }
            std::wstring msg;
            bool ok = sh::perm_apply_os(st, sh::wide_to_utf8(args[2]), msg);
            wprintf(L"%ls%ls%ls\n", ok ? C_GRN() : C_RED(), msg.c_str(), C_RST());
            return ok ? 0 : 1;
        }
        if (sub == L"reapply") {
            bool quiet = (args.size() >= 3 && args[2] == L"--quiet");
            std::wstring msg;
            bool ok = sh::perm_reapply_saved(st, msg);
            if (!quiet) wprintf(L"%ls\n", msg.c_str());
            return ok ? 0 : 1;
        }
        if (sub == L"restore") {
            std::wstring msg;
            bool ok = sh::perm_restore_backup(msg);
            wprintf(L"%ls%ls%ls\n", ok ? C_GRN() : C_RED(), msg.c_str(), C_RST());
            return ok ? 0 : 1;
        }
        if (sub == L"diff") {
            auto rows = sh::perm_get_diff();
            wprintf(L"%ls%-8ls %-24ls %-34ls %ls%ls\n", C_BOLD(), L"AREA", L"FIELD", L"ORIGINAL BACKUP", L"CURRENT LIVE", C_RST());
            for (const auto& r : rows) {
                bool changed = (r.originalVal != r.currentVal && r.originalVal != "(no backup)");
                wprintf(L"%-8hs %-24hs %-34hs %ls%hs%ls\n",
                        r.area.c_str(), r.field.c_str(), r.originalVal.c_str(),
                        changed ? C_YLW() : C_RST(), r.currentVal.c_str(), C_RST());
            }
            return 0;
        }
        fwprintf(stderr, L"unknown perm subcommand: %ls\n", args[1].c_str());
        return 2;
    }

    // ---- probe ----
    if (cmd == L"probe") {
        std::wstring runner = sh::find_tool_binary(L"spoofrun.exe");
        std::wstring probe  = sh::find_tool_binary(L"probever.exe");
        if (runner.empty() || probe.empty()) {
            fwprintf(stderr, L"spoofrun.exe / probever.exe not found next to spoofctl.exe\n");
            return 1;
        }
        std::wstring cmdLine = L"\"" + runner + L"\"";
        for (size_t i = 1; i < args.size(); ++i) {
            cmdLine += L" " + args[i];
        }
        cmdLine += L" -- \"" + probe + L"\"";
        STARTUPINFOW si{}; si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        std::vector<wchar_t> buf(cmdLine.begin(), cmdLine.end());
        buf.push_back(L'\0');
        if (!CreateProcessW(runner.c_str(), buf.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) {
            fwprintf(stderr, L"failed to launch probe: %lu\n", (unsigned long)GetLastError());
            return 1;
        }
        WaitForSingleObject(pi.hProcess, 15000);
        DWORD rc = 0;
        GetExitCodeProcess(pi.hProcess, &rc);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        return (int)rc;
    }

    // ---- check ----
    if (cmd == L"check") {
        if (args.size() < 2) { fwprintf(stderr, L"check needs an image path\n"); return 2; }
        auto r = sh::resolve_for_process(st, args[1]);
        wprintf(L"Image  : %ls\n", args[1].c_str());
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

    // ---- global ----
    if (cmd == L"global") {
        if (args.size() < 2) { fwprintf(stderr, L"global needs an OS profile id or 'off'\n"); return 2; }
        std::string id = sh::wide_to_utf8(args[1]);
        if (sh::to_lower_a(id) == "off") st.globalOs.clear();
        else {
            if (!st.find_os(id)) { fwprintf(stderr, L"unknown OS profile id: %hs\n", id.c_str()); return 1; }
            st.globalOs = id;
        }
        std::wstring err;
        if (!sh::save_active_state(st, &err)) { fwprintf(stderr, L"%ls\n", err.c_str()); return 1; }
        wprintf(L"%lsglobal OS set to %hs%ls\n", C_GRN(), st.globalOs.empty() ? "off" : st.globalOs.c_str(), C_RST());
        return 0;
    }

    // ---- device ----
    if (cmd == L"device") {
        if (args.size() < 2) { fwprintf(stderr, L"device needs a device id or 'off'\n"); return 2; }
        std::string id = sh::wide_to_utf8(args[1]);
        if (sh::to_lower_a(id) == "off") st.globalDevice.clear();
        else {
            if (!st.find_device(id)) { fwprintf(stderr, L"unknown device profile id: %hs\n", id.c_str()); return 1; }
            st.globalDevice = id;
        }
        std::wstring err;
        if (!sh::save_active_state(st, &err)) { fwprintf(stderr, L"%ls\n", err.c_str()); return 1; }
        wprintf(L"%lsglobal Device set to %hs%ls\n", C_GRN(), st.globalDevice.empty() ? "off" : st.globalDevice.c_str(), C_RST());
        return 0;
    }

    // ---- randomize ----
    if (cmd == L"randomize") {
        if (args.size() < 2) { fwprintf(stderr, L"randomize on|off|reseed\n"); return 2; }
        std::wstring sub = sh::to_lower_w(args[1]);
        if (sub == L"on") { st.features.randomizeSerials = true; if (st.features.serialSeed == 0) st.features.serialSeed = sh::generate_random_seed(); }
        else if (sub == L"reseed") { st.features.randomizeSerials = true; st.features.serialSeed = sh::generate_random_seed(); }
        else if (sub == L"off") { st.features.randomizeSerials = false; st.features.serialSeed = 0; }
        std::wstring err;
        if (!sh::save_active_state(st, &err)) { fwprintf(stderr, L"%ls\n", err.c_str()); return 1; }
        wprintf(L"randomizeSerials=%d seed=0x%llX\n", (int)st.features.randomizeSerials, (unsigned long long)st.features.serialSeed);
        return 0;
    }

    // ---- app ----
    if (cmd == L"app") {
        if (args.size() < 2) { fwprintf(stderr, L"app add|del|list\n"); return 2; }
        std::wstring sub = sh::to_lower_w(args[1]);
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
            if (args.size() < 4) { fwprintf(stderr, L"app add <match> <os-id|-> [device-id]\n"); return 2; }
            std::string match = sh::wide_to_utf8(args[2]);
            std::string osId = sh::wide_to_utf8(args[3]);
            std::string devId = (args.size() >= 5) ? sh::wide_to_utf8(args[4]) : "";
            if (osId == "-" || osId == "none") osId.clear();
            if (devId == "-" || devId == "none") devId.clear();
            if (!osId.empty() && osId != "off" && !st.find_os(osId)) { fwprintf(stderr, L"unknown OS profile: %hs\n", osId.c_str()); return 1; }
            if (!devId.empty() && devId != "off" && !st.find_device(devId)) { fwprintf(stderr, L"unknown device profile: %hs\n", devId.c_str()); return 1; }
            bool updated = false;
            for (auto& r : st.apps) {
                if (sh::to_lower_a(r.match) == sh::to_lower_a(match)) { r.profile = osId; r.device = devId; r.enabled = true; updated = true; break; }
            }
            if (!updated) {
                sh::AppRule r; r.match = match; r.profile = osId; r.device = devId; r.enabled = true;
                st.apps.push_back(std::move(r));
            }
            std::wstring err;
            if (!sh::save_active_state(st, &err)) { fwprintf(stderr, L"%ls\n", err.c_str()); return 1; }
            wprintf(L"%lsrule saved%ls\n", C_GRN(), C_RST());
            return 0;
        }
        if (sub == L"del") {
            if (args.size() < 3) { fwprintf(stderr, L"app del <match>\n"); return 2; }
            std::string m = sh::to_lower_a(sh::wide_to_utf8(args[2]));
            size_t before = st.apps.size();
            st.apps.erase(std::remove_if(st.apps.begin(), st.apps.end(),
                          [&](const sh::AppRule& r) { return sh::to_lower_a(r.match) == m; }),
                          st.apps.end());
            sh::save_active_state(st);
            wprintf(L"%zu rule(s) removed\n", before - st.apps.size());
            return 0;
        }
    }

    // ---- appinit / menu / ifeo / kill / where ----
    if (cmd == L"appinit") {
        if (args.size() < 2) { fwprintf(stderr, L"appinit on|off|status\n"); return 2; }
        std::wstring sub = sh::to_lower_w(args[1]);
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
        if (args.size() < 2) { fwprintf(stderr, L"menu install|remove|status\n"); return 2; }
        std::wstring sub = sh::to_lower_w(args[1]);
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
        if (args.size() < 2) { fwprintf(stderr, L"ifeo add|del|list|stale\n"); return 2; }
        std::wstring sub = sh::to_lower_w(args[1]);
        if (sub == L"add") {
            if (args.size() < 4) { fwprintf(stderr, L"ifeo add <exe> <os-id|-> [device-id]\n"); return 2; }
            std::wstring exe = args[2];
            std::string osId = sh::wide_to_utf8(args[3]);
            std::string devId = (args.size() >= 5) ? sh::wide_to_utf8(args[4]) : "";
            if (osId == "-" || osId == "none") osId.clear();
            if (devId == "-" || devId == "none") devId.clear();
            std::wstring msg;
            if (!sh::ifeo_add(exe, msg)) { fwprintf(stderr, L"%ls\n", msg.c_str()); return 1; }
            std::wstring base = exe;
            size_t sl = base.find_last_of(L"\\/");
            if (sl != std::wstring::npos) base = base.substr(sl + 1);
            std::string match = "*\\" + sh::wide_to_utf8(base);
            bool found = false;
            for (auto& r : st.apps) {
                if (sh::to_lower_a(r.match) == sh::to_lower_a(match)) { r.profile = osId; r.device = devId; r.enabled = true; found = true; break; }
            }
            if (!found) { sh::AppRule r; r.match = match; r.profile = osId; r.device = devId; r.enabled = true; st.apps.push_back(std::move(r)); }
            sh::save_active_state(st);
            wprintf(L"%ls%ls%ls\n", C_GRN(), msg.c_str(), C_RST());
            return 0;
        }
        if (sub == L"del") {
            if (args.size() < 3) { fwprintf(stderr, L"ifeo del <exe>\n"); return 2; }
            std::wstring msg;
            bool ok = sh::ifeo_remove(args[2], msg);
            wprintf(L"%ls\n", msg.c_str());
            return ok ? 0 : 1;
        }
        auto list = sh::ifeo_list();
        if (sub == L"stale") {
            int stale = 0;
            for (const auto& e : list) if (e.stale) { wprintf(L"STALE: %-30ls %ls\n", e.exeName.c_str(), e.debugger.c_str()); stale++; }
            if (stale == 0) wprintf(L"no stale entries\n");
            return 0;
        }
        wprintf(L"%-32ls %-8ls %ls\n", L"EXECUTABLE", L"OURS", L"DEBUGGER");
        for (const auto& e : list) wprintf(L"%-32ls %-8ls %ls\n", e.exeName.c_str(), e.isOurs ? L"yes" : L"no", e.debugger.c_str());
        return 0;
    }

    if (cmd == L"kill") {
        if (args.size() < 2) { fwprintf(stderr, L"kill on|off\n"); return 2; }
        bool en = (sh::to_lower_w(args[1]) == L"on");
        bool ok = sh::set_kill_switch(en);
        wprintf(L"kill switch %ls (%ls)\n", en ? L"ENABLED" : L"disabled", ok ? L"ok" : L"failed");
        return ok ? 0 : 1;
    }

    if (cmd == L"where") {
        wprintf(L"exe dir       : %ls\n", sh::get_exe_dir().c_str());
        wprintf(L"os catalog    : %ls\n", st.osCatalogPath.c_str());
        wprintf(L"device catalog: %ls\n", st.deviceCatalogPath.c_str());
        wprintf(L"active config : %ls\n", st.activePath.c_str());
        wprintf(L"perm state    : %ls\n", sh::get_perm_state_path().c_str());
        wprintf(L"orig backup   : %ls\n", sh::get_perm_backup_path().c_str());
        wprintf(L"kill switch   : %ls\n", sh::get_kill_switch_path().c_str());
        return 0;
    }

    fwprintf(stderr, L"unknown command: %ls\n", args[0].c_str());
    print_usage();
    return 2;
}
