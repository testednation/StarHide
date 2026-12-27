#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <string>

static void enable_debug_privilege() {
    HANDLE tok = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &tok)) return;
    LUID luid{};
    if (LookupPrivilegeValueW(nullptr, L"SeDebugPrivilege", &luid)) {
        TOKEN_PRIVILEGES tp{};
        tp.PrivilegeCount = 1;
        tp.Privileges[0].Luid = luid;
        tp.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
        AdjustTokenPrivileges(tok, FALSE, &tp, sizeof(tp), nullptr, nullptr);
    }
    CloseHandle(tok);
}

int wmain(int argc, wchar_t** argv) {
    DWORD pid = 0;
    std::wstring dll;
    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"--pid" && i + 1 < argc) pid = (DWORD)_wtoi(argv[++i]);
        else if (a == L"--dll" && i + 1 < argc) dll = argv[++i];
    }
    if (pid == 0 || dll.empty()) {
        fwprintf(stderr, L"usage: spoofinject --pid <pid> --dll <path>\n");
        return 2;
    }

    enable_debug_privilege();
    HANDLE hProc = OpenProcess(PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
                               PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
                               FALSE, pid);
    if (!hProc) {
        fwprintf(stderr, L"spoofinject: OpenProcess(%lu) failed: %lu\n", (unsigned long)pid, (unsigned long)GetLastError());
        return 1;
    }

    SIZE_T bytes = (dll.size() + 1) * sizeof(wchar_t);
    LPVOID mem = VirtualAllocEx(hProc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!mem) {
        CloseHandle(hProc);
        return 3;
    }
    if (!WriteProcessMemory(hProc, mem, dll.c_str(), bytes, nullptr)) {
        VirtualFreeEx(hProc, mem, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return 4;
    }

    auto pLoad = (LPTHREAD_START_ROUTINE)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "LoadLibraryW");
    HANDLE th = CreateRemoteThread(hProc, nullptr, 0, pLoad, mem, 0, nullptr);
    if (!th) {
        VirtualFreeEx(hProc, mem, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return 5;
    }

    WaitForSingleObject(th, 8000);
    DWORD rc = 0;
    GetExitCodeThread(th, &rc);
    CloseHandle(th);
    VirtualFreeEx(hProc, mem, 0, MEM_RELEASE);
    CloseHandle(hProc);
    return rc ? 0 : 6;
}
