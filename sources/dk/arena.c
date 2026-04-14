#include "dk/arena.h"

#include "dk/context.h"
#include "dk/allocator.h"
#include "dk/platform.h"

// === Constants ===

#define DK_ARENA_ALIGNMENT 16ULL

// === Implementation ===

// --- Helper Functions ---

DK_INLINE void *dkAlignPointer(void *pointer, uintptr alignment) {
    return dkCast(void*) ((dkCast(uintptr) pointer + (alignment - 1)) & ~(alignment - 1));
}

// TODO: These need specialisations for signed and unsigned types to be truly generic!!!

u64 dkDivideCeil(u64 dividend, u64 divisor) {
    return (dividend + divisor - 1) / divisor;
}

u64 dkNearestMultipleCeilU64(u64 value, u64 multiple) {
    return ((value + multiple - 1) / multiple) * multiple;
}

usize dkGetAlignmentOffsetPtr(void *address, uintptr alignment) {
    usize alignedPosition = (dkCast(uintptr) address + alignment - 1) & ~(alignment - 1);
    return alignedPosition - dkCast(uintptr) address;
}

usize dkGetAlignmentOffset(uintptr address, uintptr alignment) {
    usize alignedPosition = (address + alignment - 1) & ~(alignment - 1);
    return alignedPosition - address;
}



// --- BufferArena ---

DK_INTERNAL void *dkBufferArena_Push(dkBufferArena *arena, usize size, usize alignment) {
    u8 *currentPosition = arena->memory + arena->used;
    uintptr alignmentOffset = dkGetAlignmentOffsetPtr(currentPosition, alignment);
    usize newUsed = arena->used + size + alignmentOffset;

    if (newUsed > arena->bufferSize)
        return null;

    arena->used = newUsed;
    return currentPosition + alignmentOffset;
}

DK_INTERNAL void dkBufferArena_FreeAll(dkBufferArena *arena) {
    arena->used = dkCast(u8*) &arena[1] - arena->memory;
}

// - Allocator

DK_INTERNAL void *dkBufferArena_AllocateFn(void *internal, usize size, usize alignment) {
    return dkBufferArena_Push(internal, size, alignment);
}

DK_INTERNAL void *dkBufferArena_ResizeFn(void *internal, void *memory, usize oldSize, usize newSize, usize alignment) {
    dkAllocatorVTable vtable = {
        .allocateFn = dkBufferArena_AllocateFn
    };
    dkAllocator allocator = {
        .internal = internal,
        .vtable = &vtable
    };

    return dkAllocator_DefaultResizeBehaviour(allocator, memory, oldSize, newSize, alignment);
}

DK_INTERNAL void dkBufferArena_FreeAllFn(void *internal) {
    dkBufferArena_FreeAll(internal);
}

DK_INTERNAL const dkAllocatorVTable dkBufferArena_VTable = {
    .allocateFn = dkBufferArena_AllocateFn,
    .resizeFn = dkBufferArena_ResizeFn,
    .freeAllFn = dkBufferArena_FreeAllFn
};

// --- DynamicArena ---

DK_INTERNAL bool dkDynamicArena_AllocateChunk(dkDynamicArena *self) {
    void *memory = dkOS_Allocate(self->chunkSize);
    if (!memory) return false;

    dkArenaChunk *chunk = dkAlignPointer(memory, DK_ARENA_ALIGNMENT);
    *chunk = (dkArenaChunk){
        .memory = memory,
        .capacity = self->chunkSize,
        .previous = self->last,
        .next = null,
    };

    self->last->next = chunk;
    self->last = chunk;
    self->current = chunk;
    self->used = dkCast(usize) &chunk[1] - dkCast(usize) memory;
    return true;
}

// - Implementation

