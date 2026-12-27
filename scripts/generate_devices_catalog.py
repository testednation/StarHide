#!/usr/bin/env python3
"""Generate comprehensive StarHide device spoofing catalog covering all major manufacturers."""
import json
import os
import uuid

def make_uuid(seed: str) -> str:
    return str(uuid.uuid5(uuid.NAMESPACE_DNS, f"starhide.device.{seed}")).upper()

# Schema for each device entry:
# id: unique slug
# label: display name
# manufacturer: canonical manufacturer name (used for GUI manufacturer filter)
# category: Laptop | Desktop | Workstation | Server | Handheld | Mini-PC | Tablet | All-in-One | Motherboard | Rugged
# systemManufacturer, systemProductName, systemVersion, systemFamily, systemSku, systemSerial, systemUuid
# boardManufacturer, boardProduct, boardVersion, boardSerial
# biosVendor, biosVersion, biosReleaseDate (MM/DD/YYYY), biosMajor, biosMinor
# chassisManufacturer, chassisType (SMBIOS code: 3=Desktop,4=LowProfile,7=Tower,8=Portable,9=Laptop,10=Notebook,11=Handheld,13=AllInOne,14=SubNotebook,23=RackMount,30=Tablet,31=Convertible,32=Detachable), chassisVersion, chassisSerial, chassisAssetTag
# acpiOemId (6 chars), acpiOemTableId (8 chars)
# processorManufacturer, processorName, processorSocket
# gpuName, gpuVendorId (hex uint16), gpuDeviceId (hex uint16)
# diskModel, diskSerial
# macOui (XX:XX:XX real IEEE OUI for manufacturer)
# serialPattern (for "Randomize Serials": A=alnum, D=digit, L=upper letter, H=hex)
# oemSupportUrl, oemSupportPhone
# hostnamePrefix

def dev(
    id, label, manufacturer, category,
    sys_mfg, sys_prod, sys_ver, sys_fam, sys_sku, sys_ser,
    brd_mfg, brd_prod, brd_ver, brd_ser,
    bios_vnd, bios_ver, bios_date,
    chas_type, acpi_oem, acpi_tbl,
    cpu_mfg, cpu_name, cpu_sock,
    gpu_name, gpu_vid, gpu_did,
    disk_model, mac_oui, serial_pat,
    support_url="", hostname_prefix="DESKTOP",
    bios_maj=1, bios_min=0, chas_mfg=None
):
    return {
        "label": label,
        "manufacturer": manufacturer,
        "category": category,
        "systemManufacturer": sys_mfg,
        "systemProductName": sys_prod,
        "systemVersion": sys_ver,
        "systemFamily": sys_fam,
        "systemSku": sys_sku,
        "systemSerial": sys_ser,
        "systemUuid": make_uuid(id),
        "boardManufacturer": brd_mfg,
        "boardProduct": brd_prod,
        "boardVersion": brd_ver,
        "boardSerial": brd_ser,
        "biosVendor": bios_vnd,
        "biosVersion": bios_ver,
        "biosReleaseDate": bios_date,
        "biosMajor": bios_maj,
        "biosMinor": bios_min,
        "chassisManufacturer": chas_mfg or sys_mfg,
        "chassisType": chas_type,
        "chassisVersion": sys_ver,
        "chassisSerial": sys_ser,
        "chassisAssetTag": f"AT-{sys_ser[:8]}",
        "acpiOemId": (acpi_oem + "      ")[:6],
        "acpiOemTableId": (acpi_tbl + "        ")[:8],
        "processorManufacturer": cpu_mfg,
        "processorName": cpu_name,
        "processorSocket": cpu_sock,
        "gpuName": gpu_name,
        "gpuVendorId": gpu_vid,
        "gpuDeviceId": gpu_did,
        "diskModel": disk_model,
        "diskSerial": f"S{sys_ser.replace('-', '')[:12]}",
        "macOui": mac_oui,
        "serialPattern": serial_pat,
        "oemSupportUrl": support_url,
        "hostnamePrefix": hostname_prefix,
    }

DEVICES = {}

def add(*args, **kwargs):
    entry = dev(*args, **kwargs)
    DEVICES[args[0]] = entry

# =========================================================================
# 1. DELL & ALIENWARE
# =========================================================================
add("dell-xps-13-9340", "Dell XPS 13 9340", "Dell", "Laptop",
    "Dell Inc.", "XPS 13 9340", "1.0", "XPS", "0C4C", "7K9M2X3",
    "Dell Inc.", "0H2F9V", "A00", "/7K9M2X3/CNCMK0041200AB/",
    "Dell Inc.", "1.10.0", "08/14/2024", 10, "DELL  ", "CBX3   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "PC811 NVMe SK hynix 1TB",
    "D4:BE:D9", "AAAAAAA", "https://www.dell.com/support", "DELL-XPS13", 1, 10)

add("dell-xps-15-9530", "Dell XPS 15 9530", "Dell", "Laptop",
    "Dell Inc.", "XPS 15 9530", "1.0", "XPS", "0BE6", "4P8Q7Y3",
    "Dell Inc.", "01WV13", "A00", "/4P8Q7Y3/CNCMK0035601CD/",
    "Dell Inc.", "1.16.0", "07/12/2024", 10, "DELL  ", "CBX3   ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i9-13900H", "BGA1744",
    "NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 0x2860, "PM9A1 NVMe Samsung 1024GB",
    "D4:BE:D9", "AAAAAAA", "https://www.dell.com/support", "DELL-XPS15", 1, 16)

add("dell-latitude-7440", "Dell Latitude 7440", "Dell", "Laptop",
    "Dell Inc.", "Latitude 7440", "1.0", "Latitude", "0BF4", "9H3R6Z3",
    "Dell Inc.", "07T2M8", "A00", "/9H3R6Z3/CNWSC0039100EF/",
    "Dell Inc.", "1.18.0", "09/05/2024", 10, "DELL  ", "CBX3   ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-1365U", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0xA7A1, "KBG50ZNS512G NVMe KIOXIA 512GB",
    "18:03:73", "AAAAAAA", "https://www.dell.com/support", "DELL-LAT7440", 1, 18)

add("dell-precision-5680", "Dell Precision 5680 Workstation", "Dell", "Workstation",
    "Dell Inc.", "Precision 5680", "1.0", "Precision", "0BF8", "2L5T8W3",
    "Dell Inc.", "0P9K2R", "A00", "/2L5T8W3/CNCMK0041902GH/",
    "Dell Inc.", "1.14.1", "08/21/2024", 10, "DELL  ", "CBX3   ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i9-13900H", "BGA1744",
    "NVIDIA RTX 4000 Ada Generation Laptop GPU", 0x10DE, 0x27B0, "Samsung SSD 990 PRO 2TB",
    "B8:AC:6F", "AAAAAAA", "https://www.dell.com/support", "DELL-PREC5680", 1, 14)

add("dell-optiplex-7010", "Dell OptiPlex 7010 Tower", "Dell", "Desktop",
    "Dell Inc.", "OptiPlex Tower 7010", "1.0", "OptiPlex", "0C03", "6D4V1N3",
    "Dell Inc.", "0X4M9P", "A00", "/6D4V1N3/CNFCW0032100JK/",
    "Dell Inc.", "1.19.0", "09/10/2024", 3, "DELL  ", "CBX3   ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-13700", "LGA1700",
    "Intel(R) UHD Graphics 770", 0x8086, 0xA780, "SN740 NVMe WD 512GB",
    "54:BF:64", "AAAAAAA", "https://www.dell.com/support", "DELL-OPTI7010", 1, 19)

add("dell-inspiron-15-3530", "Dell Inspiron 15 3530", "Dell", "Laptop",
    "Dell Inc.", "Inspiron 15 3530", "1.0", "Inspiron", "0C1A", "8F2B9K3",
    "Dell Inc.", "0G8W4T", "A00", "/8F2B9K3/CNCMK0038800LM/",
    "Dell Inc.", "1.13.0", "06/28/2024", 10, "DELL  ", "CBX3   ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i5-1335U", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0xA7A1, "BC901 NVMe SK hynix 512GB",
    "F8:B1:56", "AAAAAAA", "https://www.dell.com/support", "DELL-INSP3530", 1, 13)

add("dell-poweredge-r760", "Dell PowerEdge R760 Server", "Dell", "Server",
    "Dell Inc.", "PowerEdge R760", "1.0", "PowerEdge", "SKU=NotProvided;ModelName=PowerEdge R760", "3G7H5M3",
    "Dell Inc.", "03067K", "A02", ".3G7H5M3.CNIVC004120012.",
    "Dell Inc.", "2.2.4", "07/18/2024", 23, "DELL  ", "PE_SC3 ",
    "Intel(R) Corporation", "Intel(R) Xeon(R) Gold 6430", "LGA4677",
    "Matrox G200eW3", 0x102B, 0x0536, "DELL PERC H755 Front",
    "24:6E:96", "AAAAAAA", "https://www.dell.com/support", "DELL-R760", 2, 2)

add("alienware-m18-r2", "Alienware m18 R2", "Alienware", "Laptop",
    "Alienware", "Alienware m18 R2", "1.0", "Alienware", "0C9A", "5J8N4P3",
    "Alienware", "0M7C2V", "A00", "/5J8N4P3/CNCMK0043300PQ/",
    "Alienware", "1.8.0", "09/18/2024", 10, "ALWARE", "CBX3   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4090 Laptop GPU", 0x10DE, 0x2757, "Samsung SSD 990 PRO 2TB",
    "B0:83:FE", "AAAAAAA", "https://www.dell.com/support", "ALIENWARE-M18", 1, 8)

add("alienware-aurora-r16", "Alienware Aurora R16", "Alienware", "Desktop",
    "Alienware", "Alienware Aurora R16", "1.0", "Alienware", "0C41", "9M2K6R3",
    "Alienware", "0R8V3N", "A00", "/9M2K6R3/CNFCW0040500RS/",
    "Alienware", "2.11.0", "08/29/2024", 7, "ALWARE", "CBX3   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900KF", "LGA1700",
    "NVIDIA GeForce RTX 4090", 0x10DE, 0x2684, "WD_BLACK SN850X 2000GB",
    "B0:83:FE", "AAAAAAA", "https://www.dell.com/support", "ALIENWARE-R16", 2, 11)

# =========================================================================
# 2. LENOVO
# =========================================================================
add("lenovo-thinkpad-x1-carbon-g12", "Lenovo ThinkPad X1 Carbon Gen 12", "Lenovo", "Laptop",
    "LENOVO", "21KC001WUS", "ThinkPad X1 Carbon Gen 12", "ThinkPad X1 Carbon Gen 12", "LENOVO_MT_21KC_BU_Think_FM_ThinkPad X1 Carbon Gen 12", "PF4K9M2X",
    "LENOVO", "21KC001WUS", "SDK0T76463 WIN", "L1HF41A00BC",
    "LENOVO", "N3YET68W (1.33 )", "08/22/2024", 10, "LENOVO", "TP-N3Y ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 165U", "BGA2049",
    "Intel(R) Graphics", 0x8086, 0x7D45, "SAMSUNG MZVL21T0HCLR-00BL7",
    "28:D2:44", "PFAAAAAA", "https://pcsupport.lenovo.com", "THINKPAD-X1C12", 1, 33)

add("lenovo-thinkpad-t14-g5", "Lenovo ThinkPad T14 Gen 5", "Lenovo", "Laptop",
    "LENOVO", "21ML002KUS", "ThinkPad T14 Gen 5", "ThinkPad T14 Gen 5", "LENOVO_MT_21ML_BU_Think_FM_ThinkPad T14 Gen 5", "PF4T7N8R",
    "LENOVO", "21ML002KUS", "Not Defined", "L1HF42B01DE",
    "LENOVO", "N47ET20W (1.08 )", "09/12/2024", 10, "LENOVO", "TP-N47 ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 5 125U", "BGA2049",
    "Intel(R) Graphics", 0x8086, 0x7D45, "SKHynix_HFS512GEJ9X125N",
    "54:EE:75", "PFAAAAAA", "https://pcsupport.lenovo.com", "THINKPAD-T14G5", 1, 8)

add("lenovo-thinkpad-p16-g2", "Lenovo ThinkPad P16 Gen 2 Workstation", "Lenovo", "Workstation",
    "LENOVO", "21FA0024US", "ThinkPad P16 Gen 2", "ThinkPad P16 Gen 2", "LENOVO_MT_21FA_BU_Think_FM_ThinkPad P16 Gen 2", "PF4P3W9K",
    "LENOVO", "21FA0024US", "SDK0T76463 WIN", "L1HF39C02FG",
    "LENOVO", "N3TET55W (1.55 )", "07/19/2024", 10, "LENOVO", "TP-N3T ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i9-13980HX", "BGA1964",
    "NVIDIA RTX 5000 Ada Generation Laptop GPU", 0x10DE, 0x2730, "SAMSUNG MZVL22T0HBLB-00BL7",
    "98:FA:9B", "PFAAAAAA", "https://pcsupport.lenovo.com", "THINKPAD-P16", 1, 55)

