#include "dk/platform.h"

#include "dk/intrinsics.h"

#include <tlhelp32.h>

// === Constants ===

#define DK_FILETIME_EPOCH_OFFSET       116444736000000000LL
#define DK_FILETIME_TICKS_PER_SECOND   10_000_000LL

// === Functions ===

// --- Time ---

dkTimestamp dkGetCurrentTimestamp(void) {
    FILETIME fileTime;
    GetSystemTimePreciseAsFileTime(&fileTime);
    return dkTimestamp_fromWindowsFileTime(fileTime);
}

// --- Generic ---

usize dkOS_GetAllocationGranularity(void) {
    SYSTEM_INFO systemInfo;
    GetSystemInfo(&systemInfo);
    return systemInfo.dwAllocationGranularity;
}

void *dkOS_Allocate(usize size) {
    usize allocGranularity = dkOS_GetAllocationGranularity();
    if (size == 0 || size % allocGranularity != 0)
        return null;
    return VirtualAlloc(null, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
}

void dkOS_Free(void *address, usize size) {
    VirtualFree(address, 0, MEM_RELEASE);
}

void *dkOS_Reserve(usize size) {
    usize allocGranularity = dkOS_GetAllocationGranularity();
    if (size == 0 || size % allocGranularity != 0)
        return null;
    return VirtualAlloc(null, size, MEM_RESERVE, PAGE_READWRITE);
}

bool dkOS_Commit(void *address, usize size) {
    usize allocGranularity = dkOS_GetAllocationGranularity();
    if (size == 0 || size % allocGranularity != 0)
        return false;
    void *result = VirtualAlloc(address, size, MEM_COMMIT, PAGE_READWRITE);
    return result != null;
}

void dkOS_Decommit(void *address, usize size) {
    VirtualFree(address, size, MEM_DECOMMIT);
}

void dkOS_Release(void *address, usize size) {
    VirtualFree(address, 0, MEM_RELEASE);
}

// - Process Functions

u32 dkOS_GetProcessIdByName(dkString8 processName) {
    DWORD processId = 0;
    HANDLE snapshotHandle = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshotHandle != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32 processEntry = {};
        processEntry.dwSize = sizeof(processEntry);
        if (Process32First(snapshotHandle, &processEntry)) {
            do {
                dkString8 entryString = dkString8_FromRawCString(processEntry.szExeFile);
                if (dkString8_EqualsIgnoreCase(processName, entryString)) {
                    processId = processEntry.th32ProcessID;
                    break;
                }
            } while (Process32Next(snapshotHandle, &processEntry));
        }
        CloseHandle(snapshotHandle);
    }
    return processId;
}

// --- Windows Specific ---

dkResult dkWin32GetLastError(void) {
    DWORD lastError = GetLastError();
    switch (lastError) {
        case ERROR_INSUFFICIENT_BUFFER:
            return dkResult_BufferTooSmall;
        case ERROR_INVALID_FLAGS:
        case ERROR_INVALID_PARAMETER:
            return dkResult_InvalidArgument;
        case ERROR_NO_UNICODE_TRANSLATION:
            return dkResult_InvalidUnicode;
        case ERROR_ACCESS_DENIED:
        case ERROR_SHARING_VIOLATION:
            return dkResult_PermissionDenied;
        case ERROR_FILE_EXISTS:
        case ERROR_ALREADY_EXISTS:
            return dkResult_AlreadyExists;
        case ERROR_FILE_NOT_FOUND:
        case ERROR_PATH_NOT_FOUND:
            return dkResult_NotExists;
        case ERROR_NO_DATA:
            return dkResult_ClosedPipe;
        case ERROR_TIMEOUT:
        case WAIT_TIMEOUT:
            return dkResult_TimeOut;
        case ERROR_NOT_SUPPORTED:
            return dkResult_Unsupported;
        case ERROR_HANDLE_EOF:
            return dkResult_EndOfFile;
        case ERROR_INVALID_HANDLE:
            return dkResult_InvalidFile;
        case ERROR_NEGATIVE_SEEK:
            return dkResult_InvalidOffset;
        default:
            return dkResult_OSCallFailed;
    }
}

dkWinString dkString8FilePathToWin32FilePath(dkAllocator allocator, dkString8 filePath) {
    const dkWinString prefix = dkWinString_Literal("");
//    const dkWinString prefix = dkWinString_Literal("\\\\?\\"); // TODO: This is goofy
    if (dkString8_IsEmpty(filePath)) {
        // TODO: Is it acceptable to pass an empty string here?
        dkSetResultToEnum(InvalidArgument);
        return (dkWinString) {0};
    }

    i32 outputStringLength = MultiByteToWideChar(
        CP_UTF8,
        0,
        dkCast(const char*) filePath.data,
        dkCast(i32) filePath.length,
        null,
        0
    );

    if (!outputStringLength) {
        dkSetResult(dkWin32GetLastError());
        return (dkWinString) {0};
    }

    dkWinString result = dkWinString_AllocateBuffer(allocator, outputStringLength + prefix.length);
    if (!dkResultIsSuccess()) return (dkWinString) {0};

    i32 written = MultiByteToWideChar(
        CP_UTF8,
        0,
        dkCast(const char*) filePath.data,
        dkCast(i32) filePath.length,
        dkCast(wchar_t*) result.data + prefix.length,
        outputStringLength
    );

    if (!written) {
        dkSetResult(dkWin32GetLastError());
        dkWinString_Free(allocator, &result);
        return (dkWinString) {0};
    }

    dkMemoryCopy(dkCast(void*) result.data, dkCast(void*) prefix.data, prefix.length * sizeof(wchar_t));
    return result;
}

