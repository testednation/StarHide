#include "smbios_builder.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace sh {

namespace {

void append_u32(std::vector<uint8_t>& v, uint32_t x) {
    v.push_back((uint8_t)(x & 0xFF));
    v.push_back((uint8_t)((x >> 8) & 0xFF));
    v.push_back((uint8_t)((x >> 16) & 0xFF));
    v.push_back((uint8_t)((x >> 24) & 0xFF));
}

struct StrTable {
    std::vector<std::string> items;
    uint8_t add(const std::string& s) {
        if (s.empty()) return 0;
        items.push_back(s);
        return (uint8_t)items.size();
    }
    void emit(std::vector<uint8_t>& out) const {
        if (items.empty()) {
            out.push_back(0);
            out.push_back(0);
            return;
        }
        for (const auto& s : items) {
            out.insert(out.end(), s.begin(), s.end());
            out.push_back(0);
        }
        out.push_back(0); // double-null terminator
    }
};

void uuid_str_to_smbios_bytes(const std::string& uuidStr, uint8_t out[16]) {
    std::memset(out, 0, 16);
    unsigned int d1 = 0, d2 = 0, d3 = 0;
    unsigned int b[8] = {0};
    if (std::sscanf(uuidStr.c_str(),
                    "%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x",
                    &d1, &d2, &d3,
                    &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &b[6], &b[7]) == 11) {
        // SMBIOS 2.6+ UUID encoding: first 3 fields little-endian, last 8 bytes big-endian
        out[0] = (uint8_t)(d1 & 0xFF);
        out[1] = (uint8_t)((d1 >> 8) & 0xFF);
        out[2] = (uint8_t)((d1 >> 16) & 0xFF);
        out[3] = (uint8_t)((d1 >> 24) & 0xFF);
        out[4] = (uint8_t)(d2 & 0xFF);
        out[5] = (uint8_t)((d2 >> 8) & 0xFF);
        out[6] = (uint8_t)(d3 & 0xFF);
        out[7] = (uint8_t)((d3 >> 8) & 0xFF);
        for (int i = 0; i < 8; ++i) out[8 + i] = (uint8_t)b[i];
    }
}

std::string smbios_bytes_to_uuid_str(const uint8_t in[16]) {
    uint32_t d1 = (uint32_t)in[0] | ((uint32_t)in[1] << 8) | ((uint32_t)in[2] << 16) | ((uint32_t)in[3] << 24);
    uint16_t d2 = (uint16_t)((uint16_t)in[4] | ((uint16_t)in[5] << 8));
    uint16_t d3 = (uint16_t)((uint16_t)in[6] | ((uint16_t)in[7] << 8));
    char buf[40];
    std::snprintf(buf, sizeof(buf),
        "%08X-%04X-%04X-%02X%02X-%02X%02X%02X%02X%02X%02X",
        d1, d2, d3,
        in[8], in[9], in[10], in[11], in[12], in[13], in[14], in[15]);
    return buf;
}

std::string get_smbios_string(const uint8_t* strBase, const uint8_t* end, uint8_t idx) {
    if (idx == 0) return "";
    const uint8_t* p = strBase;
    uint8_t cur = 1;
    while (p < end && *p != 0) {
        const uint8_t* s = p;
        while (p < end && *p != 0) p++;
        if (cur == idx) return std::string((const char*)s, (size_t)(p - s));
        if (p < end) p++; // skip NUL
        cur++;
    }
    return "";
}

} // namespace