add("lenovo-legion-pro-7i-g9", "Lenovo Legion Pro 7 16IRX9H", "Lenovo", "Laptop",
    "LENOVO", "83DE", "Legion Pro 7 16IRX9H", "Legion Pro 7 16IRX9H", "LENOVO_MT_83DE_BU_idea_FM_Legion Pro 7 16IRX9H", "MP2L8K4V",
    "LENOVO", "LNVNB161216", "SDK0T76463 WIN", "MP2L8K4V",
    "LENOVO", "N2CN24WW", "07/04/2024", 10, "LENOVO", "CB-01  ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4080 Laptop GPU", 0x10DE, 0x27A0, "SAMSUNG MZVL21T0HCLR-00BL2",
    "C8:5B:76", "MPAAAAAA", "https://pcsupport.lenovo.com", "LEGION-PRO7", 1, 24)

add("lenovo-yoga-9i-14", "Lenovo Yoga 9 2-in-1 14IMH9", "Lenovo", "Tablet",
    "LENOVO", "83AC", "Yoga 9 2-in-1 14IMH9", "Yoga 9 2-in-1 14IMH9", "LENOVO_MT_83AC_BU_idea_FM_Yoga 9 2-in-1 14IMH9", "YX09M4B2",
    "LENOVO", "LNVNB161216", "NO DPK", "YX09M4B2",
    "LENOVO", "N0CN25WW", "08/08/2024", 31, "LENOVO", "CB-01  ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "UMIS RPJTJ1T24MGE2QDQ",
    "68:F7:28", "YXAAAAAA", "https://pcsupport.lenovo.com", "YOGA-9I", 1, 25)

add("lenovo-thinkcentre-m90q-g4", "Lenovo ThinkCentre M90q Gen 4", "Lenovo", "Mini-PC",
    "LENOVO", "12EH001QUS", "ThinkCentre M90q Gen 4", "ThinkCentre M90q Gen 4", "LENOVO_MT_12EH_BU_Think_FM_ThinkCentre M90q Gen 4", "MJ0K7P3D",
    "LENOVO", "332B", "SDK0T76530 WIN", "MJ0K7P3D",
    "LENOVO", "M4MKT39A", "08/16/2024", 3, "LENOVO", "TC-M4M ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-13700T", "LGA1700",
    "Intel(R) UHD Graphics 770", 0x8086, 0xA780, "SAMSUNG MZVL4512HBLU-00BL7",
    "00:21:CC", "MJAAAAAA", "https://pcsupport.lenovo.com", "THINKCENTRE-M90Q", 1, 39)

add("lenovo-legion-go", "Lenovo Legion Go 8APU1", "Lenovo", "Handheld",
    "LENOVO", "83E1", "Legion Go 8APU1", "Legion Go 8APU1", "LENOVO_MT_83E1_BU_idea_FM_Legion Go 8APU1", "YM104G8K",
    "LENOVO", "LNVNB161216", "SDK0T76463 WIN", "YM104G8K",
    "LENOVO", "N3CN35WW", "08/28/2024", 11, "LENOVO", "CB-01  ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen Z1 Extreme", "FP8",
    "AMD Radeon(TM) Graphics", 0x1002, 0x15BF, "WD PC SN740 SDDPMQD-512G-1101",
    "C8:5B:76", "YMAAAAAA", "https://pcsupport.lenovo.com", "LEGION-GO", 1, 35)

add("lenovo-thinksystem-sr650-v3", "Lenovo ThinkSystem SR650 V3", "Lenovo", "Server",
    "Lenovo", "ThinkSystem SR650 V3 -[7D76CTO1WW]-", "06", "ThinkSystem", "7D76CTO1WW", "J104K9M2",
    "Lenovo", "SB27A94661", "02", "L1HF41S0098",
    "Lenovo", "ESE126D-3.30", "08/01/2024", 23, "LENOVO", "THINKSYS",
    "Intel(R) Corporation", "Intel(R) Xeon(R) Platinum 8462Y+", "LGA4677",
    "Matrox G200e (Emulex)", 0x102B, 0x0538, "ThinkSystem RAID 940-8i",
    "08:94:EF", "J1AAAAAA", "https://datacentersupport.lenovo.com", "SR650V3", 3, 30)

# =========================================================================
# 3. HP (HEWLETT-PACKARD)
# =========================================================================
add("hp-elitebook-840-g11", "HP EliteBook 840 14 inch G11", "HP", "Laptop",
    "HP", "HP EliteBook 840 14 inch G11 Notebook PC", "SBKPF", "103C_5336AN HP EliteBook", "A2B45AV", "5CG4182K9M",
    "HP", "8C20", "KBC Version 42.19.00", "PPNKR00WBH4182",
    "HP", "W70 Ver. 01.03.01", "08/19/2024", 10, "HPQOEM", "SLIC-BPC",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 165U", "BGA2049",
    "Intel(R) Graphics", 0x8086, 0x7D45, "SAMSUNG MZVL2512HCJQ-00BH1",
    "3C:D9:2B", "5CGDDDDAAA", "https://support.hp.com", "HP-EB840G11", 1, 3)

add("hp-spectre-x360-14", "HP Spectre x360 14-eu0xxx", "HP", "Tablet",
    "HP", "HP Spectre x360 2-in-1 Laptop 14-eu0xxx", "Type1ProductConfigId", "103C_5335KV HP Spectre", "9H5B2UA#ABA", "5CD4097P4R",
    "HP", "8C15", "88.34", "PQLMN00WBH4097",
    "HP", "F.12", "07/26/2024", 31, "HPQOEM", "8C15    ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "WD PC SN810 SDCPNRY-1T00-1006",
    "9C:B6:54", "5CDDDDDAAA", "https://support.hp.com", "HP-SPECTRE14", 1, 12)

add("hp-zbook-fury-16-g11", "HP ZBook Fury 16 G11 Workstation", "HP", "Workstation",
    "HP", "HP ZBook Fury 16 G11 Mobile Workstation PC", "SBKPF", "103C_5336AN HP ZBook", "A1Z88AV", "CND4221X7V",
    "HP", "8CA6", "KBC Version 24.48.00", "PZBFK00WBH4221",
    "HP", "W96 Ver. 01.02.02", "08/30/2024", 10, "HPQOEM", "SLIC-BPC",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA RTX 5000 Ada Generation Laptop GPU", 0x10DE, 0x2730, "KXG80PNV2T04 KIOXIA",
    "EC:B1:D7", "CNDDDDDAAA", "https://support.hp.com", "HP-ZBOOK16", 1, 2)

add("hp-omen-16", "HP OMEN Gaming Laptop 16-wf1xxx", "HP", "Laptop",
    "HP", "OMEN by HP Gaming Laptop 16-wf1xxx", "Type1ProductConfigId", "103C_5335KV HP OMEN", "9R641UA#ABA", "5CD4153N8W",
    "HP", "8C78", "53.21", "POMEN00WBH4153",
    "HP", "F.09", "08/05/2024", 10, "HPQOEM", "8C78    ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i7-14700HX", "BGA1964",
    "NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 0x2860, "WD PC SN810 SDCPNRY-1T00-1006",
    "10:60:4B", "5CDDDDDAAA", "https://support.hp.com", "HP-OMEN16", 1, 9)

add("hp-elitedesk-800-g9", "HP Elite Mini 800 G9 Desktop", "HP", "Mini-PC",
    "HP", "HP Elite Mini 800 G9 Desktop PC", "SBKPF", "103C_53307F HP EliteDesk", "6M8P2UT#ABA", "MXL4112G5T",
    "HP", "8951", "KBC Version 06.31.00", "PUDDK00WBH4112",
    "HP", "U21 Ver. 02.15.00", "07/11/2024", 4, "HPQOEM", "SLIC-BPC",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-13700T", "LGA1700",
    "Intel(R) UHD Graphics 770", 0x8086, 0xA780, "SAMSUNG MZVL4512HBLU-00BH1",
    "D0:BF:9C", "MXLDDDDAAA", "https://support.hp.com", "HP-ELITE800", 2, 15)

add("hp-proliant-dl380-g11", "HPE ProLiant DL380 Gen11 Server", "HP", "Server",
    "HPE", "ProLiant DL380 Gen11", "1.0", "ProLiant", "P52534-B21", "MXQ41907BC",
    "HPE", "ProLiant DL380 Gen11", "1.0", "PWQRM0ARH41907",
    "HPE", "U54 v2.30 (08/08/2024)", "08/08/2024", 23, "HPE   ", "ProLiant",
    "Intel(R) Corporation", "Intel(R) Xeon(R) Gold 6442Y", "LGA4677",
    "Matrox G200eh3", 0x102B, 0x0538, "HPE MR408i-o Gen11",
    "94:57:A5", "MXQDDDDDAA", "https://support.hpe.com", "HPE-DL380G11", 2, 30)

# =========================================================================
# 4. ASUS (ASUSTeK COMPUTER INC.)
# =========================================================================
add("asus-rog-zephyrus-g16", "ASUS ROG Zephyrus G16 GU605", "ASUS", "Laptop",
    "ASUSTeK COMPUTER INC.", "ROG Zephyrus G16 GU605MI_GU605MI", "1.0", "ROG Zephyrus G16", "GU605MI-G16.U94070", "S4NRKD01284715C",
    "ASUSTeK COMPUTER INC.", "GU605MI", "1.0", "BSN12345678901234567",
    "American Megatrends International, LLC.", "GU605MI.322", "08/15/2024", 10, "_ASUS_", "Notebook",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 9 185H", "BGA2049",
    "NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 0x2860, "WD PC SN560 SDDPNQE-1T00-1102",
    "2C:FD:A1", "S4NRKDDDDDDDDDA", "https://www.asus.com/support", "ASUS-G16", 3, 22)

add("asus-rog-strix-scar-18", "ASUS ROG Strix SCAR 18 G834JYR", "ASUS", "Laptop",
    "ASUSTeK COMPUTER INC.", "ROG Strix SCAR 18 G834JYR_G834JYR", "1.0", "ROG Strix SCAR 18", "G834JYR-XS97", "S3NRKD04918221A",
    "ASUSTeK COMPUTER INC.", "G834JYR", "1.0", "BSN23456789012345678",
    "American Megatrends International, LLC.", "G834JYR.316", "07/22/2024", 10, "_ASUS_", "Notebook",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4090 Laptop GPU", 0x10DE, 0x2757, "Samsung SSD 990 PRO 2TB",
    "04:D4:C4", "S3NRKDDDDDDDDDA", "https://www.asus.com/support", "ROG-SCAR18", 3, 16)

add("asus-zenbook-14-oled", "ASUS Zenbook 14 OLED UX3405MA", "ASUS", "Laptop",
    "ASUSTeK COMPUTER INC.", "ASUS Zenbook 14 UX3405MA_UX3405MA", "1.0", "Zenbook", "UX3405MA-DS76", "S2N0CV18472909E",
    "ASUSTeK COMPUTER INC.", "UX3405MA", "1.0", "BSN34567890123456789",
    "American Megatrends International, LLC.", "UX3405MA.308", "08/02/2024", 10, "_ASUS_", "Notebook",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "Micron_2400_MTFDKBA1T0QFM",
    "50:46:5D", "S2N0CVDDDDDDDDA", "https://www.asus.com/support", "ASUS-ZENBOOK14", 3, 8)

add("asus-rog-ally-x", "ASUS ROG Ally X RC72LA", "ASUS", "Handheld",
    "ASUSTeK COMPUTER INC.", "ROG Ally X RC72LA_RC72LA", "1.0", "ROG Ally X", "RC72LA-ALLYX.Z1X_1T", "S7NVKD00948122B",
    "ASUSTeK COMPUTER INC.", "RC72LA", "1.0", "BSN45678901234567890",
    "American Megatrends International, LLC.", "RC72LA.308", "09/10/2024", 11, "_ASUS_", "Notebook",
    "Advanced Micro Devices, Inc.", "AMD Ryzen Z1 Extreme", "FP8",
    "AMD Radeon(TM) Graphics", 0x1002, 0x15BF, "WD PC SN560 SDDPNQE-1T00-1102",
    "D4:5D:64", "S7NVKDDDDDDDDDA", "https://www.asus.com/support", "ROG-ALLYX", 3, 8)

add("asus-rog-maximus-z790-hero", "ASUS ROG MAXIMUS Z790 HERO Desktop", "ASUS", "Motherboard",
    "ASUS", "System Product Name", "System Version", "To be filled by O.E.M.", "SKU", "231029481702419",
    "ASUSTeK COMPUTER INC.", "ROG MAXIMUS Z790 HERO", "Rev 1.xx", "231029481702419",
    "American Megatrends Inc.", "2503", "08/09/2024", 3, "ALASKA", "A M I   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900K", "LGA1700",
    "NVIDIA GeForce RTX 4090", 0x10DE, 0x2684, "Samsung SSD 990 PRO 2TB",
    "F0:2F:74", "DDDDDDDDDDDDDDD", "https://www.asus.com/support", "ASUS-Z790HERO", 25, 3)

add("asus-tuf-b650-plus", "ASUS TUF GAMING B650-PLUS WIFI", "ASUS", "Motherboard",
    "ASUS", "System Product Name", "System Version", "To be filled by O.E.M.", "SKU", "240219384710294",
    "ASUSTeK COMPUTER INC.", "TUF GAMING B650-PLUS WIFI", "Rev 1.xx", "240219384710294",
    "American Megatrends Inc.", "3024", "08/02/2024", 3, "ALASKA", "A M I   ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 7800X3D 8-Core Processor", "AM5",
    "AMD Radeon RX 7900 XTX", 0x1002, 0x744C, "WD_BLACK SN850X 2000GB",
    "C8:7F:54", "DDDDDDDDDDDDDDD", "https://www.asus.com/support", "ASUS-TUFB650", 30, 24)

