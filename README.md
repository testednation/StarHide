# StarHide v2.0.0 — Windows OS Version & All-Manufacturers Device Spoofer

Zero-dependency native C++17 (Win32, x64 + x86) toolkit for spoofing **Windows OS version/edition** AND **hardware/device/manufacturer identity across 84+ manufacturers (130+ authentic device profiles)** — per-process, per-app, via Explorer right-click, IFEO auto-launch, background service (`SpoofSvc`), or machine-wide (`AppInit_DLLs`).

## What's New in v2.0.0

- **All-Manufacturers Device Spoofing (`config/devices.json`)**: 130 authentic device profiles covering **84 manufacturers**:
  - **Major PC / Laptop / Workstation / Server OEMs**: Dell, Alienware, Lenovo, HP / HPE, ASUS, Apple (Boot Camp / Intel SMBIOS), Microsoft Surface, Acer, MSI, Samsung, LG, Gigabyte / AORUS, Razer, Framework, Huawei, Honor, Xiaomi / Redmi, Dynabook / Toshiba, Fujitsu, VAIO / Sony, Panasonic Toughbook, Getac, Intel NUC, Supermicro, Cisco UCS, IBM, Inspur, Oracle / Sun
  - **Motherboard & Component Vendors**: ASRock, ASUS ROG/TUF, MSI MAG/MEG, Gigabyte AORUS, EVGA, Biostar, Colorful, Sapphire, Maxsun, Foxconn, ECS, Shuttle, Zotac
  - **Gaming Handhelds & Mini-PCs**: Valve Steam Deck OLED, ASUS ROG Ally X, Lenovo Legion Go, MSI Claw, GPD, AYANEO, OneXPlayer, Minisforum, Beelink, Geekom, Chuwi
  - **Custom, Linux & Regional OEMs**: Clevo, XMG / Schenker, TUXEDO, System76, Medion, Corsair, NZXT, Origin PC, CyberPowerPC, iBUYPOWER, Puget Systems, Falcon Northwest, MAINGEAR, Gateway, Packard Bell, Compaq, eMachines, NEC, Sharp, Mouse Computer, Realme, Infinix, Tecno, Google, Qualcomm, NVIDIA, AMD, Wortmann TERRA, TongFang, Mechrevo, ThundeRobot, Hasee, Machenike, Nokia, Positivo, BenQ, Haier
  - **Anti-VM Bare-Metal Stealth Presets**: Hide VMware / VirtualBox / QEMU / Hyper-V signatures behind clean bare-metal desktop & laptop SMBIOS/ACPI/OEM identities.
- **Multi-Layer Device Spoofing Engine (`spoofer64.dll` & `spoofer32.dll`)**:
  - **SMBIOS 3.3 (`GetSystemFirmwareTable('RSMB')` & `NtQuerySystemInformation(SystemFirmwareTableInformation)`)**: Spec-compliant raw SMBIOS Type 0 (BIOS), Type 1 (System + RFC 4122 UUID), Type 2 (Baseboard), Type 3 (Chassis), Type 4 (Processor), Type 17 (Memory), Type 127.
  - **ACPI OEMID Patching (`GetSystemFirmwareTable('ACPI')`)**: Patches 6-byte OEMID and 8-byte OEM Table ID with automatic ACPI 8-bit checksum recalculation.
  - **Hardware / BIOS / OEM / Machine ID Registry (`NtQueryValueKey`)**: Intercepts `HARDWARE\DESCRIPTION\System\BIOS`, `Control\SystemInformation`, `CurrentVersion\OEMInformation`, `CentralProcessor\*`, `Services\mssmbios\Data\SMBiosData`, `DEVICEMAP\Scsi\*`, `Cryptography\MachineGuid`, `SQMClient\MachineId`, and `Hardware Profiles\*\HwProfileGuid`.
  - **WMI Interception**: Hooks `fastprox!CWbemObject::Get` for `Win32_ComputerSystem`, `Win32_ComputerSystemProduct`, `Win32_BaseBoard`, `Win32_BIOS`, `Win32_SystemEnclosure`, `Win32_Processor`, `Win32_VideoController`, `Win32_DiskDrive`, and `Win32_NetworkAdapterConfiguration` (plus `spoofsvc.exe` injects into `wmiprvse.exe`).
  - **Network MAC OUI Spoofing**: Replaces physical adapter MAC addresses via `GetAdaptersAddresses` / `GetAdaptersInfo` using authentic IEEE OUI prefixes per manufacturer.
  - **Optional GPU/Display & Hostname Spoofing**: `EnumDisplayDevicesW/A`, `SetupDiGetDeviceRegistryPropertyW`, and `GetComputerName[Ex]W/A`.
  - **One-Click Serial / UUID / MAC Randomization**: Pattern-accurate per-manufacturer serial generator (Dell 7-char Service Tag, Lenovo `PFxxxxxx`, HP `5CDxxxxxxx`, Apple `C02xxxxxxxxx`, etc.).
- **Full StarHide 1.0.1 OS Version/Edition Parity**: Preserves all 127 Windows 95 through Windows 11 26H2 & Server 2025 profiles (`config/profiles.json`), PEB patching, NT/Win32 version APIs, `NtQueryValueKey` OS keys, and `GetFileVersionInfo*`.
- **Upgraded Native Win32 GUI (`StarHide.exe`)**: 4 tabs (OS Version, Device & Manufacturer Spoofing with manufacturer/category filters + live SMBIOS preview, Per-App Rules & IFEO, System Switches & Live `probever.exe` Self-Test).

## Quick CLI Examples (`spoofctl.exe` & `spoofrun.exe`)

```bat
:: List all 84 manufacturers or filter devices
spoofctl manufacturers
spoofctl devices dell
spoofctl devices apple

:: Set global OS and/or Device profile
spoofctl global win11-24h2-pro
spoofctl device lenovo-thinkpad-x1-carbon-g12
spoofctl randomize reseed

:: Launch a single program with custom OS + Device identity without changing global settings
spoofrun --profile win10-22h2-pro --device apple-macbook-pro-16-1 -- probever.exe

:: Add per-app rule (with optional IFEO auto-launch)
spoofctl app add "*\target.exe" win11-23h2-pro dell-xps-13-9340
spoofctl ifeo add target.exe win11-23h2-pro dell-xps-13-9340

:: Emergency kill switch (immediately pauses all hooks)
spoofctl kill on
```

## Emergency Safety Net

Create an empty file at `%ProgramData%\Spoof\DISABLE` (or click **Enable Kill Switch** in the GUI / run `spoofctl kill on`) to immediately make all StarHide hooks pass through untouched.
