#!/usr/bin/env bash
set -euo pipefail

ROOT="/home/antigravity/StarHide"
DIST="$ROOT/dist/StarHide-2.1.0"
WPREFIX="/home/antigravity/.wine_starhide_ft"
rm -rf "$WPREFIX"

PASS=0
FAIL=0

ok()   { echo "  [PASS] $1"; PASS=$((PASS+1)); }
fail() { echo "  [FAIL] $1"; FAIL=$((FAIL+1)); }

assert_contains() {
    local hay="$1" needle="$2" label="$3"
    if printf '%s' "$hay" | grep -Fq "$needle"; then
        ok "$label"
    else
        fail "$label (missing: '$needle')"
        echo "    --- output snippet ---"
        printf '%s\n' "$hay" | head -n 25 | sed 's/^/    /'
    fi
}

assert_not_contains() {
    local hay="$1" needle="$2" label="$3"
    if printf '%s' "$hay" | grep -Fq "$needle"; then
        fail "$label (unexpected: '$needle')"
    else
        ok "$label"
    fi
}

run_wine() {
    WINEDEBUG=-all WINEARCH=win64 WINEPREFIX="$WPREFIX" wine "$@" 2>/dev/null | tr -d '\r'
}

echo "================================================================"
echo "  StarHide v2.1.0 — End-to-End Functional Test Suite"
echo "================================================================"

echo ""
echo "[1/9] Core C++ Unit Tests & PE Binary Integrity"
if (cd "$ROOT" && make -s test >/dev/null && python3 scripts/verify_pe.py >/dev/null); then
    ok "Core unit tests (127 OS + 130 devices SMBIOS/ACPI/perm) & all 12 PE binaries verified"
else
    fail "Core unit tests or PE verification failed"
fi

echo ""
echo "[2/9] CLI Discovery & --json Machine-Readable Output"
ST_JSON=$(run_wine "$DIST/spoofctl.exe" --json status)
if python3 -c '
import json, sys
d = json.loads(sys.argv[1])
assert d["osProfiles"] == 127, d
assert d["deviceProfiles"] == 130, d
assert d["manufacturers"] == 84, d
assert d["killSwitch"] is False, d
' "$ST_JSON"; then
    ok "spoofctl --json status valid (127 OS, 130 devices, 84 manufacturers)"
else
    fail "spoofctl --json status invalid: $ST_JSON"
fi

MFG_JSON=$(run_wine "$DIST/spoofctl.exe" --json manufacturers)
if python3 -c 'import json,sys; d=json.loads(sys.argv[1]); assert len(d)==84' "$MFG_JSON"; then
    ok "spoofctl --json manufacturers returns all 84 manufacturers"
else
    fail "spoofctl --json manufacturers count mismatch"
fi

DEV_JSON=$(run_wine "$DIST/spoofctl.exe" --json devices apple)
if python3 -c 'import json,sys; d=json.loads(sys.argv[1]); assert len(d)>=4 and all(x["manufacturer"]=="Apple" for x in d)' "$DEV_JSON"; then
    ok "spoofctl --json devices apple filter works"
else
    fail "spoofctl --json devices apple failed"
fi

echo ""
echo "[3/9] Live OS Version & Edition Spoofing (spoofrun + spoofer64.dll + probever)"
for spec in \
    "winxp-sp3|os.version=5.1.2600|os.productName=Microsoft Windows XP|os.displayVersion=SP3" \
    "win7-sp1-pro|os.version=6.1.7601|os.productName=Windows 7 Professional|os.edition=Professional" \
    "win11-24h2-pro|os.version=10.0.26100|os.displayVersion=24H2|os.edition=Professional" \
    "srv2022-dc|os.version=10.0.20348|os.productName=Windows Server 2022 Datacenter|os.edition=ServerDatacenter"
do
    IFS='|' read -r pid exp0 exp1 exp2 <<< "$spec"
    OUT=$(run_wine "$DIST/spoofrun.exe" --profile "$pid" -- "$DIST/probever.exe" --kv)
    assert_contains "$OUT" "$exp0" "OS spoof $pid -> $exp0 (RtlGetVersion)"
    assert_contains "$OUT" "$exp1" "OS spoof $pid -> $exp1"
    assert_contains "$OUT" "$exp2" "OS spoof $pid -> $exp2"
done

echo ""
echo "[4/9] Live All-Manufacturers Device Spoofing (SMBIOS + Registry + CPU + MAC OUI)"
for spec in \
    "dell-xps-13-9340|device.smbios.manufacturer=Dell Inc.|device.smbios.product=XPS 13 9340|device.reg.board=0H2F9V|device.mac=D4:BE:D9:" \
    "apple-macbook-pro-16-1|device.smbios.manufacturer=Apple Inc.|device.smbios.product=MacBookPro16,1|device.reg.board=Mac-E1008331FDC96864|device.mac=A4:83:E7:" \
    "lenovo-thinkpad-x1-carbon-g12|device.smbios.manufacturer=LENOVO|device.smbios.product=21KC001WUS|device.reg.bios=N3YET68W|device.mac=28:D2:44:" \
    "asus-rog-ally-x|device.smbios.manufacturer=ASUSTeK COMPUTER INC.|device.smbios.product=ROG Ally X|device.reg.cpu=AMD Ryzen Z1 Extreme|device.mac=D4:5D:64:" \
    "valve-steam-deck-oled|device.smbios.manufacturer=Valve|device.smbios.product=Galileo|device.reg.bios=F7G0112|device.mac=C4:6E:1F:" \
    "stealth-baremetal-desktop|device.smbios.manufacturer=ASUS|device.reg.board=PRIME Z790-A WIFI|device.reg.cpu=Intel(R) Core(TM) i7-14700K|device.mac=2C:FD:A1:"
