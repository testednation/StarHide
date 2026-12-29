# StarHide v2.1.0 — Windows OS Version & All-Manufacturers Device Spoofer

Zero-dependency native C++17 (Win32, x64 + x86) toolkit with a **modern dark-mode Win32 UI**, **ANSI-colored + `--json` CLI**, and **safe permanent Registry persistence + 1-click backup/restore** for spoofing **Windows OS version/edition** AND **hardware/device/manufacturer identity across 84+ manufacturers (130+ authentic device profiles)**.

## What's New in v2.1.0

- **Professional Modern Dark Win32 UI (`StarHide.exe`)**:
  - Deep Slate / Midnight Pro dark theme with native Windows 10/11 dark title bar (`DWMWA_USE_IMMERSIVE_DARK_MODE`), left navigation rail, 6 structured views (**Overview Dashboard**, **OS Version & Edition**, **Device Spoofing (84 OEMs)**, **Per-App Rules & IFEO**, **Permanent Changes & Backup**, **System & Live Probe**), custom rounded accent buttons, dark themed ListViews, and real-time SMBIOS/ACPI/MAC/UUID inspection.
- **Save Permanent Changes (with Automatic Backup, Boot Auto-Reapply & 1-Click Restore)**:
  - Persist selected Device and/or OS identity directly to Windows Registry (`HARDWARE\DESCRIPTION\System\BIOS`, `Control\SystemInformation`, `OEMInformation`, `CentralProcessor\*`, `MachineGuid`, `SQMClient\MachineId`, `HwProfileGuid`, persistent NIC `NetworkAddress` MAC, persistent hostname, and `Windows NT\CurrentVersion`).
  - Automatically snapshots your original Registry keys to `%ProgramData%\Spoof\backup_original.json` before the first permanent write.
  - Installs a boot auto-reapply hook (`HKLM\...\Run\StarHidePermReapply` + `SpoofSvc` startup hook) so volatile `HKLM\HARDWARE` keys automatically re-apply after every reboot.
  - Compare **Original Backup vs Current Live Registry** side-by-side and undo everything cleanly with **Restore Original Backup**.
- **Upgraded Professional CLI (`spoofctl.exe`)**:
  - ANSI color output, `--json` machine-readable output, `perm status|backup|apply-device|apply-os|reapply|diff|restore`, and `probe` command.
- **All-Manufacturers Device Spoofing (`config/devices.json`)**: 130 authentic device profiles across **84 manufacturers** (Dell, Alienware, Lenovo, HP/HPE, ASUS, Apple, Microsoft Surface, Acer, MSI, Samsung, LG, Gigabyte/AORUS, Razer, Framework, Huawei, Honor, Xiaomi/Redmi, Dynabook/Toshiba, Fujitsu, VAIO/Sony, Panasonic, Getac, ASRock, Intel NUC, Supermicro, Cisco, IBM, Valve Steam Deck, GPD, AYANEO, OneXPlayer, Minisforum, Beelink, Geekom, Chuwi, Clevo, XMG, TUXEDO, System76, Corsair, NZXT, Origin PC, CyberPowerPC, iBUYPOWER, Puget Systems, Falcon Northwest, MAINGEAR, EVGA, Biostar, Colorful, Sapphire, Maxsun, Zotac, Gateway, Packard Bell, Compaq, eMachines, NEC, Sharp, Mouse Computer, Realme, Infinix, Tecno, Inspur, Google, Qualcomm, NVIDIA, AMD, Shuttle, Foxconn, ECS, Wortmann TERRA, TongFang, Mechrevo, ThundeRobot, Hasee, Machenike, Nokia, Positivo, Oracle/Sun, BenQ, Haier, plus Anti-VM Bare-Metal Stealth presets).

## Quick CLI Examples (`spoofctl.exe` & `spoofrun.exe`)

```bat
:: List all 84 manufacturers or filter devices (add --json for scripting)
spoofctl manufacturers
spoofctl devices dell
spoofctl --json status

:: Runtime-only spoofing (non-destructive)
spoofctl global win11-24h2-pro
spoofctl device lenovo-thinkpad-x1-carbon-g12
spoofctl randomize reseed
spoofctl probe --profile win10-22h2-pro --device apple-macbook-pro-16-1

:: Save permanent changes to Registry (auto-backups originals + boot auto-reapply)
spoofctl perm backup
spoofctl perm apply-device dell-xps-13-9340 --randomize --mac
spoofctl perm apply-os win11-24h2-pro
spoofctl perm diff
spoofctl perm restore

:: Per-app rule + IFEO auto-launch
spoofctl app add "*\target.exe" win11-23h2-pro dell-xps-13-9340
spoofctl ifeo add target.exe win11-23h2-pro dell-xps-13-9340

:: Emergency kill switch (immediately pauses all hooks)
spoofctl kill on
```

## Emergency Safety Net

Create an empty file at `%ProgramData%\Spoof\DISABLE` (or click **Emergency Kill Switch** in the GUI / run `spoofctl kill on`) to immediately make all StarHide runtime hooks pass through untouched. To revert permanent Registry changes, click **Restore Original Backup** or run `spoofctl perm restore`.

## Verification & Testing

```bash
make test             # Core C++ unit tests (127 OS + 130 devices SMBIOS/ACPI/permanent)
make test-functional  # Full 65-check live Wine end-to-end functional test suite
```