DK_INTERNAL void *dkDynamicArena_Push(dkDynamicArena *self, usize size, usize alignment) {
    u8 *currentPosition = self->current->memory + self->used;
    usize alignmentOffset = dkGetAlignmentOffsetPtr(currentPosition, alignment);

    usize totalSize = size + alignment;
    if ((self->used + totalSize) > self->current->capacity) { // TODO: Memory leak here, fix!!!
        if ((size + alignment - 1) > self->chunkSize) return null;
        if (!dkDynamicArena_AllocateChunk(self)) return null;

        currentPosition = self->current->memory + self->used;
        alignmentOffset = dkGetAlignmentOffsetPtr(currentPosition, alignment);
        totalSize = size + alignmentOffset;
    }

    self->used += totalSize;
    return currentPosition + alignmentOffset;
}

DK_INTERNAL void dkDynamicArena_FreeAll(dkDynamicArena *self) {
    self->current = self->first;
    self->used = dkCast(usize) &self->first[1] - dkCast(usize) self->first->memory;
}

DK_INTERNAL void dkDynamicArena_Shrink(dkDynamicArena *self) {
    for (dkArenaChunk *chunk = self->current->next; chunk != null; chunk = chunk->next) {
        u8 *chunkMemory = chunk->memory;
        usize chunkSize = chunk->capacity;
        *chunk = (dkArenaChunk){0};
        dkOS_Free(chunkMemory, chunkSize);
    }
    self->last = self->current;
}

DK_INTERNAL void dkDynamicArena_Clear(dkDynamicArena *self) {
    for (dkArenaChunk *chunk = self->first->next; chunk != null; chunk = chunk->next) {
        u8 *chunkMemory = chunk->memory;
        usize chunkSize = chunk->capacity;
        *chunk = (dkArenaChunk){0};
        dkOS_Free(chunkMemory, chunkSize);
    }
    self->current = self->first;
    self->last = self->first;
    self->used = dkCast(usize) &self->first[1] - dkCast(usize) self->first->memory;
}

DK_INTERNAL void dkDynamicArena_EndScratch(dkDynamicArena *self, dkArenaChunk *savedChunk, usize used) {
    bool chunkFound = false;
    for (dkArenaChunk *chunk = self->first; chunk != null; chunk = chunk->next) {
        if (chunk == savedChunk) {
            chunkFound = true;
            break;
        }
    }

    usize internalSize = dkCast(usize) &savedChunk[1] - dkCast(usize) savedChunk->memory;
    if (!chunkFound || used < internalSize)
        return;

    self->current = savedChunk;
    self->used = used;
}

DK_INTERNAL void dkDynamicArena_Deinit(dkDynamicArena *self) {
    dkDynamicArena_Clear(self);

    u8 *chunkMemory = self->first->memory;
    usize chunkSize = self->first->capacity;
    *self->first = (dkArenaChunk){0};
    *self = (dkDynamicArena){0};

    dkOS_Free(chunkMemory, chunkSize);
}

// - Allocator

DK_INTERNAL void *dkDynamicArena_AllocateFn(void *internal, usize size, usize alignment) {
    return dkDynamicArena_Push(internal, size, alignment);
}

DK_INTERNAL void *dkDynamicArena_ResizeFn(void *internal, void *memory, usize oldSize, usize newSize, usize alignment) {
    dkAllocatorVTable vtable = {
        .allocateFn = dkDynamicArena_AllocateFn
    };
    dkAllocator allocator = {
        .internal = internal,
        .vtable = &vtable
    };

    return dkAllocator_DefaultResizeBehaviour(allocator, memory, oldSize, newSize, alignment);
}

DK_INTERNAL void dkDynamicArena_FreeAllFn(void *internal) {
    dkDynamicArena_Clear(internal);
}

DK_INTERNAL const dkAllocatorVTable dkDynamicArena_VTable = {
    .allocateFn = dkDynamicArena_AllocateFn,
    .resizeFn = dkDynamicArena_ResizeFn,
    .freeAllFn = dkDynamicArena_FreeAllFn
};

