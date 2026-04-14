#include "helper.h"

#include "dk/logger.h"
#include "dk/platform.h"

#include "MinHook.h"

#define IMGUI_BACKEND_HAS_WINDOWS_H
#include "dcimgui.h"
#include "dcimgui_impl_win32.h"
#include "dcimgui_impl_opengl3.h"

#include <Psapi.h>

// === Constants ===

const wchar_t *WINDOW_CLASS_NAME = L"DKKSTM";

// --- Hooks ---

// - Original Functions

HWND(WINAPI *PFN_CreateWindowExW)(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID) = null;
BOOL (WINAPI *PFN_SwapBuffers)(HDC hdc) = null;

// - Detour Functions

HWND WINAPI Detour_CreateWindowExW(DWORD, LPCWSTR, LPCWSTR, DWORD, int, int, int, int, HWND, HMENU, HINSTANCE, LPVOID);
BOOL WINAPI Detour_SwapBuffers(HDC hdc);

// - Hooks

static const Hook IMGUI_HOOKS[] = {
        {
                .enabled = true,
                .type = HookType_API,
                .hookName = "CreateWindowExW",
                .detourFn = Detour_CreateWindowExW,
                .originalFn = dkCast(void**) &PFN_CreateWindowExW,
                .api = {
                        .moduleName = L"user32.dll",
                        .functionName = "CreateWindowExW",
                },
        },
        {
                .enabled = true,
                .type = HookType_API,
                .hookName = "SwapBuffers",
                .detourFn = Detour_SwapBuffers,
                .originalFn = dkCast(void**) &PFN_SwapBuffers,
                .api = {
                        .moduleName = L"gdi32.dll",
                        .functionName = "SwapBuffers",
                }
        }
};
static const usize IMGUI_HOOK_COUNT = sizeof(IMGUI_HOOKS) / sizeof(Hook);

// - Internal State

struct {
    HWND gameWindow;
    WNDPROC originalWindowProc;
    ImGuiUserProc userProc;
    bool imguiInitialized;
    bool imguiFailed;
} g_imguiState = {};

// === Functions ===

// --- Hooking Functions ---

void *FindPattern(const char *signature, const char *mask) {
    HMODULE hModule = GetModuleHandle(null);
    if (!hModule) return null;

    MODULEINFO modInfo;
    if (!GetModuleInformation(GetCurrentProcess(), hModule, &modInfo, sizeof(MODULEINFO))) {
        return null;
    }

    char *base = dkCast(char*) modInfo.lpBaseOfDll;
    char *end = base + modInfo.SizeOfImage;
    usize maskLength = strlen(mask);

    for (char *p = base; p < end - maskLength; ++p) {
        bool found = true;
        for (usize i = 0; i < maskLength; ++i) {
            if (mask[i] != '?' && signature[i] != p[i]) {
                found = false;
                break;
            }
        }
        if (found) {
            return p;
        }
    }
    return null;
}

void InitializeHooks(Hook *hooks, usize hookCount) {
    if (MH_Initialize() != MH_OK) {
        dkLogError("MinHook initialization failed!");
        return;
    }

    for (usize i = 0; i < hookCount; ++i) {
        if (!hooks[i].enabled) continue;
        void* pTarget = null;
        switch (hooks[i].type) {
            case HookType_Address: {
                uintptr baseAddress = dkCast(uintptr) GetModuleHandleW(null);
                pTarget = dkCast(void*) (baseAddress + hooks[i].offset);
            }
                break;
            case HookType_API:
                if (MH_CreateHookApi(hooks[i].api.moduleName, hooks[i].api.functionName, hooks[i].detourFn, hooks[i].originalFn) != MH_OK) {
                    dkLogErrorFmt("Failed to create API hook for %s", hooks[i].hookName);
                }
                continue;
            case HookType_Signature:
                pTarget = FindPattern(hooks[i].signature.signature, hooks[i].signature.mask);
                if (!pTarget) {
                    dkLogErrorFmt("Failed to find signature for %s", hooks[i].hookName);
                }
                break;
        }
        if (pTarget) {
            if (MH_CreateHook(pTarget, hooks[i].detourFn, hooks[i].originalFn) != MH_OK) {
                dkLogErrorFmt("Failed to create hook for %s at address %p", hooks[i].hookName, pTarget);
            }
        }
    }
}

bool EnableHooks(void) {
    if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK) {
        return false;
    }
    return true;
}

void DisableHooks(void) {
    MH_DisableHook(MH_ALL_HOOKS);
}

// --- Win32 Procedures ---

static LRESULT CALLBACK ImGuiWindowProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (cImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) {
        return TRUE;
    }

    // If ImGui didn't handle the message, pass it to the original window procedure.
    // This lets the game process its own input as normal.
    return CallWindowProc(g_imguiState.originalWindowProc, hWnd, msg, wParam, lParam);
}

