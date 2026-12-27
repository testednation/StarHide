#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>

#include "../common/permanent.h"
#include "../common/store.h"
#include "../common/system_integration.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace {

// =========================================================================
// Modern Dark Palette (Deep Slate / Midnight Pro)
// =========================================================================
constexpr COLORREF COL_BG          = RGB(11, 17, 32);    // #0B1120 canvas
constexpr COLORREF COL_SIDEBAR     = RGB(15, 23, 42);    // #0F172A nav rail
constexpr COLORREF COL_CARD        = RGB(22, 32, 51);    // #162033 card
constexpr COLORREF COL_INPUT       = RGB(13, 21, 38);    // #0D1526 list/edit
constexpr COLORREF COL_BORDER      = RGB(38, 52, 73);    // #263449 subtle stroke
constexpr COLORREF COL_TEXT        = RGB(241, 245, 249); // #F1F5F9 primary text
constexpr COLORREF COL_MUTED       = RGB(148, 163, 184); // #94A3B8 muted text
constexpr COLORREF COL_ACCENT      = RGB(59, 130, 246);  // #3B82F6 blue
constexpr COLORREF COL_PRIMARY     = RGB(37, 99, 235);   // #2563EB
constexpr COLORREF COL_PRIMARY_HVR = RGB(59, 130, 246);
constexpr COLORREF COL_SUCCESS     = RGB(5, 150, 105);   // #059669 emerald
constexpr COLORREF COL_SUCCESS_HVR = RGB(16, 185, 129);
constexpr COLORREF COL_WARN        = RGB(217, 119, 6);   // #D97706 amber
constexpr COLORREF COL_WARN_HVR    = RGB(245, 158, 11);
constexpr COLORREF COL_DANGER      = RGB(225, 29, 72);   // #E11D48 rose
constexpr COLORREF COL_DANGER_HVR  = RGB(244, 63, 94);
constexpr COLORREF COL_SEC         = RGB(30, 41, 59);    // #1E293B secondary
constexpr COLORREF COL_SEC_HVR     = RGB(51, 65, 85);

enum BtnStyle { BTN_NAV = 0, BTN_PRIMARY, BTN_SUCCESS, BTN_WARN, BTN_DANGER, BTN_SECONDARY };

enum CtrlId {
    // Sidebar navigation buttons
    IDC_NAV_OVERVIEW = 100,
    IDC_NAV_OS       = 101,
    IDC_NAV_DEVICE   = 102,
    IDC_NAV_APPS     = 103,
    IDC_NAV_PERM     = 104,
    IDC_NAV_SYSTEM   = 105,

    // Page 0: Overview
    IDC_OV_QUICK_PROBE = 150,
    IDC_OV_GOTO_DEV    = 151,
    IDC_OV_GOTO_PERM   = 152,
    IDC_OV_KILL_BTN    = 153,
    IDC_OV_SUMMARY     = 154,

    // Page 1: OS Version & Edition
    IDC_OS_SEARCH     = 200,
    IDC_OS_TYPE_CB    = 201,
    IDC_OS_LIST       = 202,
    IDC_OS_SET_GLOBAL = 203,
    IDC_OS_SAVE_PERM  = 204,
    IDC_OS_OFF_GLOBAL = 205,
    IDC_OS_TRY_ONE    = 206,

    // Page 2: Device & Manufacturers
    IDC_DEV_MFG_CB     = 300,
    IDC_DEV_CAT_CB     = 301,
    IDC_DEV_SEARCH     = 302,
    IDC_DEV_LIST       = 303,
    IDC_DEV_PREVIEW    = 304,
    IDC_DEV_SET_GLOBAL = 305,
    IDC_DEV_SAVE_PERM  = 306,
    IDC_DEV_OFF_GLOBAL = 307,
    IDC_DEV_RANDOMIZE  = 308,
    IDC_DEV_TRY_BOTH   = 309,
    IDC_CHK_SMBIOS     = 310,
    IDC_CHK_ACPI       = 311,
    IDC_CHK_REG        = 312,
    IDC_CHK_WMI        = 313,
    IDC_CHK_MAC        = 314,
    IDC_CHK_MACHID     = 315,
    IDC_CHK_GPU        = 316,
    IDC_CHK_HOST       = 317,
    IDC_CHK_RAND       = 318,

    // Page 3: Per-App Rules & IFEO
    IDC_APP_LIST       = 400,
    IDC_APP_ADD        = 401,
    IDC_APP_ADD_IFEO   = 402,
    IDC_APP_REMOVE     = 403,

    // Page 4: Permanent Changes & Backup
    IDC_PERM_STATUS    = 450,
    IDC_PERM_CHK_BIOS  = 451,
    IDC_PERM_CHK_CPU   = 452,
    IDC_PERM_CHK_ID    = 453,
    IDC_PERM_CHK_MAC   = 454,
    IDC_PERM_CHK_HOST  = 455,
    IDC_PERM_CHK_BOOT  = 456,
    IDC_PERM_APPLY_DEV = 457,
    IDC_PERM_APPLY_OS  = 458,
    IDC_PERM_BACKUP    = 459,
    IDC_PERM_RESTORE   = 460,
    IDC_PERM_REFRESH   = 461,
    IDC_PERM_DIFF_LIST = 462,

    // Page 5: System Switches & Live Probe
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
    int dpi = 96;
    HFONT font = nullptr;
    HFONT boldFont = nullptr;
    HFONT titleFont = nullptr;
    HFONT subTitleFont = nullptr;
    HFONT monoFont = nullptr;

    HBRUSH brBg = nullptr;
    HBRUSH brSidebar = nullptr;
    HBRUSH brCard = nullptr;
    HBRUSH brInput = nullptr;

    sh::Store store;
    sh::PermState perm;
    std::vector<std::string> filteredOsIds;
    std::vector<std::string> filteredDevIds;
    std::string selectedOsId;
    std::string selectedDevId;
    int activePage = 0;

    std::map<int, BtnStyle> btnStyles;
    HWND navBtns[6]{};
    std::vector<HWND> pages[6];

