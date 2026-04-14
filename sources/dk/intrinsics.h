#pragma once

#include "dk/defines.h"

// --- Byte Swap Intrinsics ---

#if DK_COMPILER_MSVC
    #if !defined(_INC_STDLIB)
        unsigned short   __cdecl _byteswap_ushort(unsigned short val);
        unsigned long    __cdecl _byteswap_ulong(unsigned long val);
        unsigned __int64 __cdecl _byteswap_uint64(unsigned __int64 val);
        #pragma intrinsic(_byteswap_ushort)
        #pragma intrinsic(_byteswap_ulong)
        #pragma intrinsic(_byteswap_uint64)
    #endif
#endif

DK_INLINE u16 dkByteSwap16(u16 x) {
#if DK_COMPILER_MSVC
    return _byteswap_ushort(x);
#elif DK_HAS_BUILTIN(__builtin_bswap16)
    return __builtin_bswap16(x);
#else
    return (x << 8) | (x >> 8);
#endif
}

DK_INLINE u32 dkByteSwap32(u32 x) {
#if DK_COMPILER_MSVC
    return dkCast(u32) _byteswap_ulong((unsigned long)x);
#elif DK_HAS_BUILTIN(__builtin_bswap32)
    return __builtin_bswap32(x);
#else
    return ((x << 24) & 0xFF000000) |
           ((x <<  8) & 0x00FF0000) |
           ((x >>  8) & 0x0000FF00) |
           ((x >> 24) & 0x000000FF);
#endif
}

DK_INLINE u64 dkByteSwap64(u64 x) {
#if DK_COMPILER_MSVC
    return _byteswap_uint64(x);
#elif DK_HAS_BUILTIN(__builtin_bswap64)
    return __builtin_bswap64(x);
#else
    x = ((x << 8) & 0xFF00FF00FF00FF00ULL)  | ((x >> 8) & 0x00FF00FF00FF00FFULL);
    x = ((x << 16) & 0xFFFF0000FFFF0000ULL) | ((x >> 16) & 0x0000FFFF0000FFFFULL);
    return (x << 32) | (x >> 32);
#endif
}

// --- Memory Intrinsics ---

DK_IMPL void dkMemoryCopyFallback(void *destination, const void *source, usize bytes);

DK_INLINE void dkMemoryCopy(void *destination, const void *source, usize bytes) {
#if DK_HAS_BUILTIN(__builtin_memcpy)
    __builtin_memcpy(destination, source, bytes);
#else
    dkMemoryCopyFallback(destination, source, bytes);
#endif
}

// --- Count Leading Zeroes ---

DK_INLINE i32 dkCountLeadingZeros(u64 x) {
    if (!x) return -1; // TODO: Tempted to remove this check since the caller should know better
#if DK_HAS_BUILTIN(__builtin_clzll)
    return __builtin_clzll(x);
#elif DK_COMPILER_MSVC
    unsigned long index;
    _BitScanReverse64(&index, x); // TODO: Handle this shit!!!
    return 63 - index;
#else
    int n = 64;
    for (; x > 0; x >>= 1) --n;
    return n;
#endif
}
