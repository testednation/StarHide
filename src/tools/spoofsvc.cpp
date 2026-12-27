#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "../common/permanent.h"
#include "../common/store.h"
#include "../common/system_integration.h"

namespace {

const wchar_t* kSvcName = L"SpoofSvc";
const wchar_t* kSvcDisplay = L"StarHide OS & Device Spoof Service";
const wchar_t* kSvcDesc = L"Watches for matching processes (including WMI hosts) and injects the StarHide OS/Device spoofer DLL.";

SERVICE_STATUS_HANDLE g_ssh = nullptr;
HANDLE g_stopEv = nullptr;
std::set<DWORD> g_seenPids;

void svc_log(const std::string& msg) {
    std::wstring dir = sh::get_program_data_spoof_dir();
    CreateDirectoryW(dir.c_str(), nullptr);
    std::wstring path = dir + L"\\spoofsvc.log";
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char line[1024];
    int n = std::snprintf(line, sizeof(line), "%04u-%02u-%02u %02u:%02u:%02u %s\r\n",
                          st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, msg.c_str());
    HANDLE h = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD w = 0;
        WriteFile(h, line, (DWORD)n, &w, nullptr);
        CloseHandle(h);
    }
}

bool is_protected_or_self(const std::wstring& exeLower) {
    static const wchar_t* kSkip[] = {
        L"spoofsvc.exe", L"spoofinject.exe", L"spoofinject32.exe",
        L"spoofrun.exe", L"spoofrunw.exe", L"spoofrun32.exe",
        L"starhide.exe", L"spoofctl.exe",
        L"services.exe", L"lsass.exe", L"csrss.exe", L"smss.exe",
        L"wininit.exe", L"winlogon.exe", L"system", L"registry", nullptr
    };
    size_t sl = exeLower.find_last_of(L"\\/");
    std::wstring base = (sl != std::wstring::npos) ? exeLower.substr(sl + 1) : exeLower;
    for (int i = 0; kSkip[i]; ++i) {
        if (base == kSkip[i]) return true;
    }
    return false;
}