// --- Input Hooking ---

void CreateInputHook(void) {
    HWND windowHandle = FindWindowW(WINDOW_CLASS_NAME, null);
    if (!windowHandle) {
        // Handle error: window not found
        return;
    }

    g_imguiState.originalWindowProc = (WNDPROC)SetWindowLongPtr(windowHandle, GWLP_WNDPROC, (LONG_PTR) ImGuiWindowProc);
}

void RemoveInputHook(void) {
    if (g_imguiState.originalWindowProc) {
        HWND windowHandle = FindWindowW(WINDOW_CLASS_NAME, NULL);
        if (windowHandle) {
            SetWindowLongPtr(windowHandle, GWLP_WNDPROC, (LONG_PTR) g_imguiState.originalWindowProc);
        }
    }
}

// --- MinHook Hooks ---

HWND WINAPI Detour_CreateWindowExW(
        DWORD dwExStyle,
        LPCWSTR lpClassName,
        LPCWSTR lpWindowName,
        DWORD dwStyle,
        int x,
        int y,
        int nWidth,
        int nHeight,
        HWND hWndParent,
        HMENU hMenu,
        HINSTANCE hInstance,
        LPVOID lpParam) {
    HWND hWnd = PFN_CreateWindowExW(dwExStyle, lpClassName, lpWindowName, dwStyle, x, y, nWidth, nHeight, hWndParent, hMenu, hInstance, lpParam);
    if (hWnd && g_imguiState.gameWindow == null) {
        if (wcscmp(lpClassName, WINDOW_CLASS_NAME) == 0) {
            g_imguiState.gameWindow = hWnd;
            CreateInputHook();
        }
    }
    return hWnd;
}

BOOL WINAPI Detour_SwapBuffers(HDC hdc) {
    if (!g_imguiState.imguiInitialized) {
        HWND hwnd = WindowFromDC(hdc);
        ImGui_CreateContext(null);

        ImGuiIO* io = ImGui_GetIO();
        io->IniFilename = null;

        if (!cImGui_ImplWin32_InitForOpenGL(hwnd)) {
            g_imguiState.imguiFailed = true;
            g_imguiState.imguiInitialized = true;
            return PFN_SwapBuffers(hdc);
        }

        if (!cImGui_ImplOpenGL3_Init()) {
            g_imguiState.imguiFailed = true;
            g_imguiState.imguiInitialized = true;
            return PFN_SwapBuffers(hdc);
        }

        g_imguiState.imguiInitialized = true;
    }

    if (!g_imguiState.imguiFailed) {
        cImGui_ImplOpenGL3_NewFrame();
        cImGui_ImplWin32_NewFrame();
        ImGui_NewFrame();

        g_imguiState.userProc();

        ImGui_Render();
        cImGui_ImplOpenGL3_RenderDrawData(ImGui_GetDrawData());
    }

    return PFN_SwapBuffers(hdc);
}

// --- ImGui API Functions ---

bool CreateImGuiHooks(ImGuiUserProc userProc) {
    if (!userProc) return false;
    g_imguiState.userProc = userProc;
    InitializeHooks(dkCast(Hook*) IMGUI_HOOKS, IMGUI_HOOK_COUNT);
    return true;
}

// --- Context Functions ---

bool CreateContext(dkString8 logFileName) {
    dkContext_InitDefault();
    if (!dkResultIsSuccess()) {
        dkContext_DeinitDefault();
        return false;
    }

    dkString8 exePath = dkGetExecutablePath(dk_context.tempAllocator);
    if (!dkResultIsSuccess()) {
        dkContext_DeinitDefault();
        return false;
    }

    dkString8 exeDirPath = dkGetDirectoryFromFilePath(exePath);
    dkString8 logPath = dkJoinTwoFilePaths(dk_context.tempAllocator, exeDirPath, logFileName);
    if (!dkResultIsSuccess()) {
        dkContext_DeinitDefault();
        return false;
    }

    dkFile *file = dkAllocator_Allocate(dk_context.allocator, sizeof(dkFile), 16);
    if (!file) {
        dkContext_DeinitDefault();
        return false;
    }

    *file = dkFile_Open(logPath, dkFileAccessFlags_Write | dkFileAccessFlags_CreateNew);
    if (!dkResultIsSuccess()) {
        dkAllocator_Free(dk_context.allocator, file, sizeof(dkFile), 16);
        dkContext_DeinitDefault();
        return false;
    }

    dk_context.logger = dkFileLogger_Create(file, dkLogLevel_Debug);
    return true;
}

void TearDownContext(void) {
    dkFile *file = dk_context.logger.internal;
    dkFile_Close(file);
    dkAllocator_Free(dk_context.allocator, file, sizeof(dkFile), 16);
    dkArena_Deinit(&dk_context.arena);
    dk_context = (dkContext) {};
}
