#include "dk/file.h"

#include "dk/intrinsics.h"

#include <limits.h>

// === Constants ===

// --- Regular ---

#define DK_U64_MAX ULLONG_MAX

// --- Windows Specific ---

#define DK_WIN32_PATH_MAX 32767ull

#define DK_FILETIME_EPOCH_OFFSET       116444736000000000LL
#define DK_FILETIME_TICKS_PER_SECOND   10_000_000LL

// === Types ===

typedef struct {
    HANDLE handle;
    dkFileAccessFlags accessFlags;
    u8 padding[4];
} dkFileImpl;

typedef struct {
    void *data;
    u64 size;
    HANDLE mappingHandle;
    u8 padding[8];
} dkFileMappingImpl;

static_assert(sizeof(dkFileImpl) == sizeof(dkFile),
    "dk/file.c: dkFileImpl does not match the size of dkFile.");

static_assert(sizeof(dkFileMappingImpl) == sizeof(dkFileMapping),
    "dk/file.c: dkFileMappingImpl does not match the size of dkFileMapping.");

// === Internal ===

static SRWLOCK g_currentDirectoryLock = {0};

// === Functions ===

// --- File Paths ---

DK_API dkString8 dkGetDirectoryFromFilePath(dkString8 path) {
    if (dkString8_IsEmpty(path)) return path;

    for (usize i = path.length; i > 0; --i) {
        u8 c = path.data[i - 1];
        if (c == '/' || c == '\\') {
            return (dkString8) { .data = path.data, .length = i };
        }
    }

    return (dkString8) {};
}

DK_API dkString8 dkGetFileNameFromFilePath(dkString8 path) {
    if (dkString8_IsEmpty(path)) return path;

    for (usize i = path.length; i > 0; --i) {
        u8 c = path.data[i - 1];
        if (c == '/' || c == '\\') {
            return (dkString8) { .data = path.data + i, .length = path.length - i };
        }
    }

    return path;
}

DK_API DK_RAISE dkString8 dkJoinTwoFilePaths(dkAllocator allocator, dkString8 a, dkString8 b) {
    dkString8 paths[] = {a, b};
    return dkJoinFilePaths(allocator, paths, 2);
}

DK_API DK_RAISE dkString8 dkJoinFilePaths(dkAllocator allocator, dkString8 *paths, usize count) {
    if (!count || !paths) {
        dkSetResultToEnum(InvalidArgument);
        return (dkString8) {0};
    }

    usize exactLength = 0;
    bool lastEndedWithSeperator = false;
    for (usize i = 0; i < count; ++i) {
        dkString8 path = paths[i];
        if (path.length == 0) continue;

        bool startsWithSeperator = (path.data[0] == '/' || path.data[0] == '\\');
        usize startIndex = 0;

        if (lastEndedWithSeperator && startsWithSeperator) {
            startIndex = 1;
        } else if (!lastEndedWithSeperator && !startsWithSeperator && exactLength > 0) {
            exactLength += 1;
        }

        exactLength += (path.length - startIndex);
        lastEndedWithSeperator = (path.data[path.length - 1] == '/' || path.data[path.length - 1] == '\\');
    }

    if (exactLength == 0) return (dkString8) {0};
    dkString8 result = dkString8_AllocateBuffer(allocator, exactLength);
    if (!dkResultIsSuccess()) return (dkString8){0};

    usize writeIndex = 0;
    lastEndedWithSeperator = false;
    for (u64 i = 0; i < count; ++i) {
        dkString8 path = paths[i];
        if (path.length == 0) continue;

        bool startsWithSeperator = (path.data[0] == '/' || path.data[0] == '\\');
        usize startIndex = 0;

        if (lastEndedWithSeperator && startsWithSeperator) {
            startIndex = 1;
        } else if (!lastEndedWithSeperator && !startsWithSeperator && writeIndex > 0) {
            (dkCast(u8*) result.data)[writeIndex++] = '/'; // TODO: Potentially make this `\` on Windows? Probably fine.
        }

        usize copyLength = path.length - startIndex;
        dkMemoryCopy(dkCast(void*) (result.data + writeIndex), path.data + startIndex, copyLength);
        writeIndex += copyLength;

        lastEndedWithSeperator = (path.data[path.length - 1] == '/' || path.data[path.length - 1] == '\\');
    }

    return result;
}

// TODO: Check code around DK_WIN32_PATH_MAX better!!!

