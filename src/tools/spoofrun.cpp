#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <string>
#include <vector>

#include "../common/store.h"
#include "../common/system_integration.h"

namespace {

bool is_target_32bit_pe(const std::wstring& exePath, bool& is32Out) {
    HANDLE h = CreateFileW(exePath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    IMAGE_DOS_HEADER dos{};
    DWORD got = 0;
    bool ok = ReadFile(h, &dos, sizeof(dos), &got, nullptr) && got == sizeof(dos) && dos.e_magic == IMAGE_DOS_SIGNATURE;
    if (ok) {
        SetFilePointer(h, dos.e_lfanew, nullptr, FILE_BEGIN);
        DWORD sig = 0;
        IMAGE_FILE_HEADER fh{};
        ok = ReadFile(h, &sig, sizeof(sig), &got, nullptr) && sig == IMAGE_NT_SIGNATURE &&
             ReadFile(h, &fh, sizeof(fh), &got, nullptr) && got == sizeof(fh);
        if (ok) is32Out = (fh.Machine == IMAGE_FILE_MACHINE_I386);
    }
    CloseHandle(h);
    return ok;
}

std::wstring quote_arg(const std::wstring& s) {
    if (s.find_first_of(L" \t\"") == std::wstring::npos && !s.empty()) return s;
    std::wstring out = L"\"";
    for (wchar_t c : s) {
        if (c == L'"') out += L"\\\"";
        else out.push_back(c);
    }
    out.push_back(L'"');
    return out;
}

bool inject_dll_into_process(HANDLE hProc, DWORD pid, const std::wstring& dllPath, std::wstring& errOut) {
    wchar_t evName[64];
    swprintf(evName, 64, L"Local\\SpoofReady_%lu", (unsigned long)pid);
    HANDLE hReady = CreateEventW(nullptr, TRUE, FALSE, evName);

    SIZE_T bytes = (dllPath.size() + 1) * sizeof(wchar_t);
    LPVOID remote = VirtualAllocEx(hProc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remote) {
        errOut = L"VirtualAllocEx failed: " + std::to_wstring(GetLastError());
        if (hReady) CloseHandle(hReady);
        return false;
    }
    if (!WriteProcessMemory(hProc, remote, dllPath.c_str(), bytes, nullptr)) {
        errOut = L"WriteProcessMemory failed: " + std::to_wstring(GetLastError());
        VirtualFreeEx(hProc, remote, 0, MEM_RELEASE);
        if (hReady) CloseHandle(hReady);
        return false;
    }
    auto pLoadLib = (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    HANDLE hThread = CreateRemoteThread(hProc, nullptr, 0, pLoadLib, remote, 0, nullptr);
    if (!hThread) {
        errOut = L"CreateRemoteThread failed: " + std::to_wstring(GetLastError());
        VirtualFreeEx(hProc, remote, 0, MEM_RELEASE);
        if (hReady) CloseHandle(hReady);
        return false;
    }
    WaitForSingleObject(hThread, 10000);
    DWORD exitCode = 0;
    GetExitCodeThread(hThread, &exitCode);
    CloseHandle(hThread);
    VirtualFreeEx(hProc, remote, 0, MEM_RELEASE);

    if (exitCode == 0) {
        errOut = L"LoadLibraryW in target returned 0 (dll: " + dllPath + L")";
        if (hReady) CloseHandle(hReady);
        return false;
    }
    if (hReady) {
        WaitForSingleObject(hReady, 3000);
        CloseHandle(hReady);
    }
    return true;
}

void print_usage() {
    wprintf(L"usage: spoofrun [options] -- <program> [args...]\n"
            L"  --profile <id>       OS version/edition profile id (or 'off')\n"
            L"  --device <id>        Device/manufacturer profile id (or 'off')\n"
            L"  --randomize-serials  Generate fresh randomized serials/UUID/MAC\n"
            L"  --store <path>       Use this profiles.json instead of default search path\n"
            L"  --debug              Set SPOOF_DEBUG=1 (logs to %%TEMP%%\\spoofer-<pid>.log)\n"
            L"  --list               List OS profile ids and exit\n"
            L"  --list-devices       List device profile ids and exit\n"
            L"  --ifeo <program>...  IFEO Debugger shim mode\n");
}

int run_main(int argc, wchar_t** argv) {
    std::wstring profileOpt;
    std::wstring deviceOpt;
    std::wstring storeOpt;
    bool randomize = false;
    bool debug = false;
    bool ifeo = false;
    bool listOs = false;
    bool listDev = false;

    int progIdx = -1;
    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"--") { progIdx = i + 1; break; }
        else if (a == L"--profile" && i + 1 < argc) profileOpt = argv[++i];
        else if (a == L"--device" && i + 1 < argc) deviceOpt = argv[++i];
        else if (a == L"--store" && i + 1 < argc) storeOpt = argv[++i];
        else if (a == L"--randomize-serials") randomize = true;
        else if (a == L"--debug") debug = true;
        else if (a == L"--list") listOs = true;
        else if (a == L"--list-devices") listDev = true;
        else if (a == L"--ifeo") { ifeo = true; progIdx = i + 1; break; }
        else if (a == L"-h" || a == L"--help") { print_usage(); return 0; }
        else { progIdx = i; break; }
    }

    if (listOs || listDev) {
        sh::Store st;
        sh::load_store(st, storeOpt);
        if (listOs) {
            for (const auto& id : st.osOrder) {
                const auto& p = st.osProfiles.at(id);
                wprintf(L"%-32hs %lu.%lu.%-6lu %ls\n", id.c_str(),
                        (unsigned long)p.major, (unsigned long)p.minor, (unsigned long)p.build,
                        sh::utf8_to_wide(p.label).c_str());
            }
        }
        if (listDev) {
            for (const auto& id : st.deviceOrder) {
                const auto& d = st.deviceProfiles.at(id);
                wprintf(L"%-34hs %-20ls %-12ls %ls\n", id.c_str(),
                        sh::utf8_to_wide(d.manufacturer).c_str(),
                        sh::utf8_to_wide(d.category).c_str(),
                        sh::utf8_to_wide(d.label).c_str());
            }
        }
        return 0;
    }

    if (progIdx < 0 || progIdx >= argc) {
        print_usage();
        return 2;
    }

    std::wstring targetExe = argv[progIdx];
    std::wstring cmdLine;
    for (int i = progIdx; i < argc; ++i) {
        if (i > progIdx) cmdLine.push_back(L' ');
        cmdLine += quote_arg(argv[i]);
    }

    // Resolve full path to check 32-bit vs 64-bit PE header
    wchar_t fullExe[MAX_PATH * 4]{};
    if (!SearchPathW(nullptr, targetExe.c_str(), L".exe", (DWORD)(sizeof(fullExe) / sizeof(fullExe[0])), fullExe, nullptr)) {
        wcsncpy(fullExe, targetExe.c_str(), (sizeof(fullExe) / sizeof(fullExe[0])) - 1);
    }

#if defined(_M_X64) || defined(__x86_64__)
    // If launching a 32-bit target from 64-bit spoofrun, delegate to spoofrun32.exe
    bool targetIs32 = false;
    if (is_target_32bit_pe(fullExe, targetIs32) && targetIs32) {
        std::wstring run32 = sh::find_tool_binary(L"spoofrun32.exe");
        if (!run32.empty()) {
            std::wstring fwd = quote_arg(run32);
            if (!profileOpt.empty()) fwd += L" --profile " + quote_arg(profileOpt);
            if (!deviceOpt.empty())  fwd += L" --device " + quote_arg(deviceOpt);
            if (!storeOpt.empty())   fwd += L" --store " + quote_arg(storeOpt);
            if (randomize)           fwd += L" --randomize-serials";
            if (debug)               fwd += L" --debug";
            fwd += ifeo ? L" --ifeo " : L" -- ";
            fwd += cmdLine;

            STARTUPINFOW si{};
            si.cb = sizeof(si);
            PROCESS_INFORMATION pi{};
            std::vector<wchar_t> buf(fwd.begin(), fwd.end());
            buf.push_back(L'\0');
            if (CreateProcessW(run32.c_str(), buf.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) {
                WaitForSingleObject(pi.hProcess, INFINITE);
                DWORD rc = 0;
                GetExitCodeProcess(pi.hProcess, &rc);
                CloseHandle(pi.hThread);
                CloseHandle(pi.hProcess);
                return (int)rc;
            }
        }
    }
    const wchar_t* dllName = L"spoofer64.dll";
#else
    const wchar_t* dllName = L"spoofer32.dll";
#endif

    // Set environment variables inherited by child
    if (!profileOpt.empty()) SetEnvironmentVariableW(L"SPOOF_PROFILE", profileOpt.c_str());
    if (!deviceOpt.empty())  SetEnvironmentVariableW(L"SPOOF_DEVICE", deviceOpt.c_str());
    if (!storeOpt.empty())   SetEnvironmentVariableW(L"SPOOF_STORE", storeOpt.c_str());
    if (randomize)           SetEnvironmentVariableW(L"SPOOF_RANDOMIZE", L"1");
    if (debug)               SetEnvironmentVariableW(L"SPOOF_DEBUG", L"1");

    DWORD flags = CREATE_SUSPENDED;
    if (ifeo) flags |= DEBUG_ONLY_THIS_PROCESS; // prevents IFEO recursion!

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(L'\0');

    if (!CreateProcessW(nullptr, cmdBuf.data(), nullptr, nullptr, TRUE, flags, nullptr, nullptr, &si, &pi)) {
        fwprintf(stderr, L"spoofrun: CreateProcessW failed: %lu\n", (unsigned long)GetLastError());
        return 1;
    }

    if (ifeo) {
        // Detach debugger immediately while process is suspended
        DebugSetProcessKillOnExit(FALSE);
        DebugActiveProcessStop(pi.dwProcessId);
    }

    if (!sh::is_kill_switch_active()) {
        std::wstring dllPath = sh::find_tool_binary(dllName);
        if (!dllPath.empty()) {
            std::wstring err;
            if (!inject_dll_into_process(pi.hProcess, pi.dwProcessId, dllPath, err)) {
                fwprintf(stderr, L"spoofrun: %ls\n", err.c_str());
            }
        } else {
            fwprintf(stderr, L"spoofrun: missing %ls\n", dllName);
        }
    }

    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);

#ifndef SPOOFRUN_GUI
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD rc = 0;
    GetExitCodeProcess(pi.hProcess, &rc);
    CloseHandle(pi.hProcess);
    return (int)rc;
#else
    CloseHandle(pi.hProcess);
    return 0;
#endif
}

} // namespace

#ifdef SPOOFRUN_GUI
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int rc = run_main(argc, argv);
    if (argv) LocalFree(argv);
    return rc;
}
#else
int wmain(int argc, wchar_t** argv) {
    return run_main(argc, argv);
}
#endif
