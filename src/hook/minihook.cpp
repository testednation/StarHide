#include "minihook.h"

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstring>
#include <vector>

namespace sh {

namespace {

struct HookEntry {
    void* target = nullptr;
    void* detour = nullptr;
    uint8_t* trampoline = nullptr;
    uint8_t savedBytes[32]{};
    size_t patchLen = 0;
    bool active = false;
};

CRITICAL_SECTION g_cs;
bool g_initialized = false;
std::vector<HookEntry> g_hooks;

struct DecodedInsn {
    uint8_t len = 0;
    bool valid = false;
    bool isRipRel = false;
    uint8_t dispOffset = 0; // offset of 4-byte disp inside instruction
    bool isRelCall = false; // E8 rel32
    bool isRelJmp  = false; // E9 rel32
    bool isShortJmp = false; // EB rel8
    bool isShortJcc = false; // 70..7F rel8
    bool isNearJcc  = false; // 0F 80..8F rel32
    uint8_t jccCond = 0;
    int64_t relTarget = 0;
};

// Lightweight x86/x64 instruction length & ModRM/RIP-relative decoder
DecodedInsn decode_insn(const uint8_t* code, bool is64) {
    DecodedInsn d{};
    const uint8_t* p = code;
    bool has66 = false;
    bool hasRex = false;
    uint8_t rex = 0;

    // 1. Legacy prefixes
    for (int i = 0; i < 4; ++i) {
        uint8_t b = *p;
        if (b == 0xF0 || b == 0xF2 || b == 0xF3 ||
            b == 0x2E || b == 0x36 || b == 0x3E || b == 0x26 ||
            b == 0x64 || b == 0x65 || b == 0x67) {
            p++;
        } else if (b == 0x66) {
            has66 = true;
            p++;
        } else {
            break;
        }
    }

    // 2. REX prefix (x64 only)
    if (is64 && (*p >= 0x40 && *p <= 0x4F)) {
        hasRex = true;
        rex = *p++;
    }
    bool rexW = hasRex && ((rex & 0x08) != 0);

    uint8_t op = *p++;
    bool hasModRM = false;
    uint8_t immSize = 0;

    auto decode_modrm = [&](bool& isRip, uint8_t& dispOff) {
        uint8_t modrm = *p++;
        uint8_t mod = (modrm >> 6) & 3;
        uint8_t rm  = modrm & 7;
        if (mod != 3 && rm == 4) {
            // SIB byte
            uint8_t sib = *p++;
            uint8_t base = sib & 7;
            if (mod == 0 && base == 5) {
                dispOff = (uint8_t)(p - code);
                p += 4;
            }
        }
        if (mod == 0 && rm == 5) {
            dispOff = (uint8_t)(p - code);
            if (is64) isRip = true;
            p += 4;
        } else if (mod == 1) {
            dispOff = (uint8_t)(p - code);
            p += 1;
        } else if (mod == 2) {
            dispOff = (uint8_t)(p - code);
            p += 4;
        }
    };

    if (op == 0x0F) {
        uint8_t op2 = *p++;
        if (op2 >= 0x80 && op2 <= 0x8F) {
            // Near Jcc rel32
            int32_t rel = 0;
            std::memcpy(&rel, p, 4);
            p += 4;
            d.isNearJcc = true;
            d.jccCond = op2 & 0x0F;
            d.len = (uint8_t)(p - code);
            d.relTarget = (int64_t)(uintptr_t)(code + d.len) + rel;
            d.valid = true;
            return d;
        }
        if (op2 == 0x05 || op2 == 0x07 || op2 == 0x31 || op2 == 0xA2 || op2 == 0x0B) {
            // syscall, sysret, rdtsc, cpuid, ud2
            d.len = (uint8_t)(p - code);
            d.valid = true;
            return d;
        }
        if (op2 == 0x1E || op2 == 0x1F || op2 == 0x10 || op2 == 0x11 || op2 == 0x28 || op2 == 0x29 ||
            op2 == 0x2E || op2 == 0x2F || op2 == 0x57 ||
            (op2 >= 0x40 && op2 <= 0x4F) || op2 == 0xAF || op2 == 0xB6 || op2 == 0xB7 ||
            op2 == 0xBE || op2 == 0xBF || op2 == 0xB1 || op2 == 0xC1 || op2 == 0xA3 || op2 == 0xAB) {
            decode_modrm(d.isRipRel, d.dispOffset);
            d.len = (uint8_t)(p - code);
            d.valid = true;
            return d;
        }
        if (op2 == 0x38) {
            p++; // 3-byte opcode 0F 38 xx
            decode_modrm(d.isRipRel, d.dispOffset);
            d.len = (uint8_t)(p - code);
            d.valid = true;
            return d;
        }
        if (op2 == 0x3A) {
            p++; // 3-byte opcode 0F 3A xx + imm8
            decode_modrm(d.isRipRel, d.dispOffset);
            p += 1;
            d.len = (uint8_t)(p - code);
            d.valid = true;
            return d;
        }
        if (op2 == 0xBA || op2 == 0xA4 || op2 == 0xAC || op2 == 0x70 || op2 == 0xC6) {
            decode_modrm(d.isRipRel, d.dispOffset);
            p += 1;
            d.len = (uint8_t)(p - code);
            d.valid = true;
            return d;
        }
        return d; // unknown 0F opcode
    }

    // 1-byte opcodes
    switch (op) {
        case 0x90: case 0xC3: case 0xC9: case 0xCC: case 0xF4: case 0xFC: case 0xFD:
            break;
        case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x57:
        case 0x58: case 0x59: case 0x5A: case 0x5B: case 0x5C: case 0x5D: case 0x5E: case 0x5F:
            break; // push/pop r
        case 0x6A: immSize = 1; break; // push imm8
        case 0x68: immSize = has66 ? 2 : 4; break; // push imm32
        case 0xC2: immSize = 2; break; // ret imm16
        case 0xB0: case 0xB1: case 0xB2: case 0xB3: case 0xB4: case 0xB5: case 0xB6: case 0xB7:
            immSize = 1; break; // mov r8, imm8
        case 0xB8: case 0xB9: case 0xBA: case 0xBB: case 0xBC: case 0xBD: case 0xBE: case 0xBF:
            immSize = rexW ? 8 : (has66 ? 2 : 4); break; // mov r, imm
        case 0xE8: {
            int32_t rel = 0;
            std::memcpy(&rel, p, 4);
            p += 4;
            d.isRelCall = true;
            d.len = (uint8_t)(p - code);
            d.relTarget = (int64_t)(uintptr_t)(code + d.len) + rel;
            d.valid = true;
            return d;
        }
        case 0xE9: {
            int32_t rel = 0;
            std::memcpy(&rel, p, 4);
            p += 4;
            d.isRelJmp = true;
            d.len = (uint8_t)(p - code);
            d.relTarget = (int64_t)(uintptr_t)(code + d.len) + rel;
            d.valid = true;
            return d;
        }
        case 0xEB: {
            int8_t rel = (int8_t)*p++;
            d.isShortJmp = true;
            d.len = (uint8_t)(p - code);
            d.relTarget = (int64_t)(uintptr_t)(code + d.len) + rel;
            d.valid = true;
            return d;
        }
        case 0x70: case 0x71: case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
        case 0x78: case 0x79: case 0x7A: case 0x7B: case 0x7C: case 0x7D: case 0x7E: case 0x7F: {
            int8_t rel = (int8_t)*p++;
            d.isShortJcc = true;
            d.jccCond = op & 0x0F;
            d.len = (uint8_t)(p - code);
            d.relTarget = (int64_t)(uintptr_t)(code + d.len) + rel;
            d.valid = true;
            return d;
        }
        case 0x04: case 0x0C: case 0x14: case 0x1C: case 0x24: case 0x2C: case 0x34: case 0x3C: case 0xA8:
            immSize = 1; break;
        case 0x05: case 0x0D: case 0x15: case 0x1D: case 0x25: case 0x2D: case 0x35: case 0x3D: case 0xA9:
            immSize = has66 ? 2 : 4; break;
        case 0xA0: case 0xA1: case 0xA2: case 0xA3:
            immSize = is64 ? 8 : 4; break;
        case 0x80: case 0x82: case 0x83: case 0xC0: case 0xC1: case 0xC6: case 0x6B:
            hasModRM = true; immSize = 1; break;
        case 0x81: case 0xC7: case 0x69:
            hasModRM = true; immSize = has66 ? 2 : 4; break;
        case 0xF6: {
            uint8_t reg = (*p >> 3) & 7;
            hasModRM = true;
            immSize = (reg == 0 || reg == 1) ? 1 : 0;
            break;
        }
        case 0xF7: {
            uint8_t reg = (*p >> 3) & 7;
            hasModRM = true;
            immSize = (reg == 0 || reg == 1) ? (has66 ? 2 : 4) : 0;
            break;
        }
        default:
            // Common ALU/MOV/LEA/TEST/XCHG/FF/FE/D0-D3/84-8F/63 opcodes with ModRM
            if ((op <= 0x3B && (op & 7) <= 3) ||
                (op >= 0x84 && op <= 0x8F) ||
                op == 0x63 || op == 0xD0 || op == 0xD1 || op == 0xD2 || op == 0xD3 ||
                op == 0xFE || op == 0xFF) {
                hasModRM = true;
            } else {
                return d;
            }
            break;
    }

    if (hasModRM) {
        decode_modrm(d.isRipRel, d.dispOffset);
    }
    p += immSize;
    d.len = (uint8_t)(p - code);
    d.valid = true;
    return d;
}

uint8_t* alloc_trampoline_near(void* target) {
#if defined(_M_X64) || defined(__x86_64__)
    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    uintptr_t gran = si.dwAllocationGranularity ? si.dwAllocationGranularity : 0x10000;
    uintptr_t base = (uintptr_t)target;
    uintptr_t minAddr = (base > 0x70000000ULL) ? (base - 0x70000000ULL) : (uintptr_t)si.lpMinimumApplicationAddress;
    uintptr_t maxAddr = base + 0x70000000ULL;
    if (maxAddr > (uintptr_t)si.lpMaximumApplicationAddress)
        maxAddr = (uintptr_t)si.lpMaximumApplicationAddress;

    // Search outward in both directions from target for a free slot within +-1.75GB
    for (uintptr_t delta = gran; delta < 0x70000000ULL; delta += gran) {
        uintptr_t cand[2] = { base + delta, base > delta ? base - delta : 0 };
        for (int i = 0; i < 2; ++i) {
            uintptr_t addr = cand[i] & ~(gran - 1);
            if (addr < minAddr || addr >= maxAddr) continue;
            MEMORY_BASIC_INFORMATION mbi{};
            if (VirtualQuery((void*)addr, &mbi, sizeof(mbi)) && mbi.State == MEM_FREE) {
                void* p = VirtualAlloc((void*)addr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                if (p) return (uint8_t*)p;
            }
        }
    }
#endif
    return (uint8_t*)VirtualAlloc(nullptr, 4096, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
}

void write_abs_jmp(uint8_t* dst, void* target) {
#if defined(_M_X64) || defined(__x86_64__)
    // FF 25 00 00 00 00 <8-byte addr> (14 bytes)
    dst[0] = 0xFF; dst[1] = 0x25;
    dst[2] = 0x00; dst[3] = 0x00; dst[4] = 0x00; dst[5] = 0x00;
    uint64_t addr = (uint64_t)(uintptr_t)target;
    std::memcpy(dst + 6, &addr, 8);
#else
    dst[0] = 0xE9;
    int32_t rel = (int32_t)((intptr_t)target - (intptr_t)(dst + 5));
    std::memcpy(dst + 1, &rel, 4);
#endif
}

bool in_rel32_range(const void* fromAfter5, const void* to) {
    int64_t diff = (int64_t)(uintptr_t)to - (int64_t)(uintptr_t)fromAfter5;
    return diff >= -0x7FFFFF00LL && diff <= 0x7FFFFF00LL;
}

} // namespace

bool hook_init() {
    if (!g_initialized) {
        InitializeCriticalSection(&g_cs);
        g_initialized = true;
    }
    return true;
}

void hook_shutdown() {
    if (!g_initialized) return;
    hook_remove_all();
    DeleteCriticalSection(&g_cs);
    g_initialized = false;
}

HookStatus hook_install(void* target, void* detour, void** originalOut) {
    if (!g_initialized) hook_init();
    if (!target || !detour) return HOOK_ERR_NULL_TARGET;

    EnterCriticalSection(&g_cs);

#if defined(_M_X64) || defined(__x86_64__)
    const bool is64 = true;
#else
    const bool is64 = false;
#endif

    // Follow transparent export forwarders / import jump stubs (FF 25 or E9) if inside same module or kernel32->kernelbase
    uint8_t* t = (uint8_t*)target;
    for (int hops = 0; hops < 4; ++hops) {
        if (is64 && t[0] == 0x48 && t[1] == 0xFF && t[2] == 0x25) {
            int32_t disp = 0;
            std::memcpy(&disp, t + 3, 4);
            uint8_t** slot = (uint8_t**)(t + 7 + disp);
            if (!IsBadReadPtr(slot, sizeof(void*)) && *slot) { t = *slot; continue; }
        } else if (is64 && t[0] == 0xFF && t[1] == 0x25) {
            int32_t disp = 0;
            std::memcpy(&disp, t + 2, 4);
            uint8_t** slot = (uint8_t**)(t + 6 + disp);
            if (!IsBadReadPtr(slot, sizeof(void*)) && *slot) { t = *slot; continue; }
        } else if (!is64 && t[0] == 0xFF && t[1] == 0x25) {
            uint32_t addr = 0;
            std::memcpy(&addr, t + 2, 4);
            uint8_t** slot = (uint8_t**)(uintptr_t)addr;
            if (!IsBadReadPtr(slot, sizeof(void*)) && *slot) { t = *slot; continue; }
        } else if (t[0] == 0xEB && t[1] == 0x05) {
            break;
        }
        break;
    }

    for (const auto& h : g_hooks) {
        if (h.target == t) {
            LeaveCriticalSection(&g_cs);
            return HOOK_ERR_ALREADY_HOOKED;
        }
    }

    uint8_t* tramp = alloc_trampoline_near(t);
    if (!tramp) {
        LeaveCriticalSection(&g_cs);
        return HOOK_ERR_ALLOC_FAILED;
    }

    // Determine whether we can use a 5-byte E9 jump via a relay slot in tramp!
    // Layout of trampoline page (4096 bytes):
    //   [0..255]:   relocated original prologue + jump back to (t + stolen)
    //   [256..271]: relay stub (14-byte abs jump to `detour`, used on x64 so patch at `t` is ONLY 5 bytes!)
    //   [320..511]: indirect target pointer slots for relocated RIP/Jcc/CALL
    bool use5BytePatch = !is64 || in_rel32_range(t + 5, tramp + 256);
    size_t minPatch = use5BytePatch ? 5 : 14;

    // Decode instructions until we have >= minPatch bytes
    size_t stolen = 0;
    uint8_t* dst = tramp;
    uint8_t* aux = tramp + 320;
    bool ok = true;

    while (stolen < minPatch) {
        DecodedInsn ins = decode_insn(t + stolen, is64);
        if (!ins.valid || ins.len == 0 || stolen + ins.len > 28) {
            ok = false;
            break;
        }
        const uint8_t* src = t + stolen;

        if (ins.isRelJmp || ins.isShortJmp) {
            write_abs_jmp(dst, (void*)(uintptr_t)ins.relTarget);
            dst += is64 ? 14 : 5;
        } else if (ins.isRelCall) {
            if (is64) {
                // call qword ptr [rip + offset_to_aux]; store target in aux
                uint64_t tgt = (uint64_t)ins.relTarget;
                std::memcpy(aux, &tgt, 8);
                int32_t disp = (int32_t)((intptr_t)aux - (intptr_t)(dst + 6));
                dst[0] = 0xFF; dst[1] = 0x15;
                std::memcpy(dst + 2, &disp, 4);
                dst += 6;
                aux += 8;
            } else {
                dst[0] = 0xE8;
                int32_t rel = (int32_t)((intptr_t)ins.relTarget - (intptr_t)(dst + 5));
                std::memcpy(dst + 1, &rel, 4);
                dst += 5;
            }
        } else if (ins.isShortJcc || ins.isNearJcc) {
            // Invert Jcc over an absolute jump!
            // J!cc +skip; abs_jmp(relTarget)
            uint8_t invCond = ins.jccCond ^ 1;
            uint8_t jmpSize = is64 ? 14 : 5;
            dst[0] = (uint8_t)(0x70 | invCond);
            dst[1] = jmpSize;
            dst += 2;
            write_abs_jmp(dst, (void*)(uintptr_t)ins.relTarget);
            dst += jmpSize;
        } else if (is64 && ins.isRipRel) {
            std::memcpy(dst, src, ins.len);
            int32_t oldDisp = 0;
            std::memcpy(&oldDisp, src + ins.dispOffset, 4);
            int64_t absTarget = (int64_t)(uintptr_t)(src + ins.len) + oldDisp;
            int64_t newDisp = absTarget - (int64_t)(uintptr_t)(dst + ins.len);
            if (newDisp < -0x7FFFFFFFLL || newDisp > 0x7FFFFFFFLL) {
                ok = false;
                break;
            }
            int32_t nd = (int32_t)newDisp;
            std::memcpy(dst + ins.dispOffset, &nd, 4);
            dst += ins.len;
        } else {
            std::memcpy(dst, src, ins.len);
            dst += ins.len;
        }
        stolen += ins.len;
    }

    if (!ok) {
        VirtualFree(tramp, 0, MEM_RELEASE);
        LeaveCriticalSection(&g_cs);
        return HOOK_ERR_UNSUPPORTED_PROLOGUE;
    }

    // Append jump back from trampoline to (t + stolen)
    write_abs_jmp(dst, t + stolen);

    // Prepare relay at tramp + 256 (for x64 5-byte patch)
    if (is64 && use5BytePatch) {
        write_abs_jmp(tramp + 256, detour);
    }

    // Write patch at target
    DWORD oldProt = 0;
    if (!VirtualProtect(t, stolen, PAGE_EXECUTE_READWRITE, &oldProt)) {
        VirtualFree(tramp, 0, MEM_RELEASE);
        LeaveCriticalSection(&g_cs);
        return HOOK_ERR_PROTECT_FAILED;
    }

    HookEntry entry;
    entry.target = t;
    entry.detour = detour;
    entry.trampoline = tramp;
    entry.patchLen = stolen;
    std::memcpy(entry.savedBytes, t, stolen);

    if (use5BytePatch) {
        void* jmpDest = is64 ? (void*)(tramp + 256) : detour;
        int32_t rel = (int32_t)((intptr_t)jmpDest - (intptr_t)(t + 5));
        t[0] = 0xE9;
        std::memcpy(t + 1, &rel, 4);
        for (size_t i = 5; i < stolen; ++i) t[i] = 0x90;
    } else {
        write_abs_jmp(t, detour);
        for (size_t i = 14; i < stolen; ++i) t[i] = 0x90;
    }

    DWORD dummy = 0;
    VirtualProtect(t, stolen, oldProt, &dummy);
    FlushInstructionCache(GetCurrentProcess(), t, stolen);
    FlushInstructionCache(GetCurrentProcess(), tramp, 4096);

    entry.active = true;
    g_hooks.push_back(entry);
    if (originalOut) *originalOut = (void*)tramp;

    LeaveCriticalSection(&g_cs);
    return HOOK_OK;
}

HookStatus hook_install_api(const wchar_t* moduleName, const char* procName,
                            void* detour, void** originalOut) {
    HMODULE hm = GetModuleHandleW(moduleName);
    if (!hm) return HOOK_ERR_NOT_FOUND;
    void* fn = (void*)GetProcAddress(hm, procName);
    if (!fn) return HOOK_ERR_NOT_FOUND;
    return hook_install(fn, detour, originalOut);
}

void hook_remove_all() {
    if (!g_initialized) return;
    EnterCriticalSection(&g_cs);
    for (auto& h : g_hooks) {
        if (!h.active || !h.target) continue;
        DWORD oldProt = 0;
        if (VirtualProtect(h.target, h.patchLen, PAGE_EXECUTE_READWRITE, &oldProt)) {
            std::memcpy(h.target, h.savedBytes, h.patchLen);
            DWORD dummy = 0;
            VirtualProtect(h.target, h.patchLen, oldProt, &dummy);
            FlushInstructionCache(GetCurrentProcess(), h.target, h.patchLen);
        }
        h.active = false;
    }
    g_hooks.clear();
    LeaveCriticalSection(&g_cs);
}

} // namespace sh
#endif