    // Page 0
    HWND hOvSummary = nullptr, hOvKillBtn = nullptr;
    // Page 1
    HWND hOsSearch = nullptr, hOsType = nullptr, hOsList = nullptr;
    // Page 2
    HWND hDevMfg = nullptr, hDevCat = nullptr, hDevSearch = nullptr, hDevList = nullptr, hDevPreview = nullptr;
    HWND hChkSmbios = nullptr, hChkAcpi = nullptr, hChkReg = nullptr, hChkWmi = nullptr;
    HWND hChkMac = nullptr, hChkMachId = nullptr, hChkGpu = nullptr, hChkHost = nullptr, hChkRand = nullptr;
    // Page 3
    HWND hAppList = nullptr;
    // Page 4
    HWND hPermStatus = nullptr, hPermDiffList = nullptr;
    HWND hPermChkBios = nullptr, hPermChkCpu = nullptr, hPermChkId = nullptr;
    HWND hPermChkMac = nullptr, hPermChkHost = nullptr, hPermChkBoot = nullptr;
    // Page 5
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

void set_font(HWND h, HFONT f) { SendMessageW(h, WM_SETFONT, (WPARAM)f, TRUE); }

void enable_dark_titlebar(HWND hwnd) {
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm) return;
    typedef HRESULT (WINAPI* PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
    auto fn = (PFN_DwmSetWindowAttribute)GetProcAddress(dwm, "DwmSetWindowAttribute");
    if (fn) {
        BOOL dark = TRUE;
        fn(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
        fn(hwnd, 19, &dark, sizeof(dark));
    }
    FreeLibrary(dwm);
}

void style_dark_listview(HWND lv) {
    ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    ListView_SetBkColor(lv, COL_INPUT);
    ListView_SetTextBkColor(lv, COL_INPUT);
    ListView_SetTextColor(lv, COL_TEXT);
}

void switch_page(int idx) {
    g.activePage = idx;
    for (int p = 0; p < 6; ++p) {
        for (HWND h : g.pages[p]) ShowWindow(h, (p == idx) ? SW_SHOW : SW_HIDE);
        if (g.navBtns[p]) InvalidateRect(g.navBtns[p], nullptr, TRUE);
    }
    InvalidateRect(g.hwnd, nullptr, TRUE);
}

sh::PermOptions read_perm_options_from_ui() {
    sh::PermOptions o;
    o.applyBiosReg       = (SendMessageW(g.hPermChkBios, BM_GETCHECK, 0, 0) == BST_CHECKED);
    o.applyCpuReg        = (SendMessageW(g.hPermChkCpu,  BM_GETCHECK, 0, 0) == BST_CHECKED);
    o.applyMachineIds    = (SendMessageW(g.hPermChkId,   BM_GETCHECK, 0, 0) == BST_CHECKED);
    o.applyMacReg        = (SendMessageW(g.hPermChkMac,  BM_GETCHECK, 0, 0) == BST_CHECKED);
    o.applyHostname      = (SendMessageW(g.hPermChkHost, BM_GETCHECK, 0, 0) == BST_CHECKED);
    o.installBootReapply = (SendMessageW(g.hPermChkBoot, BM_GETCHECK, 0, 0) == BST_CHECKED);
    o.randomizeSerials   = g.store.features.randomizeSerials;
    o.serialSeed         = g.store.features.serialSeed;
    return o;
}

void populate_perm_diff() {
    sh::load_perm_state(g.perm);
    if (g.hPermStatus) {
        std::wstring st = L"Permanent Mode: ";
        st += g.perm.active ? L"ACTIVE" : L"Inactive (Runtime-Only)";
        st += L"   |   Saved Device: " + (g.perm.deviceId.empty() ? L"(none)" : sh::utf8_to_wide(g.perm.deviceId));
        st += L"   |   Saved OS: " + (g.perm.osId.empty() ? L"(none)" : sh::utf8_to_wide(g.perm.osId));
        st += L"\r\nOriginal Backup: ";
        st += sh::perm_backup_exists() ? (L"SAVED (" + sh::get_perm_backup_path() + L")") : L"Not yet created (auto-created before first permanent write)";
        st += L"   |   Boot Auto-Reapply: ";
        st += (g.perm.active && g.perm.options.installBootReapply) ? L"ENABLED" : L"Off";
        SetWindowTextW(g.hPermStatus, st.c_str());
    }

    if (!g.hPermDiffList) return;
    ListView_DeleteAllItems(g.hPermDiffList);
    auto rows = sh::perm_get_diff();
    int rIdx = 0;
    for (const auto& r : rows) {
        std::wstring wa = sh::utf8_to_wide(r.area);
        std::wstring wf = sh::utf8_to_wide(r.field);
        std::wstring wo = sh::utf8_to_wide(r.originalVal);
        std::wstring wc = sh::utf8_to_wide(r.currentVal);
        LVITEMW it{};
        it.mask = LVIF_TEXT;
        it.iItem = rIdx;
        it.pszText = const_cast<LPWSTR>(wa.c_str());
        ListView_InsertItem(g.hPermDiffList, &it);
        ListView_SetItemText(g.hPermDiffList, rIdx, 1, const_cast<LPWSTR>(wf.c_str()));
        ListView_SetItemText(g.hPermDiffList, rIdx, 2, const_cast<LPWSTR>(wo.c_str()));
        ListView_SetItemText(g.hPermDiffList, rIdx, 3, const_cast<LPWSTR>(wc.c_str()));
        rIdx++;
    }
}

void update_status_views() {
    sh::load_perm_state(g.perm);
    auto ai = sh::appinit_status();
    int mc = sh::menu_status_count();
    auto ifeos = sh::ifeo_list();
    int ourIfeo = 0;
    for (const auto& e : ifeos) if (e.isOurs) ourIfeo++;
    bool ks = sh::is_kill_switch_active();

    if (g.hKillBtn) {
        SetWindowTextW(g.hKillBtn, ks ? L"Disable Kill Switch (Resume)" : L"Enable Kill Switch (Emergency Pause)");
        g.btnStyles[IDC_SYS_KILL_TOGGLE] = ks ? BTN_SUCCESS : BTN_DANGER;
        InvalidateRect(g.hKillBtn, nullptr, TRUE);
    }
    if (g.hOvKillBtn) {
        SetWindowTextW(g.hOvKillBtn, ks ? L"Resume Spoofing (Kill Switch ON)" : L"Emergency Kill Switch");
        g.btnStyles[IDC_OV_KILL_BTN] = ks ? BTN_SUCCESS : BTN_DANGER;
        InvalidateRect(g.hOvKillBtn, nullptr, TRUE);
    }

    if (g.hSysInfo) {
        wchar_t buf[512];
        swprintf(buf, 512,
                 L"OS Catalog: %zu profiles  |  Device Catalog: %zu devices across %zu manufacturers\r\n"
                 L"Explorer Menu: %d entries  |  AppInit_DLLs: x64=%ls, x86=%ls  |  IFEO Rules: %d  |  Kill Switch: %ls",
                 g.store.osProfiles.size(), g.store.deviceProfiles.size(), g.store.list_manufacturers().size(),
                 mc, ai.enabled64 ? L"ON" : L"off", ai.enabled32 ? L"ON" : L"off", ourIfeo,
                 ks ? L"ACTIVE" : L"off");
        SetWindowTextW(g.hSysInfo, buf);
    }

    if (g.hOvSummary) {
        std::string osTxt = g.store.globalOs.empty() ? "Off (Real Windows)" : g.store.globalOs;
        if (const auto* p = g.store.find_os(g.store.globalOs))
            osTxt = p->label + " (" + std::to_string(p->major) + "." + std::to_string(p->minor) + "." + std::to_string(p->build) + ")";
        std::string devTxt = g.store.globalDevice.empty() ? "Off (Real Hardware)" : g.store.globalDevice;
        if (const auto* d = g.store.find_device(g.store.globalDevice))
            devTxt = d->manufacturer + " - " + d->label + " (OUI " + d->macOui + ")";

        std::string s;
        s += "RUNTIME SPOOFING (Non-Destructive, Instant Undo)\r\n";
        s += "  Active Global OS       : " + osTxt + "\r\n";
        s += "  Active Global Device   : " + devTxt + "\r\n";
        s += "  Per-App Rules          : " + std::to_string(g.store.apps.size()) + " configured (" + std::to_string(ourIfeo) + " IFEO auto-launch)\r\n";
        s += "  Catalog Coverage       : " + std::to_string(g.store.osProfiles.size()) + " OS editions  |  " +
             std::to_string(g.store.deviceProfiles.size()) + " devices across " + std::to_string(g.store.list_manufacturers().size()) + " manufacturers\r\n\r\n";
        s += "PERMANENT REGISTRY PERSISTENCE\r\n";
        s += "  Permanent Changes      : " + std::string(g.perm.active ? "ACTIVE" : "Inactive") + "\r\n";
        s += "  Saved Permanent Device : " + (g.perm.deviceId.empty() ? std::string("(none)") : g.perm.deviceId) + "\r\n";
        s += "  Saved Permanent OS     : " + (g.perm.osId.empty() ? std::string("(none)") : g.perm.osId) + "\r\n";
        s += "  Original Reg Backup    : " + std::string(sh::perm_backup_exists() ? "Saved safely (1-click restore available)" : "Auto-created before first permanent write") + "\r\n\r\n";
        s += "CLI QUICK REFERENCE (spoofctl.exe)\r\n";
        s += "  spoofctl devices apple                 |  spoofctl perm apply-device dell-xps-13-9340 --randomize\r\n";
        s += "  spoofctl perm diff                     |  spoofctl perm restore\r\n";
        s += "  spoofctl probe --profile win11-24h2-pro --device lenovo-thinkpad-x1-carbon-g12";
        SetWindowTextW(g.hOvSummary, sh::utf8_to_wide(s).c_str());
    }

    populate_perm_diff();
    InvalidateRect(g.hwnd, nullptr, TRUE);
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
        SetWindowTextW(g.hDevPreview, L"Select a device from any of the 84 manufacturers above to inspect its SMBIOS, ACPI OEMID, Serial, UUID, MAC OUI, CPU & GPU.");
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
    SetWindowTextW(g.hDevPreview, sh::utf8_to_wide(txt).c_str());
}

void populate_os_list() {
    ListView_DeleteAllItems(g.hOsList);
    g.filteredOsIds.clear();
    std::string q = sh::to_lower_a(sh::wide_to_utf8(get_ctrl_text(g.hOsSearch)));
    int typeIdx = (int)SendMessageW(g.hOsType, CB_GETCURSEL, 0, 0);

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
        LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = row; it.pszText = ver;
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
    if (mfgIdx > 0) { wchar_t buf[128]{}; SendMessageW(g.hDevMfg, CB_GETLBTEXT, mfgIdx, (LPARAM)buf); mfgFilter = sh::wide_to_utf8(buf); }
    int catIdx = (int)SendMessageW(g.hDevCat, CB_GETCURSEL, 0, 0);
    std::string catFilter;
    if (catIdx > 0) { wchar_t buf[128]{}; SendMessageW(g.hDevCat, CB_GETLBTEXT, catIdx, (LPARAM)buf); catFilter = sh::wide_to_utf8(buf); }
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
        LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = row; it.pszText = const_cast<LPWSTR>(wmfg.c_str());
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
        std::wstring wi = sh::ifeo_is_installed_for(wm) ? L"Yes (IFEO)" : L"No";
        LVITEMW it{}; it.mask = LVIF_TEXT; it.iItem = row; it.pszText = const_cast<LPWSTR>(wm.c_str());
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
    if (GetOpenFileNameW(&ofn)) { outPath = fileBuf; return true; }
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
    if (runner.empty()) { MessageBoxW(g.hwnd, L"spoofrunw.exe not found.", L"StarHide", MB_ICONERROR); return; }

    std::wstring cmd = L"\"" + runner + L"\"";
    if (!osId.empty()) cmd += L" --profile " + sh::utf8_to_wide(osId);
    if (!devId.empty()) cmd += L" --device " + sh::utf8_to_wide(devId);
    if (g.store.features.randomizeSerials) cmd += L" --randomize-serials";
    cmd += L" -- \"" + target + L"\"";
    STARTUPINFOW si{}; si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(L'\0');
    if (CreateProcessW(runner.c_str(), buf.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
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

    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    HANDLE hRead = nullptr, hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return;
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{}; si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWrite; si.hStdError = hWrite;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end()); buf.push_back(L'\0');
    std::string captured;
    if (CreateProcessW(runner.c_str(), buf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(hWrite); hWrite = nullptr;
        char chunk[1024]; DWORD got = 0;
        while (ReadFile(hRead, chunk, sizeof(chunk), &got, nullptr) && got > 0) captured.append(chunk, got);
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    }
    if (hWrite) CloseHandle(hWrite);
    CloseHandle(hRead);

    std::string crlf;
    for (size_t i = 0; i < captured.size(); ++i) {
        if (captured[i] == '\n' && (i == 0 || captured[i - 1] != '\r')) crlf.push_back('\r');
        crlf.push_back(captured[i]);
    }
    SetWindowTextW(g.hProbeOut, crlf.empty() ? L"(probe returned no output)" : sh::utf8_to_wide(crlf).c_str());
}

void do_apply_device_permanent() {
    std::string devId = !g.selectedDevId.empty() ? g.selectedDevId : g.store.globalDevice;
    if (devId.empty()) {
        MessageBoxW(g.hwnd, L"Select a device profile in the 'Device Spoofing' tab first.", L"StarHide", MB_ICONINFORMATION);
        return;
    }
    const auto* d = g.store.find_device(devId);
    std::wstring prompt = L"Save '" + sh::utf8_to_wide(d ? d->label : devId) + L"' PERMANENTLY to the Windows Registry?\n\n"
                          L"• Original registry keys will be backed up automatically first.\n"
                          L"• Volatile BIOS/CPU keys will auto-reapply on every reboot if checked.\n"
                          L"• You can undo everything in one click via 'Restore Original Backup'.";
    if (MessageBoxW(g.hwnd, prompt.c_str(), L"StarHide - Save Permanent Changes", MB_YESNO | MB_ICONQUESTION) != IDYES) return;

    auto opts = read_perm_options_from_ui();
    std::wstring msg;
    bool ok = sh::perm_apply_device(g.store, devId, opts, msg);
    sh::load_store(g.store);
    update_status_views();
    MessageBoxW(g.hwnd, msg.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONERROR);
}

void do_apply_os_permanent() {
    std::string osId = !g.selectedOsId.empty() ? g.selectedOsId : g.store.globalOs;
    if (osId.empty()) {
        MessageBoxW(g.hwnd, L"Select an OS profile in the 'OS Version' tab first.", L"StarHide", MB_ICONINFORMATION);
        return;
    }
    const auto* p = g.store.find_os(osId);
    std::wstring prompt = L"Save OS metadata '" + sh::utf8_to_wide(p ? p->label : osId) + L"' PERMANENTLY to HKLM\\...\\CurrentVersion?\n\n"
                          L"• Original registry keys will be backed up automatically first.\n"
                          L"• Undo anytime via 'Restore Original Backup'.";
    if (MessageBoxW(g.hwnd, prompt.c_str(), L"StarHide - Save Permanent OS Changes", MB_YESNO | MB_ICONQUESTION) != IDYES) return;

    std::wstring msg;
    bool ok = sh::perm_apply_os(g.store, osId, msg);
    sh::load_store(g.store);
    update_status_views();
    MessageBoxW(g.hwnd, msg.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONERROR);
}

void reload_all() {
    sh::load_store(g.store);
    populate_os_list();
    populate_device_filters();
    populate_device_list();
    populate_app_list();
    sync_feature_checkboxes_from_store();
    update_status_views();
}

void add_column(HWND lv, int idx, const wchar_t* text, int width) {
    LVCOLUMNW c{}; c.mask = LVCF_TEXT | LVCF_WIDTH;
    c.pszText = const_cast<LPWSTR>(text); c.cx = S(width);
    ListView_InsertColumn(lv, idx, &c);
}

HWND mk_btn(HWND parent, int id, const wchar_t* text, int x, int y, int w, int h,
            BtnStyle style, std::vector<HWND>* bucket) {
    HWND b = CreateWindowExW(0, L"BUTTON", text, WS_CHILD | BS_OWNERDRAW | WS_TABSTOP,
                             S(x), S(y), S(w), S(h), parent, (HMENU)(intptr_t)id, nullptr, nullptr);
    g.btnStyles[id] = style;
    set_font(b, style == BTN_NAV ? g.boldFont : g.boldFont);
    if (bucket) bucket->push_back(b);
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

void draw_owner_button(const DRAWITEMSTRUCT* dis) {
    HDC dc = dis->hDC;
    RECT rc = dis->rcItem;
    int id = (int)dis->CtlID;
    BtnStyle st = g.btnStyles.count(id) ? g.btnStyles[id] : BTN_SECONDARY;
    bool pressed = (dis->itemState & ODS_SELECTED) != 0;
    bool focused = (dis->itemState & ODS_FOCUS) != 0;

    wchar_t text[128]{};
    GetWindowTextW(dis->hwndItem, text, 128);

    if (st == BTN_NAV) {
        int navIdx = id - IDC_NAV_OVERVIEW;
        bool active = (navIdx == g.activePage);
        COLORREF bg = active ? RGB(29, 44, 72) : (pressed ? RGB(22, 34, 56) : COL_SIDEBAR);
        HBRUSH br = CreateSolidBrush(bg);
        FillRect(dc, &rc, br);
        DeleteObject(br);

        if (active) {
            RECT pill{ rc.left + S(4), rc.top + S(7), rc.left + S(8), rc.bottom - S(7) };
            HBRUSH pbr = CreateSolidBrush(COL_ACCENT);
            FillRect(dc, &pill, pbr);
            DeleteObject(pbr);
        }

        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, active ? COL_TEXT : COL_MUTED);
        SelectObject(dc, active ? g.boldFont : g.font);
        RECT tr = rc;
        tr.left += S(18);
        DrawTextW(dc, text, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        return;
    }

    COLORREF fill = COL_SEC, border = COL_BORDER, fg = COL_TEXT;
    if (st == BTN_PRIMARY)   { fill = pressed ? RGB(29, 78, 216) : COL_PRIMARY; border = COL_PRIMARY_HVR; }
    else if (st == BTN_SUCCESS) { fill = pressed ? RGB(4, 120, 87) : COL_SUCCESS; border = COL_SUCCESS_HVR; }
    else if (st == BTN_WARN)    { fill = pressed ? RGB(180, 83, 9) : COL_WARN; border = COL_WARN_HVR; }
    else if (st == BTN_DANGER)  { fill = pressed ? RGB(190, 18, 60) : COL_DANGER; border = COL_DANGER_HVR; }
    else                        { fill = pressed ? COL_SEC_HVR : COL_SEC; border = focused ? COL_ACCENT : COL_BORDER; }

    HBRUSH bgClear = CreateSolidBrush(COL_BG);
    FillRect(dc, &rc, bgClear);
    DeleteObject(bgClear);

    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, 1, border);
    HGDIOBJ oldB = SelectObject(dc, br);
    HGDIOBJ oldP = SelectObject(dc, pen);
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, S(8), S(8));
    SelectObject(dc, oldB);
    SelectObject(dc, oldP);
    DeleteObject(br);
    DeleteObject(pen);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, fg);
    SelectObject(dc, g.boldFont);
    DrawTextW(dc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
}

void draw_dashboard_card(HDC dc, int x, int y, int w, int h, const wchar_t* title,
                         const wchar_t* value, const wchar_t* sub, COLORREF accent) {
    RECT r{ S(x), S(y), S(x + w), S(y + h) };
    HBRUSH br = CreateSolidBrush(COL_CARD);
    HPEN pen = CreatePen(PS_SOLID, 1, COL_BORDER);
    HGDIOBJ ob = SelectObject(dc, br);
    HGDIOBJ op = SelectObject(dc, pen);
    RoundRect(dc, r.left, r.top, r.right, r.bottom, S(10), S(10));
    SelectObject(dc, ob); SelectObject(dc, op);
    DeleteObject(br); DeleteObject(pen);

    RECT bar{ r.left + S(1), r.top + S(12), r.left + S(5), r.bottom - S(12) };
    HBRUSH abr = CreateSolidBrush(accent);
    FillRect(dc, &bar, abr);
    DeleteObject(abr);

    SetBkMode(dc, TRANSPARENT);
    RECT tr{ r.left + S(16), r.top + S(12), r.right - S(12), r.top + S(32) };
    SetTextColor(dc, COL_MUTED);
    SelectObject(dc, g.font);
    DrawTextW(dc, title, -1, &tr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    RECT vr{ r.left + S(16), r.top + S(34), r.right - S(12), r.top + S(62) };
    SetTextColor(dc, COL_TEXT);
    SelectObject(dc, g.subTitleFont);
    DrawTextW(dc, value, -1, &vr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    RECT sr{ r.left + S(16), r.top + S(64), r.right - S(12), r.bottom - S(10) };
    SetTextColor(dc, accent);
    SelectObject(dc, g.font);
    DrawTextW(dc, sub, -1, &sr, DT_LEFT | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
}

void create_ui(HWND hwnd) {
    g.hwnd = hwnd;
    HDC dc = GetDC(hwnd);
    g.dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(hwnd, dc);

    enable_dark_titlebar(hwnd);

    g.font         = CreateFontW(-S(14), 0, 0, 0, FW_NORMAL,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g.boldFont     = CreateFontW(-S(14), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g.subTitleFont = CreateFontW(-S(16), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g.titleFont    = CreateFontW(-S(22), 0, 0, 0, FW_BOLD,     FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g.monoFont     = CreateFontW(-S(13), 0, 0, 0, FW_NORMAL,   FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");

    g.brBg      = CreateSolidBrush(COL_BG);
    g.brSidebar = CreateSolidBrush(COL_SIDEBAR);
    g.brCard    = CreateSolidBrush(COL_CARD);
    g.brInput   = CreateSolidBrush(COL_INPUT);

    // ---- Sidebar Navigation Buttons ----
    const wchar_t* navLabels[6] = {
        L"Overview",
        L"OS Version & Edition",
        L"Device Spoofing (84 OEMs)",
        L"Per-App Rules & IFEO",
        L"Permanent Changes",
        L"System & Live Probe"
    };
    for (int i = 0; i < 6; ++i) {
        g.navBtns[i] = mk_btn(hwnd, IDC_NAV_OVERVIEW + i, navLabels[i], 0, 88 + i * 44, 228, 42, BTN_NAV, nullptr);
        ShowWindow(g.navBtns[i], SW_SHOW);
    }

    const int X = 252; // main content left x
    const int W = 886; // main content width

    // =========================================================================
    // PAGE 0: Overview Dashboard
    // =========================================================================
    g.hOvSummary = CreateWindowExW(0, L"EDIT", L"",
                                   WS_CHILD | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL | WS_BORDER,
                                   S(X), S(296), S(W), S(338), hwnd, (HMENU)IDC_OV_SUMMARY, nullptr, nullptr);
    set_font(g.hOvSummary, g.monoFont);
    g.pages[0].push_back(g.hOvSummary);

    mk_btn(hwnd, IDC_OV_GOTO_DEV,    L"Browse All 84 Manufacturers",  X,       652, 225, 36, BTN_PRIMARY, &g.pages[0]);
    mk_btn(hwnd, IDC_OV_GOTO_PERM,   L"Save Permanent Changes...",    X + 237, 652, 225, 36, BTN_SUCCESS, &g.pages[0]);
    mk_btn(hwnd, IDC_OV_QUICK_PROBE, L"Run Live Identity Probe",      X + 474, 652, 200, 36, BTN_SECONDARY, &g.pages[0]);
    g.hOvKillBtn = mk_btn(hwnd, IDC_OV_KILL_BTN, L"Emergency Kill Switch", X + 686, 652, 200, 36, BTN_DANGER, &g.pages[0]);

    // =========================================================================
    // PAGE 1: OS Version & Edition
    // =========================================================================
    mk_lbl(hwnd, L"Search OS:", X, 76, 76, 22, g.pages[1]);
    g.hOsSearch = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL | WS_BORDER,
                                  S(X + 80), S(73), S(320), S(26), hwnd, (HMENU)IDC_OS_SEARCH, nullptr, nullptr);
    set_font(g.hOsSearch, g.font);
    g.pages[1].push_back(g.hOsSearch);

    g.hOsType = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
                                S(X + 416), S(73), S(180), S(140), hwnd, (HMENU)IDC_OS_TYPE_CB, nullptr, nullptr);
    set_font(g.hOsType, g.font);
    SendMessageW(g.hOsType, CB_ADDSTRING, 0, (LPARAM)L"All Editions");
    SendMessageW(g.hOsType, CB_ADDSTRING, 0, (LPARAM)L"Workstation Only");
    SendMessageW(g.hOsType, CB_ADDSTRING, 0, (LPARAM)L"Server Only");
    SendMessageW(g.hOsType, CB_SETCURSEL, 0, 0);
    g.pages[1].push_back(g.hOsType);

    g.hOsList = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                S(X), S(110), S(W), S(524), hwnd, (HMENU)IDC_OS_LIST, nullptr, nullptr);
    style_dark_listview(g.hOsList);
    set_font(g.hOsList, g.font);
    add_column(g.hOsList, 0, L"Version", 105);
    add_column(g.hOsList, 1, L"Windows Edition Name", 320);
    add_column(g.hOsList, 2, L"Edition ID", 155);
    add_column(g.hOsList, 3, L"Type", 95);
    add_column(g.hOsList, 4, L"Profile ID", 185);
    g.pages[1].push_back(g.hOsList);

    mk_btn(hwnd, IDC_OS_SET_GLOBAL, L"Use OS Globally",             X,       652, 185, 36, BTN_PRIMARY, &g.pages[1]);
    mk_btn(hwnd, IDC_OS_SAVE_PERM,  L"Save OS Permanently",         X + 197, 652, 195, 36, BTN_SUCCESS, &g.pages[1]);
    mk_btn(hwnd, IDC_OS_OFF_GLOBAL, L"Turn Global OS Off",          X + 404, 652, 175, 36, BTN_SECONDARY, &g.pages[1]);
    mk_btn(hwnd, IDC_OS_TRY_ONE,    L"Try OS on One Program...",    X + 591, 652, 215, 36, BTN_SECONDARY, &g.pages[1]);

    // =========================================================================
    // PAGE 2: Device & Manufacturer Spoofing (84 Manufacturers)
    // =========================================================================
    mk_lbl(hwnd, L"Manufacturer:", X, 76, 92, 22, g.pages[2]);
    g.hDevMfg = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
                                S(X + 96), S(73), S(235), S(320), hwnd, (HMENU)IDC_DEV_MFG_CB, nullptr, nullptr);
    set_font(g.hDevMfg, g.font);
    g.pages[2].push_back(g.hDevMfg);

    mk_lbl(hwnd, L"Category:", X + 344, 76, 68, 22, g.pages[2]);
    g.hDevCat = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | CBS_DROPDOWNLIST | WS_VSCROLL,
                                S(X + 414), S(73), S(145), S(240), hwnd, (HMENU)IDC_DEV_CAT_CB, nullptr, nullptr);
    set_font(g.hDevCat, g.font);
    g.pages[2].push_back(g.hDevCat);

    mk_lbl(hwnd, L"Search:", X + 572, 76, 52, 22, g.pages[2]);
    g.hDevSearch = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL | WS_BORDER,
                                   S(X + 628), S(73), S(258), S(26), hwnd, (HMENU)IDC_DEV_SEARCH, nullptr, nullptr);
    set_font(g.hDevSearch, g.font);
    g.pages[2].push_back(g.hDevSearch);

    g.hDevList = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                 S(X), S(110), S(W), S(308), hwnd, (HMENU)IDC_DEV_LIST, nullptr, nullptr);
    style_dark_listview(g.hDevList);
    set_font(g.hDevList, g.font);
    add_column(g.hDevList, 0, L"Manufacturer", 145);
    add_column(g.hDevList, 1, L"Device Model", 270);
    add_column(g.hDevList, 2, L"Category", 95);
    add_column(g.hDevList, 3, L"BIOS Version", 120);
    add_column(g.hDevList, 4, L"MAC OUI", 82);
    add_column(g.hDevList, 5, L"Device ID", 150);
    g.pages[2].push_back(g.hDevList);

    // 2 clean rows of dark checkboxes
    g.hChkSmbios = mk_chk(hwnd, IDC_CHK_SMBIOS, L"SMBIOS (RSMB)",      X,       428, 150, 22, g.pages[2]);
    g.hChkAcpi   = mk_chk(hwnd, IDC_CHK_ACPI,   L"ACPI OEMID",         X + 160, 428, 130, 22, g.pages[2]);
    g.hChkReg    = mk_chk(hwnd, IDC_CHK_REG,    L"BIOS/OEM Registry",  X + 300, 428, 170, 22, g.pages[2]);
    g.hChkWmi    = mk_chk(hwnd, IDC_CHK_WMI,    L"WMI Providers",      X + 480, 428, 145, 22, g.pages[2]);
    g.hChkMac    = mk_chk(hwnd, IDC_CHK_MAC,    L"MAC OUI",            X + 635, 428, 120, 22, g.pages[2]);

    g.hChkMachId = mk_chk(hwnd, IDC_CHK_MACHID, L"Machine IDs / GUID", X,       454, 155, 22, g.pages[2]);
    g.hChkGpu    = mk_chk(hwnd, IDC_CHK_GPU,    L"GPU / Display",      X + 160, 454, 130, 22, g.pages[2]);
    g.hChkHost   = mk_chk(hwnd, IDC_CHK_HOST,   L"Hostname",           X + 300, 454, 130, 22, g.pages[2]);
    g.hChkRand   = mk_chk(hwnd, IDC_CHK_RAND,   L"Randomize Serials",  X + 480, 454, 175, 22, g.pages[2]);

    g.hDevPreview = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                                    S(X), S(486), S(W), S(150), hwnd, (HMENU)IDC_DEV_PREVIEW, nullptr, nullptr);
    set_font(g.hDevPreview, g.monoFont);
    g.pages[2].push_back(g.hDevPreview);

    mk_btn(hwnd, IDC_DEV_SET_GLOBAL, L"Use Device Globally",        X,       652, 175, 36, BTN_PRIMARY, &g.pages[2]);
    mk_btn(hwnd, IDC_DEV_SAVE_PERM,  L"Save Permanently",           X + 185, 652, 165, 36, BTN_SUCCESS, &g.pages[2]);
    mk_btn(hwnd, IDC_DEV_RANDOMIZE,  L"Randomize Serials & UUID",   X + 360, 652, 200, 36, BTN_WARN,    &g.pages[2]);
    mk_btn(hwnd, IDC_DEV_TRY_BOTH,   L"Try OS + Device...",         X + 570, 652, 160, 36, BTN_SECONDARY, &g.pages[2]);
    mk_btn(hwnd, IDC_DEV_OFF_GLOBAL, L"Turn Off",                   X + 740, 652, 146, 36, BTN_SECONDARY, &g.pages[2]);

    // =========================================================================
    // PAGE 3: Per-App Rules & IFEO
    // =========================================================================
    mk_lbl(hwnd, L"Per-app rules override global defaults. Select an OS profile and/or Device profile first, then add an executable below.",
           X, 76, W, 22, g.pages[3]);

    g.hAppList = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_BORDER | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                 S(X), S(106), S(W), S(530), hwnd, (HMENU)IDC_APP_LIST, nullptr, nullptr);
    style_dark_listview(g.hAppList);
    set_font(g.hAppList, g.font);
    add_column(g.hAppList, 0, L"Program Match Pattern", 360);
    add_column(g.hAppList, 1, L"OS Profile", 190);
    add_column(g.hAppList, 2, L"Device Profile", 215);
    add_column(g.hAppList, 3, L"Every Launch", 105);
    g.pages[3].push_back(g.hAppList);

    mk_btn(hwnd, IDC_APP_ADD,      L"Add Rule (Selected OS + Device)...", X,       652, 275, 36, BTN_PRIMARY, &g.pages[3]);
    mk_btn(hwnd, IDC_APP_ADD_IFEO, L"Auto-Apply at Every Launch (IFEO)...",X + 287, 652, 285, 36, BTN_SUCCESS, &g.pages[3]);
    mk_btn(hwnd, IDC_APP_REMOVE,   L"Remove Selected Rule",                X + 584, 652, 195, 36, BTN_DANGER,  &g.pages[3]);

    // =========================================================================
    // PAGE 4: Permanent Changes & Registry Backup
    // =========================================================================
    g.hPermStatus = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_MULTILINE | ES_READONLY,
                                    S(X), S(74), S(W), S(54), hwnd, (HMENU)IDC_PERM_STATUS, nullptr, nullptr);
    set_font(g.hPermStatus, g.monoFont);
    g.pages[4].push_back(g.hPermStatus);

    g.hPermChkBios = mk_chk(hwnd, IDC_PERM_CHK_BIOS, L"BIOS, SystemInfo && OEM Registry", X,       140, 255, 22, g.pages[4]);
    g.hPermChkCpu  = mk_chk(hwnd, IDC_PERM_CHK_CPU,  L"CPU ProcessorNameString",          X + 275, 140, 215, 22, g.pages[4]);
    g.hPermChkId   = mk_chk(hwnd, IDC_PERM_CHK_ID,   L"MachineGuid, SQM && HwProfile",    X + 510, 140, 255, 22, g.pages[4]);

    g.hPermChkMac  = mk_chk(hwnd, IDC_PERM_CHK_MAC,  L"Persistent NIC MAC (NetworkAddress)", X,   168, 265, 22, g.pages[4]);
    g.hPermChkHost = mk_chk(hwnd, IDC_PERM_CHK_HOST, L"Persistent Computer Name",        X + 270, 168, 215, 22, g.pages[4]);
    g.hPermChkBoot = mk_chk(hwnd, IDC_PERM_CHK_BOOT, L"Auto-Reapply Volatile Keys on Boot", X + 505, 168, 275, 22, g.pages[4]);

    SendMessageW(g.hPermChkBios, BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(g.hPermChkCpu,  BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(g.hPermChkId,   BM_SETCHECK, BST_CHECKED, 0);
    SendMessageW(g.hPermChkBoot, BM_SETCHECK, BST_CHECKED, 0);

    mk_btn(hwnd, IDC_PERM_APPLY_DEV, L"Save Selected Device Permanently", X,       204, 245, 36, BTN_SUCCESS,   &g.pages[4]);
    mk_btn(hwnd, IDC_PERM_APPLY_OS,  L"Save Selected OS Permanently",     X + 255, 204, 220, 36, BTN_PRIMARY,   &g.pages[4]);
    mk_btn(hwnd, IDC_PERM_BACKUP,    L"Backup Original",                  X + 485, 204, 140, 36, BTN_SECONDARY, &g.pages[4]);
    mk_btn(hwnd, IDC_PERM_RESTORE,   L"Restore Original Backup",          X + 635, 204, 185, 36, BTN_DANGER,    &g.pages[4]);
    mk_btn(hwnd, IDC_PERM_REFRESH,   L"Refresh",                          X + 828, 204, 58,  36, BTN_SECONDARY, &g.pages[4]);

    g.hPermDiffList = CreateWindowExW(0, WC_LISTVIEWW, L"", WS_CHILD | WS_BORDER | LVS_REPORT | LVS_SINGLESEL,
                                      S(X), S(254), S(W), S(434), hwnd, (HMENU)IDC_PERM_DIFF_LIST, nullptr, nullptr);
    style_dark_listview(g.hPermDiffList);
    set_font(g.hPermDiffList, g.font);
    add_column(g.hPermDiffList, 0, L"Area", 75);
    add_column(g.hPermDiffList, 1, L"Registry Value", 195);
    add_column(g.hPermDiffList, 2, L"Original Backup", 295);
    add_column(g.hPermDiffList, 3, L"Current Live Registry", 300);
    g.pages[4].push_back(g.hPermDiffList);

    // =========================================================================
    // PAGE 5: System Switches & Live Probe
    // =========================================================================
    g.hSysInfo = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_BORDER | ES_MULTILINE | ES_READONLY,
                                 S(X), S(74), S(W), S(46), hwnd, (HMENU)IDC_SYS_INFO_LBL, nullptr, nullptr);
    set_font(g.hSysInfo, g.monoFont);
    g.pages[5].push_back(g.hSysInfo);

    mk_btn(hwnd, IDC_SYS_MENU_ADD,    L"Add Explorer Right-Click Menus", X,       132, 220, 34, BTN_PRIMARY,   &g.pages[5]);
    mk_btn(hwnd, IDC_SYS_MENU_DEL,    L"Remove Right-Click Menus",       X + 230, 132, 195, 34, BTN_SECONDARY, &g.pages[5]);
    mk_btn(hwnd, IDC_SYS_APPINIT_ON,  L"Machine-Wide Injection: ON",     X + 435, 132, 220, 34, BTN_WARN,      &g.pages[5]);
    mk_btn(hwnd, IDC_SYS_APPINIT_OFF, L"Machine-Wide Injection: OFF",    X + 665, 132, 220, 34, BTN_SECONDARY, &g.pages[5]);

    mk_btn(hwnd, IDC_SYS_SVC_INSTALL, L"Install & Start SpoofSvc",       X,       176, 220, 34, BTN_SUCCESS,   &g.pages[5]);
    mk_btn(hwnd, IDC_SYS_SVC_REMOVE,  L"Stop & Uninstall SpoofSvc",      X + 230, 176, 195, 34, BTN_SECONDARY, &g.pages[5]);
    g.hKillBtn = mk_btn(hwnd, IDC_SYS_KILL_TOGGLE, L"Enable Kill Switch (Emergency Pause)", X + 435, 176, 290, 34, BTN_DANGER, &g.pages[5]);

    mk_btn(hwnd, IDC_SYS_EDIT_OS,     L"Edit profiles.json",             X,       220, 155, 32, BTN_SECONDARY, &g.pages[5]);
    mk_btn(hwnd, IDC_SYS_EDIT_DEV,    L"Edit devices.json",              X + 165, 220, 155, 32, BTN_SECONDARY, &g.pages[5]);
    mk_btn(hwnd, IDC_SYS_RELOAD,      L"Reload Catalogs",                X + 330, 220, 145, 32, BTN_SECONDARY, &g.pages[5]);
    mk_btn(hwnd, IDC_SYS_RUN_PROBE,   L"Run Live Identity Probe (Selected OS + Device)", X + 485, 220, 400, 32, BTN_PRIMARY, &g.pages[5]);

    g.hProbeOut = CreateWindowExW(0, L"EDIT",
                                  L"Click 'Run Live Identity Probe' to launch probever.exe through spoofrun.exe + spoofer64.dll and verify SMBIOS, BIOS/OEM Registry, MAC OUI, CPU, GPU, and OS APIs live.",
                                  WS_CHILD | WS_BORDER | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | WS_VSCROLL,
                                  S(X), S(264), S(W), S(424), hwnd, (HMENU)IDC_SYS_PROBE_OUT, nullptr, nullptr);
    set_font(g.hProbeOut, g.monoFont);
    g.pages[5].push_back(g.hProbeOut);

    reload_all();
    switch_page(0);
}

void run_svc_cmd(const wchar_t* arg) {
    std::wstring svc = sh::find_tool_binary(L"spoofsvc.exe");
    if (svc.empty()) { MessageBoxW(g.hwnd, L"spoofsvc.exe not found.", L"StarHide", MB_ICONERROR); return; }
    ShellExecuteW(g.hwnd, sh::is_elevated() ? L"open" : L"runas", svc.c_str(), arg, nullptr, SW_HIDE);
}

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            create_ui(hwnd);
            return 0;

        case WM_ERASEBKGND:
            return 1; // handled cleanly in WM_PAINT

        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(hwnd, &ps);
            RECT cr{};
            GetClientRect(hwnd, &cr);

            // Main background
            FillRect(dc, &cr, g.brBg);

            // Left sidebar rail
            RECT sb{ 0, 0, S(230), cr.bottom };
            FillRect(dc, &sb, g.brSidebar);
            RECT sbLine{ S(229), 0, S(230), cr.bottom };
            HBRUSH lbr = CreateSolidBrush(COL_BORDER);
            FillRect(dc, &sbLine, lbr);
            DeleteObject(lbr);

            // Brand header in sidebar
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, COL_ACCENT);
            SelectObject(dc, g.titleFont);
            RECT br1{ S(18), S(18), S(220), S(46) };
            DrawTextW(dc, L"STARHIDE", -1, &br1, DT_LEFT | DT_SINGLELINE);

