#include "dk/string.h"
#include "dk/context.h"
#include "dk/arena.h"
#include "dk/logger.h"
#include "dk/platform.h"
#include "dk/file.h"

int main(void) {
    dkContext_InitDefault();
    if (!dkResultIsSuccess()) {
        return 1; // TODO!!!
    }

    dkString8 targetProcess = dkString8_Literal("DkkStm.exe");
    dkString8 dllPath = dkGetAbsoluteFilePath(dk_context.allocator, dkString8_Literal("dokapon_payload.dll"));
    if (!dkResultIsSuccess()) return 1;
    dkLogDebug(dllPath);

    dkLogInfoFmt("Looking for %s...", targetProcess.data); // hack
    DWORD processId = dkOS_GetProcessIdByName(targetProcess);
    if (!processId) {
        // Hack: When launching the game from outside of Steam, the SteamAPI_RestartAppIfNecessary
        // function call will kill the current process and start a new one, this code just lets me
        // launch the game from File Explorer.
        dkLogInfoFmt("Waiting for %s to launch.", targetProcess.data); // hack
        while (!processId) {
            processId = dkOS_GetProcessIdByName(targetProcess);
        }
        DWORD second = 0;
        dkLogInfoFmt("Found %lu, checking for a second process.", processId);
        while (second == 0 || second == processId) {
            second = dkOS_GetProcessIdByName(targetProcess);
        }
        dkLogInfoFmt("Second process: %lu", second);
        processId = second;
    }

    dkLogInfoFmt("Found process, PID: %lu", processId);
    HANDLE processHandle = OpenProcess(PROCESS_ALL_ACCESS, FALSE, processId);
    if (!processHandle) {
        dkLogError("Failed to open process.");
        return 1;
    }

    if (!dkWin32InjectDll(processHandle, dllPath)) {
        dkLogError("Failed to inject DLL.");
        return 1;
    }

    dkLogInfo("Injection succeeded, closing program.");
    CloseHandle(processHandle);
    return 0;
}