// --- VirtualArena ---

// - Helper Functions

DK_INTERNAL usize dkVirtualArena_CalculateBlocks(usize position, usize initialSize, usize blockSize) {
    return position > initialSize ? dkDivideCeil(position - initialSize, blockSize) : 0;
}

DK_INTERNAL bool dkVirtualArena_CommitBlocks(dkVirtualArena *self, usize newBlocks) {
    bool result = true;
    usize offset = (self->blockCount * self->blockSize) + self->initialSize;
    u8 *startPosition = self->memory + offset;

    usize allocatedBlocks = 0;
    for (; allocatedBlocks < newBlocks; ++allocatedBlocks) {
        u8 *allocationOffset = startPosition + (allocatedBlocks * self->blockSize);

        result = dkOS_Commit(allocationOffset, self->blockSize);
        if (!result)
            break;
    }

    // Cleanup branch :))
    if (result != dkResult_Success) {
        for (usize i = 0; i < allocatedBlocks; ++i) {
            u8 *allocationOffset = startPosition + (i * self->blockSize);
            dkOS_Decommit(allocationOffset, self->blockSize);
        }
    } else {
        self->blockCount += allocatedBlocks;
    }

    return result;
}

// - Implementation

DK_INTERNAL void *dkVirtualArena_Push(dkVirtualArena *self, usize size, usize alignment) {
    u8 *currentPosition = self->memory + self->used;
    usize alignmentOffset = dkGetAlignmentOffsetPtr(currentPosition, alignment);
    usize newPosition = self->used + size + alignmentOffset;
    if (newPosition > self->reservedSize) return null;

    usize newBlockCount = dkVirtualArena_CalculateBlocks(newPosition, self->initialSize, self->blockSize);
    if (newBlockCount > self->blockCount) {
        if (!dkVirtualArena_CommitBlocks(self, newBlockCount - self->blockCount))
            return null;
    }

    self->used = newPosition;
    return currentPosition + alignmentOffset;
}

DK_INTERNAL void dkVirtualArena_FreeAll(dkVirtualArena *self) {
    self->used = dkCast(u8*) &self[1] - self->memory;
}

DK_INTERNAL void dkVirtualArena_Clear(dkVirtualArena *self) {
    u8 *startAddress = self->memory + self->initialSize;
    for (usize i = 0; i < self->blockCount; ++i) {
        u8 *decommitAddress = startAddress + (i * self->blockSize);
        dkOS_Decommit(decommitAddress, self->blockSize);
    }

    self->blockCount = 0;
    self->used = dkCast(u8*) &self[1] - self->memory;
}

DK_INTERNAL void dkVirtualArena_Shrink(dkVirtualArena *self) {
    usize usedBlocks = dkVirtualArena_CalculateBlocks(self->used, self->initialSize, self->blockSize);
    if (usedBlocks >= self->blockCount) return;

    u8 *startAddress = self->memory + self->initialSize;
    for (usize i = usedBlocks; i < self->blockCount; ++i) {
        u8 *decommitAddress = startAddress + (i * self->blockSize);
        dkOS_Decommit(decommitAddress, self->blockSize);
    }

    self->blockCount = usedBlocks;
}

DK_INTERNAL void dkVirtualArena_Deinit(dkVirtualArena *self) {
    dkVirtualArena_Clear(self);

    usize initialSize = self->initialSize;
    usize reservedSize = self->reservedSize;
    void *reservedAddress = self->memory;
    *self = (dkVirtualArena){0};

    dkOS_Decommit(reservedAddress, initialSize);
    dkOS_Release(reservedAddress, reservedSize);
}

// - Allocator

DK_INTERNAL void *dkVirtualArena_AllocateFn(void *internal, usize size, usize alignment) {
    return dkVirtualArena_Push(internal, size, alignment);
}