std::vector<uint8_t> build_raw_smbios_table(const ResolvedSpoof& spoof) {
    const DeviceProfile& d = spoof.device;
    std::vector<uint8_t> tbl;
    tbl.reserve(1024);

    // ---- Type 0: BIOS Information (24 bytes formatted) ----
    {
        StrTable st;
        uint8_t iVendor = st.add(d.biosVendor);
        uint8_t iVer    = st.add(d.biosVersion);
        uint8_t iDate   = st.add(d.biosReleaseDate);
        std::vector<uint8_t> rec(24, 0);
        rec[0] = 0;    // Type 0
        rec[1] = 24;   // Length
        rec[2] = 0x00; rec[3] = 0x00; // Handle 0x0000
        rec[4] = iVendor;
        rec[5] = iVer;
        rec[6] = 0x00; rec[7] = 0xF0; // Starting Address Segment 0xF000
        rec[8] = iDate;
        rec[9] = 0xFF; // ROM Size (16MB+)
        // Characteristics (64-bit): PCI, PNP, Flashable, Shadowing, Boot from CD, Selectable Boot, ACPI
        rec[10] = 0x80; rec[11] = 0x0B; rec[12] = 0x09; rec[13] = 0x00;
        rec[18] = 0x03; // Ext1: ACPI + USB Legacy
        rec[19] = 0x0D; // Ext2: BIOS Boot Spec + UEFI + Targeted Content
        rec[20] = (uint8_t)(d.biosMajor & 0xFF);
        rec[21] = (uint8_t)(d.biosMinor & 0xFF);
        rec[22] = 0xFF;
        rec[23] = 0xFF;
        tbl.insert(tbl.end(), rec.begin(), rec.end());
        st.emit(tbl);
    }

    // ---- Type 1: System Information (27 bytes formatted) ----
    {
        StrTable st;
        uint8_t iMfg    = st.add(d.systemManufacturer);
        uint8_t iProd   = st.add(d.systemProductName);
        uint8_t iVer    = st.add(d.systemVersion);
        uint8_t iSerial = st.add(spoof.effectiveSerial.empty() ? d.systemSerial : spoof.effectiveSerial);
        uint8_t iSku    = st.add(d.systemSku);
        uint8_t iFam    = st.add(d.systemFamily);
        std::vector<uint8_t> rec(27, 0);
        rec[0] = 1;    // Type 1
        rec[1] = 27;   // Length
        rec[2] = 0x01; rec[3] = 0x00; // Handle 0x0001
        rec[4] = iMfg;
        rec[5] = iProd;
        rec[6] = iVer;
        rec[7] = iSerial;
        uuid_str_to_smbios_bytes(spoof.effectiveUuid.empty() ? d.systemUuid : spoof.effectiveUuid, &rec[8]);
        rec[24] = 0x06; // Wake-up Type: Power Switch
        rec[25] = iSku;
        rec[26] = iFam;
        tbl.insert(tbl.end(), rec.begin(), rec.end());
        st.emit(tbl);
    }

    // ---- Type 2: Baseboard Information (15 bytes formatted) ----
    {
        StrTable st;
        uint8_t iMfg    = st.add(d.boardManufacturer);
        uint8_t iProd   = st.add(d.boardProduct);
        uint8_t iVer    = st.add(d.boardVersion);
        uint8_t iSerial = st.add(spoof.effectiveBoardSerial.empty() ? d.boardSerial : spoof.effectiveBoardSerial);
        uint8_t iAsset  = st.add(d.chassisAssetTag);
        uint8_t iLoc    = st.add("Default string");
        std::vector<uint8_t> rec(15, 0);
        rec[0] = 2;    // Type 2
        rec[1] = 15;   // Length
        rec[2] = 0x02; rec[3] = 0x00; // Handle 0x0002
        rec[4] = iMfg;
        rec[5] = iProd;
        rec[6] = iVer;
        rec[7] = iSerial;
        rec[8] = iAsset;
        rec[9] = 0x09; // Hosting board + replaceable
        rec[10] = iLoc;
        rec[11] = 0x03; rec[12] = 0x00; // Chassis handle 0x0003
        rec[13] = 0x0A; // Board Type: Motherboard
        rec[14] = 0;    // Contained object handles
        tbl.insert(tbl.end(), rec.begin(), rec.end());
        st.emit(tbl);
    }

    // ---- Type 3: System Enclosure / Chassis (22 bytes formatted) ----
    {
        StrTable st;
        uint8_t iMfg    = st.add(d.chassisManufacturer.empty() ? d.systemManufacturer : d.chassisManufacturer);
        uint8_t iVer    = st.add(d.chassisVersion.empty() ? d.systemVersion : d.chassisVersion);
        uint8_t iSerial = st.add(spoof.effectiveSerial.empty() ? d.chassisSerial : spoof.effectiveSerial);
        uint8_t iAsset  = st.add(d.chassisAssetTag);
        std::vector<uint8_t> rec(22, 0);
        rec[0] = 3;    // Type 3
        rec[1] = 22;   // Length
        rec[2] = 0x03; rec[3] = 0x00; // Handle 0x0003
        rec[4] = iMfg;
        rec[5] = (uint8_t)(d.chassisType ? d.chassisType : 3);
        rec[6] = iVer;
        rec[7] = iSerial;
        rec[8] = iAsset;
        rec[9]  = 0x03; // Boot-up State: Safe
        rec[10] = 0x03; // Power Supply State: Safe
        rec[11] = 0x03; // Thermal State: Safe
        rec[12] = 0x03; // Security Status: None
        rec[17] = 0x01; // Height: 1U / unspecified
        rec[18] = 0x01; // Power cords
        tbl.insert(tbl.end(), rec.begin(), rec.end());
        st.emit(tbl);
    }

    // ---- Type 4: Processor Information (48 bytes formatted) ----
    {
        StrTable st;
        uint8_t iSock = st.add(d.processorSocket.empty() ? "CPU1" : d.processorSocket);
        uint8_t iMfg  = st.add(d.processorManufacturer);
        uint8_t iVer  = st.add(d.processorName);
        uint8_t iSer  = st.add("To Be Filled By O.E.M.");
        uint8_t iTag  = st.add("To Be Filled By O.E.M.");
        uint8_t iPart = st.add("To Be Filled By O.E.M.");
        std::vector<uint8_t> rec(48, 0);
        rec[0] = 4;    // Type 4
        rec[1] = 48;   // Length
        rec[2] = 0x04; rec[3] = 0x00; // Handle 0x0004
        rec[4] = iSock;
        rec[5] = 0x03; // Central Processor
        rec[6] = 0xC6; // Intel Core / Modern Family
        rec[7] = iMfg;
        // Processor ID (8 bytes at 8..15)
        rec[8] = 0xA6; rec[9] = 0x06; rec[10] = 0x0A; rec[11] = 0x00;
        rec[12] = 0xFF; rec[13] = 0xFB; rec[14] = 0xEB; rec[15] = 0xBF;
        rec[16] = iVer;
        rec[17] = 0x89; // Voltage ~0.9V
        rec[18] = 0x64; rec[19] = 0x00; // External Clock 100 MHz
        rec[20] = 0x88; rec[21] = 0x13; // Max Speed 5000 MHz
        rec[22] = 0xE8; rec[23] = 0x0D; // Current Speed 3560 MHz
        rec[24] = 0x41; // Populated + CPU Enabled
        rec[25] = 0x02; // Upgrade: Unknown
        rec[26] = 0xFF; rec[27] = 0xFF; // L1
        rec[28] = 0xFF; rec[29] = 0xFF; // L2
        rec[30] = 0xFF; rec[31] = 0xFF; // L3
        rec[32] = iSer;
        rec[33] = iTag;
        rec[34] = iPart;
        rec[35] = 8;    // Core Count
        rec[36] = 8;    // Core Enabled
        rec[37] = 16;   // Thread Count
        rec[38] = 0xFC; rec[39] = 0x00; // 64-bit, Multi-Core, HT, NX, Power
        tbl.insert(tbl.end(), rec.begin(), rec.end());
        st.emit(tbl);
    }

    // ---- Type 17: Memory Device (40 bytes formatted) ----
    {
        StrTable st;
        uint8_t iLoc  = st.add("DIMM 0");
        uint8_t iBank = st.add("BANK 0");
        uint8_t iMfg  = st.add("SK Hynix");
        uint8_t iSer  = st.add("82419A0B");
        uint8_t iTag  = st.add("9876543210");
        uint8_t iPart = st.add("HMCG78AGBSA092N");
        std::vector<uint8_t> rec(40, 0);
        rec[0] = 17;   // Type 17
        rec[1] = 40;   // Length
        rec[2] = 0x11; rec[3] = 0x00; // Handle 0x0011
        rec[4] = 0x10; rec[5] = 0x00; // Array handle
        rec[6] = 0xFE; rec[7] = 0xFF;
        rec[8] = 64;   // Total width 64-bit
        rec[10] = 64;  // Data width 64-bit
        rec[12] = 0x00; rec[13] = 0x40; // Size = 16384 MB (0x4000)
        rec[14] = (d.chassisType == 10 || d.chassisType == 9 || d.chassisType == 31) ? 0x0D : 0x09; // SODIMM vs DIMM
        rec[16] = iLoc;
        rec[17] = iBank;
        rec[18] = 0x22; // DDR5
        rec[21] = 0xE0; rec[22] = 0x15; // Speed 5600 MT/s
        rec[23] = iMfg;
        rec[24] = iSer;
        rec[25] = iTag;
        rec[26] = iPart;
        tbl.insert(tbl.end(), rec.begin(), rec.end());
        st.emit(tbl);
    }

    // ---- Type 127: End-of-Table ----
    {
        tbl.push_back(127);
        tbl.push_back(4);
        tbl.push_back(0x7F);
        tbl.push_back(0x00);
        tbl.push_back(0);
        tbl.push_back(0);
    }

    // Wrap in Windows RawSMBIOSData (8-byte header)
    std::vector<uint8_t> out;
    out.reserve(8 + tbl.size());
    out.push_back(0); // Used20CallingMethod
    out.push_back(3); // SMBIOSMajorVersion
    out.push_back(3); // SMBIOSMinorVersion
    out.push_back(0); // DmiRevision
    append_u32(out, (uint32_t)tbl.size());
    out.insert(out.end(), tbl.begin(), tbl.end());
    return out;
}

