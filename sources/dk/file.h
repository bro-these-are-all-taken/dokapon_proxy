#pragma once

#include "dk/defines.h"
#include "dk/context.h"
#include "dk/string.h"
#include "dk/platform.h"

#define DK_FILE_ERROR DK_U64_MAX

typedef struct {
    u8 internal[16];
} dkFile;

typedef struct {
    void *data;
    u64 size;
    u8 internal[16];
} dkFileMapping;

typedef enum {
    dkFileAccessFlags_Read      = dkNthBit(0),
    dkFileAccessFlags_Write     = dkNthBit(1),
    dkFileAccessFlags_Execute   = dkNthBit(2),
    dkFileAccessFlags_Shared    = dkNthBit(3),
    dkFileAccessFlags_CreateNew = dkNthBit(4),
    dkFileAccessFlags_ReadWrite = dkFileAccessFlags_Read | dkFileAccessFlags_Write,
} dkFileAccessFlagBits;
typedef i32 dkFileAccessFlags;

typedef enum {
    dkFileSeekMode_Begin,
    dkFileSeekMode_Current,
    dkFileSeekMode_End,
} dkFileSeekMode;

typedef struct {
    u64 size;
    dkTimestamp createdTime;
    u64 modifiedTime;
    bool isDirectory;
    bool isReadOnly;
} dkFileInfo;

// === Functions ===

// --- File Paths ---

// Returns the directory path INCLUDING the trailing slash (e.g. "C:/folder/file.txt" -> "C:/folder/")

DK_API dkString8 dkGetDirectoryFromFilePath(dkString8 path);

// Returns JUST the file name (e.g. "C:/folder/file.txt" -> "file.txt")

DK_API dkString8 dkGetFileNameFromFilePath(dkString8 path);

DK_API DK_USES_TEMP DK_RAISE dkString8 dkGetAbsoluteFilePath(dkAllocator allocator, dkString8 relativePath);

DK_API DK_RAISE dkString8 dkNormalizeFilePath(dkAllocator allocator, dkString8 path);

DK_API DK_RAISE dkString8 dkJoinTwoFilePaths(dkAllocator allocator, dkString8 a, dkString8 b);
DK_API DK_RAISE dkString8 dkJoinFilePaths(dkAllocator allocator, dkString8 *filePaths, usize filePathCount);

DK_API DK_USES_TEMP DK_RAISE dkString8 dkGetExecutablePath(dkAllocator allocator);

DK_API DK_USES_TEMP DK_RAISE dkString8 dkGetWorkingDirectory(dkAllocator allocator);
DK_API DK_RAISE void dkSetWorkingDirectory(dkString8 path);

// --- File Queries ---

DK_API DK_USES_TEMP DK_RAISE dkFileInfo dkGetFileInfo(dkString8 filePath);
DK_API DK_USES_TEMP DK_RAISE usize dkGetFileSize(dkString8 filePath);

// TODO: Rethink API for this, would be nice if I could do `if (dk_fileExists(/* ... */))`.
//       This is still an issue, as this function's result is influenced by `dk_context.lastResult`.
DK_API DK_USES_TEMP DK_RAISE bool dkFileExists(dkString8 filePath);

// --- Non-Stateful I/O ---

// `usize` results are the number of bytes read/written into the buffer/file.

DK_API DK_USES_TEMP DK_RAISE usize dkReadFileIntoBuffer(dkString8 filePath, u8 *buffer, usize bufferSize);
DK_API DK_RAISE dkString8 dkReadFileIntoString8(dkAllocator allocator, dkString8 filePath);

DK_API DK_USES_TEMP DK_RAISE usize dkWriteBufferIntoFile(dkString8 filePath, u8 *buffer, usize bufferSize);
DK_API DK_RAISE usize dkWriteString8IntoFile(dkString8 filePath, dkString8 contents);

// --- Files ---

// - Init/Deinit

DK_API DK_USES_TEMP DK_RAISE dkFile dkFile_Open(dkString8 filePath, dkFileAccessFlags flags);
DK_API void dkFile_Close(dkFile *file);

// - Properties

DK_API bool dkFile_CanRead(dkFile *file);
DK_API bool dkFile_CanWrite(dkFile *file);

// - Read/Write

DK_API DK_RAISE usize dkFile_Read(dkFile *file, u8 *buffer, usize size);
DK_API DK_RAISE usize dkFile_Write(dkFile *file, const u8 *buffer, usize size);
DK_API DK_RAISE void dkFile_Flush(dkFile *file);

// - File Movement

DK_API DK_RAISE usize dkFile_GetPosition(dkFile *file);
DK_API DK_RAISE void  dkFile_SetPosition(dkFile *file, usize position);

DK_API DK_RAISE void dkFile_Rewind(dkFile *file);
DK_API DK_RAISE void dkFile_SeekToEnd(dkFile *file);

// - Memory Mapping

// TODO: This API works well using Win32, but check that it can translate correctly to other userspace OS calls.

DK_API DK_RAISE dkFileMapping dkFile_CreateMapping(dkFile *file);
DK_API DK_USES_TEMP DK_RAISE dkFileMapping dkCreateFileMapping(dkString8 filePath, dkFileAccessFlags flags);

DK_API void dkCloseFileMapping(dkFileMapping *fileMapping);

// --- Directories ---

DK_API DK_RAISE bool dkDirectoryExists(dkString8 dirPath);

DK_API DK_RAISE bool dkCreateDirectory(dkString8 dirPath);
DK_API DK_RAISE void dkDeleteDirectory(dkString8 dirPath);