do
    IFS='|' read -r did e1 e2 e3 e4 <<< "$spec"
    OUT=$(run_wine "$DIST/spoofrun.exe" --device "$did" -- "$DIST/probever.exe" --kv)
    assert_contains "$OUT" "$e1" "Device $did -> $e1"
    assert_contains "$OUT" "$e2" "Device $did -> $e2"
    assert_contains "$OUT" "$e3" "Device $did -> $e3"
    assert_contains "$OUT" "$e4" "Device $did -> $e4"
done

echo ""
echo "[5/9] Combined OS + Device Spoofing & Serial/UUID Randomization"
R1=$(run_wine "$DIST/spoofrun.exe" --profile win10-22h2-pro --device hp-elitebook-840-g11 --randomize-serials -- "$DIST/probever.exe" --kv)
sleep 1
R2=$(run_wine "$DIST/spoofrun.exe" --profile win10-22h2-pro --device hp-elitebook-840-g11 --randomize-serials -- "$DIST/probever.exe" --kv)
assert_contains "$R1" "os.displayVersion=22H2" "Combined OS+Device -> OS 22H2"
assert_contains "$R1" "device.smbios.manufacturer=HP" "Combined OS+Device -> HP SMBIOS"
assert_contains "$R1" "device.mac=3C:D9:2B:" "Combined OS+Device -> HP IEEE MAC OUI"
SN1=$(printf '%s\n' "$R1" | grep '^device.smbios.serial=' | cut -d= -f2)
SN2=$(printf '%s\n' "$R2" | grep '^device.smbios.serial=' | cut -d= -f2)
UUID1=$(printf '%s\n' "$R1" | grep '^device.smbios.uuid=' | cut -d= -f2)
UUID2=$(printf '%s\n' "$R2" | grep '^device.smbios.uuid=' | cut -d= -f2)
if [ -n "$SN1" ] && [ "$SN1" != "$SN2" ] && [ "$UUID1" != "$UUID2" ]; then
    ok "Randomize Serials & UUID produced unique IDs (SN1=$SN1 != SN2=$SN2)"
else
    fail "Randomize Serials & UUID did not vary (SN1=$SN1 SN2=$SN2)"
fi

echo ""
echo "[6/9] Global Config & Per-App Rule Resolution"
run_wine "$DIST/spoofctl.exe" --no-color global win10-22h2-pro >/dev/null
run_wine "$DIST/spoofctl.exe" --no-color device dell-xps-13-9340 >/dev/null
run_wine "$DIST/spoofctl.exe" --no-color app add '*\probever.exe' win7-sp1-pro razer-blade-16-2024 >/dev/null
CHK=$(run_wine "$DIST/spoofctl.exe" --no-color check 'C:\Tools\probever.exe')
assert_contains "$CHK" "OS     : win7-sp1-pro" "Per-app rule wins over global OS"
assert_contains "$CHK" "Device : razer-blade-16-2024" "Per-app rule wins over global Device"
PRB=$(run_wine "$DIST/spoofrun.exe" -- "$DIST/probever.exe" --kv)
assert_contains "$PRB" "device.smbios.manufacturer=Razer" "Live spoofrun auto-resolves per-app Razer profile"
assert_contains "$PRB" "os.productName=Windows 7 Professional" "Live spoofrun auto-resolves per-app Win7 OS"

echo ""
echo "[7/9] Emergency Kill Switch (%ProgramData%\\Spoof\\DISABLE)"
run_wine "$DIST/spoofctl.exe" --no-color kill on >/dev/null
KS_OUT=$(run_wine "$DIST/spoofrun.exe" --profile winxp-sp3 --device apple-macbook-pro-16-1 -- "$DIST/probever.exe" --kv)
assert_not_contains "$KS_OUT" "device.smbios.manufacturer=Apple Inc." "Kill switch ON cleanly bypasses device hooks"
assert_not_contains "$KS_OUT" "os.productName=Microsoft Windows XP" "Kill switch ON cleanly bypasses OS hooks"
run_wine "$DIST/spoofctl.exe" --no-color kill off >/dev/null
KS_OFF=$(run_wine "$DIST/spoofrun.exe" --profile winxp-sp3 --device apple-macbook-pro-16-1 -- "$DIST/probever.exe" --kv)
assert_contains "$KS_OFF" "device.smbios.manufacturer=Apple Inc." "Kill switch OFF resumes device hooks"
assert_contains "$KS_OFF" "os.productName=Microsoft Windows XP" "Kill switch OFF resumes OS hooks"