// - Time

// FILETIME represents the number of 100 ns ticks that have occurred since 12AM, Jan 1, 1601 (UTC):
// https://learn.microsoft.com/en-us/windows/win32/sysinfo/file-times

dkTimestamp dkTimestamp_fromWindowsFileTime(FILETIME fileTime) {
    i64 fileTimeAsInt = 0;
    dkMemoryCopy(&fileTimeAsInt, &fileTime, sizeof(FILETIME));

    i64 ticksSince1970 = fileTimeAsInt - DK_FILETIME_EPOCH_OFFSET;
    i64 nanoSeconds = ticksSince1970 * 100;

    return nanoSeconds;
}

FILETIME dkTimestamp_toWindowsFileTime(dkTimestamp timestamp) {
    i64 timestampToTicks = timestamp / 100;
    i64 ticksSince1601 = timestampToTicks + DK_FILETIME_EPOCH_OFFSET;
    if (ticksSince1601 < 0) return (FILETIME) {0};

    FILETIME result = {0};
    dkMemoryCopy(&result, &ticksSince1601, sizeof(i64));

    return result;
}

// - DLL Injection

DK_INTERNAL DK_RAISE  void *dkWin32AllocateExternalMemory(HANDLE processHandle, usize size) {
    if (!processHandle || !size) {
        dkSetResultToEnum(OutOfMemory);
        return null;
    }

    void *allocatedMemory = VirtualAllocEx(
            processHandle,
            null,
            size,
            MEM_COMMIT | MEM_RESERVE,
            PAGE_READWRITE
    );

    if (!allocatedMemory) {
        dkSetResultToEnum(OutOfMemory);
        return null;
    }

    return allocatedMemory;
}

DK_INTERNAL DK_RAISE bool dkWin32WriteExternalMemory(HANDLE processHandle, void *targetAddress, const void *buffer, usize bufferSize) {
    if (!targetAddress || !buffer || !bufferSize) {
        dkSetResultToEnum(InvalidArgument);
        return false;
    }

    SIZE_T bytesWritten = 0;
    BOOL success = WriteProcessMemory(
            processHandle,
            targetAddress,
            buffer,
            bufferSize,
            &bytesWritten
    );

    if (!success || bytesWritten != bufferSize) {
        dkSetResult(dkWin32GetLastError());
        return false;
    }

    return true;
}

DK_INTERNAL DK_RAISE HANDLE dkWin32CreateRemoteThread(HANDLE processHandle, LPTHREAD_START_ROUTINE startRoutine, void* parameter) {
    if (!startRoutine) {
        dkSetResultToEnum(InvalidArgument);
        return null;
    }

    DWORD threadId = 0;
    HANDLE threadHandle = CreateRemoteThread(
            processHandle,
            null,
            0,
            startRoutine,
            parameter,
            0,
            &threadId
    );

    if (!threadHandle) {
        dkSetResult(dkWin32GetLastError());
        return null;
    }

    return threadHandle;
}

DK_IMPL bool dkWin32InjectDll(HANDLE processHandle, dkString8 dllPath) {
    dkWinString filePath = dkString8FilePathToWin32FilePath(dk_context.tempAllocator, dllPath);
    if (!dkResultIsSuccess()) return false;

    usize pathMemorySize = (filePath.length + 1) * sizeof(wchar_t);
    void *remoteStringAddress = dkWin32AllocateExternalMemory(processHandle, pathMemorySize);
    if (!remoteStringAddress) {
        dkSetResult(dkWin32GetLastError());
        return false;
    }

    if (!dkWin32WriteExternalMemory(processHandle, remoteStringAddress, filePath.data, pathMemorySize))
        return false;

    HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
    if (!kernel32) {
        dkSetResult(dkWin32GetLastError());
        return false;
    }

    LPTHREAD_START_ROUTINE loadLibraryAddress = dkCast(LPTHREAD_START_ROUTINE) GetProcAddress(kernel32, "LoadLibraryW");
    if (!loadLibraryAddress) {
        dkSetResult(dkWin32GetLastError());
        return false;
    }

    HANDLE threadHandle = dkWin32CreateRemoteThread(processHandle, loadLibraryAddress, remoteStringAddress);
    if (!threadHandle) {
        dkSetResult(dkWin32GetLastError());
        return false;
    }

    WaitForSingleObject(threadHandle, INFINITE);
    CloseHandle(threadHandle);

    return true;
}