DK_INTERNAL void *dkVirtualArena_ResizeFn(void *internal, void *memory, usize oldSize, usize newSize, usize alignment) {
    dkAllocatorVTable vtable = {
        .allocateFn = dkVirtualArena_AllocateFn
    };
    dkAllocator allocator = {
        .internal = internal,
        .vtable = &vtable
    };

    return dkAllocator_DefaultResizeBehaviour(allocator, memory, oldSize, newSize, alignment);
}

DK_INTERNAL void dkVirtualArena_FreeAllFn(void *internal) {
    dkVirtualArena_Clear(internal);
}

DK_INTERNAL const dkAllocatorVTable dkVirtualArena_VTable = {
    .allocateFn = dkVirtualArena_AllocateFn,
    .resizeFn = dkVirtualArena_ResizeFn,
    .freeAllFn = dkVirtualArena_FreeAllFn
};

// --- Tracking Arena ---

DK_INTERNAL void *dkTrackingArena_Push(dkTrackingArena *self, usize size, usize alignment) {
    usize alignmentOffset = dkGetAlignmentOffset(sizeof(dkTrackingArenaNode), alignment);
    usize totalSize = sizeof(dkTrackingArenaNode) + alignmentOffset + size;

    dkTrackingArenaNode *node = dkAllocator_Allocate(self->backingAllocator, totalSize, DK_ARENA_ALIGNMENT);
    if (!node) return null;

    *node = (dkTrackingArenaNode){
        .size = totalSize,
        .previous = self->last,
        .next = null,
    };

    if (self->last) {
        self->last->next = node;
        self->last = node;
    } else {
        self->first = node;
        self->last = node;
    }

    return dkCast(u8*) &node[1] + alignmentOffset;
}

DK_INTERNAL void dkTrackingArena_Clear(dkTrackingArena *self) {
    dkTrackingArenaNode *node = self->last;
    while (node) {
        dkTrackingArenaNode *next = node->previous;
        usize size = node->size;
        dkAllocator_Free(self->backingAllocator, node, size, DK_ARENA_ALIGNMENT);
        node = next;
    }
    self->first = null;
    self->last = null;
}

DK_INTERNAL void dkTrackingArena_EndScratch(dkTrackingArena *self, dkTrackingArenaNode *saved) {
    dkTrackingArenaNode *node = self->last;
    while (node && node != saved) {
        dkTrackingArenaNode *next = node->previous;
        usize size = node->size;
        dkAllocator_Free(self->backingAllocator, node, size, DK_ARENA_ALIGNMENT);
        node = next;
    }

    self->last = saved;
    if (saved) {
        saved->next = null;
    } else {
        self->first = null;
    }
}

DK_INTERNAL void dkTrackingArena_Deinit(dkTrackingArena *self) {
    dkTrackingArena_Clear(self);
    dkAllocator allocator = self->backingAllocator;
    *self = (dkTrackingArena){0};
    dkAllocator_Free(allocator, self, sizeof(dkTrackingArena), DK_ARENA_ALIGNMENT);
}

// - Allocator

DK_INTERNAL void *dkTrackingArena_AllocateFn(void *internal, usize size, usize alignment) {
    return dkBufferArena_Push(internal, size, alignment);
}

DK_INTERNAL void *
dkTrackingArena_ResizeFn(void *internal, void *memory, usize oldSize, usize newSize, usize alignment) {
    dkAllocatorVTable vtable = {
        .allocateFn = dkTrackingArena_AllocateFn
    };
    dkAllocator allocator = {
        .internal = internal,
        .vtable = &vtable
    };

    return dkAllocator_DefaultResizeBehaviour(allocator, memory, oldSize, newSize, alignment);
}

DK_INTERNAL void dkTrackingArena_FreeAllFn(void *internal) {
    dkTrackingArena_Clear(internal);
}

DK_INTERNAL const dkAllocatorVTable dkTrackingArena_VTable = {
    .allocateFn = dkTrackingArena_AllocateFn,
    .resizeFn = dkTrackingArena_ResizeFn,
    .freeAllFn = dkTrackingArena_FreeAllFn
};