dkString8 dkGetAbsoluteFilePath(dkAllocator allocator, dkString8 relativePath) {
    dkWinString relativePathUTF16 = dkString8FilePathToWin32FilePath(dk_context.tempAllocator, relativePath);
    if (!dkResultIsSuccess()) return (dkString8) {};
    dkWinString absolutePathUTF16 = dkWinString_AllocateBuffer(dk_context.tempAllocator, DK_WIN32_PATH_MAX);
    if (!dkResultIsSuccess()) return (dkString8) {};

    DWORD newPathLength = GetFullPathNameW(
        relativePathUTF16.data,
        dkCast(DWORD) (absolutePathUTF16.length + 1),
        dkCast(wchar_t*) absolutePathUTF16.data,
        null
    );
    if (!newPathLength) {
        dkSetResult(dkWin32GetLastError());
        return (dkString8) {};
    }

    absolutePathUTF16.length = newPathLength;
    return dkWinString_ToString8(allocator, absolutePathUTF16);
}

dkString8 dkGetExecutablePath(dkAllocator allocator) {
    dkWinString exePathUTF16 = dkWinString_AllocateBuffer(dk_context.tempAllocator, DK_WIN32_PATH_MAX);
    if (!dkResultIsSuccess()) return (dkString8) {};

    DWORD pathLength = GetModuleFileNameW(null, dkCast(wchar_t*) exePathUTF16.data, dkCast(DWORD) exePathUTF16.length + 1);
    if (!pathLength) {
        dkSetResult(dkWin32GetLastError());
        return (dkString8) {};
    }

    exePathUTF16.length = pathLength;
    return dkWinString_ToString8(allocator, exePathUTF16);
}

dkString8 dkGetWorkingDirectory(dkAllocator allocator) {
    DWORD bufferSize = GetCurrentDirectoryW(0, null);
    if (!bufferSize) {
        dkSetResult(dkWin32GetLastError());
        return (dkString8) {};
    }

    dkWinString workingDirectoryUTF16 = dkWinString_AllocateBuffer(dk_context.tempAllocator, bufferSize - 1);
    DWORD written = GetCurrentDirectoryW(bufferSize, dkCast(wchar_t*) workingDirectoryUTF16.data);
    if (!written) {
        dkSetResult(dkWin32GetLastError());
        return (dkString8) {};
    }

    return dkWinString_ToString8(allocator, workingDirectoryUTF16);
}

// --- File Queries ---

dkFileInfo dkGetFileInfo(dkString8 filePath) {
    if (dkString8_IsEmpty(filePath)) {
        dkSetResultToEnum(InvalidArgument);
        return (dkFileInfo) {};
    }

    dkWinString filePathUTF16 = dkString8FilePathToWin32FilePath(dk_context.tempAllocator, filePath);
    if (!dkResultIsSuccess()) return (dkFileInfo) {};

    WIN32_FILE_ATTRIBUTE_DATA fileData = {0};
    if (!GetFileAttributesExW(filePathUTF16.data, GetFileExInfoStandard, &fileData)) {
        dkSetResult(dkWin32GetLastError());
        return (dkFileInfo) {};
    }

    return (dkFileInfo) {
        .size = (dkCast(u64) fileData.nFileSizeHigh << 32) | fileData.nFileSizeLow,
        .createdTime = dkTimestamp_fromWindowsFileTime(fileData.ftCreationTime),
        .modifiedTime = dkTimestamp_fromWindowsFileTime(fileData.ftLastWriteTime),
        .isDirectory = !!(fileData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY),
        .isReadOnly = !!(fileData.dwFileAttributes & FILE_ATTRIBUTE_READONLY),
    };
}

usize dkGetFileSize(dkString8 filePath) {
    if (dkString8_IsEmpty(filePath)) {
        dkSetResultToEnum(InvalidArgument);
        return 0;
    }

    dkWinString filePathUTF16 = dkString8FilePathToWin32FilePath(dk_context.tempAllocator, filePath);
    if (!dkResultIsSuccess()) return 0;

    WIN32_FILE_ATTRIBUTE_DATA fileData = {0};
    if (!GetFileAttributesExW(filePathUTF16.data, GetFileExInfoStandard, &fileData)) {
        dkSetResult(dkWin32GetLastError());
        return 0;
    }

    return (dkCast(u64) fileData.nFileSizeHigh << 32) | fileData.nFileSizeLow;
}

bool dkFileExists(dkString8 filePath) {
    dkFileInfo info = dkGetFileInfo(filePath);
    return dkResultIsSuccess() && !info.isDirectory;
}

// --- Non-Stateful I/O ---

usize dkReadFileIntoBuffer(dkString8 filePath, u8 *buffer, usize bufferSize) {
    if (!buffer || !bufferSize || dkString8_IsEmpty(filePath)) {
        dkSetResultToEnum(InvalidArgument);
        return 0;
    }

    dkFileInfo fileInfo = dkGetFileInfo(filePath);
    if (!dkResultIsSuccess()) return 0;

    dkFile file = dkFile_Open(filePath, dkFileAccessFlags_Read);
    if (!dkResultIsSuccess()) return 0;

    usize bytesToRead = fileInfo.size > bufferSize ? bufferSize: fileInfo.size;
    usize bytesRead = dkFile_Read(&file, buffer, bytesToRead);
    dkFile_Close(&file);

    if (dkResultIsSuccess() && fileInfo.size > bufferSize)
        dkSetResultToEnum(Incomplete);

    return bytesRead;
}