SmbiosSummary parse_raw_smbios_table(const uint8_t* data, size_t size) {
    SmbiosSummary s;
    if (!data || size < 12) return s;
    s.majorVer = data[1];
    s.minorVer = data[2];
    uint32_t tblLen = (uint32_t)data[4] | ((uint32_t)data[5] << 8) |
                      ((uint32_t)data[6] << 16) | ((uint32_t)data[7] << 24);
    if (8 + (size_t)tblLen > size) tblLen = (uint32_t)(size - 8);

    const uint8_t* p = data + 8;
    const uint8_t* end = data + 8 + tblLen;
    while (p + 4 <= end) {
        uint8_t type = p[0];
        uint8_t len  = p[1];
        if (len < 4 || p + len > end) break;
        const uint8_t* strBase = p + len;
        const uint8_t* next = strBase;
        while (next + 1 < end && !(next[0] == 0 && next[1] == 0)) next++;
        if (next + 2 <= end) next += 2;
        else next = end;

        if (type == 0 && len >= 9) {
            s.biosVendor      = get_smbios_string(strBase, next, p[4]);
            s.biosVersion     = get_smbios_string(strBase, next, p[5]);
            s.biosReleaseDate = get_smbios_string(strBase, next, p[8]);
            s.valid = true;
        } else if (type == 1 && len >= 24) {
            s.sysManufacturer = get_smbios_string(strBase, next, p[4]);
            s.sysProduct      = get_smbios_string(strBase, next, p[5]);
            s.sysVersion      = get_smbios_string(strBase, next, p[6]);
            s.sysSerial       = get_smbios_string(strBase, next, p[7]);
            s.sysUuid         = smbios_bytes_to_uuid_str(p + 8);
            if (len >= 27) {
                s.sysSku    = get_smbios_string(strBase, next, p[25]);
                s.sysFamily = get_smbios_string(strBase, next, p[26]);
            }
            s.valid = true;
        } else if (type == 2 && len >= 8) {
            s.boardManufacturer = get_smbios_string(strBase, next, p[4]);
            s.boardProduct      = get_smbios_string(strBase, next, p[5]);
            s.boardVersion      = get_smbios_string(strBase, next, p[6]);
            s.boardSerial       = get_smbios_string(strBase, next, p[7]);
        } else if (type == 3 && len >= 9) {
            s.chassisManufacturer = get_smbios_string(strBase, next, p[4]);
            s.chassisType         = p[5] & 0x7F;
            s.chassisSerial       = get_smbios_string(strBase, next, p[7]);
        } else if (type == 4 && len >= 17) {
            s.cpuManufacturer = get_smbios_string(strBase, next, p[7]);
            s.cpuVersion      = get_smbios_string(strBase, next, p[16]);
        } else if (type == 127) {
            break;
        }
        p = next;
    }
    return s;
}

