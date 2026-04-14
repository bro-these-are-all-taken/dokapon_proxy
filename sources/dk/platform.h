#pragma once

#include "dk/defines.h"
#include "dk/context.h"
#include "dk/allocator.h"
#include "dk/string.h"

#if !defined(_WINDOWS_)
    #if !defined(WIN32_LEAN_AND_MEAN)
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#endif

// === Constants ===

// --- Conversion Factors ---

#define DK_NANOSECONDS_PER_SECOND      1000000000LL
#define DK_NANOSECONDS_PER_MILLISECOND 1000000LL
#define DK_NANOSECONDS_PER_MICROSECOND 1000LL

#define DK_MILLISECONDS_PER_SECOND     1000LL
#define DK_MICROSECONDS_PER_SECOND     1000000LL

// === Types ===

// Wall-clock time in nanoseconds since Unix epoch (1970-01-01 00:00:00 UTC).
// May be adjusted by NTP, user changes, etc.
// Signed to allow representing dates before the Unix epoch.

typedef i64 dkTimestamp;

// === Functions ===

// --- Generic ---

// - Time

DK_API dkTimestamp dkGetCurrentTimestamp(void);

// - Page Allocation Functions

usize dkOS_GetAllocationGranularity(void);

void *dkOS_Allocate(usize size);
void dkOS_Free(void *address, usize size);

void *dkOS_Reserve(usize size);
bool dkOS_Commit(void *address, usize size);
void dkOS_Decommit(void *address, usize size);
void dkOS_Release(void *address, usize size);

// - Process Functions

u32 dkOS_GetProcessIdByName(dkString8 processName);

// --- Windows Specific ---

DK_IMPL dkResult dkWin32GetLastError(void);

DK_IMPL DK_RAISE dkWinString dkString8FilePathToWin32FilePath(dkAllocator allocator, dkString8 filePath);

// - Time

DK_IMPL dkTimestamp dkTimestamp_fromWindowsFileTime(FILETIME fileTime);

DK_IMPL FILETIME dkTimestamp_toWindowsFileTime(dkTimestamp timestamp);

// - DLL Injection

DK_IMPL DK_RAISE bool dkWin32InjectDll(HANDLE processHandle, dkString8 dllPath);