// --- Arena ---

// - Initialization

DK_API DK_RAISE dkArena dkArena_InitWithBuffer(void *buffer, usize bufferSize) {
    if (!buffer || !bufferSize) {
        dkSetResultToEnum(InvalidArgument);
        return (dkArena){0};
    }

    usize alignmentSize = dkGetAlignmentOffsetPtr(buffer, DK_ARENA_ALIGNMENT);
    if (bufferSize <= (sizeof(dkBufferArena) + alignmentSize)) {
        dkSetResultToEnum(BufferTooSmall);
        return (dkArena){0};
    }

    dkBufferArena *self = dkCast(dkBufferArena*) (dkCast(u8*) buffer + alignmentSize);
    *self = (dkBufferArena){
        .memory = buffer,
        .used = sizeof(dkBufferArena) + alignmentSize,
        .bufferSize = bufferSize,
    };

    return (dkArena){
        .type = dkArenaType_Buffer,
        .internal = self,
    };
}

DK_API DK_RAISE dkArena dkArena_InitDynamic(usize initialSize, usize chunkSize) {
    usize newInitialSize = initialSize, newChunkSize = chunkSize;
    usize internalAllocSize = sizeof(dkDynamicArena) + sizeof(dkArenaChunk) + ((DK_ARENA_ALIGNMENT - 1) * 2);
    if (newInitialSize <= internalAllocSize) newInitialSize += internalAllocSize;
    if (newChunkSize <= internalAllocSize) newChunkSize += internalAllocSize;

    usize allocGranularity = dkOS_GetAllocationGranularity();
    if (newInitialSize % allocGranularity)
        newInitialSize = dkNearestMultipleCeilU64(newInitialSize, allocGranularity);
    if (newChunkSize % allocGranularity)
        newChunkSize = dkNearestMultipleCeilU64(newChunkSize, allocGranularity);

    u8 *memory = dkOS_Allocate(newInitialSize);
    if (!memory) {
        dkSetResultToEnum(OutOfMemory);
        return (dkArena){0};
    }

    dkDynamicArena *self = dkAlignPointer(memory, DK_ARENA_ALIGNMENT);
    dkArenaChunk *initialChunk = dkAlignPointer(&self[1], DK_ARENA_ALIGNMENT);

    *initialChunk = (dkArenaChunk){
        .memory = memory,
        .capacity = newInitialSize,
        .previous = null,
        .next = null,
    };

    *self = (dkDynamicArena){
        .used = dkCast(usize) &initialChunk[1] - dkCast(usize) memory,
        .chunkSize = newChunkSize,
        .first = initialChunk,
        .last = initialChunk,
        .current = initialChunk,
    };

    return (dkArena){
        .type = dkArenaType_Dynamic,
        .internal = self,
    };
}

DK_API DK_RAISE dkArena dkArena_InitVirtual(usize initialSize, usize blockSize, usize reservedSize) {
    if (!initialSize || !blockSize || !reservedSize || (reservedSize % blockSize)) {
        dkSetResultToEnum(InvalidArgument);
        return (dkArena){0};
    }

    usize newInitialSize = initialSize, newBlockSize = blockSize, newReservedSize = reservedSize;
    usize allocGranularity = dkOS_GetAllocationGranularity();
    if (newBlockSize % allocGranularity) {
        newBlockSize = dkNearestMultipleCeilU64(newBlockSize, allocGranularity);
        if (newReservedSize % newBlockSize)
            newReservedSize = dkNearestMultipleCeilU64(newReservedSize, newBlockSize);
    }

    if (newInitialSize % allocGranularity)
        newInitialSize = dkNearestMultipleCeilU64(initialSize, allocGranularity);

    usize totalReserved = newReservedSize + newInitialSize;
    u8 *reservedAddress = dkOS_Reserve(totalReserved);
    if (!reservedAddress) {
        dkSetResultToEnum(OutOfMemory);
        return (dkArena){0};
    }

    if (!dkOS_Commit(reservedAddress, newInitialSize)) {
        dkOS_Release(reservedAddress, totalReserved);
        dkSetResultToEnum(OutOfMemory);
        return (dkArena){0};
    }

    dkVirtualArena *self = dkAlignPointer(reservedAddress, DK_ARENA_ALIGNMENT);
    *self = (dkVirtualArena){
        .memory = reservedAddress,
        .used = dkCast(usize) &self[1] - dkCast(usize) reservedAddress,
        .blockCount = 0,
        .blockSize = newBlockSize,
        .initialSize = newInitialSize,
        .reservedSize = newReservedSize,
    };

    return (dkArena){
        .type = dkArenaType_Virtual,
        .internal = self,
    };
}