bool run_injector_helper(DWORD pid, bool isWow64) {
    std::wstring helper = sh::find_tool_binary(isWow64 ? L"spoofinject32.exe" : L"spoofinject.exe");
    std::wstring dll = sh::find_tool_binary(isWow64 ? L"spoofer32.dll" : L"spoofer64.dll");
    if (helper.empty() || dll.empty()) return false;

    std::wstring cmd = L"\"" + helper + L"\" --pid " + std::to_wstring(pid) + L" --dll \"" + dll + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(L'\0');
    if (!CreateProcessW(helper.c_str(), buf.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    WaitForSingleObject(pi.hProcess, 6000);
    DWORD rc = 1;
    GetExitCodeProcess(pi.hProcess, &rc);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return rc == 0;
}

struct SweepStats {
    int scanned = 0, matched = 0, injected = 0, failed = 0;
};

SweepStats do_sweep(const sh::Store& store, bool onlyNew) {
    SweepStats stats;
    if (sh::is_kill_switch_active()) return stats;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return stats;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    std::set<DWORD> alive;

    if (Process32FirstW(snap, &pe)) {
        do {
            DWORD pid = pe.th32ProcessID;
            if (pid <= 4) continue;
            alive.insert(pid);
            if (onlyNew && g_seenPids.count(pid)) continue;
            g_seenPids.insert(pid);
            stats.scanned++;

            HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
            if (!hProc) continue;
            wchar_t pathBuf[MAX_PATH * 4]{};
            DWORD cch = (DWORD)(sizeof(pathBuf) / sizeof(pathBuf[0]));
            bool gotPath = QueryFullProcessImageNameW(hProc, 0, pathBuf, &cch) != 0;
            BOOL isWow64 = FALSE;
            IsWow64Process(hProc, &isWow64);
            CloseHandle(hProc);
            if (!gotPath) continue;

            std::wstring fullPath(pathBuf, cch);
            std::wstring low = sh::to_lower_w(fullPath);
            if (is_protected_or_self(low)) continue;

            bool isWmiHost = (low.find(L"\\wmiprvse.exe") != std::wstring::npos);
            sh::ResolvedSpoof res = sh::resolve_for_process(store, fullPath);
            bool shouldInject = res.hasOs || res.hasDevice || (isWmiHost && !store.globalDevice.empty());
            if (!shouldInject) continue;

            stats.matched++;
            if (run_injector_helper(pid, isWow64 != FALSE)) {
                stats.injected++;
                svc_log("injected pid=" + std::to_string(pid) + " exe=" + sh::wide_to_utf8(fullPath) +
                        (isWmiHost ? " (wmi host)" : ""));
            } else {
                stats.failed++;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);

    // Prune exited PIDs
    for (auto it = g_seenPids.begin(); it != g_seenPids.end(); ) {
        if (!alive.count(*it)) it = g_seenPids.erase(it);
        else ++it;
    }
    return stats;
}

void run_watch_loop(bool foreground) {
    sh::Store store;
    sh::load_store(store);
    {
        std::wstring permMsg;
        if (sh::perm_reapply_saved(store, permMsg) && !permMsg.empty()) {
            svc_log("perm reapply: " + sh::wide_to_utf8(permMsg));
        }
    }
    svc_log("started: globalOs=" + (store.globalOs.empty() ? "off" : store.globalOs) +
            " globalDevice=" + (store.globalDevice.empty() ? "off" : store.globalDevice) +
            " rules=" + std::to_string(store.apps.size()));

    if (foreground) {
        wprintf(L"run: globalOs=%hs globalDevice=%hs rules=%zu (Ctrl+C to stop)\n",
                store.globalOs.empty() ? "off" : store.globalOs.c_str(),
                store.globalDevice.empty() ? "off" : store.globalDevice.c_str(),
                store.apps.size());
    }

    auto st = do_sweep(store, false);
    svc_log("startup sweep: scanned=" + std::to_string(st.scanned) +
            " injected=" + std::to_string(st.injected) +
            " failed=" + std::to_string(st.failed));

    ULONGLONG lastReload = GetTickCount64();
    while (WaitForSingleObject(g_stopEv, 350) == WAIT_TIMEOUT) {
        ULONGLONG now = GetTickCount64();
        if (now - lastReload > 3000) {
            sh::load_store(store);
            lastReload = now;
        }
        do_sweep(store, true);
    }
    svc_log("stopping");
}

void set_svc_state(DWORD state) {
    if (!g_ssh) return;
    SERVICE_STATUS ss{};
    ss.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    ss.dwCurrentState = state;
    ss.dwControlsAccepted = (state == SERVICE_RUNNING) ? (SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN) : 0;
    SetServiceStatus(g_ssh, &ss);
}

void WINAPI svc_ctrl_handler(DWORD ctrl) {
    if (ctrl == SERVICE_CONTROL_STOP || ctrl == SERVICE_CONTROL_SHUTDOWN) {
        set_svc_state(SERVICE_STOP_PENDING);
        if (g_stopEv) SetEvent(g_stopEv);
    }
}

void WINAPI svc_main(DWORD, LPWSTR*) {
    g_ssh = RegisterServiceCtrlHandlerW(kSvcName, svc_ctrl_handler);
    if (!g_ssh) return;
    set_svc_state(SERVICE_START_PENDING);
    g_stopEv = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    set_svc_state(SERVICE_RUNNING);
    run_watch_loop(false);
    set_svc_state(SERVICE_STOPPED);
    if (g_stopEv) CloseHandle(g_stopEv);
}

BOOL WINAPI console_ctrl_handler(DWORD) {
    if (g_stopEv) SetEvent(g_stopEv);
    return TRUE;
}

int cmd_install() {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CREATE_SERVICE);
    if (!scm) { fwprintf(stderr, L"install: open SCM failed (%lu) - run elevated\n", (unsigned long)GetLastError()); return 1; }
    wchar_t exe[MAX_PATH * 2]{};
    GetModuleFileNameW(nullptr, exe, (DWORD)(sizeof(exe) / sizeof(exe[0])));
    std::wstring bin = std::wstring(L"\"") + exe + L"\"";
    SC_HANDLE svc = CreateServiceW(scm, kSvcName, kSvcDisplay, SERVICE_ALL_ACCESS,
                                   SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START,
                                   SERVICE_ERROR_NORMAL, bin.c_str(),
                                   nullptr, nullptr, nullptr, nullptr, nullptr);
    if (!svc) {
        DWORD e = GetLastError();
        CloseServiceHandle(scm);
        fwprintf(stderr, L"install: CreateService failed (%lu)\n", (unsigned long)e);
        return 1;
    }
    SERVICE_DESCRIPTIONW sd{};
    sd.lpDescription = const_cast<LPWSTR>(kSvcDesc);
    ChangeServiceConfig2W(svc, SERVICE_CONFIG_DESCRIPTION, &sd);
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    wprintf(L"installed %ls (auto-start)\n", kSvcName);
    return 0;
}

int cmd_uninstall() {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) { fwprintf(stderr, L"uninstall: open SCM failed (%lu)\n", (unsigned long)GetLastError()); return 1; }
    SC_HANDLE svc = OpenServiceW(scm, kSvcName, SERVICE_STOP | DELETE);
    if (!svc) { CloseServiceHandle(scm); wprintf(L"uninstall: %ls is not installed\n", kSvcName); return 0; }
    SERVICE_STATUS ss{};
    ControlService(svc, SERVICE_CONTROL_STOP, &ss);
    BOOL ok = DeleteService(svc);
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    wprintf(ok ? L"uninstalled %ls\n" : L"uninstall: DeleteService failed\n", kSvcName);
    return ok ? 0 : 1;
}

int cmd_start_stop(bool start) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) { fwprintf(stderr, L"open SCM failed (%lu) - run elevated\n", (unsigned long)GetLastError()); return 1; }
    SC_HANDLE svc = OpenServiceW(scm, kSvcName, start ? SERVICE_START : SERVICE_STOP);
    if (!svc) { CloseServiceHandle(scm); fwprintf(stderr, L"service not installed\n"); return 1; }
    BOOL ok = FALSE;
    if (start) ok = StartServiceW(svc, 0, nullptr);
    else { SERVICE_STATUS ss{}; ok = ControlService(svc, SERVICE_CONTROL_STOP, &ss); }
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    wprintf(ok ? (start ? L"started %ls\n" : L"stopped %ls\n") : L"service control failed\n", kSvcName);
    return ok ? 0 : 1;
}

