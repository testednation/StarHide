#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include "../common/store.h"
#include "../common/system_integration.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

namespace {

enum CtrlId {
    IDC_STATUS_BANNER = 100,
    IDC_TAB_MAIN      = 101,

    // Tab 0: OS Profiles
    IDC_OS_SEARCH     = 200,
    IDC_OS_TYPE_CB    = 201,
    IDC_OS_LIST       = 202,
    IDC_OS_SET_GLOBAL = 203,
    IDC_OS_OFF_GLOBAL = 204,
    IDC_OS_TRY_ONE    = 205,

    // Tab 1: Device & Manufacturer Spoofing
    IDC_DEV_MFG_CB    = 300,
    IDC_DEV_CAT_CB    = 301,
    IDC_DEV_SEARCH    = 302,
    IDC_DEV_LIST      = 303,
    IDC_DEV_PREVIEW   = 304,
    IDC_DEV_SET_GLOBAL = 305,
    IDC_DEV_OFF_GLOBAL = 306,
    IDC_DEV_RANDOMIZE  = 307,
    IDC_DEV_TRY_BOTH   = 308,
    IDC_CHK_SMBIOS     = 310,
    IDC_CHK_ACPI       = 311,
    IDC_CHK_REG        = 312,
    IDC_CHK_WMI        = 313,
    IDC_CHK_MAC        = 314,
    IDC_CHK_MACHID     = 315,
    IDC_CHK_GPU        = 316,
    IDC_CHK_HOST       = 317,
    IDC_CHK_RAND       = 318,

    // Tab 2: Per-App Rules & IFEO
    IDC_APP_LIST       = 400,
    IDC_APP_ADD        = 401,
    IDC_APP_ADD_IFEO   = 402,
    IDC_APP_REMOVE     = 403,

    // Tab 3: System Switches & Live Probe
    IDC_SYS_MENU_ADD   = 500,
    IDC_SYS_MENU_DEL   = 501,
    IDC_SYS_APPINIT_ON = 502,
    IDC_SYS_APPINIT_OFF= 503,
    IDC_SYS_SVC_INSTALL= 504,
    IDC_SYS_SVC_REMOVE = 505,
    IDC_SYS_KILL_TOGGLE= 506,
    IDC_SYS_EDIT_OS    = 507,
    IDC_SYS_EDIT_DEV   = 508,
    IDC_SYS_RELOAD     = 509,
    IDC_SYS_RUN_PROBE  = 510,
    IDC_SYS_PROBE_OUT  = 511,
    IDC_SYS_INFO_LBL   = 512,
};

struct AppState {
    HWND hwnd = nullptr;
    HFONT font = nullptr;
    HFONT boldFont = nullptr;
    HFONT monoFont = nullptr;
    int dpi = 96;

    sh::Store store;
    std::vector<std::string> filteredOsIds;
    std::vector<std::string> filteredDevIds;
    std::string selectedOsId;
    std::string selectedDevId;
    int activeTab = 0;

    HWND hBanner = nullptr;
    HWND hTab = nullptr;

    // Tab 0 controls
    std::vector<HWND> tab0;
    HWND hOsSearch = nullptr, hOsType = nullptr, hOsList = nullptr;

    // Tab 1 controls
    std::vector<HWND> tab1;
    HWND hDevMfg = nullptr, hDevCat = nullptr, hDevSearch = nullptr, hDevList = nullptr, hDevPreview = nullptr;
    HWND hChkSmbios = nullptr, hChkAcpi = nullptr, hChkReg = nullptr, hChkWmi = nullptr;
    HWND hChkMac = nullptr, hChkMachId = nullptr, hChkGpu = nullptr, hChkHost = nullptr, hChkRand = nullptr;

    // Tab 2 controls
    std::vector<HWND> tab2;
    HWND hAppList = nullptr;