bool patch_acpi_table_oem(uint8_t* table, size_t size,
                          const std::string& oemId,
                          const std::string& oemTableId) {
    // ACPI SDT Header is 36 bytes:
    // 0..3: Signature, 4..7: Length, 8: Revision, 9: Checksum,
    // 10..15: OEMID (6 bytes), 16..23: OEM Table ID (8 bytes)
    if (!table || size < 36) return false;
    uint32_t tblLen = (uint32_t)table[4] | ((uint32_t)table[5] << 8) |
                      ((uint32_t)table[6] << 16) | ((uint32_t)table[7] << 24);
    if (tblLen < 36 || tblLen > size) tblLen = (uint32_t)size;

    char oem6[6];
    std::memset(oem6, ' ', 6);
    std::memcpy(oem6, oemId.data(), std::min<size_t>(6, oemId.size()));
    std::memcpy(table + 10, oem6, 6);

    char tbl8[8];
    std::memset(tbl8, ' ', 8);
    std::memcpy(tbl8, oemTableId.data(), std::min<size_t>(8, oemTableId.size()));
    std::memcpy(table + 16, tbl8, 8);

    // Recompute ACPI 8-bit checksum so sum of all bytes == 0 mod 256
    table[9] = 0;
    uint8_t sum = 0;
    for (uint32_t i = 0; i < tblLen; ++i) sum = (uint8_t)(sum + table[i]);
    table[9] = (uint8_t)(0 - sum);
    return true;
}

} // namespace sh