int cmd_status() {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) { wprintf(L"service : query failed\n"); return 1; }
    SC_HANDLE svc = OpenServiceW(scm, kSvcName, SERVICE_QUERY_STATUS);
    if (!svc) {
        wprintf(L"service : not installed\n");
    } else {
        SERVICE_STATUS_PROCESS ssp{};
        DWORD need = 0;
        if (QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, reinterpret_cast<LPBYTE>(&ssp), sizeof(ssp), &need)) {
            const wchar_t* st = L"UNKNOWN";
            if (ssp.dwCurrentState == SERVICE_RUNNING) st = L"RUNNING";
            else if (ssp.dwCurrentState == SERVICE_STOPPED) st = L"STOPPED";
            else if (ssp.dwCurrentState == SERVICE_START_PENDING) st = L"START_PENDING";
            else if (ssp.dwCurrentState == SERVICE_STOP_PENDING) st = L"STOP_PENDING";
            wprintf(L"service : %ls (pid %lu)\n", st, (unsigned long)ssp.dwProcessId);
        }
        CloseServiceHandle(svc);
    }
    CloseServiceHandle(scm);
    wprintf(L"log     : %ls\\spoofsvc.log\n", sh::get_program_data_spoof_dir().c_str());
    wprintf(L"kill    : %ls\n", sh::is_kill_switch_active() ? L"YES - injector idle" : L"no");
    return 0;
}

} // namespace

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) {
        SERVICE_TABLE_ENTRYW tbl[] = {
            { const_cast<LPWSTR>(kSvcName), svc_main },
            { nullptr, nullptr }
        };
        if (!StartServiceCtrlDispatcherW(tbl)) {
            wprintf(L"spoofsvc <command>\n"
                    L"  install            register the auto-start service (admin)\n"
                    L"  uninstall          stop and delete the service\n"
                    L"  start | stop       control the running service\n"
                    L"  status             service state, log path, kill switch\n"
                    L"  sweep              inject matching processes that are already running\n"
                    L"  run                same poll loop in the foreground (Ctrl+C to stop)\n");
        }
        return 0;
    }

    std::wstring cmd = sh::to_lower_w(argv[1]);
    if (cmd == L"install") return cmd_install();
    if (cmd == L"uninstall") return cmd_uninstall();
    if (cmd == L"start") return cmd_start_stop(true);
    if (cmd == L"stop") return cmd_start_stop(false);
    if (cmd == L"status") return cmd_status();
    if (cmd == L"sweep") {
        if (sh::is_kill_switch_active()) { wprintf(L"sweep: DISABLE file present, nothing injected\n"); return 0; }
        sh::Store st;
        sh::load_store(st);
        auto res = do_sweep(st, false);
        wprintf(L"sweep: scanned=%d matched=%d injected=%d failed=%d\n",
                res.scanned, res.matched, res.injected, res.failed);
        return 0;
    }
    if (cmd == L"run") {
        g_stopEv = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        SetConsoleCtrlHandler(console_ctrl_handler, TRUE);
        run_watch_loop(true);
        CloseHandle(g_stopEv);
        return 0;
    }
    fwprintf(stderr, L"unknown command: %ls\n", argv[1]);
    return 2;
}