    // Tab 3 controls
    std::vector<HWND> tab3;
    HWND hSysInfo = nullptr, hProbeOut = nullptr, hKillBtn = nullptr;
};

AppState g;

int S(int px) { return MulDiv(px, g.dpi, 96); }

std::wstring get_ctrl_text(HWND h) {
    int len = GetWindowTextLengthW(h);
    if (len <= 0) return L"";
    std::wstring s((size_t)len + 1, L'\0');
    GetWindowTextW(h, &s[0], len + 1);
    s.resize((size_t)len);
    return s;
}

void set_font(HWND h, HFONT f) {
    SendMessageW(h, WM_SETFONT, (WPARAM)f, TRUE);
}

void show_tab(int idx) {
    g.activeTab = idx;
    auto toggle = [](const std::vector<HWND>& ctrls, bool vis) {
        for (HWND h : ctrls) ShowWindow(h, vis ? SW_SHOW : SW_HIDE);
    };
    toggle(g.tab0, idx == 0);
    toggle(g.tab1, idx == 1);
    toggle(g.tab2, idx == 2);
    toggle(g.tab3, idx == 3);
}

void update_banner() {
    std::wstring osPart = g.store.globalOs.empty() ? L"Off (Real Windows)" : sh::utf8_to_wide(g.store.globalOs);
    if (const auto* p = g.store.find_os(g.store.globalOs)) {
        osPart = sh::utf8_to_wide(p->label) + L" (" + std::to_wstring(p->major) + L"." +
                 std::to_wstring(p->minor) + L"." + std::to_wstring(p->build) + L")";
    }

    std::wstring devPart = g.store.globalDevice.empty() ? L"Off (Real Hardware)" : sh::utf8_to_wide(g.store.globalDevice);
    if (const auto* d = g.store.find_device(g.store.globalDevice)) {
        devPart = sh::utf8_to_wide(d->manufacturer + " - " + d->label);
    }

    std::wstring ks = sh::is_kill_switch_active() ? L"  |  [KILL SWITCH ACTIVE]" : L"";
    std::wstring elev = sh::is_elevated() ? L"  [Administrator]" : L"  [Standard User]";

    std::wstring text = L"Global OS: " + osPart + L"   |   Global Device: " + devPart + ks + elev;
    SetWindowTextW(g.hBanner, text.c_str());

    if (g.hKillBtn) {
        SetWindowTextW(g.hKillBtn, sh::is_kill_switch_active()
            ? L"Disable Kill Switch (Resume Spoofing)"
            : L"Enable Kill Switch (Emergency Pause)");
    }

    if (g.hSysInfo) {
        auto ai = sh::appinit_status();
        int mc = sh::menu_status_count();
        auto ifeos = sh::ifeo_list();
        int ourIfeo = 0;
        for (const auto& e : ifeos) if (e.isOurs) ourIfeo++;
        wchar_t buf[512];
        swprintf(buf, 512,
                 L"OS Catalog: %zu profiles  |  Device Catalog: %zu devices across %zu manufacturers\r\n"
                 L"Explorer Menu: %d entries  |  AppInit_DLLs: x64=%ls, x86=%ls  |  IFEO Rules: %d  |  Kill Switch: %ls",
                 g.store.osProfiles.size(), g.store.deviceProfiles.size(), g.store.list_manufacturers().size(),
                 mc, ai.enabled64 ? L"ON" : L"off", ai.enabled32 ? L"ON" : L"off", ourIfeo,
                 sh::is_kill_switch_active() ? L"ACTIVE" : L"off");
        SetWindowTextW(g.hSysInfo, buf);
    }
}

void sync_feature_checkboxes_from_store() {
    const auto& f = g.store.features;
    SendMessageW(g.hChkSmbios, BM_SETCHECK, f.spoofSmbios ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g.hChkAcpi,   BM_SETCHECK, f.spoofAcpi   ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g.hChkReg,    BM_SETCHECK, f.spoofRegistry ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g.hChkWmi,    BM_SETCHECK, f.spoofWmi    ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g.hChkMac,    BM_SETCHECK, f.spoofMac    ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g.hChkMachId, BM_SETCHECK, f.spoofMachineIds ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g.hChkGpu,    BM_SETCHECK, f.spoofGpu    ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g.hChkHost,   BM_SETCHECK, f.spoofHostname ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g.hChkRand,   BM_SETCHECK, f.randomizeSerials ? BST_CHECKED : BST_UNCHECKED, 0);
}

void save_feature_checkboxes_to_store() {
    auto& f = g.store.features;
    f.spoofSmbios     = (SendMessageW(g.hChkSmbios, BM_GETCHECK, 0, 0) == BST_CHECKED);
    f.spoofAcpi       = (SendMessageW(g.hChkAcpi,   BM_GETCHECK, 0, 0) == BST_CHECKED);
    f.spoofRegistry   = (SendMessageW(g.hChkReg,    BM_GETCHECK, 0, 0) == BST_CHECKED);
    f.spoofWmi        = (SendMessageW(g.hChkWmi,    BM_GETCHECK, 0, 0) == BST_CHECKED);
    f.spoofMac        = (SendMessageW(g.hChkMac,    BM_GETCHECK, 0, 0) == BST_CHECKED);
    f.spoofMachineIds = (SendMessageW(g.hChkMachId, BM_GETCHECK, 0, 0) == BST_CHECKED);
    f.spoofGpu        = (SendMessageW(g.hChkGpu,    BM_GETCHECK, 0, 0) == BST_CHECKED);
    f.spoofHostname   = (SendMessageW(g.hChkHost,   BM_GETCHECK, 0, 0) == BST_CHECKED);
    f.randomizeSerials= (SendMessageW(g.hChkRand,   BM_GETCHECK, 0, 0) == BST_CHECKED);
    if (f.randomizeSerials && f.serialSeed == 0) f.serialSeed = sh::generate_random_seed();
    sh::save_active_state(g.store);
}

void update_device_preview() {
    const sh::DeviceProfile* d = g.store.find_device(g.selectedDevId);
    if (!d) {
        SetWindowTextW(g.hDevPreview, L"Select a device profile from the list to inspect its SMBIOS, ACPI, BIOS, Board, CPU, GPU, and MAC OUI details.");
        return;
    }
    sh::ResolvedSpoof tmp;
    tmp.hasDevice = true;
    tmp.device = *d;
    tmp.features = g.store.features;
    sh::populate_effective_device_ids(tmp);

    std::string txt;
    txt += "Profile ID   : " + d->id + "  [" + d->manufacturer + " / " + d->category + "]\r\n";
    txt += "System       : " + d->systemManufacturer + " | " + d->systemProductName + " (Ver: " + d->systemVersion + ")\r\n";
    txt += "Family / SKU : " + d->systemFamily + " | SKU: " + d->systemSku + "\r\n";
    txt += "Baseboard    : " + d->boardManufacturer + " | " + d->boardProduct + " (Rev: " + d->boardVersion + ")\r\n";
    txt += "BIOS / ACPI  : " + d->biosVendor + " | " + d->biosVersion + " (" + d->biosReleaseDate + ") | ACPI OEMID: [" + d->acpiOemId + "]\r\n";
    txt += "Serial / UUID: SN=" + tmp.effectiveSerial + " | BoardSN=" + tmp.effectiveBoardSerial + " | UUID=" + tmp.effectiveUuid + "\r\n";
    txt += "MAC / Host   : MAC=" + sh::format_mac_string(tmp.effectiveMac, ':') + " (OUI " + d->macOui + ") | Host=" + tmp.effectiveHostname + " | MachineGuid=" + tmp.effectiveMachineGuid + "\r\n";
    txt += "CPU / GPU    : " + d->processorName + " | " + d->gpuName + " | Disk: " + d->diskModel;

    std::wstring w = sh::utf8_to_wide(txt);
    SetWindowTextW(g.hDevPreview, w.c_str());
}

void populate_os_list() {
    ListView_DeleteAllItems(g.hOsList);
    g.filteredOsIds.clear();

    std::string q = sh::to_lower_a(sh::wide_to_utf8(get_ctrl_text(g.hOsSearch)));
    int typeIdx = (int)SendMessageW(g.hOsType, CB_GETCURSEL, 0, 0); // 0=All, 1=Workstation, 2=Server

    int row = 0;
    for (const auto& id : g.store.osOrder) {
        const auto& p = g.store.osProfiles.at(id);
        bool isServer = (p.productType != 1);
        if (typeIdx == 1 && isServer) continue;
        if (typeIdx == 2 && !isServer) continue;

        if (!q.empty()) {
            std::string hay = sh::to_lower_a(p.id + " " + p.label + " " + p.productName + " " + p.editionId + " " + std::to_string(p.build));
            if (hay.find(q) == std::string::npos) continue;
        }

        g.filteredOsIds.push_back(id);
        wchar_t ver[32];
        swprintf(ver, 32, L"%lu.%lu.%lu", (unsigned long)p.major, (unsigned long)p.minor, (unsigned long)p.build);
        LVITEMW it{};
        it.mask = LVIF_TEXT;
        it.iItem = row;
        it.pszText = ver;
        ListView_InsertItem(g.hOsList, &it);

        std::wstring lbl = sh::utf8_to_wide(p.label);
        std::wstring ed  = sh::utf8_to_wide(p.editionId);
        std::wstring tp  = isServer ? L"Server" : L"Workstation";
        std::wstring wid = sh::utf8_to_wide(p.id);
        ListView_SetItemText(g.hOsList, row, 1, const_cast<LPWSTR>(lbl.c_str()));
        ListView_SetItemText(g.hOsList, row, 2, const_cast<LPWSTR>(ed.c_str()));
        ListView_SetItemText(g.hOsList, row, 3, const_cast<LPWSTR>(tp.c_str()));
        ListView_SetItemText(g.hOsList, row, 4, const_cast<LPWSTR>(wid.c_str()));

        if (id == g.selectedOsId || (g.selectedOsId.empty() && id == g.store.globalOs)) {
            ListView_SetItemState(g.hOsList, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            g.selectedOsId = id;
        }
        row++;
    }
}

void populate_device_filters() {
    SendMessageW(g.hDevMfg, CB_RESETCONTENT, 0, 0);
    auto mfgs = g.store.list_manufacturers();
    std::wstring allMfg = L"All Manufacturers (" + std::to_wstring(mfgs.size()) + L")";
    SendMessageW(g.hDevMfg, CB_ADDSTRING, 0, (LPARAM)allMfg.c_str());
    for (const auto& m : mfgs) {
        std::wstring wm = sh::utf8_to_wide(m);
        SendMessageW(g.hDevMfg, CB_ADDSTRING, 0, (LPARAM)wm.c_str());
    }
    SendMessageW(g.hDevMfg, CB_SETCURSEL, 0, 0);

    SendMessageW(g.hDevCat, CB_RESETCONTENT, 0, 0);
    std::set<std::string> cats;
    for (const auto& kv : g.store.deviceProfiles) cats.insert(kv.second.category);
    SendMessageW(g.hDevCat, CB_ADDSTRING, 0, (LPARAM)L"All Categories");
    for (const auto& c : cats) {
        std::wstring wc = sh::utf8_to_wide(c);
        SendMessageW(g.hDevCat, CB_ADDSTRING, 0, (LPARAM)wc.c_str());
    }
    SendMessageW(g.hDevCat, CB_SETCURSEL, 0, 0);
}

void populate_device_list() {
    ListView_DeleteAllItems(g.hDevList);
    g.filteredDevIds.clear();

    int mfgIdx = (int)SendMessageW(g.hDevMfg, CB_GETCURSEL, 0, 0);
    std::string mfgFilter;
    if (mfgIdx > 0) {
        wchar_t buf[128]{};
        SendMessageW(g.hDevMfg, CB_GETLBTEXT, mfgIdx, (LPARAM)buf);
        mfgFilter = sh::wide_to_utf8(buf);
    }

    int catIdx = (int)SendMessageW(g.hDevCat, CB_GETCURSEL, 0, 0);
    std::string catFilter;
    if (catIdx > 0) {
        wchar_t buf[128]{};
        SendMessageW(g.hDevCat, CB_GETLBTEXT, catIdx, (LPARAM)buf);
        catFilter = sh::wide_to_utf8(buf);
    }

    std::string q = sh::to_lower_a(sh::wide_to_utf8(get_ctrl_text(g.hDevSearch)));

    int row = 0;
    for (const auto& id : g.store.deviceOrder) {
        const auto& d = g.store.deviceProfiles.at(id);
        if (!mfgFilter.empty() && d.manufacturer != mfgFilter) continue;
        if (!catFilter.empty() && d.category != catFilter) continue;
        if (!q.empty()) {
            std::string hay = sh::to_lower_a(d.id + " " + d.manufacturer + " " + d.label + " " +
                                             d.systemProductName + " " + d.boardProduct + " " + d.category + " " + d.processorName);
            if (hay.find(q) == std::string::npos) continue;
        }
        g.filteredDevIds.push_back(id);

        std::wstring wmfg = sh::utf8_to_wide(d.manufacturer);
        std::wstring wlbl = sh::utf8_to_wide(d.label);
        std::wstring wcat = sh::utf8_to_wide(d.category);
        std::wstring wbios= sh::utf8_to_wide(d.biosVersion);
        std::wstring woui = sh::utf8_to_wide(d.macOui);
        std::wstring wid  = sh::utf8_to_wide(d.id);

        LVITEMW it{};
        it.mask = LVIF_TEXT;
        it.iItem = row;
        it.pszText = const_cast<LPWSTR>(wmfg.c_str());
        ListView_InsertItem(g.hDevList, &it);
        ListView_SetItemText(g.hDevList, row, 1, const_cast<LPWSTR>(wlbl.c_str()));
        ListView_SetItemText(g.hDevList, row, 2, const_cast<LPWSTR>(wcat.c_str()));
        ListView_SetItemText(g.hDevList, row, 3, const_cast<LPWSTR>(wbios.c_str()));
        ListView_SetItemText(g.hDevList, row, 4, const_cast<LPWSTR>(woui.c_str()));
        ListView_SetItemText(g.hDevList, row, 5, const_cast<LPWSTR>(wid.c_str()));

        if (id == g.selectedDevId || (g.selectedDevId.empty() && id == g.store.globalDevice)) {
            ListView_SetItemState(g.hDevList, row, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            g.selectedDevId = id;
        }
        row++;
    }
    update_device_preview();
}

void populate_app_list() {
    ListView_DeleteAllItems(g.hAppList);
    int row = 0;
    for (const auto& r : g.store.apps) {
        std::wstring wm = sh::utf8_to_wide(r.match);
        std::wstring wo = r.profile.empty() ? L"(inherit global)" : sh::utf8_to_wide(r.profile);
        std::wstring wd = r.device.empty() ? L"(inherit global)" : sh::utf8_to_wide(r.device);
        bool hasIfeo = sh::ifeo_is_installed_for(wm);
        std::wstring wi = hasIfeo ? L"Yes (IFEO)" : L"No";

        LVITEMW it{};
        it.mask = LVIF_TEXT;
        it.iItem = row;
        it.pszText = const_cast<LPWSTR>(wm.c_str());
        ListView_InsertItem(g.hAppList, &it);
        ListView_SetItemText(g.hAppList, row, 1, const_cast<LPWSTR>(wo.c_str()));
        ListView_SetItemText(g.hAppList, row, 2, const_cast<LPWSTR>(wd.c_str()));
        ListView_SetItemText(g.hAppList, row, 3, const_cast<LPWSTR>(wi.c_str()));
        row++;
    }
}

bool pick_exe_file(HWND owner, std::wstring& outPath) {
    wchar_t fileBuf[MAX_PATH * 2]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = L"Programs (*.exe)\0*.exe\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = (DWORD)(sizeof(fileBuf) / sizeof(fileBuf[0]));
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        outPath = fileBuf;
        return true;
    }
    return false;
}

void launch_with_spoof(const std::string& osId, const std::string& devId) {
    if (osId.empty() && devId.empty()) {
        MessageBoxW(g.hwnd, L"Select an OS profile and/or a Device profile first.", L"StarHide", MB_ICONINFORMATION);
        return;
    }
    std::wstring target;
    if (!pick_exe_file(g.hwnd, target)) return;

    std::wstring runner = sh::find_tool_binary(L"spoofrunw.exe");
    if (runner.empty()) runner = sh::find_tool_binary(L"spoofrun.exe");
    if (runner.empty()) {
        MessageBoxW(g.hwnd, L"spoofrunw.exe / spoofrun.exe was not found next to StarHide.exe.", L"StarHide", MB_ICONERROR);
        return;
    }

    std::wstring cmd = L"\"" + runner + L"\"";
    if (!osId.empty()) cmd += L" --profile " + sh::utf8_to_wide(osId);
    if (!devId.empty()) cmd += L" --device " + sh::utf8_to_wide(devId);
    if (g.store.features.randomizeSerials) cmd += L" --randomize-serials";
    cmd += L" -- \"" + target + L"\"";

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(L'\0');
    if (CreateProcessW(runner.c_str(), buf.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    } else {
        std::wstring msg = L"Could not start launcher (error " + std::to_wstring(GetLastError()) + L")";
        MessageBoxW(g.hwnd, msg.c_str(), L"StarHide", MB_ICONERROR);
    }
}

void run_live_probe() {
    std::wstring runner = sh::find_tool_binary(L"spoofrun.exe");
    std::wstring probe  = sh::find_tool_binary(L"probever.exe");
    if (runner.empty() || probe.empty()) {
        SetWindowTextW(g.hProbeOut, L"Error: spoofrun.exe or probever.exe not found next to StarHide.exe.");
        return;
    }

    std::string osId  = !g.selectedOsId.empty()  ? g.selectedOsId  : g.store.globalOs;
    std::string devId = !g.selectedDevId.empty() ? g.selectedDevId : g.store.globalDevice;

    std::wstring cmd = L"\"" + runner + L"\"";
    if (!osId.empty())  cmd += L" --profile " + sh::utf8_to_wide(osId);
    if (!devId.empty()) cmd += L" --device " + sh::utf8_to_wide(devId);
    if (g.store.features.randomizeSerials) cmd += L" --randomize-serials";
    cmd += L" -- \"" + probe + L"\"";

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE hRead = nullptr, hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return;
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWrite;
    si.hStdError = hWrite;

    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(L'\0');
    std::string captured;
    if (CreateProcessW(runner.c_str(), buf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(hWrite);
        hWrite = nullptr;
        char chunk[1024];
        DWORD got = 0;
        while (ReadFile(hRead, chunk, sizeof(chunk), &got, nullptr) && got > 0) {
            captured.append(chunk, got);
        }
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    if (hWrite) CloseHandle(hWrite);
    CloseHandle(hRead);

    // Normalize LF -> CRLF for Win32 Edit control
    std::string crlf;
    for (size_t i = 0; i < captured.size(); ++i) {
        if (captured[i] == '\n' && (i == 0 || captured[i - 1] != '\r')) crlf.push_back('\r');
        crlf.push_back(captured[i]);
    }
    std::wstring outW = sh::utf8_to_wide(crlf);
    if (outW.empty()) outW = L"(probe returned no output)";
    SetWindowTextW(g.hProbeOut, outW.c_str());
}

void reload_all() {
    sh::load_store(g.store);
    populate_os_list();
    populate_device_filters();
    populate_device_list();
    populate_app_list();
    sync_feature_checkboxes_from_store();
    update_banner();
}

void add_column(HWND lv, int idx, const wchar_t* text, int width) {
    LVCOLUMNW c{};
    c.mask = LVCF_TEXT | LVCF_WIDTH;
    c.pszText = const_cast<LPWSTR>(text);
    c.cx = S(width);
    ListView_InsertColumn(lv, idx, &c);
}

HWND mk_btn(HWND parent, int id, const wchar_t* text, int x, int y, int w, int h, std::vector<HWND>& bucket) {
    HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | BS_PUSHBUTTON,
                             S(x), S(y), S(w), S(h), parent, (HMENU)(intptr_t)id, nullptr, nullptr);
    set_font(b, g.font);
    bucket.push_back(b);
    return b;
}

HWND mk_chk(HWND parent, int id, const wchar_t* text, int x, int y, int w, int h, std::vector<HWND>& bucket) {
    HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | BS_AUTOCHECKBOX,
                             S(x), S(y), S(w), S(h), parent, (HMENU)(intptr_t)id, nullptr, nullptr);
    set_font(b, g.font);
    bucket.push_back(b);
    return b;
}

HWND mk_lbl(HWND parent, const wchar_t* text, int x, int y, int w, int h, std::vector<HWND>& bucket, HFONT f = nullptr) {
    HWND s = CreateWindowExW(0, L"STATIC", text, WS_CHILD,
                             S(x), S(y), S(w), S(h), parent, nullptr, nullptr, nullptr);
    set_font(s, f ? f : g.font);
    bucket.push_back(s);
    return s;
}

void create_ui(HWND hwnd) {
    g.hwnd = hwnd;
    HDC dc = GetDC(hwnd);
    g.dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(hwnd, dc);

    g.font = CreateFontW(-S(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                         DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g.boldFont = CreateFontW(-S(14), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g.monoFont = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                             DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");

    g.hBanner = CreateWindowExW(WS_EX_STATICEDGE, L"STATIC", L"Loading...",
                                WS_CHILD | WS_VISIBLE | SS_CENTERIMAGE | SS_PATHELLIPSIS,
                                S(12), S(10), S(956), S(28), hwnd, (HMENU)IDC_STATUS_BANNER, nullptr, nullptr);
    set_font(g.hBanner, g.boldFont);

    g.hTab = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                             S(12), S(44), S(956), S(604), hwnd, (HMENU)IDC_TAB_MAIN, nullptr, nullptr);
    set_font(g.hTab, g.font);

    const wchar_t* tabs[] = {
        L"1. OS Version && Edition",
        L"2. Device && Manufacturer Spoofing (All Manufacturers)",
        L"3. Per-App Rules && IFEO",
        L"4. System Switches && Live Probe"
    };
    for (int i = 0; i < 4; ++i) {
        TCITEMW ti{};
        ti.mask = TCIF_TEXT;
        ti.pszText = const_cast<LPWSTR>(tabs[i]);
        TabCtrl_InsertItem(g.hTab, i, &ti);
    }

    // ---- TAB 0: OS Version & Edition ----
    mk_lbl(hwnd, L"Filter OS:", 26, 84, 70, 22, g.tab0);
    g.hOsSearch = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL,
                                  S(98), S(81), S(260), S(24), hwnd, (HMENU)IDC_OS_SEARCH, nullptr, nullptr);
    set_font(g.hOsSearch, g.font);
    g.tab0.push_back(g.hOsSearch);

    g.hOsType = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
                                S(370), S(81), S(160), S(120), hwnd, (HMENU)IDC_OS_TYPE_CB, nullptr, nullptr);
    set_font(g.hOsType, g.font);
    SendMessageW(g.hOsType, CB_ADDSTRING, 0, (LPARAM)L"All Editions");
    SendMessageW(g.hOsType, CB_ADDSTRING, 0, (LPARAM)L"Workstation Only");
    SendMessageW(g.hOsType, CB_ADDSTRING, 0, (LPARAM)L"Server Only");
    SendMessageW(g.hOsType, CB_SETCURSEL, 0, 0);
    g.tab0.push_back(g.hOsType);

    g.hOsList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                S(26), S(114), S(926), S(476), hwnd, (HMENU)IDC_OS_LIST, nullptr, nullptr);
    ListView_SetExtendedListViewStyle(g.hOsList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    set_font(g.hOsList, g.font);
    add_column(g.hOsList, 0, L"Version", 110);
    add_column(g.hOsList, 1, L"Name", 330);
    add_column(g.hOsList, 2, L"Edition", 160);
    add_column(g.hOsList, 3, L"Type", 100);
    add_column(g.hOsList, 4, L"Profile ID", 190);
    g.tab0.push_back(g.hOsList);

    mk_btn(hwnd, IDC_OS_SET_GLOBAL, L"Use OS for this whole PC", 26, 600, 210, 32, g.tab0);
    mk_btn(hwnd, IDC_OS_OFF_GLOBAL, L"Turn global OS off", 246, 600, 170, 32, g.tab0);
    mk_btn(hwnd, IDC_OS_TRY_ONE,    L"Try OS on one program...", 426, 600, 210, 32, g.tab0);

    // ---- TAB 1: Device & Manufacturer Spoofing ----
    mk_lbl(hwnd, L"Manufacturer:", 26, 84, 92, 22, g.tab1);
    g.hDevMfg = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
                                S(120), S(81), S(230), S(320), hwnd, (HMENU)IDC_DEV_MFG_CB, nullptr, nullptr);
    set_font(g.hDevMfg, g.font);
    g.tab1.push_back(g.hDevMfg);

    mk_lbl(hwnd, L"Category:", 362, 84, 68, 22, g.tab1);
    g.hDevCat = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
                                S(432), S(81), S(145), S(240), hwnd, (HMENU)IDC_DEV_CAT_CB, nullptr, nullptr);
    set_font(g.hDevCat, g.font);
    g.tab1.push_back(g.hDevCat);

    mk_lbl(hwnd, L"Search:", 590, 84, 52, 22, g.tab1);
    g.hDevSearch = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL,
                                   S(644), S(81), S(308), S(24), hwnd, (HMENU)IDC_DEV_SEARCH, nullptr, nullptr);
    set_font(g.hDevSearch, g.font);
    g.tab1.push_back(g.hDevSearch);

