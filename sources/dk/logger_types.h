#pragma once

#include "dk/defines.h"

#include "dk/string.h"

// === Types ===

typedef enum {
    dkLogLevel_Debug   = 0,
    dkLogLevel_Info    = 10,
    dkLogLevel_Warning = 20,
    dkLogLevel_Error   = 30,
    dkLogLevel_Fatal   = 40,
} dkLogLevel;

typedef struct dkLogger dkLogger;
struct dkLogger {
    void *internal;
    dkLogLevel lowestLogLevel;
    void (*logFn)(dkLogger *logger, dkLogLevel logLevel, dkString8 string);
};