usize dkWriteBufferIntoFile(dkString8 filePath, u8 *buffer, usize bufferSize) {
    if (!buffer || !bufferSize || dkString8_IsEmpty(filePath)) {
        dkSetResultToEnum(InvalidArgument);
        return 0;
    }

    dkFile file = dkFile_Open(filePath, dkFileAccessFlags_Write);
    if (!dkResultIsSuccess()) return 0;

    // Can fail here, but is cadkt by dkFile_Write, then passed to the calling user
    usize bytesWritten = dkFile_Write(&file, buffer, bufferSize);
    dkFile_Close(&file);
    return bytesWritten;
}

// --- Files ---

// - Init/Deinit

dkFile dkFile_Open(dkString8 filePath, dkFileAccessFlags flags) {
    if (dkString8_IsEmpty(filePath) || !flags) {
        dkSetResultToEnum(InvalidArgument);
        return (dkFile) {};
    }

    dkWinString filePathUTF16 = dkString8FilePathToWin32FilePath(dk_context.tempAllocator, filePath);
    if (!dkResultIsSuccess()) return (dkFile) {};

    DWORD desiredAccess = 0;
    if (flags & dkFileAccessFlags_Read)
        desiredAccess |= GENERIC_READ;
    if (flags & dkFileAccessFlags_Write)
        desiredAccess |= GENERIC_WRITE;

    DWORD shareMode = 0;
    if (flags & dkFileAccessFlags_Shared)
        shareMode = FILE_SHARE_READ;

    SECURITY_ATTRIBUTES securityAttributes = {
        .nLength = sizeof(SECURITY_ATTRIBUTES),
    };

    DWORD creationDisposition = OPEN_EXISTING;
    if (flags & dkFileAccessFlags_CreateNew)
        creationDisposition = CREATE_ALWAYS;

    HANDLE file = CreateFileW(
        filePathUTF16.data,
        desiredAccess,
        shareMode,
        &securityAttributes,
        creationDisposition,
        FILE_ATTRIBUTE_NORMAL,
        null
    );

    if (file == INVALID_HANDLE_VALUE) {
        dkSetResult(dkWin32GetLastError());
        return (dkFile) {};
    }

    dkFileImpl internal = {
        .handle = file,
        .accessFlags = flags,
    };
    dkFile result = {};
    dkMemoryCopy(&result, &internal, sizeof(dkFileImpl));
    return result;
}

void dkFile_Close(dkFile *file) {
    if (!file) return;
    dkFileImpl *internal = dkCast(dkFileImpl*) file;
    CloseHandle(internal->handle);
    *file = (dkFile) {0};
}

// - Properties

DK_API bool dkFile_CanRead(dkFile *file) {
    if (!file) return false;
    dkFileImpl *fileImpl = dkCast(dkFileImpl*) file;
    return fileImpl->accessFlags & dkFileAccessFlags_Read;
}

DK_API bool dkFile_CanWrite(dkFile *file) {
    if (!file) return false;
    dkFileImpl *fileImpl = dkCast(dkFileImpl*) file;
    return fileImpl->accessFlags & dkFileAccessFlags_Write;
}

// - Read/Write

usize dkFile_Read(dkFile *file, u8 *buffer, usize size) {
    if (!file || !buffer || !size) {
        dkSetResultToEnum(InvalidArgument);
        return 0;
    }

    dkFileImpl *internal = dkCast(dkFileImpl*) file;

    DWORD bytesRead = 0;
    if (!ReadFile(internal->handle, buffer, dkCast(DWORD) size, &bytesRead, null)) {
        dkSetResultToEnum(OSCallFailed);
        return 0;
    }

    return bytesRead;
}

usize dkFile_Write(dkFile *file, const u8 *buffer, usize size) {
    if (!file || !buffer || !size) {
        dkSetResultToEnum(InvalidArgument);
        return 0;
    }

    dkFileImpl *internal = dkCast(dkFileImpl*) file;

    DWORD bytesWritten = 0;
    if (!WriteFile(internal->handle, buffer, dkCast(DWORD) size, &bytesWritten, null))
        return dkResult_OSCallFailed;

    return bytesWritten;
}

void dkFile_Flush(dkFile *file) {
    if (!file) {
        dkSetResultToEnum(InvalidArgument);
        return;
    }

    dkFileImpl *impl = dkCast(dkFileImpl*) file;
    if (!impl->handle || impl->handle == INVALID_HANDLE_VALUE) {
        dkSetResultToEnum(InvalidFile);
        return;
    }

    if (!FlushFileBuffers(impl->handle)) {
        dkSetResult(dkWin32GetLastError());
    }
}

