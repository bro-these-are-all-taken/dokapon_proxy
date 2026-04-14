#pragma once

#include "dk/defines.h"
#include "dk/string.h"
#include "dk/file.h"
#include "dk/logger_types.h"

#include "dk/context.h"

// === Types ===

typedef struct {
    u8 *buffer;
    usize capacity;
    usize used;
} dkMemoryLogger;

// === Functions ===

// --- Generic API ---

#define dkLog(logger, level, string)   \
_Generic((string),                     \
    dkString8:      dkLogString8,      \
    dkCString:      dkLogCString,      \
    dkString16:     dkLogString16,     \
    dkWinString:    dkLogWinString,    \
    char*:          dkLogRawCString,   \
    const char*:    dkLogRawCString,   \
    wchar_t*:       dkLogRawWinString, \
    const wchar_t*: dkLogRawWinString  \
)(logger, level, string)

#define dkContextLog(level, string) dkLog(&dk_context.logger, level, string)

// Doesn't support custom string types directly, could write a wrapper around this
// but I'd rather keep it small for this project.

// NOTE: If things break, add a proper define for the format attribute for dkLogFmt
//       instead of having a raw attribute this high.

#if DK_HAS_ATTRIBUTE(format)
    __attribute__((format(printf, 3, 4)))
#endif

DK_IMPL DK_USES_TEMP DK_RAISE void dkLogFmt(dkLogger *logger, dkLogLevel level, const char *fmt, ...);

#define dkContextLogFmt(level, string, ...) \
    dkLogFmt(&dk_context.logger, level, string __VA_OPT__(,) __VA_ARGS__)

// --- Formatted Logging Wrappers ---

#define dkLogDebugFmt(fmt, ...) dkContextLogFmt(dkLogLevel_Debug, fmt, ##__VA_ARGS__)
#define dkLogInfoFmt(fmt, ...)  dkContextLogFmt(dkLogLevel_Info,  fmt, ##__VA_ARGS__)
#define dkLogWarnFmt(fmt, ...)  dkContextLogFmt(dkLogLevel_Warning, fmt, ##__VA_ARGS__)
#define dkLogErrorFmt(fmt, ...) dkContextLogFmt(dkLogLevel_Error, fmt, ##__VA_ARGS__)
#define dkLogFatalFmt(fmt, ...) dkContextLogFmt(dkLogLevel_Fatal, fmt, ##__VA_ARGS__)

// --- String Object Logging Wrappers ---

#define dkLogDebug(string) dkContextLog(dkLogLevel_Debug, string)
#define dkLogInfo(string)  dkContextLog(dkLogLevel_Info,  string)
#define dkLogWarn(string)  dkContextLog(dkLogLevel_Warning, string)
#define dkLogError(string) dkContextLog(dkLogLevel_Error, string)
#define dkLogFatal(string) dkContextLog(dkLogLevel_Fatal, string)

// --- Logger Creation ---

// TODO: This should probably take a config struct long term

DK_API dkLogger dkConsoleLogger_Create(dkLogLevel lowestLevel);

DK_API DK_RAISE dkLogger dkFileLogger_Create(dkFile *file, dkLogLevel lowestLevel);

// --- Wrapper Functions ---

DK_INLINE bool dkSkipLog(dkLogger *logger, dkLogLevel level) {
    return !logger || !logger->logFn || logger->lowestLogLevel > level;
}

DK_INLINE void dkLogString8(dkLogger *logger, dkLogLevel level, dkString8 string) {
    if (dkSkipLog(logger, level)) return;
    logger->logFn(logger, level, string);
}

DK_INLINE DK_USES_TEMP void dkLogString16(dkLogger *logger, dkLogLevel level, dkString16 string) {
    if (dkSkipLog(logger, level)) return;
    dkString8 stringUTF8 = dkString16_ToString8(dk_context.tempAllocator, string);
    if (!dkResultIsSuccess()) return;
    logger->logFn(logger, level, stringUTF8);
}

DK_INLINE void dkLogCString(dkLogger *logger, dkLogLevel level, dkCString string) {
    if (dkSkipLog(logger, level)) return;
    dkString8 stringUTF8 = dkCString_ToString8(string);
    logger->logFn(logger, level, stringUTF8);
}

DK_INLINE DK_USES_TEMP void dkLogWinString(dkLogger *logger, dkLogLevel level, dkWinString string) {
    if (dkSkipLog(logger, level)) return;
    dkString8 stringUTF8 = dkWinString_ToString8(dk_context.tempAllocator, string);
    if (!dkResultIsSuccess()) return;
    logger->logFn(logger, level, stringUTF8);
}

DK_INLINE void dkLogRawCString(dkLogger *logger, dkLogLevel level, const char *string) {
    if (dkSkipLog(logger, level)) return;
    dkString8 wrappedString = dkString8_FromRawCString(string);
    logger->logFn(logger, level, wrappedString);
}

DK_INLINE DK_USES_TEMP void dkLogRawWinString(dkLogger *logger, dkLogLevel level, const wchar_t *string) {
    if (dkSkipLog(logger, level)) return;
    dkString16 wrappedString = dkString16_FromRawWinString(string);
    dkString8 stringUTF8 = dkString16_ToString8(dk_context.tempAllocator, wrappedString);
    if (!dkResultIsSuccess()) return;
    logger->logFn(logger, level, stringUTF8);
}
