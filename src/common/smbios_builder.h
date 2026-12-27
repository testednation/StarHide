#pragma once
#include "store.h"
#include <cstdint>
#include <string>
#include <vector>

namespace sh {

// Builds a complete, spec-compliant Windows RawSMBIOSData buffer
// (8-byte RawSMBIOSData header + SMBIOS Type 0, 1, 2, 3, 4, 17, 127 tables).
std::vector<uint8_t> build_raw_smbios_table(const ResolvedSpoof& spoof);

// Parses a Windows RawSMBIOSData buffer back into key fields (for verification/probing).
struct SmbiosSummary {
    bool valid = false;
    uint8_t majorVer = 0;
    uint8_t minorVer = 0;
    std::string biosVendor;
    std::string biosVersion;
    std::string biosReleaseDate;
    std::string sysManufacturer;
    std::string sysProduct;
    std::string sysVersion;
    std::string sysSerial;
    std::string sysUuid;
    std::string sysSku;
    std::string sysFamily;
    std::string boardManufacturer;
    std::string boardProduct;
    std::string boardVersion;
    std::string boardSerial;
    std::string chassisManufacturer;
    uint8_t chassisType = 0;
    std::string chassisSerial;
    std::string cpuManufacturer;
    std::string cpuVersion;
};

SmbiosSummary parse_raw_smbios_table(const uint8_t* data, size_t size);

// Patches ACPI SDT header OEMID (bytes 10..15) and OEM Table ID (bytes 16..23)
// and recalculates the ACPI 8-bit header checksum (byte 9) so checksum sums to 0.
bool patch_acpi_table_oem(uint8_t* table, size_t size,
                          const std::string& oemId,
                          const std::string& oemTableId);

} // namespace sh
