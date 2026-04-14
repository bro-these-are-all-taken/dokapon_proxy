#pragma once

#include "dk/defines.h"
#include "dk/allocator_types.h"

// TODO: Worth considering adding a used() function to the API for debugging purposes.

// === Functions ===

// --- Allocators ---

DK_IMPL dkAllocator dkAllocator_LibC(void);

// --- Wrapper Functions ---

DK_INLINE bool dkAllocator_IsValid(dkAllocator allocator) {
return allocator.vtable && allocator.vtable->allocateFn;
}

DK_INLINE void *dkAllocator_Allocate(dkAllocator allocator, usize size, usize alignment) {
    dkDebugAssert(dkAllocator_IsValid(allocator) && size && alignment && dkIsValidAlignment(alignment));
    return allocator.vtable->allocateFn(allocator.internal, size, alignment);
}

DK_INLINE void *dkAllocator_Resize(dkAllocator allocator, void *memory, usize oldSize, usize newSize, usize alignment) {
    dkDebugAssert(dkAllocator_IsValid(allocator) && allocator.vtable->resizeFn && alignment && dkIsValidAlignment(alignment));

    if (!newSize) {
        if (memory && allocator.vtable->freeFn) {
            allocator.vtable->freeFn(allocator.internal, memory, oldSize, alignment);
        }
        return null;
    }

    if (!memory) {
        return allocator.vtable->allocateFn(allocator.internal, newSize, alignment);
    }

    return allocator.vtable->resizeFn(allocator.internal, memory, oldSize, newSize, alignment);
}

DK_INLINE void dkAllocator_Free(dkAllocator allocator, void *memory, usize size, usize alignment) {
    dkDebugAssert(allocator.vtable && allocator.vtable->freeFn);
    allocator.vtable->freeFn(allocator.internal, memory, size, alignment);
}

DK_INLINE void dkAllocator_FreeAll(dkAllocator allocator) {
    dkDebugAssert(allocator.vtable && allocator.vtable->freeAllFn);
    allocator.vtable->freeAllFn(allocator.internal);
}

DK_INLINE dkAllocFeatures dkAllocator_QueryFeatures(dkAllocator allocator) {
    dkDebugAssert(allocator.vtable);

    i32 result = 0;
    if (allocator.vtable->allocateFn)
        result |= dkAllocType_Allocate;
    if (allocator.vtable->resizeFn)
        result |= dkAllocType_Resize;
    if (allocator.vtable->freeFn)
        result |= dkAllocType_Free;
    if (allocator.vtable->freeAllFn)
        result |= dkAllocType_FreeAll;

    return result;
}

// --- Implementation Helper Functions ---

DK_IMPL void *dkAllocator_DefaultResizeBehaviour(dkAllocator allocator, void *memory, usize oldSize, usize newSize, usize alignment);
