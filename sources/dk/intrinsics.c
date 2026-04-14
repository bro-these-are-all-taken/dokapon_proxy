#include "dk/intrinsics.h"

#include <string.h>

DK_IMPL void dkMemoryCopyFallback(void *destination, const void *source, usize bytes) {
    memcpy(destination, source, bytes);
}