# =========================================================================
# 5. APPLE (Boot Camp / Intel & Apple Silicon Identifiers)
# =========================================================================
add("apple-macbook-pro-16-1", "Apple MacBook Pro 16-inch (MacBookPro16,1)", "Apple", "Laptop",
    "Apple Inc.", "MacBookPro16,1", "1.0", "MacBook Pro", "MVVK2LL/A", "C02ZN4B8MD6R",
    "Apple Inc.", "Mac-E1008331FDC96864", "MacBookPro16,1", "C02941200R0N9P41A",
    "Apple Inc.", "2020.140.5.0.0 (iBridge: 21.16.6074.0.0,0)", "06/24/2024", 9, "APPLE ", "Apple00 ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-9980HK CPU @ 2.40GHz", "U3E1",
    "AMD Radeon Pro 5500M", 0x1002, 0x7340, "APPLE SSD AP1024N",
    "A4:83:E7", "C02AAAAAAAAA", "https://support.apple.com", "MACBOOK-PRO", 20, 20)

add("apple-macbook-air-9-1", "Apple MacBook Air (MacBookAir9,1)", "Apple", "Laptop",
    "Apple Inc.", "MacBookAir9,1", "1.0", "MacBook Air", "MVH22LL/A", "FVFCN2K8MNHP",
    "Apple Inc.", "Mac-0CFF9C7C2B63DF8D", "MacBookAir9,1", "C02018300J2N2K91M",
    "Apple Inc.", "2020.140.5.0.0 (iBridge: 21.16.6074.0.0,0)", "06/24/2024", 9, "APPLE ", "Apple00 ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i5-1030NG7 CPU @ 1.10GHz", "U3E1",
    "Intel(R) Iris(R) Plus Graphics", 0x8086, 0x8A5C, "APPLE SSD AP0512N",
    "F0:18:98", "FVFAAAAAAAAA", "https://support.apple.com", "MACBOOK-AIR", 20, 20)

add("apple-imac-20-1", "Apple iMac 27-inch 5K (iMac20,1)", "Apple", "All-in-One",
    "Apple Inc.", "iMac20,1", "1.0", "iMac", "MXWU2LL/A", "C02D41M7PN5T",
    "Apple Inc.", "Mac-CFF7D910A743CAAF", "iMac20,1", "C02032100Q4P1M81V",
    "Apple Inc.", "2020.140.5.0.0 (iBridge: 21.16.6074.0.0,0)", "06/24/2024", 13, "APPLE ", "Apple00 ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i7-10700K CPU @ 3.80GHz", "LGA1200",
    "AMD Radeon Pro 5500 XT", 0x1002, 0x7340, "APPLE SSD AP0512N",
    "3C:22:FB", "C02AAAAAAAAA", "https://support.apple.com", "IMAC-5K", 20, 20)

add("apple-mac-pro-7-1", "Apple Mac Pro (MacPro7,1)", "Apple", "Workstation",
    "Apple Inc.", "MacPro7,1", "1.0", "Mac Pro", "Z0W3LL/A", "F5KCG1R9P7QM",
    "Apple Inc.", "Mac-27AD2F918AE68F61", "MacPro7,1", "C07011400W9M8K21B",
    "Apple Inc.", "2020.140.5.0.0 (iBridge: 21.16.6074.0.0,0)", "06/24/2024", 7, "APPLE ", "Apple00 ",
    "Intel(R) Corporation", "Intel(R) Xeon(R) W-3275M CPU @ 2.50GHz", "LGA3647",
    "AMD Radeon Pro W6800X Duo", 0x1002, 0x73A3, "APPLE SSD AP2048N",
    "DC:A9:04", "F5KAAAAAAAAA", "https://support.apple.com", "MAC-PRO", 20, 20)

# =========================================================================
# 6. MICROSOFT SURFACE
# =========================================================================
add("ms-surface-laptop-studio-2", "Microsoft Surface Laptop Studio 2", "Microsoft", "Laptop",
    "Microsoft Corporation", "Surface Laptop Studio 2", "124I:00018T:000M:0300000D:0B:07F:5C:06P:48S:01E:0Y:1K:000U:01", "Surface", "Surface_Laptop_Studio_2_2029", "019482734953",
    "Microsoft Corporation", "Surface Laptop Studio 2", "1.0", "A019482734953",
    "Microsoft Corporation", "21.101.143", "07/16/2024", 10, "MSFTHW", "SURFACE ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-13700H", "BGA1744",
    "NVIDIA GeForce RTX 4060 Laptop GPU", 0x10DE, 0x28E0, "KBG50ZNS1T02 KIOXIA 1024GB",
    "28:18:78", "0DDDDDDDDDDD", "https://support.microsoft.com/surface", "SURFACE-LS2", 21, 101)

add("ms-surface-pro-9", "Microsoft Surface Pro 9", "Microsoft", "Tablet",
    "Microsoft Corporation", "Surface Pro 9", "124I:00022T:000M:0300000D:0B:07F:5C:06P:48S:01E:0Y:1K:000U:01", "Surface", "Surface_Pro_9_2038", "028374615953",
    "Microsoft Corporation", "Surface Pro 9", "1.0", "A028374615953",
    "Microsoft Corporation", "16.101.143", "08/04/2024", 32, "MSFTHW", "SURFACE ",
    "Intel(R) Corporation", "12th Gen Intel(R) Core(TM) i7-1255U", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0x46A8, "SAMSUNG MZ9L4512HBLU-00BMV",
    "C4:9D:ED", "0DDDDDDDDDDD", "https://support.microsoft.com/surface", "SURFACE-PRO9", 16, 101)

add("ms-surface-laptop-6", "Microsoft Surface Laptop 6 for Business", "Microsoft", "Laptop",
    "Microsoft Corporation", "Surface Laptop 6 for Business", "1.0", "Surface", "Surface_Laptop_6_2077", "037481926453",
    "Microsoft Corporation", "Surface Laptop 6", "1.0", "A037481926453",
    "Microsoft Corporation", "11.102.143", "09/03/2024", 10, "MSFTHW", "SURFACE ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 165H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "Micron_2400_MTFDKBA512QFM",
    "60:45:BD", "0DDDDDDDDDDD", "https://support.microsoft.com/surface", "SURFACE-L6", 11, 102)

# =========================================================================
# 7. ACER
# =========================================================================
add("acer-swift-go-14", "Acer Swift Go 14 SFG14-73", "Acer", "Laptop",
    "Acer", "Swift SFG14-73", "V1.12", "Swift 3", "0000000000000000", "NXKTSAA00141809B2A3400",
    "MTL", "Mighty_MTH", "V1.12", "NBKTS1100141809B2A3400",
    "Insyde Corp.", "V1.12", "07/30/2024", 10, "ACRSYS", "ACRPRDCT",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "Micron_2450_MTFDKBA1T0TFK",
    "90:E6:BA", "NXAAAAAAAAA", "https://www.acer.com/support", "ACER-SWIFT14", 1, 12)

add("acer-predator-helios-18", "Acer Predator Helios 18 PH18-72", "Acer", "Laptop",
    "Acer", "Predator PH18-72", "V1.08", "Predator", "0000000000000000", "NHQNQAA00242108C4F3400",
    "RPL", "Bale_RTX", "V1.08", "NBQNQ1100242108C4F3400",
    "Insyde Corp.", "V1.08", "08/14/2024", 10, "ACRSYS", "ACRPRDCT",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4090 Laptop GPU", 0x10DE, 0x2757, "WD PC SN810 SDCPNRY-2T00-1014",
    "00:1D:72", "NHAAAAAAAAA", "https://www.acer.com/support", "ACER-HELIOS18", 1, 8)

add("acer-aspire-5", "Acer Aspire 5 A515-58M", "Acer", "Laptop",
    "Acer", "Aspire A515-58M", "V1.54", "Aspire 5", "0000000000000000", "NXKHJAA00334207D1E3400",
    "RPL", "Ganymede_ADU", "V1.54", "NBKHJ1100334207D1E3400",
    "Insyde Corp.", "V1.54", "06/18/2024", 10, "ACRSYS", "ACRPRDCT",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i5-1335U", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0xA7A1, "KINGSTON OM8PGP4512Q-AA",
    "B8:70:F4", "NXAAAAAAAAA", "https://www.acer.com/support", "ACER-ASPIRE5", 1, 54)

# =========================================================================
# 8. MSI (Micro-Star International)
# =========================================================================
add("msi-raider-ge78-hx", "MSI Raider GE78 HX 14VIG", "MSI", "Laptop",
    "Micro-Star International Co., Ltd.", "Raider GE78 HX 14VIG", "REV:1.0", "Raider", "17S1.1", "K2403N0184921",
    "Micro-Star International Co., Ltd.", "MS-17S1", "REV:1.0", "BSS-0123456789",
    "American Megatrends International, LLC.", "E17S1IMS.10E", "08/21/2024", 10, "MSI_NB", "MEGABOOK",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4090 Laptop GPU", 0x10DE, 0x2757, "Samsung SSD 990 PRO 2TB",
    "4C:CC:6A", "K24DDNDDDDDDD", "https://www.msi.com/support", "MSI-RAIDER78", 1, 14)

add("msi-stealth-16-ai", "MSI Stealth 16 AI Studio A1VGG", "MSI", "Laptop",
    "Micro-Star International Co., Ltd.", "Stealth 16 AI Studio A1VGG", "REV:1.0", "Stealth", "15F4.1", "K2405N0291847",
    "Micro-Star International Co., Ltd.", "MS-15F4", "REV:1.0", "BSS-0123456789",
    "American Megatrends International, LLC.", "E15F4IMS.109", "07/19/2024", 10, "MSI_NB", "MEGABOOK",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 9 185H", "BGA2049",
    "NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 0x2860, "Micron_3400_MTFDKBA1T0TFH",
    "D8:CB:8A", "K24DDNDDDDDDD", "https://www.msi.com/support", "MSI-STEALTH16", 1, 9)

add("msi-claw-a1m", "MSI Claw A1M Handheld", "MSI", "Handheld",
    "Micro-Star International Co., Ltd.", "Claw A1M", "REV:1.0", "Claw", "1T41.1", "K2404N0048192",
    "Micro-Star International Co., Ltd.", "MS-1T41", "REV:1.0", "BSS-0123456789",
    "American Megatrends International, LLC.", "E1T41IMS.10B", "08/30/2024", 11, "MSI_NB", "MEGABOOK",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "Micron_2400_MTFDKCD1T0QFM",
    "2C:F0:5D", "K24DDNDDDDDDD", "https://www.msi.com/support", "MSI-CLAW", 1, 11)

add("msi-mag-b650-tomahawk", "MSI MAG B650 TOMAHAWK WIFI", "MSI", "Motherboard",
    "Micro-Star International Co., Ltd.", "MS-7D75", "1.0", "To be filled by O.E.M.", "To be filled by O.E.M.", "07D7511_N21E482910",
    "Micro-Star International Co., Ltd.", "MAG B650 TOMAHAWK WIFI (MS-7D75)", "1.0", "07D7511_N21E482910",
    "American Megatrends International, LLC.", "1.J0", "08/09/2024", 3, "ALASKA", "A M I   ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 9 7950X3D 16-Core Processor", "AM5",
    "NVIDIA GeForce RTX 4080 SUPER", 0x10DE, 0x2702, "Samsung SSD 990 PRO 2TB",
    "00:D8:61", "07D7511_NDDDDDDDD", "https://www.msi.com/support", "MSI-TOMAHAWK", 1, 19)

# =========================================================================
# 9. SAMSUNG
# =========================================================================
add("samsung-galaxy-book4-ultra", "Samsung Galaxy Book4 Ultra (NP960XGL)", "Samsung", "Laptop",
    "SAMSUNG ELECTRONICS CO., LTD.", "960XGL", "P04ALX", "Galaxy Book4 Ultra", "SCAI-A5A5-A5A5-A5A5-P04ALX", "5K8P91CX300412M",
    "SAMSUNG ELECTRONICS CO., LTD.", "NP960XGL-XG1US", "SGLC137A07-C01-G001-S0001+10.0.22631", "123490EN400015",
    "American Megatrends International, LLC.", "P04ALX.360.240718.01", "07/18/2024", 10, "SECCSD", "LH43STAR",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 9 185H", "BGA2049",
    "NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 0x2860, "SAMSUNG MZVL21T0HCLR-00B00",
    "00:24:54", "5K8P91CXDDDDDDA", "https://www.samsung.com/support", "GALAXY-BOOK4U", 4, 36)

add("samsung-galaxy-book4-pro-360", "Samsung Galaxy Book4 Pro 360 (NP960QGK)", "Samsung", "Tablet",
    "SAMSUNG ELECTRONICS CO., LTD.", "960QGK", "P05ALW", "Galaxy Book4 Pro 360", "SCAI-A5A5-A5A5-A5A5-P05ALW", "5K9M82DX400728K",
    "SAMSUNG ELECTRONICS CO., LTD.", "NP960QGK-KG1US", "SGLC137A08-C01-G001-S0001+10.0.22631", "123490EN400028",
    "American Megatrends International, LLC.", "P05ALW.340.240805.01", "08/05/2024", 31, "SECCSD", "LH43STAR",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "SAMSUNG MZVL21T0HCLR-00B00",
    "50:B7:C3", "5K9M82DXDDDDDDA", "https://www.samsung.com/support", "GALAXY-BOOK4P", 5, 34)