            SetTextColor(dc, COL_MUTED);
            SelectObject(dc, g.font);
            RECT br2{ S(18), S(48), S(220), S(70) };
            DrawTextW(dc, L"v2.1  OS & Device Suite", -1, &br2, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

            // Sidebar footer badge (Admin / User)
            RECT bf{ S(16), cr.bottom - S(52), S(214), cr.bottom - S(16) };
            HBRUSH fbr = CreateSolidBrush(COL_CARD);
            HPEN fpen = CreatePen(PS_SOLID, 1, COL_BORDER);
            HGDIOBJ ob = SelectObject(dc, fbr); HGDIOBJ op = SelectObject(dc, fpen);
            RoundRect(dc, bf.left, bf.top, bf.right, bf.bottom, S(8), S(8));
            SelectObject(dc, ob); SelectObject(dc, op);
            DeleteObject(fbr); DeleteObject(fpen);
            SetTextColor(dc, sh::is_elevated() ? COL_SUCCESS_HVR : COL_WARN_HVR);
            SelectObject(dc, g.boldFont);
            DrawTextW(dc, sh::is_elevated() ? L"Administrator Mode" : L"Standard User Mode",
                      -1, &bf, DT_CENTER | DT_VCENTER | DT_SINGLELINE);

            // Page header title
            const wchar_t* pageTitles[6] = {
                L"Overview & Identity Dashboard",
                L"Windows OS Version & Edition Spoofing",
                L"All-Manufacturers Device Spoofing (84 OEMs / 130+ Models)",
                L"Per-App Spoof Rules & IFEO Auto-Launch",
                L"Permanent Registry Persistence & Backup Center",
                L"System Integration Switches & Live Identity Probe"
            };
            SetTextColor(dc, COL_TEXT);
            SelectObject(dc, g.titleFont);
            RECT hdr{ S(252), S(20), cr.right - S(20), S(56) };
            DrawTextW(dc, pageTitles[g.activePage], -1, &hdr, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);

            // Overview 4 dashboard cards
            if (g.activePage == 0) {
                std::wstring osVal = g.store.globalOs.empty() ? L"Real Windows (Off)" : sh::utf8_to_wide(g.store.globalOs);
                if (const auto* p = g.store.find_os(g.store.globalOs)) osVal = sh::utf8_to_wide(p->label);
                std::wstring devVal = g.store.globalDevice.empty() ? L"Real Hardware (Off)" : sh::utf8_to_wide(g.store.globalDevice);
                if (const auto* d = g.store.find_device(g.store.globalDevice)) devVal = sh::utf8_to_wide(d->label);
                std::wstring permVal = g.perm.active ? L"Active (Saved to HKLM)" : L"Runtime-Only (Not Written)";
                std::wstring permSub = sh::perm_backup_exists() ? L"Original backup saved safely" : L"Auto-backup ready before write";
                std::wstring guardVal = sh::is_kill_switch_active() ? L"PAUSED (Kill Switch)" : L"Ready & Operational";
                auto ai = sh::appinit_status();
                std::wstring guardSub = std::wstring(L"AppInit: ") + (ai.enabled64 ? L"ON" : L"Off") +
                                        L"  |  Rules: " + std::to_wstring(g.store.apps.size());

                draw_dashboard_card(dc, 252, 74,  434, 96, L"ACTIVE GLOBAL OS PROFILE", osVal.c_str(),
                                    L"127 Windows 95 - Win11 26H2 / Server 2025 profiles", COL_ACCENT);
                draw_dashboard_card(dc, 704, 74,  434, 96, L"ACTIVE GLOBAL DEVICE PROFILE", devVal.c_str(),
                                    L"130 devices across 84 manufacturers (SMBIOS/ACPI/WMI/MAC)", COL_SUCCESS_HVR);
                draw_dashboard_card(dc, 252, 184, 434, 96, L"PERMANENT REGISTRY STATE", permVal.c_str(),
                                    permSub.c_str(), g.perm.active ? COL_WARN_HVR : COL_MUTED);
                draw_dashboard_card(dc, 704, 184, 434, 96, L"PROTECTION & ENGINE STATUS", guardVal.c_str(),
                                    guardSub.c_str(), sh::is_kill_switch_active() ? COL_DANGER_HVR : COL_SUCCESS_HVR);
            }

            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_DRAWITEM: {
            auto* dis = reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if (dis && dis->CtlType == ODT_BUTTON) {
                draw_owner_button(dis);
                return TRUE;
            }
            break;
        }

        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC dc = (HDC)wp;
            SetTextColor(dc, COL_TEXT);
            SetBkColor(dc, COL_BG);
            return (LRESULT)g.brBg;
        }

        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC dc = (HDC)wp;
            SetTextColor(dc, COL_TEXT);
            SetBkColor(dc, COL_INPUT);
            return (LRESULT)g.brInput;
        }

        case WM_NOTIFY: {
            auto* hdr = reinterpret_cast<NMHDR*>(lp);
            if (hdr->idFrom == IDC_OS_LIST && hdr->code == LVN_ITEMCHANGED) {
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
                populate_os_list(); return 0;
            }
            if ((id == IDC_DEV_SEARCH && code == EN_CHANGE) ||
                (id == IDC_DEV_MFG_CB && code == CBN_SELCHANGE) ||
                (id == IDC_DEV_CAT_CB && code == CBN_SELCHANGE)) {
                populate_device_list(); return 0;
            }
            if (id >= IDC_CHK_SMBIOS && id <= IDC_CHK_RAND && code == BN_CLICKED) {
                save_feature_checkboxes_to_store();
                update_device_preview();
                return 0;
            }
            if (code != BN_CLICKED) break;

            if (id >= IDC_NAV_OVERVIEW && id <= IDC_NAV_SYSTEM) {
                switch_page(id - IDC_NAV_OVERVIEW);
                if (id == IDC_NAV_PERM) populate_perm_diff();
                return 0;
            }

            switch (id) {
                case IDC_OV_GOTO_DEV:  switch_page(2); break;
                case IDC_OV_GOTO_PERM: switch_page(4); populate_perm_diff(); break;
                case IDC_OV_QUICK_PROBE: switch_page(5); run_live_probe(); break;
                case IDC_OV_KILL_BTN:
                case IDC_SYS_KILL_TOGGLE:
                    sh::set_kill_switch(!sh::is_kill_switch_active());
                    update_status_views();
                    break;

                case IDC_OS_SET_GLOBAL: {
                    if (g.selectedOsId.empty()) { MessageBoxW(hwnd, L"Select an OS profile first.", L"StarHide", MB_ICONINFORMATION); break; }
                    g.store.globalOs = g.selectedOsId;
                    std::wstring err;
                    if (!sh::save_active_state(g.store, &err)) MessageBoxW(hwnd, err.c_str(), L"StarHide", MB_ICONERROR);
                    update_status_views();
                    break;
                }
                case IDC_OS_SAVE_PERM: do_apply_os_permanent(); break;
                case IDC_OS_OFF_GLOBAL:
                    g.store.globalOs.clear();
                    sh::save_active_state(g.store);
                    update_status_views();
                    break;
                case IDC_OS_TRY_ONE: launch_with_spoof(g.selectedOsId, ""); break;

                case IDC_DEV_SET_GLOBAL: {
                    if (g.selectedDevId.empty()) { MessageBoxW(hwnd, L"Select a device profile first.", L"StarHide", MB_ICONINFORMATION); break; }
                    save_feature_checkboxes_to_store();
                    g.store.globalDevice = g.selectedDevId;
                    std::wstring err;
                    if (!sh::save_active_state(g.store, &err)) MessageBoxW(hwnd, err.c_str(), L"StarHide", MB_ICONERROR);
                    update_status_views();
                    break;
                }
                case IDC_DEV_SAVE_PERM: do_apply_device_permanent(); break;
                case IDC_DEV_OFF_GLOBAL:
                    g.store.globalDevice.clear();
                    sh::save_active_state(g.store);
                    update_status_views();
                    break;
                case IDC_DEV_RANDOMIZE:
                    g.store.features.randomizeSerials = true;
                    g.store.features.serialSeed = sh::generate_random_seed();
                    sync_feature_checkboxes_from_store();
                    sh::save_active_state(g.store);
                    update_device_preview();
                    break;
                case IDC_DEV_TRY_BOTH: launch_with_spoof(g.selectedOsId, g.selectedDevId); break;

                case IDC_APP_ADD:
                case IDC_APP_ADD_IFEO: {
                    if (g.selectedOsId.empty() && g.selectedDevId.empty()) {
                        MessageBoxW(hwnd, L"Select an OS profile and/or Device profile first.", L"StarHide", MB_ICONINFORMATION); break;
                    }
                    std::wstring exePath;
                    if (!pick_exe_file(hwnd, exePath)) break;
                    if (id == IDC_APP_ADD_IFEO) {
                        std::wstring msg;
                        if (!sh::ifeo_add(exePath, msg)) { MessageBoxW(hwnd, msg.c_str(), L"StarHide", MB_ICONWARNING); break; }
                    }
                    std::string match = sh::wide_to_utf8(exePath);
                    if (id == IDC_APP_ADD_IFEO) {
                        size_t sl = exePath.find_last_of(L"\\/");
                        match = "*\\" + sh::wide_to_utf8(sl != std::wstring::npos ? exePath.substr(sl + 1) : exePath);
                    }
                    bool updated = false;
                    for (auto& r : g.store.apps) {
                        if (sh::to_lower_a(r.match) == sh::to_lower_a(match)) {
                            r.profile = g.selectedOsId; r.device = g.selectedDevId; r.enabled = true; updated = true; break;
                        }
                    }
                    if (!updated) { sh::AppRule r{ match, g.selectedOsId, g.selectedDevId, true, "" }; g.store.apps.push_back(std::move(r)); }
                    sh::save_active_state(g.store);
                    populate_app_list();
                    update_status_views();
                    break;
                }
                case IDC_APP_REMOVE: {
                    int sel = ListView_GetNextItem(g.hAppList, -1, LVNI_SELECTED);
                    if (sel < 0 || (size_t)sel >= g.store.apps.size()) break;
                    std::wstring m = sh::utf8_to_wide(g.store.apps[(size_t)sel].match);
                    if (sh::ifeo_is_installed_for(m)) { std::wstring msg; sh::ifeo_remove(m, msg); }
                    g.store.apps.erase(g.store.apps.begin() + sel);
                    sh::save_active_state(g.store);
                    populate_app_list();
                    update_status_views();
                    break;
                }

                case IDC_PERM_APPLY_DEV: do_apply_device_permanent(); break;
                case IDC_PERM_APPLY_OS:  do_apply_os_permanent(); break;
                case IDC_PERM_BACKUP: {
                    std::wstring msg;
                    bool ok = sh::perm_create_backup(false, msg);
                    update_status_views();
                    MessageBoxW(hwnd, msg.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONERROR);
                    break;
                }
                case IDC_PERM_RESTORE: {
                    if (MessageBoxW(hwnd, L"Restore ALL original hardware, BIOS, OEM, MAC, and OS Registry values from backup?",
                                    L"StarHide - Restore Original Backup", MB_YESNO | MB_ICONWARNING) == IDYES) {
                        std::wstring msg;
                        bool ok = sh::perm_restore_backup(msg);
                        update_status_views();
                        MessageBoxW(hwnd, msg.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONERROR);
                    }
                    break;
                }
                case IDC_PERM_REFRESH: populate_perm_diff(); break;

                case IDC_SYS_MENU_ADD: { std::wstring m; bool ok = sh::menu_install(g.store, m); update_status_views(); MessageBoxW(hwnd, m.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONWARNING); break; }
                case IDC_SYS_MENU_DEL: { std::wstring m; bool ok = sh::menu_remove(m); update_status_views(); MessageBoxW(hwnd, m.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONWARNING); break; }
                case IDC_SYS_APPINIT_ON: {
                    if (MessageBoxW(hwnd, L"Enable machine-wide DLL injection (AppInit_DLLs)?\nSafety net: create %ProgramData%\\Spoof\\DISABLE to pause immediately.",
                                    L"StarHide", MB_YESNO | MB_ICONWARNING) == IDYES) {
                        std::wstring m; bool ok = sh::appinit_set(true, m); update_status_views();
                        MessageBoxW(hwnd, m.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONERROR);
                    }
                    break;
                }
                case IDC_SYS_APPINIT_OFF: { std::wstring m; bool ok = sh::appinit_set(false, m); update_status_views(); MessageBoxW(hwnd, m.c_str(), L"StarHide", ok ? MB_ICONINFORMATION : MB_ICONERROR); break; }
                case IDC_SYS_SVC_INSTALL: run_svc_cmd(L"install"); Sleep(350); run_svc_cmd(L"start"); MessageBoxW(hwnd, L"Requested SpoofSvc install & start.", L"StarHide", MB_ICONINFORMATION); break;
                case IDC_SYS_SVC_REMOVE:  run_svc_cmd(L"stop"); Sleep(350); run_svc_cmd(L"uninstall"); MessageBoxW(hwnd, L"Requested SpoofSvc stop & uninstall.", L"StarHide", MB_ICONINFORMATION); break;
                case IDC_SYS_EDIT_OS:  if (!g.store.osCatalogPath.empty()) ShellExecuteW(hwnd, L"open", g.store.osCatalogPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
                case IDC_SYS_EDIT_DEV: if (!g.store.deviceCatalogPath.empty()) ShellExecuteW(hwnd, L"open", g.store.deviceCatalogPath.c_str(), nullptr, nullptr, SW_SHOWNORMAL); break;
                case IDC_SYS_RELOAD:   reload_all(); break;
                case IDC_SYS_RUN_PROBE: run_live_probe(); break;
            }
            return 0;
        }

        case WM_DESTROY:
            DeleteObject(g.font); DeleteObject(g.boldFont); DeleteObject(g.subTitleFont);
            DeleteObject(g.titleFont); DeleteObject(g.monoFont);
            DeleteObject(g.brBg); DeleteObject(g.brSidebar); DeleteObject(g.brCard); DeleteObject(g.brInput);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hinst, HINSTANCE, LPWSTR, int show) {
    INITCOMMONCONTROLSEX icc{ sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = CreateSolidBrush(COL_BG);
    wc.lpszClassName = L"StarHideWindow";
    RegisterClassExW(&wc);

    HDC dc = GetDC(nullptr);
    int dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(nullptr, dc);
    int w = MulDiv(1168, dpi, 96);
    int h = MulDiv(746, dpi, 96);

    HWND hwnd = CreateWindowExW(0, L"StarHideWindow",
                                L"StarHide 2.1 — Windows OS & All-Manufacturers Device Spoofer",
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
