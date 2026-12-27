#pragma once
#include <cstdint>

namespace sh {

enum HookStatus {
    HOOK_OK = 0,
    HOOK_ERR_ALREADY_HOOKED = 1,
    HOOK_ERR_NULL_TARGET = 2,
    HOOK_ERR_UNSUPPORTED_PROLOGUE = 3,
    HOOK_ERR_ALLOC_FAILED = 4,
    HOOK_ERR_PROTECT_FAILED = 5,
    HOOK_ERR_ALREADY_DETOURED = 6,
    HOOK_ERR_NOT_FOUND = 7,
};

bool hook_init();
void hook_shutdown();

// Creates and enables an inline hook at `target`, redirecting to `detour`,
// and storing the callable trampoline pointer in `*originalOut`.
HookStatus hook_install(void* target, void* detour, void** originalOut);

// Convenience: resolves `procName` from `moduleName` (already loaded) and hooks it.
HookStatus hook_install_api(const wchar_t* moduleName, const char* procName,
                            void* detour, void** originalOut);

// Disables and restores all installed hooks.
void hook_remove_all();

} // namespace sh
