#pragma once

#include "dk/defines.h"
#include "dk/string.h"

// === Types ===

// --- Hooks ---

typedef enum {
    HookType_Address,
    HookType_API,
    HookType_Signature,
} HookType;

typedef struct {
    HookType type;
    bool enabled; // TODO: Remove or change to disabled!!!
    // - General
    const char *hookName;
    void *detourFn;
    void **originalFn;
    union {
        // - Address
        uintptr offset;
        // - API
        struct {
            const wchar_t *moduleName;
            const char *functionName;
        } api;
        // - Signature
        struct {
            const char *signature;
            const char *mask;
        } signature;
    };
} Hook;

// --- ImGui User API ---

typedef void (*ImGuiUserProc)(void);

// === Functions ===

// --- Hooking Functions ---

// TODO: Make more robust!!!
void *FindPattern(const char *signature, const char *mask);

void InitializeHooks(Hook *hooks, usize hookCount);
bool EnableHooks(void);
void DisableHooks(void);

// --- Context Functions ---

bool CreateContext(dkString8 logFileName);
void TearDownContext(void);

// --- ImGui API ---

bool CreateImGuiHooks(ImGuiUserProc userProc);
