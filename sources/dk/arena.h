#pragma once

#include "dk/defines.h"
#include "dk/allocator_types.h"

// === Constants ===

#define DK_ARENA_ALIGNMENT 16ULL
#define DK_BUFFER_ARENA_INTERNAL_SIZE (sizeof(dkBufferArena) + DK_ARENA_ALIGNMENT - 1)

// === Arena Types ===

// --- Buffer Arena ---

typedef struct {
    u8 *memory;
    usize used;
    usize bufferSize;
} dkBufferArena;

// --- Dynamic Arena ---

typedef struct dkArenaChunk dkArenaChunk;
struct dkArenaChunk {
    u8 *memory;
    usize capacity;
    dkArenaChunk *previous;
    dkArenaChunk *next;
};

typedef struct {
    usize used;
    usize chunkSize;
    dkArenaChunk *first;
    dkArenaChunk *last;
    dkArenaChunk *current;
} dkDynamicArena;

// --- Virtual Arena ---

typedef struct {
    u8 *memory;
    usize used;
    usize blockCount;
    usize blockSize;
    usize initialSize;
    usize reservedSize;
} dkVirtualArena;

// --- Tracking Arena ---

typedef struct dkTrackingArenaNode dkTrackingArenaNode;
struct dkTrackingArenaNode {
    usize size;
    dkTrackingArenaNode *next;
    dkTrackingArenaNode *previous;
};

typedef struct {
    dkAllocator backingAllocator;
    dkTrackingArenaNode *first;
    dkTrackingArenaNode *last;
} dkTrackingArena;

// --- Arena ---

typedef enum {
    dkArenaType_Buffer,
    dkArenaType_Dynamic,
    dkArenaType_Virtual,
    dkArenaType_Tracking,
} dkArenaType;

typedef struct {
    dkArenaType type;
    void *internal;
} dkArena;

// --- Temp Regions ---

typedef struct {
    dkArena *arena;
    usize used;
    void *memory;
} dkArenaScratch;

// === Functions ===

// --- Initialization ---

DK_API DK_RAISE dkArena dkArena_InitWithBuffer(void *buffer, usize bufferSize);
DK_API DK_RAISE dkArena dkArena_InitDynamic(usize initialSize, usize chunkSize);
DK_API DK_RAISE dkArena dkArena_InitVirtual(usize initialSize, usize blockSize, usize reservedSize);
DK_API DK_RAISE dkArena dkArena_InitTracking(dkAllocator allocator);

DK_API void dkArena_Deinit(dkArena *arena);

// Creates a buffer arena by allocating (bufferSize + internalSize) bytes in the current stack frame.

#define dkArena_CreateStackBuffer(bufferSize) \
    dkArena_InitWithBuffer((u8[(bufferSize) + DK_BUFFER_ARENA_INTERNAL_SIZE]){0}, (bufferSize) + DK_BUFFER_ARENA_INTERNAL_SIZE)

// --- Manipulation ---

DK_API void *dkArena_Push(dkArena *arena, usize size, usize alignment);

DK_API void dkArena_FreeAll(dkArena *arena);

DK_API void dkArena_Shrink(dkArena *arena);
DK_API void dkArena_Clear(dkArena *arena);

DK_API dkAllocator dkArena_Allocator(dkArena *arena);

// --- Temporary Regions ---

DK_API dkArenaScratch dkArena_BeginScratch(dkArena *arena);
DK_API void dkArena_EndScratch(dkArenaScratch *tempRegion);

DK_IMPL void dkArena_CleanupScratchRegion(dkArenaScratch *scratch);

#if DK_HAS_ATTRIBUTE(cleanup)
    #define dkArena_CreateScratchInScope(arena) \
        dkArenaScratch dkMacroVar(arenaScratch) __attribute__((cleanup(dkArena_CleanupScratchRegion))) = dkArena_BeginScratch(arena);
#else
    #define dkArena_CreateScratchInScope(arena) static_assert(0, "dkArena_CreateScratchInScope not available on this compiler")
#endif
