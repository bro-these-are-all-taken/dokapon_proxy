#include "dk/defines.h"
#include "dk/string.h"
#include "dk/logger.h"
#include "dk/platform.h"

#include "dll/helper.h"
//#include "dll/hooks.h"

#include "dcimgui.h"

void MyImGuiFunction(void) {
    ImGui_Begin("Dokapon Proxy", null, 0);
    ImGui_Text("ImGui is successfully rendering inside SwapBuffers!");
    ImGui_Text("I am in DLLMain!!!");
    ImGui_Text("FPS: %.1f", ImGui_GetIO()->Framerate);
    ImGui_End();
}

DWORD WINAPI MainThread(LPVOID lpParam) {
    if (!CreateContext(dkString8_Literal("loader_log.txt"))) {
        return 1;
    }

    // TODO: Hooking code here!!!
    CreateImGuiHooks(MyImGuiFunction);
    EnableHooks();

    TearDownContext();
    return 0;
}

BOOL WINAPI DllMain(HINSTANCE dllModuleHandle, DWORD functionReason, LPVOID reserved) {
    switch (functionReason) {
        case DLL_PROCESS_ATTACH:
            DisableThreadLibraryCalls(dllModuleHandle);
            CreateThread(null, 0, MainThread, dllModuleHandle, 0, null);
            break;
        case DLL_THREAD_ATTACH:
            break;
        case DLL_THREAD_DETACH:
            break;
        case DLL_PROCESS_DETACH:
            DisableHooks();
            break;
    }
    return TRUE;
}