# =========================================================================
# 10. LG
# =========================================================================
add("lg-gram-17-2024", "LG gram 17 (17Z90S)", "LG", "Laptop",
    "LG Electronics", "17Z90S-G.AA78A1", "0.1", "gram", "17Z90S-G.AA78A1", "404NZKY018492",
    "LG Electronics", "17Z90S", "FAB1", "404NZKY018492",
    "Phoenix Technologies Ltd.", "M2ZI0460 X64", "07/15/2024", 10, "LGE   ", "LGE_NB  ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "SKHynix_HFS001TEJ9X101N",
    "A8:23:FE", "404NZKYDDDDDD", "https://www.lg.com/support", "LG-GRAM17", 4, 60)

add("lg-gram-pro-16", "LG gram Pro 16 (16Z90SP)", "LG", "Laptop",
    "LG Electronics", "16Z90SP-A.ADB9U1", "0.1", "gram Pro", "16Z90SP-A.ADB9U1", "406NZMR029384",
    "LG Electronics", "16Z90SP", "FAB1", "406NZMR029384",
    "Phoenix Technologies Ltd.", "M3ZI0380 X64", "08/11/2024", 10, "LGE   ", "LGE_NB  ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "NVIDIA GeForce RTX 3050 4GB Laptop GPU", 0x10DE, 0x25EC, "SAMSUNG MZVL22T0HBLB-00B00",
    "64:BC:0C", "406NZMRDDDDDD", "https://www.lg.com/support", "LG-GRAMPRO16", 3, 80)

# =========================================================================
# 11. GIGABYTE / AORUS
# =========================================================================
add("gigabyte-aorus-17x", "GIGABYTE AORUS 17X AZG", "Gigabyte", "Laptop",
    "GIGABYTE", "AORUS 17X AZG", "1.0", "AORUS", "AORUS 17X AZG-64US665SP", "SN24180K004918",
    "GIGABYTE", "AORUS 17X AZG", "1.0", "SN24180K004918",
    "American Megatrends International, LLC.", "FB08", "07/29/2024", 10, "GBT   ", "GBTUACPI",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4090 Laptop GPU", 0x10DE, 0x2757, "GIGABYTE AG41TB",
    "74:D4:35", "SN24DD0KDDDDDD", "https://www.gigabyte.com/Support", "AORUS-17X", 1, 8)

add("gigabyte-z790-aorus-master", "GIGABYTE Z790 AORUS MASTER", "Gigabyte", "Motherboard",
    "Gigabyte Technology Co., Ltd.", "Z790 AORUS MASTER", "Default string", "Z790 MB", "Default string", "SN240814928371",
    "Gigabyte Technology Co., Ltd.", "Z790 AORUS MASTER", "x.x", "SN240814928371",
    "American Megatrends International, LLC.", "F14", "08/07/2024", 3, "ALASKA", "A M I   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900K", "LGA1700",
    "NVIDIA GeForce RTX 4090", 0x10DE, 0x2684, "Samsung SSD 990 PRO 2TB",
    "1C:1B:0D", "SN24DDDDDDDDDD", "https://www.gigabyte.com/Support", "AORUS-Z790", 14, 0)

add("gigabyte-aero-16-oled", "GIGABYTE AERO 16 OLED BSF", "Gigabyte", "Laptop",
    "GIGABYTE", "AERO 16 OLED BSF", "1.0", "AERO", "AERO 16 OLED BSF-A3US964SP", "SN23410M002841",
    "GIGABYTE", "AERO 16 OLED BSF", "1.0", "SN23410M002841",
    "American Megatrends International, LLC.", "FB0A", "06/20/2024", 10, "GBT   ", "GBTUACPI",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i9-13900H", "BGA1744",
    "NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 0x2860, "Samsung SSD 980 PRO 1TB",
    "B4:2E:99", "SN23DD0MDDDDDD", "https://www.gigabyte.com/Support", "GIGABYTE-AERO16", 1, 10)

# =========================================================================
# 12. RAZER
# =========================================================================
add("razer-blade-16-2024", "Razer Blade 16 (2024)", "Razer", "Laptop",
    "Razer", "Blade 16 (2024) - RZ09-0510", "10.04", "Razer Blade", "RZ09-05102EN4-R3U1", "BY2412M48291042",
    "Razer", "CH600", "4", "BY2412M48291042",
    "Razer", "2.02", "08/14/2024", 10, "RZR   ", "BLADE   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4090 Laptop GPU", 0x10DE, 0x2757, "SAMSUNG MZVL22T0HBLB-00B00",
    "00:0B:6B", "BY24DDMDDDDDDDD", "https://mysupport.razer.com", "RAZER-BLADE16", 2, 2)

add("razer-blade-14-2024", "Razer Blade 14 (2024)", "Razer", "Laptop",
    "Razer", "Blade 14 (2024) - RZ09-0508", "9.04", "Razer Blade", "RZ09-0508XEN3-R3U1", "BY2409K39184720",
    "Razer", "PI411", "4", "BY2409K39184720",
    "Razer", "1.06", "07/18/2024", 10, "RZR   ", "BLADE   ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 9 8945HS w/ Radeon 780M Graphics", "FP8",
    "NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 0x2860, "SAMSUNG MZVL21T0HCLR-00B00",
    "00:0B:6B", "BY24DDKDDDDDDDD", "https://mysupport.razer.com", "RAZER-BLADE14", 1, 6)

# =========================================================================
# 13. FRAMEWORK
# =========================================================================
add("framework-13-amd-7040", "Framework Laptop 13 (AMD Ryzen 7040)", "Framework", "Laptop",
    "Framework", "Laptop 13 (AMD Ryzen 7040Series)", "A7", "Laptop", "FRANMDCP07", "FRANMDCP0741820094",
    "Framework", "FRANMDCP07", "A7", "FRANMDCP0741820094",
    "INSYDE Corp.", "03.05", "03/29/2024", 10, "FRMWK ", "FRMWK13 ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 7840U w/ Radeon 780M Graphics", "FP7r2",
    "AMD Radeon 780M Graphics", 0x1002, 0x15BF, "WD_BLACK SN850X 1000GB",
    "9C:6B:00", "FRANMDCPDDDDDDDDDD", "https://frame.work/support", "FRAMEWORK-13", 3, 5)

add("framework-16-amd", "Framework Laptop 16 (AMD Ryzen 7040)", "Framework", "Laptop",
    "Framework", "Laptop 16 (AMD Ryzen 7040 Series)", "AG", "Laptop", "FRANMZCP09", "FRANMZCP0942100182",
    "Framework", "FRANMZCP09", "AG", "FRANMZCP0942100182",
    "INSYDE Corp.", "03.03", "03/27/2024", 10, "FRMWK ", "FRMWK16 ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 9 7940HS w/ Radeon 780M Graphics", "FP8",
    "AMD Radeon RX 7700S", 0x1002, 0x7480, "WD_BLACK SN850X 2000GB",
    "9C:6B:00", "FRANMZCPDDDDDDDDDD", "https://frame.work/support", "FRAMEWORK-16", 3, 3)

# =========================================================================
# 14. HUAWEI & HONOR
# =========================================================================
add("huawei-matebook-x-pro-2024", "HUAWEI MateBook X Pro 2024", "Huawei", "Laptop",
    "HUAWEI", "VGHH-XX", "M1010", "MateBook", "C233", "7N9PM24418002941",
    "HUAWEI", "VGHH-XX-PCB", "M1010", "7N9PM24418002941",
    "HUAWEI", "1.14", "07/12/2024", 10, "HUAWEI", "MATEBOOK",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 9 185H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "YMTC PC411 2TB",
    "48:46:FB", "7N9PMDDDDDDDDDDD", "https://consumer.huawei.com/support", "HUAWEI-MBXP", 1, 14)

add("honor-magicbook-art-14", "HONOR MagicBook Art 14", "Honor", "Laptop",
    "HONOR", "MRA-XXX", "M1010", "MagicBook", "C233", "A48HN24510001842",
    "HONOR", "MRA-XXX-PCB", "M1010", "A48HN24510001842",
    "HONOR", "1.08", "08/01/2024", 10, "HONOR ", "MAGICBK ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "SAMSUNG MZVL21T0HCLR-00B00",
    "70:8A:09", "A48HNDDDDDDDDDDD", "https://www.honor.com/support", "HONOR-ART14", 1, 8)

# =========================================================================
# 15. XIAOMI / REDMI
# =========================================================================
add("xiaomi-book-pro-16", "Xiaomi Book Pro 16", "Xiaomi", "Laptop",
    "TIMI", "Xiaomi Book Pro 16 2024", "1.0", "Xiaomi Book", "JYU4520CN", "39481/00482917",
    "TIMI", "TM2309", "V1.0", "39481/00482917",
    "INSYDE Corp.", "XMAAD6B0P0909", "06/18/2024", 10, "XIAOMI", "XIAOMIBK",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "YMTC PC300 1TB",
    "64:CC:2E", "DDDDD/DDDDDDDD", "https://www.mi.com/support", "XIAOMI-PRO16", 1, 9)

add("redmibook-pro-15", "RedmiBook Pro 15 2024", "Xiaomi", "Laptop",
    "TIMI", "Redmi Book Pro 15 2024", "1.0", "Redmi Book", "JYU4582CN", "41928/00718294",
    "TIMI", "TM2311", "V1.0", "41928/00718294",
    "INSYDE Corp.", "RMARD5B0P0606", "07/04/2024", 10, "XIAOMI", "REDMIBK ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 5 125H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "SAMSUNG MZVL41T0HBLB-00B00",
    "28:6C:07", "DDDDD/DDDDDDDD", "https://www.mi.com/support", "REDMI-PRO15", 1, 6)

# =========================================================================
# 16. TOSHIBA / DYNABOOK
# =========================================================================
add("dynabook-portege-x40l", "Dynabook Portege X40L-M", "Dynabook / Toshiba", "Laptop",
    "Dynabook Inc.", "PORTEGE X40L-M", "PMM20U-01C004", "Portege", "PMM20U", "4M182947H",
    "Dynabook Inc.", "F40LM-001", "1.00", "4M182947H",
    "Dynabook Inc.", "Version 1.40", "08/12/2024", 10, "TOSINV", "TOSINV00",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 165U", "BGA2049",
    "Intel(R) Graphics", 0x8086, 0x7D45, "KIOXIA KBG50ZNS512G",
    "00:1E:33", "4MDDDDDDL", "https://support.dynabook.com", "DYNABOOK-X40L", 1, 40)

add("toshiba-tecra-a50", "Toshiba Tecra A50-E", "Dynabook / Toshiba", "Laptop",
    "TOSHIBA", "TECRA A50-E", "PT595U-01X002", "Tecra", "PT595U", "8J094821H",
    "TOSHIBA", "T50E-002", "1.00", "8J094821H",
    "TOSHIBA", "Version 6.30", "05/14/2023", 10, "TOSHIB", "A0074   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i7-8650U CPU @ 1.90GHz", "U3E1",
    "Intel(R) UHD Graphics 620", 0x8086, 0x5917, "TOSHIBA KSG60ZMV512G",
    "00:00:39", "8JDDDDDDL", "https://support.dynabook.com", "TOSHIBA-TECRA", 6, 30)

# =========================================================================
# 17. FUJITSU
# =========================================================================
add("fujitsu-lifebook-u9413", "Fujitsu LIFEBOOK U9413", "Fujitsu", "Laptop",
    "FUJITSU CLIENT COMPUTING LIMITED", "LIFEBOOK U9413", "10602482911", "LIFEBOOK", "FPC04182BK", "DSAC018492",
    "FUJITSU", "FJNB2F6", "1.0", "DSAC018492",
    "FUJITSU // Insyde", "Version 2.18", "07/22/2024", 10, "FUJ   ", "FJNBB72 ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-1365U", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0xA7A1, "SAMSUNG MZVL4512HBLU-00B00",
    "00:19:99", "DSACDDDDDD", "https://support.ts.fujitsu.com", "FUJITSU-U9413", 2, 18)

add("fujitsu-primergy-rx2540", "Fujitsu PRIMERGY RX2540 M7", "Fujitsu", "Server",
    "FUJITSU", "PRIMERGY RX2540 M7", "GS01", "PRIMERGY", "VFY:R2547SC010IN", "YM2L004918",
    "FUJITSU", "D3984-A1", "S26361-D3984-A1", "54829104",
    "FUJITSU // American Megatrends Inc.", "V5.0.0.22 R1.21.0 for D3984-A1x", "08/01/2024", 23, "FUJ   ", "D3984   ",
    "Intel(R) Corporation", "Intel(R) Xeon(R) Gold 6430", "LGA4677",
    "Matrox G200e", 0x102B, 0x0522, "PRAID EP680i",
    "00:17:42", "YM2LDDDDDD", "https://support.ts.fujitsu.com", "PRIMERGY-RX2540", 1, 21)

# =========================================================================
# 18. SONY / VAIO
# =========================================================================
add("vaio-sx14", "VAIO SX14 (VJS146)", "VAIO / Sony", "Laptop",
    "VAIO Corporation", "VJS146", "C0L4A011", "VAIO SX14", "VJS14690111B", "548291048291",
    "VAIO Corporation", "VAIO", "N/A", "548291048291",
    "INSYDE Corp.", "R0190X6", "06/28/2024", 10, "VAIO  ", "VAIO_NB ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-1360P", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0xA7A0, "SAMSUNG MZVL21T0HCLR-00B00",
    "78:84:3C", "54DDDDDDDDDD", "https://us.vaio.com/pages/support", "VAIO-SX14", 1, 90)

