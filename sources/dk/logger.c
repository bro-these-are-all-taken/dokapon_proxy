#include "dk/logger.h"

#include "dk/intrinsics.h"
#include "dk/platform.h"

#include <stdio.h>
#include <stdarg.h>

// === Functions ===

// --- Generic API ---

DK_IMPL DK_USES_TEMP DK_RAISE void dkLogFmt(dkLogger *logger, dkLogLevel level, const char *fmt, ...) {
    if (dkSkipLog(logger, level)) return;

    va_list args;
    va_start(args, fmt);

    va_list argsCopy;
    va_copy(argsCopy, args);
    i32 bufferSize = vsnprintf(null, 0, fmt, argsCopy);
    va_end(argsCopy);

    if (bufferSize < 0) {
        va_end(args);
        dkSetResultToEnum(InvalidEncoding);
        return;
    }

    dkCString outputBuffer = dkCString_AllocateBuffer(dk_context.tempAllocator, bufferSize);
    if (!dkResultIsSuccess()) {
        va_end(args);
        return;
    }

    vsnprintf(dkCast(char*) outputBuffer.data, outputBuffer.length + 1, fmt, args);
    va_end(args);

    dkString8 formattedString = dkCString_ToString8(outputBuffer);
    logger->logFn(logger, level, formattedString);
}

// --- Logger Creation ---

// - Console Logger

DK_INTERNAL void dkConsoleLogger_LogFn(dkLogger *logger, dkLogLevel level, dkString8 string) {
    FILE *stream = (level >= dkLogLevel_Error) ? stderr : stdout;

    fwrite(string.data, 1, string.length, stream);
    fwrite("\n", 1, 1, stream);
}

DK_API dkLogger dkConsoleLogger_Create(dkLogLevel lowestLevel) {
    return (dkLogger) {
            .internal = null,
            .lowestLogLevel = lowestLevel,
            .logFn = dkConsoleLogger_LogFn
    };
}

// - File Logger

DK_INTERNAL void dkFileLogger_LogFn(dkLogger *logger, dkLogLevel level, dkString8 string) {
    dkFile *file = dkCast(dkFile*) logger->internal;
    if (!file) return;

    dkFile_Write(file, string.data, string.length);
    dkFile_Write(file, dkCast(const u8*) u8"\n", 1);
    dkFile_Flush(file); // hack, this should not flush on every log update!!!
}

DK_API DK_RAISE dkLogger dkFileLogger_Create(dkFile *file, dkLogLevel lowestLevel) {
    if (!file || !dkFile_CanWrite(file)) {
        dkSetResultToEnum(InvalidArgument);
        return (dkLogger) {};
    }

    return (dkLogger) {
            .internal = file,
            .lowestLogLevel = lowestLevel,
            .logFn = dkFileLogger_LogFn,
    };
}
