#pragma once

#include "dk/defines.h"

#include "dk/allocator_types.h"
#include "dk/logger_types.h"
#include "dk/arena.h"

// === Result Types ===

#define DK_RESULT_TYPES                                                       \
    DK_RESULT_X_MACRO(Success, 0, "Success")                                  \
    DK_RESULT_X_MACRO(Incomplete, 1, "Incomplete")                            \
    /* Memory Error Types */                                                  \
    DK_RESULT_X_MACRO(OutOfMemory, -1, "Out of Memory")                       \
    DK_RESULT_X_MACRO(BufferTooSmall, -2, "Buffer Too Small")                 \
    /* String Error Types */                                                  \
    DK_RESULT_X_MACRO(InvalidUnicode, -3, "Invalid Unicode")                  \
    DK_RESULT_X_MACRO(InvalidEncoding, -4, "Invalid Encoding")                \
    DK_RESULT_X_MACRO(IncompleteSequence, -5, "Incomplete Unicode Sequence")  \
    DK_RESULT_X_MACRO(UnpairedSurrogate, -6, "Unpaired Surrogate Character")  \
    DK_RESULT_X_MACRO(EncodedSurrogate, -7, "Encoded a Surrogate Character")  \
    /* File Error Types */                                                    \
    DK_RESULT_X_MACRO(InvalidFilePermissions, -8, "Invalid File Permissions") \
    DK_RESULT_X_MACRO(PermissionDenied, -9, "Permission Denied")              \
    DK_RESULT_X_MACRO(AlreadyExists, -10, "Already Exists")                   \
    DK_RESULT_X_MACRO(NotExists, -11, "Does Not Exist")                       \
    DK_RESULT_X_MACRO(ClosedPipe, -12, "Closed Pipe")                         \
    DK_RESULT_X_MACRO(TimeOut, -13, "Timeout")                                \
    DK_RESULT_X_MACRO(Unsupported, -14, "Unsupported")                        \
    DK_RESULT_X_MACRO(EndOfFile, -15, "End of File")                          \
    DK_RESULT_X_MACRO(InvalidFile, -16, "Invalid File")                       \
    DK_RESULT_X_MACRO(InvalidOffset, -17, "Invalid Offset")                   \
    /* TODO: Sort these errors!!! */                                          \
    DK_RESULT_X_MACRO(Unreachable, -18, "Unreachable Code Path")              \
    DK_RESULT_X_MACRO(IntegerOverflow, -19, "Integer Overflow")               \
    DK_RESULT_X_MACRO(OSCallFailed, -20, "OS Call Failed")                    \
    DK_RESULT_X_MACRO(UnknownError, -21, "Unknown Error")                     \
    DK_RESULT_X_MACRO(InvalidArgument, -22, "Invalid Argument")               \
    DK_RESULT_X_MACRO(NotImplemented, -23, "Not Implemented")

#define DK_RESULT_X_MACRO(type, errorCode, ignored) dkResult_##type = errorCode,

typedef enum {
    DK_RESULT_TYPES
} dkResult;

#undef DK_RESULT_X_MACRO

// === Context ===

typedef struct {
    dkResult lastResult;
    dkArena arena; // TODO: Replace with void*
    dkLogger logger;
    dkAllocator allocator;
    dkAllocator tempAllocator;
} dkContext;

// === Globals ===

// It makes more sense to access this globally rather than expose getters/setters so
// we can get similar semantics to Odin's `context`.

extern thread_local dkContext dk_context;

// === Result Macros ===

#define dkResultIsSuccess() ((dk_context.lastResult) == dkResult_Success)
#define dkResultIsSuccessType(result) ((result) >= 0)

#define dkSetResult(result) do{dk_context.lastResult=(result);}while(0)
#define dkSetResultToEnum(resultType) do{dk_context.lastResult=dkResult_##resultType;}while(0)

#define dkResetResult() do{dk_context.lastResult=dkResult_Success;}while(0)

#define dkMatchesResult(resultType) (dk_context.lastResult == dkResult_##resultType)

#define dkResultMatches(...) \
    dkConcat(dkResultMatchesImpl, __VA_OPT__(0))(__VA_ARGS__)

#define dkResultMatchesImpl(...) static_assert(0, "dkResultMatchesImpl: Expected at least one argument.")
#define dkResultMatchesImpl0(...) (dkMetaJoin(dkMatchesResult, ||, __VA_ARGS__))

// === Functions ===

DK_IMPL DK_RAISE void dkContext_InitDefault(void);

DK_IMPL void dkContext_DeinitDefault(void);