add("sony-vaio-pro-13", "Sony VAIO Pro 13 (SVP1321)", "VAIO / Sony", "Laptop",
    "Sony Corporation", "SVP132190X", "C1071C4B", "VAIO", "54557941", "275548293001842",
    "Sony Corporation", "VAIO", "N/A", "54557941-0001842",
    "Insyde Corp.", "R2081V7", "05/12/2016", 10, "SONY  ", "VAIO    ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i7-4500U CPU @ 1.80GHz", "U3E1",
    "Intel(R) HD Graphics Family", 0x8086, 0x0A16, "SAMSUNG MZHPU256HCGL-00000",
    "00:1A:80", "2755DDDDDDDDDDD", "https://www.sony.com/electronics/support", "SONY-VAIO13", 2, 81)

# =========================================================================
# 19. PANASONIC & GETAC (RUGGED)
# =========================================================================
add("panasonic-toughbook-40", "Panasonic TOUGHBOOK 40 (FZ-40)", "Panasonic", "Rugged",
    "Panasonic Corporation", "FZ-40AB-00VM", "001", "TOUGHBOOK", "FZ-40AB-00VM", "4GTSA18492",
    "Panasonic Corporation", "FZ40-1", "1", "4GTSA18492",
    "American Megatrends International, LLC.", "V1.00L16", "07/10/2024", 10, "MATSHT", "CF40    ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 165H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "KIOXIA KXG80ZNV512G",
    "00:80:45", "4GTSADDDDD", "https://na.panasonic.com/us/support", "TOUGHBOOK-40", 1, 16)

add("getac-b360-pro", "Getac B360 Pro Rugged Laptop", "Getac", "Rugged",
    "Getac", "B360G2", "1.0", "B360", "B360G2-PRO", "RG482910482",
    "Getac", "B360G2", "1.0", "RG482910482",
    "INSYDE Corp.", "R1.14.002100", "08/05/2024", 10, "GETAC ", "B360G2  ",
    "Intel(R) Corporation", "12th Gen Intel(R) Core(TM) i7-1260P", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0x46A6, "KIOXIA KBG50ZNS512G",
    "00:1B:EB", "RGDDDDDDDDD", "https://www.getac.com/us/support", "GETAC-B360", 1, 14)

# =========================================================================
# 20. ASROCK, EVGA, BIOSTAR, COLORFUL, SAPPHIRE, ZOTAC (MOTHERBOARDS / MINI)
# =========================================================================
add("asrock-z790-taichi", "ASRock Z790 Taichi", "ASRock", "Motherboard",
    "To Be Filled By O.E.M.", "To Be Filled By O.E.M.", "To Be Filled By O.E.M.", "To Be Filled By O.E.M.", "To Be Filled By O.E.M.", "M80-G4018200491",
    "ASRock", "Z790 Taichi", "1.0", "M80-G4018200491",
    "American Megatrends International, LLC.", "15.02", "08/08/2024", 3, "ALASKA", "A M I   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900K", "LGA1700",
    "NVIDIA GeForce RTX 4090", 0x10DE, 0x2684, "Samsung SSD 990 PRO 2TB",
    "70:85:C2", "M80-GDDDDDDDDDD", "https://www.asrock.com/support", "ASROCK-Z790", 15, 2)

add("asrock-b650e-steel-legend", "ASRock B650E Steel Legend WiFi", "ASRock", "Motherboard",
    "To Be Filled By O.E.M.", "To Be Filled By O.E.M.", "To Be Filled By O.E.M.", "To Be Filled By O.E.M.", "To Be Filled By O.E.M.", "M80-H2049100283",
    "ASRock", "B650E Steel Legend WiFi", "1.0", "M80-H2049100283",
    "American Megatrends International, LLC.", "3.06", "07/26/2024", 3, "ALASKA", "A M I   ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 7800X3D 8-Core Processor", "AM5",
    "AMD Radeon RX 7900 XT", 0x1002, 0x744C, "WD_BLACK SN850X 2000GB",
    "A8:A1:59", "M80-HDDDDDDDDDD", "https://www.asrock.com/support", "ASROCK-B650E", 3, 6)

add("evga-z790-classified", "EVGA Z790 CLASSIFIED", "EVGA", "Motherboard",
    "EVGA", "Z790 CLASSIFIED", "1.0", "EVGA Z790", "121-RL-E798-KR", "231214798004821",
    "EVGA Corp.", "121-RL-E798", "1.0", "231214798004821",
    "American Megatrends International, LLC.", "2.09", "08/15/2024", 3, "EVGA  ", "E798    ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900K", "LGA1700",
    "NVIDIA GeForce RTX 3090 Ti", 0x10DE, 0x2203, "Samsung SSD 990 PRO 2TB",
    "38:EA:A7", "231214DDDDDDDDD", "https://www.evga.com/support", "EVGA-Z790", 2, 9)

add("biostar-b650e-gtq", "BIOSTAR B650EGTQ", "Biostar", "Motherboard",
    "BIOSTAR Group", "B650EGTQ", "5.0", "Racing", "B650EGTQ", "BS2406184920",
    "BIOSTAR Group", "B650EGTQ", "5.0", "BS2406184920",
    "American Megatrends International, LLC.", "5.27", "07/12/2024", 3, "BIOSTR", "B650EGTQ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 7700X 8-Core Processor", "AM5",
    "AMD Radeon RX 7800 XT", 0x1002, 0x747E, "Crucial P5 Plus 1TB",
    "00:30:67", "BS24DDDDDDDD", "https://www.biostar.com.tw/app/en/support", "BIOSTAR-B650E", 5, 27)

add("colorful-igame-z790", "Colorful iGame Z790D5 FLOW", "Colorful", "Motherboard",
    "Colorful Technology And Development Co.,LTD", "iGame Z790D5 FLOW", "V20", "iGame", "Z790D5-FLOW", "CF24058192048",
    "Colorful Technology And Development Co.,LTD", "iGame Z790D5 FLOW", "V20", "CF24058192048",
    "American Megatrends International, LLC.", "1008", "08/10/2024", 3, "COLORF", "IGAME   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i7-14700K", "LGA1700",
    "NVIDIA GeForce RTX 4080 SUPER", 0x10DE, 0x2702, "Samsung SSD 990 PRO 2TB",
    "00:E0:4C", "CF24DDDDDDDDD", "https://en.colorful.cn", "COLORFUL-Z790", 10, 8)

add("zotac-magnus-one", "ZOTAC ZBOX MAGNUS ONE ERP74070C", "Zotac", "Mini-PC",
    "ZOTAC", "ZBOX-ERP74070C", "1.0", "MAGNUS ONE", "ZBOX-ERP74070C-U", "N241500048291",
    "ZOTAC", "ZBOX-ERP74070C", "1.0", "N241500048291",
    "American Megatrends International, LLC.", "B427P104", "07/08/2024", 4, "ZOTAC ", "ZBOX    ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i7-14700", "LGA1700",
    "NVIDIA GeForce RTX 4070 SUPER", 0x10DE, 0x2783, "WD_BLACK SN850X 1000GB",
    "00:01:2E", "N24DDDDDDDDDD", "https://www.zotac.com/support", "ZOTAC-MAGNUS", 1, 4)

# =========================================================================
# 21. INTEL NUC, SUPERMICRO, CISCO, IBM
# =========================================================================
add("intel-nuc-13-pro", "Intel NUC 13 Pro (NUC13ANHi7)", "Intel", "Mini-PC",
    "Intel(R) Client Systems", "NUC13ANHi7", "N11234-301", "NUC", "RNUC13ANHI70001", "BTAN34800492",
    "Intel Corporation", "NUC13ANBi7", "N11234-301", "BTAN34800492",
    "Intel Corp.", "ANRPL357.0033.2024.0725.1518", "07/25/2024", 4, "INTEL ", "ANRPL357",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-1360P", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0xA7A0, "Samsung SSD 980 PRO 1TB",
    "48:21:0B", "BTANDDDDDDDD", "https://www.intel.com/content/www/us/en/support", "INTEL-NUC13", 0, 33)

add("supermicro-x13sae-f", "Supermicro SuperWorkstation SYS-531A-IL", "Supermicro", "Workstation",
    "Supermicro", "Super Server", "0123456789", "SuperWorkstation", "SYS-531A-IL", "S492817X4102948",
    "Supermicro", "X13SAE-F", "1.01", "ZM245S018492",
    "American Megatrends International, LLC.", "3.4", "08/19/2024", 7, "SUPERM", "SMCI--MB",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900K", "LGA1700",
    "NVIDIA RTX A5000", 0x10DE, 0x2231, "Micron 7450 PRO 1.92TB",
    "00:25:90", "S49DDDDXDDDDDDD", "https://www.supermicro.com/support", "SUPERMICRO-WS", 3, 4)

add("cisco-ucs-c240-m7", "Cisco UCS C240 M7 Server", "Cisco", "Server",
    "Cisco Systems Inc", "UCSC-C240-M7SX", "A0", "UCS C-Series", "UCSC-C240-M7SX", "WZP28190K4M",
    "Cisco Systems Inc", "UCSC-C240-M7SX", "A0", "FCH281974AB",
    "Cisco Systems, Inc.", "C240M7.4.3.2c.0.0715241200", "07/15/2024", 23, "CISCO ", "UCSC240 ",
    "Intel(R) Corporation", "Intel(R) Xeon(R) Gold 6448Y", "LGA4677",
    "Matrox G200e", 0x102B, 0x0522, "Cisco 12G Modular RAID",
    "00:1E:F7", "WZPDDDDDKAA", "https://www.cisco.com/c/en/us/support", "CISCO-C240M7", 4, 3)

add("ibm-system-x3650", "IBM System x3650 M4", "IBM", "Server",
    "IBM", "System x3650 M4 -[7915AC1]-", "08", "System x", "7915AC1", "06KG842",
    "IBM", "00Y7693", "01", "Y050BG41K092",
    "IBM Corp.", "-[VVE172AUS-3.30]-", "03/18/2022", 23, "IBM   ", "SERBLADE",
    "Intel(R) Corporation", "Intel(R) Xeon(R) CPU E5-2697 v2 @ 2.70GHz", "LGA2011",
    "Matrox G200eR2", 0x102B, 0x0534, "IBM ServeRAID M5110",
    "00:09:6B", "06KADDD", "https://www.ibm.com/support", "IBM-X3650", 3, 30)

# =========================================================================
# 22. HANDHELDS (VALVE, GPD, AYANEO, ONEXPLAYER)
# =========================================================================
add("valve-steam-deck-oled", "Valve Steam Deck OLED (Galileo)", "Valve", "Handheld",
    "Valve", "Galileo", "1", "Steam Deck", "Steam Deck OLED", "FXAA41902847",
    "Valve", "Galileo", "1", "FXAA41902847",
    "Valve", "F7G0112", "07/19/2024", 11, "VALVE ", "GALILEO ",
    "Advanced Micro Devices, Inc.", "AMD Custom APU 0932", "FP7",
    "AMD Custom GPU 0932", 0x1002, 0x163F, "Phison ESMP001TBG3C3-E13TS",
    "C4:6E:1F", "FXAADDDDDDDD", "https://help.steampowered.com", "STEAMDECK-OLED", 1, 12)

add("gpd-win-4-2024", "GPD WIN 4 (2024)", "GPD", "Handheld",
    "GPD", "G1618-04", "Ver.1.0", "GPD WIN", "G1618-04-8840U", "GPD424041829",
    "GPD", "G1618-04", "Ver.1.0", "GPD424041829",
    "American Megatrends International, LLC.", "0.58", "06/24/2024", 11, "GPD   ", "G161804 ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 8840U w/ Radeon 780M Graphics", "FP7r2",
    "AMD Radeon 780M Graphics", 0x1002, 0x15BF, "WD_BLACK SN770 2TB",
    "00:E0:4C", "GPD4DDDDDDDD", "https://www.gpd.hk", "GPD-WIN4", 0, 58)

add("ayaneo-2s", "AYANEO 2S Handheld", "AYANEO", "Handheld",
    "AYANEO", "AYANEO 2S", "1.0", "AYANEO 2", "AYANEO-2S-7840U", "AYN2S24031849",
    "AYANEO", "AYANEO 2S", "1.0", "AYN2S24031849",
    "American Megatrends International, LLC.", "2.09", "05/18/2024", 11, "AYANEO", "AYANEO2S",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 7840U w/ Radeon 780M Graphics", "FP7r2",
    "AMD Radeon 780M Graphics", 0x1002, 0x15BF, "Lexar SSD NM790 2TB",
    "00:E0:4C", "AYN2SDDDDDDDD", "https://www.ayaneo.com", "AYANEO-2S", 2, 9)

add("onexplayer-2-pro", "OneXPlayer 2 Pro", "OneXPlayer", "Handheld",
    "ONE-NETBOOK", "ONEXPLAYER 2 PRO ARP23", "V1.0", "ONEXPLAYER", "OXP2P-8840U", "OXP240519482",
    "ONE-NETBOOK", "ONEXPLAYER 2 PRO", "V1.0", "OXP240519482",
    "American Megatrends International, LLC.", "1.14", "06/11/2024", 11, "ONENBK", "OXP2PRO ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 8840U w/ Radeon 780M Graphics", "FP7r2",
    "AMD Radeon 780M Graphics", 0x1002, 0x15BF, "Samsung SSD 980 PRO 2TB",
    "00:E0:4C", "OXPDDDDDDDDD", "https://onexplayerstore.com", "ONEXPLAYER2", 1, 14)