echo ""
echo "[8/9] Permanent Registry Persistence (Backup -> Apply Device & OS -> Unhooked Verify -> Diff -> Restore)"
# Clear runtime globals first
run_wine "$DIST/spoofctl.exe" --no-color global off >/dev/null
run_wine "$DIST/spoofctl.exe" --no-color device off >/dev/null
run_wine "$DIST/spoofctl.exe" --no-color app del '*\probever.exe' >/dev/null

# Capture baseline unhooked registry values
BASE_UNHOOKED=$(run_wine "$DIST/probever.exe" --kv)
BASE_MFG=$(printf '%s\n' "$BASE_UNHOOKED" | grep '^device.reg.manufacturer=' | cut -d= -f2-)
BASE_OS=$(printf '%s\n' "$BASE_UNHOOKED" | grep '^os.productName=' | cut -d= -f2-)

# 1. Backup original registry
BK_OUT=$(run_wine "$DIST/spoofctl.exe" --no-color perm backup)
assert_contains "$BK_OUT" "Original registry snapshot saved" "perm backup creates snapshot"

# 2. Apply Device & OS permanently
PDEV_OUT=$(run_wine "$DIST/spoofctl.exe" --no-color perm apply-device msi-raider-ge78-hx --randomize)
assert_contains "$PDEV_OUT" "Permanently applied device" "perm apply-device writes HKLM registry"
POS_OUT=$(run_wine "$DIST/spoofctl.exe" --no-color perm apply-os win11-24h2-pro)
assert_contains "$POS_OUT" "Permanently applied OS metadata" "perm apply-os writes HKLM CurrentVersion"

# 3. Verify UNHOOKED probever.exe (NO spoofrun!) sees the persisted Registry values!
UNHOOKED_AFTER=$(run_wine "$DIST/probever.exe" --kv)
assert_contains "$UNHOOKED_AFTER" "device.reg.manufacturer=Micro-Star International Co., Ltd." "Unhooked process reads permanent MSI manufacturer from Registry"
assert_contains "$UNHOOKED_AFTER" "device.reg.model=Raider GE78 HX 14VIG" "Unhooked process reads permanent MSI model from Registry"
assert_contains "$UNHOOKED_AFTER" "device.reg.board=MS-17S1" "Unhooked process reads permanent MSI motherboard from Registry"
assert_contains "$UNHOOKED_AFTER" "os.displayVersion=24H2" "Unhooked process reads permanent OS DisplayVersion=24H2 from Registry"

# 4. Verify perm status --json and perm diff
PST_JSON=$(run_wine "$DIST/spoofctl.exe" --json perm status)
if python3 -c 'import json,sys; d=json.loads(sys.argv[1]); assert d["active"] and d["deviceId"]=="msi-raider-ge78-hx" and d["osId"]=="win11-24h2-pro" and d["backupExists"]' "$PST_JSON"; then
    ok "spoofctl --json perm status accurately reports active Device+OS+backup"
else
    fail "spoofctl --json perm status mismatch: $PST_JSON"
fi
DIFF_OUT=$(run_wine "$DIST/spoofctl.exe" --no-color perm diff)
assert_contains "$DIFF_OUT" "Raider GE78 HX 14VIG" "perm diff displays live permanent change"

# 5. Restore original backup and verify unhooked registry matches baseline!
RST_OUT=$(run_wine "$DIST/spoofctl.exe" --no-color perm restore)
assert_contains "$RST_OUT" "Restored" "perm restore succeeds"
UNHOOKED_RESTORED=$(run_wine "$DIST/probever.exe" --kv)
REST_MFG=$(printf '%s\n' "$UNHOOKED_RESTORED" | grep '^device.reg.manufacturer=' | cut -d= -f2-)
REST_OS=$(printf '%s\n' "$UNHOOKED_RESTORED" | grep '^os.productName=' | cut -d= -f2-)
if [ "$REST_MFG" = "$BASE_MFG" ] && [ "$REST_OS" = "$BASE_OS" ]; then
    ok "Unhooked Registry restored cleanly to baseline (MFG='$REST_MFG', OS='$REST_OS')"
else
    fail "Registry restore mismatch (got MFG='$REST_MFG' want '$BASE_MFG'; OS='$REST_OS' want '$BASE_OS')"
fi

echo ""
echo "[9/9] spoofctl probe convenience command"
PROBE_CMD=$(run_wine "$DIST/spoofctl.exe" --no-color probe --profile srv2025-dc --device samsung-galaxy-book4-ultra)
assert_contains "$PROBE_CMD" "SAMSUNG ELECTRONICS CO., LTD." "spoofctl probe live-runs Samsung SMBIOS"
assert_contains "$PROBE_CMD" "Windows Server 2025 Datacenter" "spoofctl probe live-runs Server 2025 OS"

rm -rf "$WPREFIX"

echo ""
echo "================================================================"
echo "  FUNCTIONAL TEST SUMMARY: $PASS PASSED, $FAIL FAILED"
echo "================================================================"
[ "$FAIL" -eq 0 ]
