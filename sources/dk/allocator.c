#include "dk/allocator.h"

#include "dk/intrinsics.h"

#include <stdlib.h>

// --- Allocators ---

DK_INTERNAL void *dkLibC_AllocateFn(void *internal, usize size, usize alignment) {
    return _aligned_malloc(size, alignment);
}

DK_INTERNAL void *dkLibC_ResizeFn(void *internal, void *memory, usize oldSize, usize newSize, usize alignment) {
    return _aligned_realloc(memory, newSize, alignment);
}

DK_INTERNAL void dkLibC_FreeFn(void *internal, void *memory, usize size, usize alignment) {
    _aligned_free(memory);
}

DK_INTERNAL const dkAllocatorVTable dkLibCAllocator_VTable = {
    .allocateFn = dkLibC_AllocateFn,
    .resizeFn = dkLibC_ResizeFn,
    .freeFn = dkLibC_FreeFn
};

DK_IMPL dkAllocator dkAllocator_LibC(void) {
    return (dkAllocator) {
        .vtable = dkCast(dkAllocatorVTable*) &dkLibCAllocator_VTable
    };
}

// --- Implementation Helper Functions ---

void *dkAllocator_DefaultResizeBehaviour(dkAllocator allocator, void *memory, usize oldSize, usize newSize, usize alignment) {
    void *newMemory = allocator.vtable->allocateFn(allocator.internal, newSize, alignment);
    if (!newMemory) return null;

    usize copySize = oldSize < newSize ? oldSize : newSize;
    if (memory && copySize > 0)
        dkMemoryCopy(newMemory, memory, copySize);

    if (memory && allocator.vtable->freeFn)
        allocator.vtable->freeFn(allocator.internal, memory, oldSize, alignment);

    return newMemory;
}
