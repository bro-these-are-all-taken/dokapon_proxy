#include "dk/context.h"

#include "dk/allocator.h"
#include "dk/logger.h"

// === Constants ===

#define DK_GIGABYTE 1073741824ULL
#define DK_MEGABYTE 1048576ULL
#define DK_KILOBYTE 1024ULL

thread_local dkContext dk_context = {};

// === Functions ===

DK_IMPL DK_RAISE void dkContext_InitDefault(void) {
    dk_context = (dkContext) {};
    dk_context.arena = dkArena_InitVirtual(DK_MEGABYTE, DK_MEGABYTE * 16, DK_GIGABYTE);
    if (!dkResultIsSuccess()) return;
    dk_context.allocator = dkAllocator_LibC();
    dk_context.tempAllocator = dkArena_Allocator(&dk_context.arena);
    dk_context.logger = dkConsoleLogger_Create(dkLogLevel_Debug);
}

DK_IMPL void dkContext_DeinitDefault(void) {
    dkArena_Deinit(&dk_context.arena);
    dk_context = (dkContext) {};
}