# =========================================================================
# 23. MINI-PC BRANDS (MINISFORUM, BEELINK, GEEKOM, CHUWI)
# =========================================================================
add("minisforum-um790-pro", "MINISFORUM Venus UM790 Pro", "Minisforum", "Mini-PC",
    "Micro Computer (HK) Tech Limited", "Venus Series", "1.0", "UM790 Pro", "UM790Pro-32-1T", "MF79024041829",
    "Micro Computer (HK) Tech Limited", "F7BSC", "1.0", "MF79024041829",
    "American Megatrends International, LLC.", "1.09", "06/15/2024", 3, "MINISF", "F7BSC   ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 9 7940HS w/ Radeon 780M Graphics", "FP8",
    "AMD Radeon 780M Graphics", 0x1002, 0x15BF, "Kingston OM8PGP41024Q-A0",
    "58:47:CA", "MF790DDDDDDDD", "https://www.minisforum.com/support", "MINISFORUM-UM790", 1, 9)

add("beelink-ser8", "Beelink SER8 Mini PC", "Beelink", "Mini-PC",
    "AZW", "SER8", "1.0", "SER", "SER8-8845HS", "B88454G201849",
    "AZW", "SER8", "1.0", "B88454G201849",
    "American Megatrends International, LLC.", "SER8P5C8V25", "07/12/2024", 3, "AZW   ", "SER8    ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 8845HS w/ Radeon 780M Graphics", "FP8",
    "AMD Radeon 780M Graphics", 0x1002, 0x15BF, "Crucial P3 Plus 1TB",
    "84:47:09", "B88454ADDDDDD", "https://www.bee-link.com", "BEELINK-SER8", 2, 5)

add("geekom-a8", "GEEKOM A8 Mini PC", "Geekom", "Mini-PC",
    "GEEKOM", "A8", "1.0", "A Series", "GEEKOM-A8-R9", "GK8240519482",
    "GEEKOM", "A8", "1.0", "GK8240519482",
    "American Megatrends International, LLC.", "0.26", "07/01/2024", 3, "GEEKOM", "GEEKOMA8",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 9 8945HS w/ Radeon 780M Graphics", "FP8",
    "AMD Radeon 780M Graphics", 0x1002, 0x15BF, "Acer SSD N7000 2TB",
    "00:E0:4C", "GK8DDDDDDDDD", "https://www.geekompc.com", "GEEKOM-A8", 0, 26)

add("chuwi-corebook-x", "CHUWI CoreBook X", "Chuwi", "Laptop",
    "CHUWI Innovation And Technology(ShenZhen)co.,Ltd", "CoreBook X", "1.0", "CoreBook", "CWI529", "CWX240419482",
    "CHUWI Innovation And Technology(ShenZhen)co.,Ltd", "JP5X", "1.0", "CWX240419482",
    "American Megatrends International, LLC.", "JP5X_V1.08", "05/20/2024", 10, "CHUWI ", "COREBOOK",
    "Intel(R) Corporation", "12th Gen Intel(R) Core(TM) i5-12450H", "BGA1744",
    "Intel(R) UHD Graphics", 0x8086, 0x46A3, "AirDisk 512GB SSD",
    "00:E0:4C", "CWXDDDDDDDDD", "https://www.chuwi.com", "CHUWI-COREBOOK", 1, 8)

# =========================================================================
# 24. CLEVO / XMG / TUXEDO / SYSTEM76 / MEDION (ODM & LINUX/GAMING OEMS)
# =========================================================================
add("clevo-x370snw", "CLEVO X370SNW Workstation Laptop", "Clevo", "Laptop",
    "Notebook", "X370SNx", "Not Applicable", "Not Applicable", "Not Applicable", "NKX37024051849",
    "Notebook", "X370SNx", "Not Applicable", "NKX37024051849",
    "INSYDE Corp.", "1.07.09", "07/14/2024", 10, "CLEVO ", "X370SNX ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4090 Laptop GPU", 0x10DE, 0x2757, "Samsung SSD 990 PRO 2TB",
    "80:FA:5B", "NKX370DDDDDDDD", "https://www.clevo.com.tw", "CLEVO-X370", 1, 7)

add("xmg-neo-17-e24", "XMG NEO 17 (E24)", "XMG / Schenker", "Laptop",
    "SchenkerTechnologiesGmbH", "XMG NEO 17 (E24)", "Standard", "XMG NEO", "XNE17E24", "XMG2406184920",
    "NB02", "GM7IX9N", "Standard", "XMG2406184920",
    "American Megatrends International, LLC.", "N.1.12A08", "08/02/2024", 10, "XMG   ", "GM7IX9N ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4090 Laptop GPU", 0x10DE, 0x2757, "Samsung SSD 990 PRO 2TB",
    "80:FA:5B", "XMGDDDDDDDDDD", "https://www.xmg.gg/en/support", "XMG-NEO17", 1, 12)

add("tuxedo-infinitybook-pro-14", "TUXEDO InfinityBook Pro 14 Gen9", "TUXEDO", "Laptop",
    "TUXEDO", "TUXEDO InfinityBook Pro AMD Gen9", "Standard", "InfinityBook", "IBP14A9", "TUX2407194821",
    "NB04", "GXxHRXx", "Standard", "TUX2407194821",
    "American Megatrends International, LLC.", "N.1.13A09", "08/18/2024", 10, "TUXEDO", "IBP14A9 ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 8845HS w/ Radeon 780M Graphics", "FP8",
    "AMD Radeon 780M Graphics", 0x1002, 0x15BF, "Samsung SSD 990 PRO 1TB",
    "80:FA:5B", "TUXDDDDDDDDDD", "https://www.tuxedocomputers.com", "TUXEDO-IBP14", 1, 13)

add("system76-oryx-pro", "System76 Oryx Pro (oryp12)", "System76", "Laptop",
    "System76", "Oryx Pro", "oryp12", "Oryx", "oryp12", "S76ORYP1241829",
    "System76", "Oryx Pro", "oryp12", "S76ORYP1241829",
    "coreboot", "2024-07-08_92c1b42", "07/08/2024", 10, "SYS76 ", "ORYP12  ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 0x2860, "Samsung SSD 990 PRO 2TB",
    "80:FA:5B", "S76ORYPDDDDDDD", "https://support.system76.com", "SYSTEM76-ORYX", 1, 0)

add("medion-erazer-beast-x40", "MEDION ERAZER Beast X40", "Medion", "Laptop",
    "MEDION", "ERAZER Beast X40", "Standard", "ERAZER", "MD62540", "MED2405184920",
    "MEDION", "GM7IX9N", "Standard", "MED2405184920",
    "American Megatrends International, LLC.", "N.1.10M04", "06/29/2024", 10, "MEDION", "ERAZER  ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4090 Laptop GPU", 0x10DE, 0x2757, "WD_BLACK SN850X 2000GB",
    "00:13:D4", "MEDDDDDDDDDDD", "https://www.medion.com/service", "MEDION-BEAST40", 1, 10)

# =========================================================================
# 25. BOUTIQUE & CUSTOM GAMING / WORKSTATION OEMS
# =========================================================================
add("corsair-vengeance-i7500", "CORSAIR VENGEANCE i7500", "Corsair", "Desktop",
    "CORSAIR", "VENGEANCE i7500", "1.0", "VENGEANCE", "CS-9050080-NA", "241874920184",
    "Micro-Star International Co., Ltd.", "PRO Z790-P WIFI (MS-7E06)", "2.0", "07E0611_N24041829",
    "American Megatrends International, LLC.", "A.C0", "08/12/2024", 7, "CORSR ", "VENGEANC",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900K", "LGA1700",
    "NVIDIA GeForce RTX 4090", 0x10DE, 0x2684, "CORSAIR MP600 PRO XT 2TB",
    "24:18:1D", "24DDDDDDDDDD", "https://help.corsair.com", "CORSAIR-I7500", 1, 12)

add("nzxt-player-three", "NZXT Player: Three Prime", "NZXT", "Desktop",
    "NZXT", "Player Three Prime", "1.0", "BLD", "NZXT-P3P-2024", "NZ2406184920",
    "NZXT", "N7 Z790", "1.0", "NZ2406184920",
    "American Megatrends International, LLC.", "14.01", "08/09/2024", 7, "NZXT  ", "N7Z790  ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900KF", "LGA1700",
    "NVIDIA GeForce RTX 4090", 0x10DE, 0x2684, "WD_BLACK SN850X 2000GB",
    "00:E0:4C", "NZ24DDDDDDDD", "https://support.nzxt.com", "NZXT-PLAYER3", 14, 1)

add("origin-pc-neuron", "ORIGIN PC NEURON", "Origin PC", "Desktop",
    "ORIGIN PC", "NEURON", "1.0", "NEURON", "OPC-NEURON-24", "OPC240519482",
    "ASUSTeK COMPUTER INC.", "ROG STRIX Z790-E GAMING WIFI II", "Rev 1.xx", "240519482019482",
    "American Megatrends Inc.", "1503", "08/10/2024", 7, "ORIGIN", "NEURON  ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900KS", "LGA1700",
    "NVIDIA GeForce RTX 4090", 0x10DE, 0x2684, "Samsung SSD 990 PRO 4TB",
    "F0:2F:74", "OPCDDDDDDDDD", "https://www.originpc.com/support", "ORIGIN-NEURON", 15, 3)

add("cyberpowerpc-gamer-supreme", "CyberPowerPC Gamer Supreme", "CyberPowerPC", "Desktop",
    "CyberPowerPC", "GXiVR8080A38", "1.0", "Gamer Supreme", "GXiVR8080A38", "CP2404182947",
    "ASUSTeK COMPUTER INC.", "PRIME Z790-P WIFI", "Rev 1.xx", "240418294710293",
    "American Megatrends Inc.", "1663", "08/08/2024", 7, "CYBERP", "GAMERSUP",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900KF", "LGA1700",
    "NVIDIA GeForce RTX 4080 SUPER", 0x10DE, 0x2702, "WD Blue SN580 2TB",
    "C8:7F:54", "CPDDDDDDDDDD", "https://www.cyberpowerpc.com/support", "CYBERPOWER-PC", 16, 63)

add("ibuypower-y70", "iBUYPOWER Y70 Gaming Desktop", "iBUYPOWER", "Desktop",
    "iBUYPOWER", "Y70TI9N4901", "1.0", "Y-Series", "Y70TI9N4901", "IBP240518294",
    "Micro-Star International Co., Ltd.", "PRO Z790-P WIFI (MS-7E06)", "2.0", "IBP240518294",
    "American Megatrends International, LLC.", "A.C0", "08/12/2024", 7, "IBUYPR", "Y70GAME ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900KF", "LGA1700",
    "NVIDIA GeForce RTX 4090", 0x10DE, 0x2684, "WD_BLACK SN850X 2000GB",
    "4C:CC:6A", "IBPDDDDDDDDD", "https://www.ibuypower.com/support", "IBUYPOWER-Y70", 1, 12)

add("puget-systems-workstation", "Puget Systems Workstation", "Puget Systems", "Workstation",
    "Puget Systems", "Puget Workstation", "1.0", "Workstation", "PS-TR7980X", "PS240618492",
    "ASUSTeK COMPUTER INC.", "Pro WS TRX50-SAGE WIFI", "Rev 1.xx", "240618492018492",
    "American Megatrends Inc.", "0802", "07/22/2024", 7, "PUGET ", "WS-TRX50",
    "Advanced Micro Devices, Inc.", "AMD Ryzen Threadripper 7980X 64-Cores", "sTR5",
    "NVIDIA RTX 6000 Ada Generation", 0x10DE, 0x26B1, "Samsung SSD 990 PRO 4TB",
    "2C:FD:A1", "PSDDDDDDDDD", "https://www.pugetsystems.com/support", "PUGET-WS", 8, 2)

add("falcon-nw-talon", "Falcon Northwest Talon", "Falcon Northwest", "Desktop",
    "Falcon Northwest", "Talon", "5.0", "Talon", "FNW-TALON-24", "FNW24071849",
    "ASUSTeK COMPUTER INC.", "ROG MAXIMUS Z790 DARK HERO", "Rev 1.xx", "240718492019482",
    "American Megatrends Inc.", "1503", "08/10/2024", 7, "FALCON", "TALON   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900K", "LGA1700",
    "NVIDIA GeForce RTX 4090", 0x10DE, 0x2684, "Samsung SSD 990 PRO 4TB",
    "F0:2F:74", "FNWDDDDDDDD", "https://www.falcon-nw.com/support", "FALCON-TALON", 15, 3)

add("maingear-mg1", "MAINGEAR MG-1 Ultimate", "MAINGEAR", "Desktop",
    "MAINGEAR", "MG-1", "1.0", "MG-1", "MG1-ULT-24", "MG240618492",
    "Micro-Star International Co., Ltd.", "MPG Z790 CARBON WIFI (MS-7D89)", "1.0", "MG240618492",
    "American Megatrends International, LLC.", "1.D0", "08/12/2024", 7, "MAINGR", "MG1     ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900K", "LGA1700",
    "NVIDIA GeForce RTX 4090", 0x10DE, 0x2684, "Samsung SSD 990 PRO 2TB",
    "D8:CB:8A", "MGDDDDDDDDD", "https://help.maingear.com", "MAINGEAR-MG1", 1, 13)