DK_API DK_RAISE dkArena dkArena_InitTracking(dkAllocator allocator) {
    if (!dkAllocator_IsValid(allocator) || !allocator.vtable->freeFn) {
        dkSetResultToEnum(InvalidArgument);
        return (dkArena){0};
    }

    dkTrackingArena *self = dkAllocator_Allocate(allocator, sizeof(dkTrackingArena), DK_ARENA_ALIGNMENT);
    if (!self) {
        dkSetResultToEnum(OutOfMemory);
        return (dkArena){0};
    }

    *self = (dkTrackingArena){
        .backingAllocator = allocator,
        .first = null,
        .last = null,
    };

    return (dkArena){
        .type = dkArenaType_Tracking,
        .internal = self,
    };
}

DK_API void dkArena_Deinit(dkArena *arena) {
    if (!arena || !arena->internal)
        return;

    switch (arena->type) {
        case dkArenaType_Buffer:
            arena->internal = null;
            break;
        case dkArenaType_Dynamic:
            dkDynamicArena_Deinit(arena->internal);
            arena->internal = null;
            break;
        case dkArenaType_Virtual:
            dkVirtualArena_Deinit(arena->internal);
            arena->internal = null;
            break;
        case dkArenaType_Tracking:
            dkTrackingArena_Deinit(arena->internal);
            arena->internal = null;
            break;
    }
}

// - Manipulation

DK_API void *dkArena_Push(dkArena *arena, usize size, usize alignment) {
    switch (arena->type) {
        case dkArenaType_Buffer: {
            dkBufferArena *self = arena->internal;
            return dkBufferArena_Push(self, size, alignment);
        }
        case dkArenaType_Dynamic: {
            dkDynamicArena *self = arena->internal;
            return dkDynamicArena_Push(self, size, alignment);
        }
        case dkArenaType_Virtual: {
            dkVirtualArena *self = arena->internal;
            return dkVirtualArena_Push(self, size, alignment);
        }
        case dkArenaType_Tracking: {
            dkTrackingArena *self = arena->internal;
            return dkTrackingArena_Push(self, size, alignment);
        }
        default:
            return null;
    }
}

DK_API void dkArena_FreeAll(dkArena *arena) {
    if (!arena || !arena->internal) return;
    switch (arena->type) {
        case dkArenaType_Buffer:
            dkBufferArena_FreeAll(arena->internal);
            break;
        case dkArenaType_Dynamic:
            dkDynamicArena_FreeAll(arena->internal);
            break;
        case dkArenaType_Virtual:
            dkVirtualArena_FreeAll(arena->internal);
            break;
        case dkArenaType_Tracking:
            // no-op
            break;
    }
}

DK_API void dkArena_Shrink(dkArena *arena) {
    if (!arena || !arena->internal) return;
    switch (arena->type) {
        case dkArenaType_Dynamic:
            dkDynamicArena_Shrink(arena->internal);
            break;
        case dkArenaType_Virtual:
            dkVirtualArena_Shrink(arena->internal);
            break;
        case dkArenaType_Buffer:
        case dkArenaType_Tracking:
            // no-op
            break;
    }
}

