#pragma once

#include "dk/defines.h"

// NOTE: This file is necessary to resolve the circular dependency in `context.h`

typedef enum {
    dkAllocType_Allocate,
    dkAllocType_Resize,
    dkAllocType_Free,
    dkAllocType_FreeAll,
    dkAllocType_Query,
} dkAllocType;
typedef i32 dkAllocFeatures;

typedef struct {
    void *(*const allocateFn)(void *internal, usize size, usize alignment);
    void *(*const resizeFn)(void *internal, void *memory, usize oldSize, usize newSize, usize alignment);
    void  (*const freeFn)(void *internal, void *memory, usize size, usize alignment);
    void  (*const freeAllFn)(void *internal);
} dkAllocatorVTable;

typedef struct {
    void *internal;
    dkAllocatorVTable *vtable;
} dkAllocator;