# =========================================================================
# 26. REGIONAL, CLASSIC & ADDITIONAL OEMS
# (Gateway, Packard Bell, Compaq, eMachines, NEC, Sharp, Mouse Computer,
#  Realme, Infinix, Tecno, Inspur, Sapphire, Maxsun)
# =========================================================================
add("gateway-creator-15", "Gateway Creator Series 15", "Gateway", "Laptop",
    "Gateway", "GWTN156-3", "1.0", "Creator Series", "GWTN156-3BK", "GW2308194820",
    "Gateway", "GK5NP5O", "1.0", "GW2308194820",
    "American Megatrends Inc.", "N.1.15", "06/10/2023", 10, "GATEWY", "CREATOR ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i5-12450H", "BGA1744",
    "NVIDIA GeForce RTX 3050 Laptop GPU", 0x10DE, 0x25A2, "WD PC SN530 SDBPNPZ-512G",
    "00:0B:DB", "GWDDDDDDDDDD", "https://www.gatewayusa.com/support", "GATEWAY-15", 1, 15)

add("packard-bell-easynote", "Packard Bell EasyNote TE69", "Packard Bell", "Laptop",
    "Packard Bell", "EasyNote TE69KB", "V2.14", "EasyNote", "NXC2CEK001", "NXC2CEK00134201849",
    "Packard Bell", "EG50_KB", "V2.14", "NBC2C1100134201849",
    "Insyde Corp.", "V2.14", "04/18/2018", 10, "PKRDBL", "ACRPRDCT",
    "Intel(R) Corporation", "Intel(R) Core(TM) i5-8250U CPU @ 1.60GHz", "U3E1",
    "Intel(R) UHD Graphics 620", 0x8086, 0x5917, "WDC WD10SPZX-21Z10T0",
    "00:26:2D", "NXC2CDDDDDDDDDD", "https://www.packardbell.com", "PBELL-TE69", 2, 14)

add("compaq-presario-cq58", "Compaq Presario CQ58", "Compaq", "Laptop",
    "Hewlett-Packard", "Compaq Presario CQ58 Notebook PC", "088B110000305910000620100", "103C_5335KV G=N L=CON B=CPQ S=PRE", "B8K42UA#ABA", "5CB2410K9M",
    "Hewlett-Packard", "1858", "52.24", "PCUQF00WBH2410",
    "Insyde", "F.39", "07/14/2016", 10, "HPQOEM", "SLIC-MPC",
    "Intel(R) Corporation", "Intel(R) Core(TM) i3-3110M CPU @ 2.40GHz", "rPGA988B",
    "Intel(R) HD Graphics 4000", 0x8086, 0x0166, "ST500LM012 HN-M500MBB",
    "00:08:02", "5CBDDDDAAA", "https://support.hp.com", "COMPAQ-CQ58", 1, 39)

add("emachines-e732", "eMachines E732", "eMachines", "Laptop",
    "eMachines", "eMachines E732", "V1.10", "eMachines", "LX.NCF02.018", "LXNCF0201812404829",
    "eMachines", "HM55_CP", "V1.10", "LXNCF0201812404829",
    "INSYDE", "V1.10", "03/15/2012", 10, "EMACHN", "ACRPRDCT",
    "Intel(R) Corporation", "Intel(R) Core(TM) i5-480M CPU @ 2.67GHz", "rPGA988A",
    "Intel(R) HD Graphics", 0x8086, 0x0046, "WDC WD5000BEVT-22A0RT0",
    "00:26:9E", "LXNCFDDDDDDDDDD", "https://www.acer.com/support", "EMACHINES-E732", 1, 10)

add("nec-lavie-n15", "NEC LAVIE N15 (PC-N1575)", "NEC", "Laptop",
    "NEC", "PC-N1575GAW", "1.0", "LAVIE", "PC-N1575GAW", "42018492A",
    "NEC", "LNVNB161216", "SDK0T76463 WIN", "42018492A",
    "NEC", "961A1200", "06/20/2024", 10, "NEC   ", "LAVIE   ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-1355U", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0xA7A1, "KIOXIA KBG50ZNS512G",
    "00:00:4C", "42DDDDDDL", "https://support.nec-lavie.jp", "NEC-LAVIEN15", 1, 20)

add("sharp-dynabook-g8", "Sharp Dynabook G8", "Sharp", "Laptop",
    "Dynabook Inc.", "dynabook G8/W", "P1G8WPBL", "dynabook G", "P1G8WPBL", "4G194827H",
    "Dynabook Inc.", "G8W-001", "1.00", "4G194827H",
    "Dynabook Inc.", "Version 1.30", "07/04/2024", 10, "SHARP ", "DYNABOOK",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-1360P", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0xA7A0, "KIOXIA KBG50ZNS512G",
    "08:00:1F", "4GDDDDDDL", "https://dynabook.com/assistpc", "SHARP-G8", 1, 30)

add("mouse-computer-daiv-z6", "Mouse Computer DAIV Z6", "Mouse Computer", "Workstation",
    "MouseComputer", "DAIV Z6-I7G60SR-A", "1.0", "DAIV", "DAIVZ6I7G60SRA", "U104928174",
    "MouseComputer", "DAIV Z6", "1.0", "U104928174",
    "American Megatrends International, LLC.", "N.1.11M02", "07/11/2024", 10, "MOUSE ", "DAIVZ6  ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-13700H", "BGA1744",
    "NVIDIA GeForce RTX 4060 Laptop GPU", 0x10DE, 0x28E0, "Samsung SSD 980 PRO 1TB",
    "00:E0:4C", "U1DDDDDDDD", "https://www.mouse-jp.co.jp/support", "MOUSE-DAIVZ6", 1, 11)

add("realme-book-prime", "realme Book Prime", "Realme", "Laptop",
    "realme", "RMNB1002", "1.0", "realme Book", "RMNB1002-16-512", "RM2341829401",
    "realme", "CloudBook", "V1.0", "RM2341829401",
    "INSYDE Corp.", "1.09", "05/12/2023", 10, "REALME", "RMBOOK  ",
    "Intel(R) Corporation", "11th Gen Intel(R) Core(TM) i5-11320H", "BGA1449",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0x9A49, "SAMSUNG MZVLQ512HBLU-00B00",
    "48:2C:A0", "RMDDDDDDDDDD", "https://www.realme.com/support", "REALME-BOOK", 1, 9)

add("infinix-inbook-x3", "Infinix INBook X3 Slim", "Infinix", "Laptop",
    "Infinix", "XL422", "1.0", "INBook", "XL422-I7-16-512", "INF240318492",
    "Infinix", "XL422", "1.0", "INF240318492",
    "American Megatrends International, LLC.", "XL422_V1.05", "04/28/2024", 10, "INFINX", "INBOOK  ",
    "Intel(R) Corporation", "12th Gen Intel(R) Core(TM) i7-1255U", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0x46A8, "YMTC PC300 512GB",
    "00:E0:4C", "INFDDDDDDDDD", "https://www.infinixmobility.com", "INFINIX-X3", 1, 5)

add("tecno-megabook-t1", "TECNO MEGABOOK T1", "Tecno", "Laptop",
    "TECNO", "MEGABOOK T1 14", "1.0", "MEGABOOK", "T14AA", "TEC240419482",
    "TECNO", "T14AA", "1.0", "TEC240419482",
    "American Megatrends International, LLC.", "T14AA_1.06", "06/02/2024", 10, "TECNO ", "MEGABOOK",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 5 7430U with Radeon Graphics", "FP6",
    "AMD Radeon(TM) Graphics", 0x1002, 0x15E7, "Lexar SSD NM620 512GB",
    "00:E0:4C", "TECDDDDDDDDD", "https://www.tecno-mobile.com", "TECNO-T1", 1, 6)

add("inspur-nf5280m7", "Inspur NF5280M7 Server", "Inspur", "Server",
    "Inspur", "NF5280M7", "01", "NF5280", "NF5280M7", "218492014",
    "Inspur", "YZMB-01552-104", "01", "IN2406184920",
    "Inspur", "06.03.02", "07/19/2024", 23, "INSPUR", "NF5280M7",
    "Intel(R) Corporation", "Intel(R) Xeon(R) Gold 6430", "LGA4677",
    "ASPEED Graphics Family", 0x1A03, 0x2000, "Inspur PM8222-8i",
    "6C:92:BF", "21DDDDDDD", "https://en.inspur.com", "INSPUR-NF5280", 6, 3)

add("sapphire-nitro-b650i", "SAPPHIRE NITRO+ B650I WiFi", "Sapphire", "Motherboard",
    "SAPPHIRE Technology Limited", "NITRO+ B650I WIFI", "1.0", "NITRO+", "52123-01", "SP2405194820",
    "SAPPHIRE Technology Limited", "NITRO+ B650I WIFI", "1.0", "SP2405194820",
    "American Megatrends International, LLC.", "1.07", "07/20/2024", 3, "SAPPHR", "NITROB65",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 7800X3D 8-Core Processor", "AM5",
    "AMD Radeon RX 7900 XTX", 0x1002, 0x744C, "WD_BLACK SN850X 2000GB",
    "00:E0:4C", "SPDDDDDDDDDD", "https://www.sapphiretech.com", "SAPPHIRE-B650I", 1, 7)

add("maxsun-z790-terminator", "MAXSUN MS-Terminator Z790M D5", "Maxsun", "Motherboard",
    "MAXSUN", "MS-Terminator Z790M D5", "1.0", "Terminator", "MS-Z790M-D5", "MX2404182940",
    "MAXSUN", "MS-Terminator Z790M D5", "1.0", "MX2404182940",
    "American Megatrends International, LLC.", "H3.4G", "07/14/2024", 3, "MAXSUN", "TERMN790",
    "Intel(R) Corporation", "Intel(R) Core(TM) i7-14700K", "LGA1700",
    "NVIDIA GeForce RTX 4070 Ti SUPER", 0x10DE, 0x2705, "Samsung SSD 990 PRO 1TB",
    "00:E0:4C", "MXDDDDDDDDDD", "https://www.maxsun.com", "MAXSUN-Z790M", 3, 4)

# =========================================================================
# 27. ADDITIONAL GLOBAL OEMS, SILICON REFERENCE & ENTERPRISE VENDORS
# =========================================================================
add("google-pixelbook-go", "Google Pixelbook Go", "Google", "Laptop",
    "Google", "Atlas", "rev3", "Google_Atlas", "sku1", "9A0482917462",
    "Google", "Atlas", "rev3", "9A0482917462",
    "coreboot", "Google_Atlas.11827.143.0", "06/18/2024", 10, "GOOGLE", "ATLAS   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i7-8500Y CPU @ 1.50GHz", "BGA1515",
    "Intel(R) UHD Graphics 615", 0x8086, 0x591C, "SAMSUNG MZVLW256HEHP",
    "F4:F5:D8", "9ADDDDDDDDDD", "https://support.google.com/pixelbook", "PIXELBOOK-GO", 1, 0)

add("qualcomm-snapdragon-devkit", "Qualcomm Snapdragon Dev Kit for Windows", "Qualcomm", "Mini-PC",
    "Qualcomm Technologies, Inc.", "Snapdragon Dev Kit for Windows", "1.0", "Snapdragon X Elite", "QDK-X1E-84-100", "QDK2406184920",
    "Qualcomm Technologies, Inc.", "CRD-X1E-84", "1.0", "QDK2406184920",
    "Qualcomm Technologies, Inc.", "1.04.240718", "07/18/2024", 3, "QCOM  ", "QCOMEDK2",
    "Qualcomm Technologies Inc", "Snapdragon(R) X Elite - X1E84100 - Qualcomm(R) Oryon(TM) CPU", "BGA",
    "Qualcomm(R) Adreno(TM) X1-85 GPU", 0x5143, 0x0C36, "KIOXIA KBG50ZNS512G",
    "00:03:7F", "QDKDDDDDDDDDD", "https://www.qualcomm.com/support", "QCOM-DEVKIT", 1, 4)

add("nvidia-dgx-station", "NVIDIA DGX Station A100", "NVIDIA", "Workstation",
    "NVIDIA", "DGX Station A100 920-23487-2531-000", "A0", "DGX Station", "920-23487-2531-000", "1652421004829",
    "NVIDIA", "DGX Station A100", "A0", "1652421004829",
    "American Megatrends Inc.", "0.32", "07/02/2024", 7, "NVIDIA", "DGXSTN  ",
    "Advanced Micro Devices, Inc.", "AMD EPYC 7742 64-Core Processor", "SP3",
    "NVIDIA A100-SXM4-80GB", 0x10DE, 0x20B2, "Micron 7450 MAX 6.4TB",
    "00:04:4B", "165DDDDDDDDDD", "https://enterprise-support.nvidia.com", "NVIDIA-DGX", 0, 32)

add("amd-reference-am5", "AMD Reference Platform (Raphael AM5)", "AMD", "Desktop",
    "AMD", "BirmanPlus-PHX", "1.0", "Ryzen", "AMD-AM5-REF", "AMD2407194820",
    "AMD", "BirmanPlus-PHX", "1.0", "AMD2407194820",
    "American Megatrends International, LLC.", "RPH1008C", "08/01/2024", 3, "AMD   ", "AGESA   ",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 9 9950X 16-Core Processor", "AM5",
    "AMD Radeon RX 7900 XTX", 0x1002, 0x744C, "WD_BLACK SN850X 2000GB",
    "00:00:1A", "AMDDDDDDDDDDD", "https://www.amd.com/en/support", "AMD-AM5REF", 1, 8)