DK_API void dkArena_Clear(dkArena *arena) {
    if (!arena || !arena->internal) return;
    switch (arena->type) {
        case dkArenaType_Buffer:
            dkBufferArena_FreeAll(arena->internal);
            break;
        case dkArenaType_Dynamic:
            dkDynamicArena_Clear(arena->internal);
            break;
        case dkArenaType_Virtual:
            dkVirtualArena_Clear(arena->internal);
            break;
        case dkArenaType_Tracking:
            dkTrackingArena_Clear(arena->internal);
            break;
    }
}

DK_API dkAllocator dkArena_Allocator(dkArena *arena) {
    if (!arena || !arena->internal) return (dkAllocator){0};
    switch (arena->type) {
        case dkArenaType_Buffer:
            return (dkAllocator){
                .internal = arena->internal,
                .vtable = dkCast(dkAllocatorVTable*) &dkBufferArena_VTable,
            };
        case dkArenaType_Dynamic:
            return (dkAllocator){
                .internal = arena->internal,
                .vtable = dkCast(dkAllocatorVTable*) &dkDynamicArena_VTable,
            };
        case dkArenaType_Virtual:
            return (dkAllocator){
                .internal = arena->internal,
                .vtable = dkCast(dkAllocatorVTable*) &dkVirtualArena_VTable,
            };
        case dkArenaType_Tracking:
            return (dkAllocator){
                .internal = arena->internal,
                .vtable = dkCast(dkAllocatorVTable*) &dkTrackingArena_VTable,
            };
        default:
            return (dkAllocator){0};
    }
}

// --- Temporary Regions ---

DK_API dkArenaScratch dkArena_BeginScratch(dkArena *arena) {
    if (!arena || !arena->internal) return (dkArenaScratch){0};
    switch (arena->type) {
        case dkArenaType_Buffer: {
            dkBufferArena *self = arena->internal;
            return (dkArenaScratch){
                .arena = arena,
                .used = self->used,
            };
        }
        case dkArenaType_Dynamic: {
            dkDynamicArena *self = arena->internal;
            return (dkArenaScratch){
                .arena = arena,
                .used = self->used,
                .memory = self->current,
            };
        }
        case dkArenaType_Virtual: {
            dkVirtualArena *self = arena->internal;
            return (dkArenaScratch){
                .arena = arena,
                .used = self->used,
            };
        }
        case dkArenaType_Tracking: {
            dkTrackingArena *self = arena->internal;
            return (dkArenaScratch){
                .arena = arena,
                .memory = self->last,
            };
        }
        default:
            return (dkArenaScratch){0};
    }
}

DK_API void dkArena_EndScratch(dkArenaScratch *tempRegion) {
    switch (tempRegion->arena->type) {
        case dkArenaType_Buffer: {
            dkBufferArena *self = tempRegion->arena->internal;
            if (tempRegion->used > self->used) return;
            self->used = tempRegion->used;
        }
        case dkArenaType_Dynamic: {
            dkDynamicArena *self = tempRegion->arena->internal;
            dkArenaChunk *savedChunk = tempRegion->memory;
            dkDynamicArena_EndScratch(self, savedChunk, tempRegion->used);
        }
        case dkArenaType_Virtual: {
            dkVirtualArena *self = tempRegion->arena->internal;
            if (tempRegion->used > self->used) return;
            self->used = tempRegion->used;
        }
        case dkArenaType_Tracking: {
            dkTrackingArena *self = tempRegion->arena->internal;
            dkTrackingArenaNode *saved = tempRegion->memory;
            dkTrackingArena_EndScratch(self, saved);
        }
    }
}

// --- Internal Functions ---

DK_IMPL void dkArena_CleanupScratchRegion(dkArenaScratch *scratch) {
    dkArena_EndScratch(scratch);
}
