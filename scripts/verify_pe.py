#!/usr/bin/env python3
"""Verify all compiled StarHide PE binaries (arch, zero MinGW runtime imports, SHA256)."""
import hashlib
import os
import struct
import subprocess
import sys

DIST = "/home/antigravity/StarHide/dist/StarHide-2.1.0"
EXPECTED_ARCH = {
    "StarHide.exe": 0x8664,
    "spoofrun.exe": 0x8664,
    "spoofrunw.exe": 0x8664,
    "spoofctl.exe": 0x8664,
    "spoofsvc.exe": 0x8664,
    "spoofinject.exe": 0x8664,
    "spoofer64.dll": 0x8664,
    "probever.exe": 0x8664,
    "spoofrun32.exe": 0x014C,
    "spoofinject32.exe": 0x014C,
    "spoofer32.dll": 0x014C,
    "probever32.exe": 0x014C,
}
FORBIDDEN_IMPORTS = ("libstdc++", "libgcc", "libwinpthread")

errors = 0
for name, want_mach in sorted(EXPECTED_ARCH.items()):
    path = os.path.join(DIST, name)
    if not os.path.exists(path):
        print(f"MISSING: {name}")
        errors += 1
        continue
    data = open(path, "rb").read()
    assert data[:2] == b"MZ", f"{name}: bad MZ"
    lfanew = struct.unpack_from("<I", data, 0x3C)[0]
    assert data[lfanew:lfanew+4] == b"PE\x00\x00", f"{name}: bad PE"
    mach = struct.unpack_from("<H", data, lfanew + 4)[0]
    arch_str = "x64" if mach == 0x8664 else ("x86" if mach == 0x014C else hex(mach))
    if mach != want_mach:
        print(f"ARCH MISMATCH: {name} got {arch_str}")
        errors += 1
    objdump = "x86_64-w64-mingw32-objdump" if mach == 0x8664 else "i686-w64-mingw32-objdump"
    out = subprocess.check_output([objdump, "-p", path], text=True, errors="ignore")
    dlls = [line.split("DLL Name:")[1].strip() for line in out.splitlines() if "DLL Name:" in line]
    bad = [d for d in dlls if any(f in d.lower() for f in FORBIDDEN_IMPORTS)]
    if bad:
        print(f"RUNTIME DEP ERROR: {name} imports {bad}")
        errors += 1
    h = hashlib.sha256(data).hexdigest()[:16]
    print(f"OK  {name:18s} {arch_str}  {len(data):9d} bytes  sha256={h}...  imports={','.join(dlls)}")

sys.exit(errors)