    g.hDevList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                 WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                 S(26), S(114), S(926), S(276), hwnd, (HMENU)IDC_DEV_LIST, nullptr, nullptr);
    ListView_SetExtendedListViewStyle(g.hDevList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    set_font(g.hDevList, g.font);
    add_column(g.hDevList, 0, L"Manufacturer", 150);
    add_column(g.hDevList, 1, L"Device Model", 275);
    add_column(g.hDevList, 2, L"Category", 100);
    add_column(g.hDevList, 3, L"BIOS Version", 125);
    add_column(g.hDevList, 4, L"MAC OUI", 85);
    add_column(g.hDevList, 5, L"Device ID", 170);
    g.tab1.push_back(g.hDevList);

    // Feature checkboxes (2 clean unclipped rows)
    g.hChkSmbios = mk_chk(hwnd, IDC_CHK_SMBIOS, L"SMBIOS (RSMB)",     26, 396, 150, 22, g.tab1);
    g.hChkAcpi   = mk_chk(hwnd, IDC_CHK_ACPI,   L"ACPI OEMID",       184, 396, 130, 22, g.tab1);
    g.hChkReg    = mk_chk(hwnd, IDC_CHK_REG,    L"BIOS/OEM Registry",322, 396, 165, 22, g.tab1);
    g.hChkWmi    = mk_chk(hwnd, IDC_CHK_WMI,    L"WMI Providers",    496, 396, 140, 22, g.tab1);
    g.hChkMac    = mk_chk(hwnd, IDC_CHK_MAC,    L"MAC OUI",          646, 396, 120, 22, g.tab1);

    g.hChkMachId = mk_chk(hwnd, IDC_CHK_MACHID, L"Machine IDs / GUID",26, 420, 150, 22, g.tab1);
    g.hChkGpu    = mk_chk(hwnd, IDC_CHK_GPU,    L"GPU / Display",    184, 420, 130, 22, g.tab1);
    g.hChkHost   = mk_chk(hwnd, IDC_CHK_HOST,   L"Hostname",         322, 420, 120, 22, g.tab1);
    g.hChkRand   = mk_chk(hwnd, IDC_CHK_RAND,   L"Randomize Serials",496, 420, 175, 22, g.tab1);

    // Device live preview box
    g.hDevPreview = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                    WS_CHILD | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                                    S(26), S(448), S(926), S(142), hwnd, (HMENU)IDC_DEV_PREVIEW, nullptr, nullptr);
    set_font(g.hDevPreview, g.monoFont);
    g.tab1.push_back(g.hDevPreview);

    mk_btn(hwnd, IDC_DEV_SET_GLOBAL, L"Use device for whole PC", 26, 600, 200, 32, g.tab1);
    mk_btn(hwnd, IDC_DEV_OFF_GLOBAL, L"Turn global device off", 236, 600, 180, 32, g.tab1);
    mk_btn(hwnd, IDC_DEV_RANDOMIZE,  L"Randomize Serials && UUID", 426, 600, 205, 32, g.tab1);
    mk_btn(hwnd, IDC_DEV_TRY_BOTH,   L"Try OS + Device on one program...", 641, 600, 250, 32, g.tab1);

    // ---- TAB 2: Per-App Rules & IFEO ----
    mk_lbl(hwnd, L"Per-app rules override the global defaults. Select an OS profile (Tab 1) and/or Device profile (Tab 2), then add a program below.",
           26, 82, 920, 22, g.tab2);

    g.hAppList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                 WS_CHILD | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                 S(26), S(110), S(926), S(480), hwnd, (HMENU)IDC_APP_LIST, nullptr, nullptr);
    ListView_SetExtendedListViewStyle(g.hAppList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    set_font(g.hAppList, g.font);
    add_column(g.hAppList, 0, L"Program Match Pattern", 380);
    add_column(g.hAppList, 1, L"OS Profile", 200);
    add_column(g.hAppList, 2, L"Device Profile", 220);
    add_column(g.hAppList, 3, L"Every Launch", 110);
    g.tab2.push_back(g.hAppList);

    mk_btn(hwnd, IDC_APP_ADD,      L"Add rule (selected OS + Device)...", 26, 600, 260, 32, g.tab2);
    mk_btn(hwnd, IDC_APP_ADD_IFEO, L"Auto-apply at every launch (IFEO)...", 296, 600, 270, 32, g.tab2);
    mk_btn(hwnd, IDC_APP_REMOVE,   L"Remove selected rule", 576, 600, 190, 32, g.tab2);

    // ---- TAB 3: System Switches & Live Probe ----
    g.hSysInfo = CreateWindowExW(WS_EX_STATICEDGE, L"STATIC", L"", WS_CHILD,
                                 S(26), S(82), S(926), S(44), hwnd, (HMENU)IDC_SYS_INFO_LBL, nullptr, nullptr);
    set_font(g.hSysInfo, g.font);
    g.tab3.push_back(g.hSysInfo);

    mk_btn(hwnd, IDC_SYS_MENU_ADD,    L"Add Explorer Right-Click Menus", 26, 138, 225, 32, g.tab3);
    mk_btn(hwnd, IDC_SYS_MENU_DEL,    L"Remove Right-Click Menus",       260, 138, 200, 32, g.tab3);
    mk_btn(hwnd, IDC_SYS_APPINIT_ON,  L"Machine-wide Injection: ON",     470, 138, 225, 32, g.tab3);
    mk_btn(hwnd, IDC_SYS_APPINIT_OFF, L"Machine-wide Injection: OFF",    705, 138, 225, 32, g.tab3);

    mk_btn(hwnd, IDC_SYS_SVC_INSTALL, L"Install && Start SpoofSvc",      26, 180, 225, 32, g.tab3);
    mk_btn(hwnd, IDC_SYS_SVC_REMOVE,  L"Stop && Uninstall SpoofSvc",     260, 180, 200, 32, g.tab3);
    g.hKillBtn = mk_btn(hwnd, IDC_SYS_KILL_TOGGLE, L"Toggle Kill Switch",470, 180, 260, 32, g.tab3);

    mk_btn(hwnd, IDC_SYS_EDIT_OS,     L"Edit profiles.json",             26, 222, 160, 30, g.tab3);
    mk_btn(hwnd, IDC_SYS_EDIT_DEV,    L"Edit devices.json",              196, 222, 160, 30, g.tab3);
    mk_btn(hwnd, IDC_SYS_RELOAD,      L"Reload from disk",               366, 222, 150, 30, g.tab3);
    mk_btn(hwnd, IDC_SYS_RUN_PROBE,   L"Run Live Probe (Selected OS + Device)", 530, 222, 290, 30, g.tab3);

    g.hProbeOut = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT",
                                  L"Click 'Run Live Probe' to launch probever.exe under the selected OS + Device profile and verify SMBIOS, BIOS/OEM Registry, MAC OUI, CPU, GPU, and OS APIs live.",
                                  WS_CHILD | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                                  S(26), S(264), S(926), S(366), hwnd, (HMENU)IDC_SYS_PROBE_OUT, nullptr, nullptr);
    set_font(g.hProbeOut, g.monoFont);
    g.tab3.push_back(g.hProbeOut);

    reload_all();
    show_tab(0);
}