// - File Movement

usize dkFile_GetPosition(dkFile *file) {
    if (!file) {
        dkSetResultToEnum(InvalidArgument);
        return 0;
    }

    dkFileImpl *internal = dkCast(dkFileImpl*) file;

    LARGE_INTEGER result = {0};
    if (!SetFilePointerEx(internal->handle, (LARGE_INTEGER){0}, &result, FILE_CURRENT)) {
        dkSetResult(dkWin32GetLastError());
        return DK_FILE_ERROR;
    }

    return result.QuadPart;
}

void dkFile_SetPosition(dkFile *file, usize position) {
    if (!file) {
        dkSetResultToEnum(InvalidArgument);
        return;
    }

    dkFileImpl *internal = dkCast(dkFileImpl*) file;

    LARGE_INTEGER win32Position = {.QuadPart = dkCast(i64) position};
    if (!SetFilePointerEx(internal->handle, win32Position, null, FILE_BEGIN)) {
        dkSetResult(dkWin32GetLastError());
    }
}

void dkFile_Rewind(dkFile *file) {
    if (!file) {
        dkSetResultToEnum(InvalidArgument);
        return;
    }

    dkFileImpl *internal = dkCast(dkFileImpl*) file;
    if (!SetFilePointerEx(internal->handle, (LARGE_INTEGER){0}, null, FILE_BEGIN)) {
        dkSetResultToEnum(OSCallFailed);
    }
}

void dkFile_SeekToEnd(dkFile *file) {
    if (!file) {
        dkSetResultToEnum(InvalidArgument);
        return;
    }

    dkFileImpl *internal = dkCast(dkFileImpl*) file;
    if (!SetFilePointerEx(internal->handle, (LARGE_INTEGER){0}, null, FILE_END)) {
        dkSetResultToEnum(OSCallFailed);
    }
}

// - Memory Mapping

dkFileMapping dkFile_CreateMapping(dkFile *file) {
    if (!file) {
        dkSetResultToEnum(InvalidArgument);
        return (dkFileMapping) {};
    }

    dkFileImpl *internal = dkCast(dkFileImpl*) file;
    if (!(internal->accessFlags & dkFileAccessFlags_Read)) {
        dkSetResultToEnum(InvalidFilePermissions);
        return (dkFileMapping) {};
    }

    LARGE_INTEGER fileSize = {0};
    if (!GetFileSizeEx(internal->handle, &fileSize)) {
        dkSetResultToEnum(OSCallFailed);
        return (dkFileMapping) {};
    }

    DWORD protect = 0;
    DWORD mapAccess = internal->accessFlags & dkFileAccessFlags_Write ? FILE_MAP_WRITE : FILE_MAP_READ;
    if (internal->accessFlags & dkFileAccessFlags_Execute) {
        protect = internal->accessFlags & dkFileAccessFlags_Write ? PAGE_EXECUTE_READWRITE : PAGE_EXECUTE_READ;
        mapAccess |= FILE_MAP_EXECUTE;
    } else {
        protect = internal->accessFlags & dkFileAccessFlags_Write ? PAGE_READWRITE : PAGE_READONLY;
    }

    HANDLE mappingHandle = CreateFileMappingW(internal->handle, null, protect, 0, 0, null);
    if (!mappingHandle) {
        dkSetResult(dkWin32GetLastError());
        return (dkFileMapping) {};
    }

    void *mappedView = MapViewOfFile(mappingHandle, mapAccess, 0, 0, 0);
    if (!mappedView) {
        CloseHandle(mappingHandle);
        dkSetResult(dkWin32GetLastError());
        return (dkFileMapping) {};
    }

    dkFileMappingImpl fileMapping = {
        .data = mappedView,
        .size = fileSize.QuadPart,
        .mappingHandle = mappingHandle,
    };
    return *(dkCast(dkFileMapping*) &fileMapping);
}

dkFileMapping dkCreateFileMapping(dkString8 filePath, dkFileAccessFlags flags) {
    if (dkString8_IsEmpty(filePath) || !flags) {
        dkSetResultToEnum(InvalidArgument);
        return (dkFileMapping) {};
    }

    dkFile file = dkFile_Open(filePath, flags);
    if (!dkResultIsSuccess()) return (dkFileMapping) {};

    dkFileMapping result = dkFile_CreateMapping(&file);
    dkFile_Close(&file);
    return result;
}

void dkCloseFileMapping(dkFileMapping *fileMapping) {
    if (!fileMapping) return;
    dkFileMappingImpl *internal = dkCast(dkFileMappingImpl*) fileMapping;
    if (internal->data)
        UnmapViewOfFile(internal->data);
    if (internal->mappingHandle)
        CloseHandle(internal->mappingHandle);
}
