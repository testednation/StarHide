#pragma once
#include "store.h"
#include <map>
#include <string>
#include <vector>

namespace sh {

struct PermOptions {
    bool applyBiosReg = true;       // HARDWARE\DESCRIPTION\System\BIOS + Control\SystemInformation + OEMInformation
    bool applyCpuReg = true;        // HARDWARE\DESCRIPTION\System\CentralProcessor\*
    bool applyMachineIds = true;    // MachineGuid, SQM MachineId, HwProfileGuid
    bool applyMacReg = false;       // NIC NetworkAddress in Control\Class\{4d36e972...}
    bool applyHostname = false;     // SetComputerNameExW(ComputerNamePhysicalDnsHostname)
    bool applyOsReg = false;        // Windows NT\CurrentVersion ProductName/EditionID/DisplayVersion/etc.
    bool installBootReapply = true; // Re-apply volatile HKLM\HARDWARE keys automatically on every boot
    bool randomizeSerials = false;
    uint64_t serialSeed = 0;
};

struct PermState {
    bool active = false;
    std::string deviceId;
    std::string osId;
    PermOptions options;
    std::string appliedAtUtc;
    std::string effectiveSerial;
    std::string effectiveUuid;
    std::string effectiveMachineGuid;
    std::string effectiveMac;
    std::string effectiveHostname;
};

struct RegBackupEntry {
    std::string keyPath;   // relative to HKLM
    std::string valueName;
    uint32_t regType = 1;  // REG_SZ=1, REG_DWORD=4
    bool existed = false;
    std::string strVal;
    uint32_t dwordVal = 0;
};

struct PermSnapshot {
    std::string createdAtUtc;
    std::string originalHostname;
    std::vector<RegBackupEntry> entries;
};

struct PermDiffRow {
    std::string area;
    std::string field;
    std::string originalVal;
    std::string currentVal;
};

std::wstring get_perm_state_path();
std::wstring get_perm_backup_path();

// Load/save permanent state (%ProgramData%\Spoof\permanent.json)
bool load_perm_state(PermState& out);
bool save_perm_state(const PermState& st, std::wstring* errOut = nullptr);

// Backup original Windows Registry hardware/OS values before first permanent change
bool perm_backup_exists();
bool load_perm_backup(PermSnapshot& out);
bool perm_create_backup(bool forceOverwrite, std::wstring& msgOut);

// Apply permanent Device and/or OS changes to Windows Registry (+ optional boot reapply)
bool perm_apply_device(const Store& store, const std::string& deviceId,
                       const PermOptions& opts, std::wstring& msgOut);
bool perm_apply_os(const Store& store, const std::string& osId,
                   std::wstring& msgOut);

// Re-apply saved permanent volatile keys (called on boot / SpoofSvc startup)
bool perm_reapply_saved(const Store& store, std::wstring& msgOut);

// Restore every original registry value from backup_original.json and remove boot reapply
bool perm_restore_backup(std::wstring& msgOut);

// Inspect live registry vs original backup
std::vector<PermDiffRow> perm_get_diff();

} // namespace sh