void run_svc_cmd(const wchar_t* arg) {
    std::wstring svc = sh::find_tool_binary(L"spoofsvc.exe");
    if (svc.empty()) {
        MessageBoxW(g.hwnd, L"spoofsvc.exe was not found next to StarHide.exe.", L"StarHide", MB_ICONERROR);
        return;
    }
    ShellExecuteW(g.hwnd, sh::is_elevated() ? L"open" : L"runas", svc.c_str(), arg, nullptr, SW_HIDE);
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            create_ui(hwnd);
            return 0;

        case WM_NOTIFY: {
            auto* hdr = reinterpret_cast<NMHDR*>(lp);
            if (hdr->idFrom == IDC_TAB_MAIN && hdr->code == TCN_SELCHANGE) {
                show_tab(TabCtrl_GetCurSel(g.hTab));
            } else if (hdr->idFrom == IDC_OS_LIST && hdr->code == LVN_ITEMCHANGED) {
                auto* lv = reinterpret_cast<NMLISTVIEW*>(lp);
                if ((lv->uNewState & LVIS_SELECTED) && lv->iItem >= 0 && (size_t)lv->iItem < g.filteredOsIds.size()) {
                    g.selectedOsId = g.filteredOsIds[(size_t)lv->iItem];
                }
            } else if (hdr->idFrom == IDC_DEV_LIST && hdr->code == LVN_ITEMCHANGED) {
                auto* lv = reinterpret_cast<NMLISTVIEW*>(lp);
                if ((lv->uNewState & LVIS_SELECTED) && lv->iItem >= 0 && (size_t)lv->iItem < g.filteredDevIds.size()) {
                    g.selectedDevId = g.filteredDevIds[(size_t)lv->iItem];
                    update_device_preview();
                }
            }
            return 0;
        }

        case WM_COMMAND: {
            int id = LOWORD(wp);
            int code = HIWORD(wp);

            if ((id == IDC_OS_SEARCH && code == EN_CHANGE) || (id == IDC_OS_TYPE_CB && code == CBN_SELCHANGE)) {
                populate_os_list();
                return 0;
            }
            if ((id == IDC_DEV_SEARCH && code == EN_CHANGE) ||
                (id == IDC_DEV_MFG_CB && code == CBN_SELCHANGE) ||
                (id == IDC_DEV_CAT_CB && code == CBN_SELCHANGE)) {
                populate_device_list();
                return 0;
            }

            if (id >= IDC_CHK_SMBIOS && id <= IDC_CHK_RAND && code == BN_CLICKED) {
                save_feature_checkboxes_to_store();
                update_device_preview();
                return 0;
            }

            if (code != BN_CLICKED) break;

            switch (id) {
                case IDC_OS_SET_GLOBAL: {
                    if (g.selectedOsId.empty()) {
                        MessageBoxW(hwnd, L"Select an OS profile first.", L"StarHide", MB_ICONINFORMATION);
                        break;
                    }
                    g.store.globalOs = g.selectedOsId;
                    std::wstring err;
                    if (!sh::save_active_state(g.store, &err)) MessageBoxW(hwnd, err.c_str(), L"StarHide", MB_ICONERROR);
                    update_banner();
                    break;
                }
                case IDC_OS_OFF_GLOBAL: {
                    g.store.globalOs.clear();
                    std::wstring err;
                    if (!sh::save_active_state(g.store, &err)) MessageBoxW(hwnd, err.c_str(), L"StarHide", MB_ICONERROR);
                    update_banner();
                    break;
                }
                case IDC_OS_TRY_ONE:
                    launch_with_spoof(g.selectedOsId, "");
                    break;

                case IDC_DEV_SET_GLOBAL: {
                    if (g.selectedDevId.empty()) {
                        MessageBoxW(hwnd, L"Select a device profile first.", L"StarHide", MB_ICONINFORMATION);
                        break;
                    }
                    save_feature_checkboxes_to_store();
                    g.store.globalDevice = g.selectedDevId;
                    std::wstring err;
                    if (!sh::save_active_state(g.store, &err)) MessageBoxW(hwnd, err.c_str(), L"StarHide", MB_ICONERROR);
                    update_banner();
                    break;
                }
                case IDC_DEV_OFF_GLOBAL: {
                    g.store.globalDevice.clear();
                    std::wstring err;
                    if (!sh::save_active_state(g.store, &err)) MessageBoxW(hwnd, err.c_str(), L"StarHide", MB_ICONERROR);
                    update_banner();
                    break;
                }
                case IDC_DEV_RANDOMIZE: {
                    g.store.features.randomizeSerials = true;
                    g.store.features.serialSeed = sh::generate_random_seed();
                    sync_feature_checkboxes_from_store();
                    sh::save_active_state(g.store);
                    update_device_preview();
                    break;
                }
                case IDC_DEV_TRY_BOTH:
                    launch_with_spoof(g.selectedOsId, g.selectedDevId);
                    break;

                case IDC_APP_ADD:
                case IDC_APP_ADD_IFEO: {
                    if (g.selectedOsId.empty() && g.selectedDevId.empty()) {
                        MessageBoxW(hwnd, L"Select an OS profile (Tab 1) and/or Device profile (Tab 2) first.", L"StarHide", MB_ICONINFORMATION);
                        break;
                    }
                    std::wstring exePath;
                    if (!pick_exe_file(hwnd, exePath)) break;
                    if (id == IDC_APP_ADD_IFEO) {
                        std::wstring msg;
                        if (!sh::ifeo_add(exePath, msg)) {
                            MessageBoxW(hwnd, msg.c_str(), L"StarHide (Elevation Required)", MB_ICONWARNING);
                            break;
                        }
                    }
                    std::string match = sh::wide_to_utf8(exePath);
                    if (id == IDC_APP_ADD_IFEO) {
                        size_t sl = exePath.find_last_of(L"\\/");
                        match = "*\\" + sh::wide_to_utf8(sl != std::wstring::npos ? exePath.substr(sl + 1) : exePath);
                    }
                    bool updated = false;
                    for (auto& r : g.store.apps) {
                        if (sh::to_lower_a(r.match) == sh::to_lower_a(match)) {
                            r.profile = g.selectedOsId;
                            r.device = g.selectedDevId;
                            r.enabled = true;
                            updated = true;
                            break;
                        }
                    }
                    if (!updated) {
                        sh::AppRule r;
                        r.match = match; r.profile = g.selectedOsId; r.device = g.selectedDevId; r.enabled = true;
                        g.store.apps.push_back(std::move(r));
                    }
                    sh::save_active_state(g.store);
                    populate_app_list();
                    update_banner();
                    break;
                }
                case IDC_APP_REMOVE: {
                    int sel = ListView_GetNextItem(g.hAppList, -1, LVNI_SELECTED);
                    if (sel < 0 || (size_t)sel >= g.store.apps.size()) break;
                    std::wstring m = sh::utf8_to_wide(g.store.apps[(size_t)sel].match);
                    if (sh::ifeo_is_installed_for(m)) {
                        std::wstring msg;
                        sh::ifeo_remove(m, msg);
                    }
                    g.store.apps.erase(g.store.apps.begin() + sel);
                    sh::save_active_state(g.store);
                    populate_app_list();
                    update_banner();
                    break;
                }

                case IDC_SYS_MENU_ADD: {
                    std::wstring msg;
                    bool ok = sh::menu_install(g.store, msg);
                    MessageBoxW(hwnd, msg.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONWARNING);
                    update_banner();
                    break;
                }
                case IDC_SYS_MENU_DEL: {
                    std::wstring msg;
                    bool ok = sh::menu_remove(msg);
                    MessageBoxW(hwnd, msg.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONWARNING);
                    update_banner();
                    break;
                }
                case IDC_SYS_APPINIT_ON: {
                    int ans = MessageBoxW(hwnd,
                        L"Turn on machine-wide injection (AppInit_DLLs)?\n\n"
                        L"Every new GUI process will see the configured OS and Device identity.\n"
                        L"Safety net: create %ProgramData%\\Spoof\\DISABLE (or click Kill Switch) to pause immediately.",
                        L"StarHide - Machine-wide Injection", MB_YESNO | MB_ICONWARNING);
                    if (ans == IDYES) {
                        std::wstring msg;
                        bool ok = sh::appinit_set(true, msg);
                        MessageBoxW(hwnd, msg.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONERROR);
                        update_banner();
                    }
                    break;
                }
                case IDC_SYS_APPINIT_OFF: {
                    std::wstring msg;
                    bool ok = sh::appinit_set(false, msg);
                    MessageBoxW(hwnd, msg.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONERROR);
                    update_banner();
                    break;
                }
                case IDC_SYS_SVC_INSTALL:
                    run_svc_cmd(L"install");
                    Sleep(400);
                    run_svc_cmd(L"start");
                    MessageBoxW(hwnd, L"Requested SpoofSvc install & start.", L"StarHide", MB_ICONINFORMATION);
                    break;
                case IDC_SYS_SVC_REMOVE:
                    run_svc_cmd(L"stop");
                    Sleep(400);
                    run_svc_cmd(L"uninstall");
                    MessageBoxW(hwnd, L"Requested SpoofSvc stop & uninstall.", L"StarHide", MB_ICONINFORMATION);
                    break;
                case IDC_SYS_KILL_TOGGLE:
                    sh::set_kill_switch(!sh::is_kill_switch_active());
                    update_banner();
                    break;
                case IDC_SYS_EDIT_OS:
                    if (!g.store.osCatalogPath.empty())
                        ShellExecuteW(hwnd, L"open", g.store.osCatalogPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    break;
                case IDC_SYS_EDIT_DEV:
                    if (!g.store.deviceCatalogPath.empty())
                        ShellExecuteW(hwnd, L"open", g.store.deviceCatalogPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                    break;
                case IDC_SYS_RELOAD:
                    reload_all();
                    break;
                case IDC_SYS_RUN_PROBE:
                    run_live_probe();
                    break;
            }
            return 0;
        }

        case WM_DESTROY:
            if (g.font) DeleteObject(g.font);
            if (g.boldFont) DeleteObject(g.boldFont);
            if (g.monoFont) DeleteObject(g.monoFont);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE, LPWSTR, int show) {
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW);
    wc.lpszClassName = L"StarHideWindow";
    RegisterClassExW(&wc);

    HDC dc = GetDC(nullptr);
    int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(nullptr, dc);
    int w = MulDiv(996, dpi, 96);
    int h = MulDiv(696, dpi, 96);

    HWND hwnd = CreateWindowExW(0, L"StarHideWindow",
                                L"StarHide 2.0 - Windows OS & All-Manufacturers Device Spoofer",
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                CW_USEDEFAULT, CW_USEDEFAULT, w, h,
                                nullptr, nullptr, hinst, nullptr);
    if (!hwnd) return 1;

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