add("shuttle-xpc-sh610r4", "Shuttle XPC Cube SH610R4", "Shuttle", "Mini-PC",
    "Shuttle Inc.", "SH610R4", "1.0", "XPC Cube", "SH610R4", "SH2405194820",
    "Shuttle Inc.", "FH610", "1.0", "SH2405194820",
    "American Megatrends International, LLC.", "1.09", "06/28/2024", 3, "SHUTTL", "FH610   ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-13700", "LGA1700",
    "Intel(R) UHD Graphics 770", 0x8086, 0xA780, "Crucial P3 Plus 1TB",
    "00:30:1B", "SHDDDDDDDDDD", "https://www.shuttle.eu/support", "SHUTTLE-XPC", 1, 9)

add("foxconn-nt-a3800", "Foxconn Desktop Platform", "Foxconn", "Desktop",
    "Foxconn", "H610M-S", "1.0", "Foxconn", "FX-H610M", "FX2404182940",
    "Foxconn", "H610M-S", "1.0", "FX2404182940",
    "American Megatrends International, LLC.", "F12", "06/14/2024", 3, "FOXCON", "H610MS  ",
    "Intel(R) Corporation", "12th Gen Intel(R) Core(TM) i5-12400", "LGA1700",
    "Intel(R) UHD Graphics 730", 0x8086, 0x4692, "Kingston NV2 1TB",
    "00:25:56", "FXDDDDDDDDDD", "https://www.foxconn.com", "FOXCONN-PC", 1, 12)

add("ecs-liva-z5", "ECS LIVA Z5 Plus Mini PC", "ECS", "Mini-PC",
    "ECS", "LIVA Z5 Plus", "1.0", "LIVA", "LIVA-Z5-PLUS", "EC2406184920",
    "ECS", "LIVA Z5 Plus", "1.0", "EC2406184920",
    "American Megatrends International, LLC.", "5.27", "07/12/2024", 4, "ECS   ", "LIVAZ5  ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i5-1335U", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0xA7A1, "Kingston NV2 500GB",
    "00:21:97", "ECDDDDDDDDDD", "https://www.ecs.com.tw", "ECS-LIVAZ5", 5, 27)

add("wortmann-terra-mobile", "WORTMANN TERRA MOBILE 1570", "Wortmann TERRA", "Laptop",
    "WORTMANN_AG", "TERRA MOBILE 1570", "1.0", "TERRA MOBILE", "1220780", "R482910482",
    "WORTMANN_AG", "NP50RNJ", "1.0", "R482910482",
    "INSYDE Corp.", "1.07.06TW", "07/19/2024", 10, "WORTMN", "TERRA   ",
    "Intel(R) Corporation", "13th Gen Intel(R) Core(TM) i7-13700H", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0xA7A0, "Samsung SSD 980 PRO 1TB",
    "00:E0:4C", "RDDDDDDDDD", "https://www.wortmann.de", "TERRA-1570", 1, 7)

add("tongfang-gm6px0x", "TongFang GM6PX0X", "TongFang", "Laptop",
    "Standard", "GM6PX0X", "Standard", "TongFang", "GM6PX0X", "TF2405194820",
    "NB02", "GM6PX0X", "Standard", "TF2405194820",
    "American Megatrends International, LLC.", "N.1.10TF04", "07/08/2024", 10, "TNGFNG", "GM6PX0X ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4080 Laptop GPU", 0x10DE, 0x27A0, "Samsung SSD 990 PRO 2TB",
    "80:FA:5B", "TFDDDDDDDDDD", "https://www.tongfangpc.com", "TONGFANG-GM6", 1, 10)

add("mechrevo-kuangshi-16", "MECHREVO Kuangshi 16 Super", "Mechrevo", "Laptop",
    "MECHREVO", "Kuangshi 16 Super", "1.0", "Kuangshi", "MR-KS16S", "MR2406184920",
    "MECHREVO", "GM6IX9N", "1.0", "MR2406184920",
    "American Megatrends International, LLC.", "N.1.12MRO06", "08/01/2024", 10, "MECHRV", "KUANGSHI",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4090 Laptop GPU", 0x10DE, 0x2757, "YMTC PC411 2TB",
    "00:E0:4C", "MRDDDDDDDDDD", "https://www.mechrevo.com", "MECHREVO-16", 1, 12)

add("thunderobot-zero-2024", "ThundeRobot ZERO 2024", "ThundeRobot", "Laptop",
    "ThundeRobot", "ZERO 2024", "1.0", "ZERO", "TR-ZERO-24", "TR2405194820",
    "ThundeRobot", "ZERO-24", "1.0", "TR2405194820",
    "INSYDE Corp.", "1.07.08T", "07/20/2024", 10, "THUNDR", "ZERO2024",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4080 Laptop GPU", 0x10DE, 0x27A0, "Samsung SSD 990 PRO 1TB",
    "00:E0:4C", "TRDDDDDDDDDD", "https://www.thunderobot.com", "THUNDEROBOT", 1, 7)

add("hasee-tx9", "Hasee Shenzhou TX9", "Hasee", "Laptop",
    "Hasee Computer", "TX9-CU5DA", "1.0", "ZhanShen", "TX9-CU5DA", "HS2404182940",
    "Hasee Computer", "NH5x_7xD", "1.0", "HS2404182940",
    "INSYDE Corp.", "1.07.06H", "06/18/2024", 10, "HASEE ", "ZHANSHEN",
    "Intel(R) Corporation", "Intel(R) Core(TM) i7-14700HX", "BGA1964",
    "NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 0x2860, "YMTC PC300 1TB",
    "00:E0:4C", "HSDDDDDDDDDD", "https://www.hasee.com", "HASEE-TX9", 1, 7)

add("machenike-dawn-16-pro", "Machenike Dawn 16 Pro", "Machenike", "Laptop",
    "MACHENIKE", "L16P", "1.0", "Dawn", "L16P-14900HX", "MK2406184920",
    "MACHENIKE", "L16P", "1.0", "MK2406184920",
    "INSYDE Corp.", "1.07.05M", "07/10/2024", 10, "MCHNIK", "DAWN16P ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i9-14900HX", "BGA1964",
    "NVIDIA GeForce RTX 4070 Laptop GPU", 0x10DE, 0x2860, "Kingston NV2 1TB",
    "00:E0:4C", "MKDDDDDDDDDD", "https://www.machenike.com", "MACHENIKE-16", 1, 7)

add("nokia-purebook-pro", "Nokia PureBook Pro 15.6", "Nokia", "Laptop",
    "OFF Global", "Nokia PureBook Pro 15.6", "1.0", "PureBook", "NKi512TL85S", "NK2341829401",
    "OFF Global", "PureBook Pro", "1.0", "NK2341829401",
    "American Megatrends International, LLC.", "1.06", "05/12/2023", 10, "NOKIA ", "PUREBOOK",
    "Intel(R) Corporation", "12th Gen Intel(R) Core(TM) i3-1220P", "BGA1744",
    "Intel(R) UHD Graphics", 0x8086, 0x46A3, "Kingston NV2 512GB",
    "00:E0:4C", "NKDDDDDDDDDD", "https://www.nokia.com", "NOKIA-PBOOK", 1, 6)

add("positivo-vision-r15", "Positivo Vision R15", "Positivo", "Laptop",
    "Positivo Tecnologia SA", "Vision R15", "1.0", "Vision", "3002948", "4A2405194820",
    "Positivo Tecnologia SA", "N15ZP7", "1.0", "4A2405194820",
    "American Megatrends International, LLC.", "1.08.X", "06/24/2024", 10, "POSTVO", "VISION15",
    "Advanced Micro Devices, Inc.", "AMD Ryzen 7 5700U with Radeon Graphics", "FP6",
    "AMD Radeon(TM) Graphics", 0x1002, 0x164C, "Kingston NV2 512GB",
    "00:E0:4C", "4ADDDDDDDDDD", "https://www.meupositivo.com.br", "POSITIVO-R15", 1, 8)

add("oracle-server-x9-2", "Oracle Server X9-2", "Oracle / Sun", "Server",
    "Oracle Corporation", "ORACLE SERVER X9-2", "1.0", "Oracle Server", "7604281", "2418XC4092",
    "Oracle Corporation", "ASM,MOTHERBOARD,1U", "1.0", "4892014829",
    "American Megatrends Inc.", "63020400", "07/16/2024", 23, "ORACLE", "X9-2    ",
    "Intel(R) Corporation", "Intel(R) Xeon(R) Platinum 8358 CPU @ 2.60GHz", "LGA4189",
    "ASPEED Graphics Family", 0x1A03, 0x2000, "Oracle NVMe 6.4TB",
    "00:10:E0", "24DDXCDDDD", "https://support.oracle.com", "ORACLE-X9-2", 63, 2)

add("benq-joybook-s42", "BenQ Joybook S42", "BenQ", "Laptop",
    "BenQ", "Joybook S42", "1.0", "Joybook", "S42-LE08", "9H04829174",
    "BenQ", "S42", "1.0", "9H04829174",
    "Phoenix Technologies LTD", "1.14", "05/10/2010", 10, "BENQ  ", "JOYBOOK ",
    "Intel(R) Corporation", "Intel(R) Core(TM)2 Duo CPU P8600 @ 2.40GHz", "Socket P",
    "NVIDIA GeForce 9600M GT", 0x10DE, 0x0649, "WDC WD3200BEVT",
    "00:03:9D", "9HDDDDDDDD", "https://www.benq.com/support", "BENQ-S42", 1, 14)

add("haier-book-15", "Haier Boyue G42", "Haier", "Laptop",
    "Haier", "Boyue G42", "1.0", "Boyue", "HR-G42", "HR2403184920",
    "Haier", "G42", "1.0", "HR2403184920",
    "INSYDE Corp.", "1.05", "05/18/2024", 10, "HAIER ", "BOYUE   ",
    "Intel(R) Corporation", "12th Gen Intel(R) Core(TM) i5-1240P", "BGA1744",
    "Intel(R) Iris(R) Xe Graphics", 0x8086, 0x46A6, "YMTC PC300 512GB",
    "00:E0:4C", "HRDDDDDDDDDD", "https://www.haier.com", "HAIER-G42", 1, 5)

# =========================================================================
# 28. ANTI-VM BARE-METAL STEALTH PRESETS (Generic / Clean OEM profiles)
# =========================================================================
add("stealth-baremetal-desktop", "Anti-VM Bare-Metal Stealth Desktop (ASUS Z790)", "Bare-Metal Stealth", "Desktop",
    "ASUS", "System Product Name", "System Version", "Desktop", "SKU", "240819482710394",
    "ASUSTeK COMPUTER INC.", "PRIME Z790-A WIFI", "Rev 1.xx", "240819482710394",
    "American Megatrends Inc.", "1663", "08/08/2024", 3, "ALASKA", "A M I   ",
    "Intel(R) Corporation", "Intel(R) Core(TM) i7-14700K", "LGA1700",
    "NVIDIA GeForce RTX 4070 SUPER", 0x10DE, 0x2783, "Samsung SSD 990 PRO 1TB",
    "2C:FD:A1", "DDDDDDDDDDDDDDD", "https://www.asus.com/support", "DESKTOP-BM84K", 16, 63)

add("stealth-baremetal-laptop", "Anti-VM Bare-Metal Stealth Laptop (ThinkPad X1)", "Bare-Metal Stealth", "Laptop",
    "LENOVO", "21KC001WUS", "ThinkPad X1 Carbon Gen 12", "ThinkPad X1 Carbon Gen 12", "LENOVO_MT_21KC_BU_Think_FM_ThinkPad X1 Carbon Gen 12", "PF4R8K2M",
    "LENOVO", "21KC001WUS", "SDK0T76463 WIN", "L1HF41B00XY",
    "LENOVO", "N3YET68W (1.33 )", "08/22/2024", 10, "LENOVO", "TP-N3Y ",
    "Intel(R) Corporation", "Intel(R) Core(TM) Ultra 7 155H", "BGA2049",
    "Intel(R) Arc(TM) Graphics", 0x8086, 0x7D55, "SAMSUNG MZVL21T0HCLR-00BL7",
    "28:D2:44", "PFAAAAAA", "https://pcsupport.lenovo.com", "LAPTOP-TP92X", 1, 33)

catalog = {
    "abi": 2,
    "note": "StarHide v2.0 Device & Manufacturer Spoofing Catalog. Covers all major PC, laptop, workstation, server, motherboard, handheld, mini-PC, tablet, and rugged manufacturers with authentic SMBIOS Type 0/1/2/3/4, ACPI OEMID, Registry BIOS/OEM, WMI, GPU, Disk, and IEEE MAC OUI data.",
    "globalDevice": None,
    "devices": DEVICES,
}

out_path = "/home/antigravity/StarHide/config/devices.json"
with open(out_path, "w", encoding="utf-8") as f:
    json.dump(catalog, f, indent=2)
    f.write("\n")

mfgs = sorted({d["manufacturer"] for d in DEVICES.values()})
print(f"Generated {len(DEVICES)} device profiles across {len(mfgs)} manufacturers -> {out_path}")
print("Manufacturers:", ", ".join(mfgs))
