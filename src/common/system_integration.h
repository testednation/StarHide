#pragma once
#include "store.h"
#include <string>
#include <vector>

namespace sh {

struct IfeoEntry {
    std::wstring exeName;
    std::wstring debugger;
    bool isOurs = false;
    bool stale = false;
};

struct AppInitStatus {
    bool enabled64 = false;
    bool enabled32 = false;
    std::wstring dlls64;
    std::wstring dlls32;
};

bool is_elevated();

// Locate helper executables / DLLs next to current binary
std::wstring find_tool_binary(const wchar_t* name);

// AppInit_DLLs (both 64-bit and Wow6432Node registry views)
bool appinit_set(bool enable, std::wstring& msgOut);
AppInitStatus appinit_status();

// Explorer right-click menu for .exe files
bool menu_install(const Store& store, std::wstring& msgOut);
bool menu_remove(std::wstring& msgOut);
int menu_status_count();

// IFEO Debugger shim
bool ifeo_add(const std::wstring& exePathOrName, std::wstring& msgOut);
bool ifeo_remove(const std::wstring& exePathOrName, std::wstring& msgOut);
std::vector<IfeoEntry> ifeo_list();
bool ifeo_is_installed_for(const std::wstring& exeName);

} // namespace sh
