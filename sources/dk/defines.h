/**
 * A simple set of macros and definitions for programs written in C11.
 */

#pragma once

#if defined(__cplusplus)
extern "C" {
#endif

// === Platform Detection ===

// --- Architecture ---

#if defined(_M_ARM64) || defined(_M_ARM64EC) || defined(__aarch64__)
    #define DK_ARCH_AARCH64 1
#elif defined(_M_X64) || defined(__x86_64__)
    #define DK_ARCH_X86_64 1
#else
    #define DK_ARCH_UNKNOWN 1
#endif

#ifndef DK_ARCH_X86_64
    #define DK_ARCH_X86_64 0
#endif
#ifndef DK_ARCH_AARCH64
    #define DK_ARCH_AARCH64 0
#endif
#ifndef DK_ARCH_UNKNOWN
    #define DK_ARCH_UNKNOWN 0
#endif

// --- Compiler ---

#if defined(__clang__)
    #define DK_COMPILER_CLANG 1
#elif defined(__GNUC__) || defined(__GNUG__)
    #define DK_COMPILER_GCC 1
#elif defined(_MSC_VER)
    #define DK_COMPILER_MSVC 1
#else
    #define DK_COMPILER_UNKNOWN 1
#endif

#ifndef DK_COMPILER_CLANG
    #define DK_COMPILER_CLANG 0
#endif
#ifndef DK_COMPILER_GCC
    #define DK_COMPILER_GCC 0
#endif
#ifndef DK_COMPILER_MSVC
    #define DK_COMPILER_MSVC 0
#endif
#ifndef DK_COMPILER_UNKNOWN
    #define DK_COMPILER_UNKNOWN 0
#endif

// === Type Definitions ===

// --- Numeric Types ---

#include <stdint.h>
#include <stddef.h>

typedef int8_t  i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

typedef float  f32;
typedef double f64;

typedef ptrdiff_t intptr;
typedef uintptr_t uintptr;

typedef ptrdiff_t isize;
typedef size_t    usize;

#if defined(__cplusplus)
    #define null nullptr
#else
    // C-specific includes for bool, null, static_assert and thread_local:
    #if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 202311L
        #include <stdbool.h>
        #define null ((void*)0)
    #else
        #define null nullptr
    #endif
    #if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L && __STDC_VERSION__ < 202311L
        #define static_assert _Static_assert
        #define thread_local _Thread_local
    #endif
#endif

// === Compiler Intrinsics ===

#if defined(__has_builtin)
    #define DK_HAS_BUILTIN(x) __has_builtin(x)
#else
    #define DK_HAS_BUILTIN(x) 0
#endif

#if defined(__has_attribute)
    #define DK_HAS_ATTRIBUTE(x) __has_attribute(x)
#else
    #define DK_HAS_ATTRIBUTE(x) 0
#endif

// --- Function Indicators ---

// Forces the compiler to inline a function.
// NOTE: If there is no compiler intrinsic present, you are at the mercy
// of the compiler whether the function gets inlined or not!!!

#if DK_COMPILER_MSVC
    #define DK_INLINE __forceinline
#elif DK_HAS_ATTRIBUTE(always_inline)
    #define DK_INLINE __attribute__((always_inline)) inline
#else
    #define DK_INLINE static inline
#endif

// DK_API marks symbols that are part of the public library API.

#define DK_API

// DK_INTERNAL marks functions that are private to a single translation unit.

#define DK_INTERNAL static

// DK_IMPL marks implementation functions that have external linkage within the
// library but are not part of the public API (not exported from a shared library).

#define DK_IMPL

// DK_RAISE marks functions that may fail and set dk_context.lastResult on error.

#define DK_RAISE

// DK_USES_TEMP marks functions that allocate memory using `dk_context.tempAllocator`
// as a reminder to the user, in case they wanna clear scratch memory.

#define DK_USES_TEMP

// === Helper Functions/Macros ===

#define dkDebugAssert(expression) /* TODO!!! */

#define dkCast(type) (type)

#define dkDefineHandle(typeName) typedef struct typeName##Impl* typeName;

#define dkRawConcat(a, b) a##b
#define dkConcat(a, b) dkRawConcat(a,b)

#define dkNthBit(n) (1U<<(n))

#define dkIsSigned(type)   ((type)-1 < (type)0)
#define dkIsUnsigned(type) ((type)-1 > (type)0)

// === C Preprocessor Metaprogramming ===

#define dkRawConcat2(a, b) a##b
#define dkConcat2(a, b) dkRawConcat2(a, b)

#define dkRawConcat3(a, b) a##b
#define dkConcat3(a, b) dkRawConcat3(a, b)

#define dkMacroVar(variableName) dkConcat(dkConcat3(dkConcat2(_dkMacroVar_,variableName),_),__LINE__)

// TODO: Remove everything after this!!!

#define dkMetaArgCount(...) \
    dkMetaImplArgCount(__VA_ARGS__, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1)
#define dkMetaImplArgCount(_1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14, _15, _16, N, ...) N

#define dkMetaIfEmpty(ifEmpty, ifNotEmpty, ...) \
    __VA_OPT__(ifNotEmpty) dkConcat(dkMetaImplIfEmpty, __VA_OPT__(0))(ifEmpty)
#define dkMetaImplIfEmpty(x) x
#define dkMetaImplIfEmpty0(x)

#define dkMetaForEach(macro, ...) \
    __VA_OPT__(dkConcat(dkMetaImplForEach, dkMetaArgCount(__VA_ARGS__))(macro, __VA_ARGS__))

#define dkMetaImplForEach1(macro, arg)       macro(arg)
#define dkMetaImplForEach2(macro, arg, ...)  macro(arg) dkMetaImplForEach1(macro, __VA_ARGS__)
#define dkMetaImplForEach3(macro, arg, ...)  macro(arg) dkMetaImplForEach2(macro, __VA_ARGS__)
#define dkMetaImplForEach4(macro, arg, ...)  macro(arg) dkMetaImplForEach3(macro, __VA_ARGS__)
#define dkMetaImplForEach5(macro, arg, ...)  macro(arg) dkMetaImplForEach4(macro, __VA_ARGS__)
#define dkMetaImplForEach6(macro, arg, ...)  macro(arg) dkMetaImplForEach5(macro, __VA_ARGS__)
#define dkMetaImplForEach7(macro, arg, ...)  macro(arg) dkMetaImplForEach6(macro, __VA_ARGS__)
#define dkMetaImplForEach8(macro, arg, ...)  macro(arg) dkMetaImplForEach7(macro, __VA_ARGS__)
#define dkMetaImplForEach9(macro, arg, ...)  macro(arg) dkMetaImplForEach8(macro, __VA_ARGS__)
#define dkMetaImplForEach10(macro, arg, ...) macro(arg) dkMetaImplForEach9(macro, __VA_ARGS__)
#define dkMetaImplForEach11(macro, arg, ...) macro(arg) dkMetaImplForEach10(macro, __VA_ARGS__)
#define dkMetaImplForEach12(macro, arg, ...) macro(arg) dkMetaImplForEach11(macro, __VA_ARGS__)
#define dkMetaImplForEach13(macro, arg, ...) macro(arg) dkMetaImplForEach12(macro, __VA_ARGS__)
#define dkMetaImplForEach14(macro, arg, ...) macro(arg) dkMetaImplForEach13(macro, __VA_ARGS__)
#define dkMetaImplForEach15(macro, arg, ...) macro(arg) dkMetaImplForEach14(macro, __VA_ARGS__)
#define dkMetaImplForEach16(macro, arg, ...) macro(arg) dkMetaImplForEach15(macro, __VA_ARGS__)

// --- Join Macro ---

#define dkMetaJoin(macro, separator, ...) \
    __VA_OPT__(dkConcat(dkMetaImplJoin, dkMetaArgCount(__VA_ARGS__))(macro, separator, __VA_ARGS__))

#define dkMetaImplJoin1(macro,  separator, arg)      macro(arg)
#define dkMetaImplJoin2(macro,  separator, arg, ...) macro(arg) separator dkMetaImplJoin1(macro,  separator, __VA_ARGS__)
#define dkMetaImplJoin3(macro,  separator, arg, ...) macro(arg) separator dkMetaImplJoin2(macro,  separator, __VA_ARGS__)
#define dkMetaImplJoin4(macro,  separator, arg, ...) macro(arg) separator dkMetaImplJoin3(macro,  separator, __VA_ARGS__)
#define dkMetaImplJoin5(macro,  separator, arg, ...) macro(arg) separator dkMetaImplJoin4(macro,  separator, __VA_ARGS__)
#define dkMetaImplJoin6(macro,  separator, arg, ...) macro(arg) separator dkMetaImplJoin5(macro,  separator, __VA_ARGS__)
#define dkMetaImplJoin7(macro,  separator, arg, ...) macro(arg) separator dkMetaImplJoin6(macro,  separator, __VA_ARGS__)
#define dkMetaImplJoin8(macro,  separator, arg, ...) macro(arg) separator dkMetaImplJoin7(macro,  separator, __VA_ARGS__)
#define dkMetaImplJoin9(macro,  separator, arg, ...) macro(arg) separator dkMetaImplJoin8(macro,  separator, __VA_ARGS__)
#define dkMetaImplJoin10(macro, separator, arg, ...) macro(arg) separator dkMetaImplJoin9(macro,  separator, __VA_ARGS__)
#define dkMetaImplJoin11(macro, separator, arg, ...) macro(arg) separator dkMetaImplJoin10(macro, separator, __VA_ARGS__)
#define dkMetaImplJoin12(macro, separator, arg, ...) macro(arg) separator dkMetaImplJoin11(macro, separator, __VA_ARGS__)
#define dkMetaImplJoin13(macro, separator, arg, ...) macro(arg) separator dkMetaImplJoin12(macro, separator, __VA_ARGS__)
#define dkMetaImplJoin14(macro, separator, arg, ...) macro(arg) separator dkMetaImplJoin13(macro, separator, __VA_ARGS__)
#define dkMetaImplJoin15(macro, separator, arg, ...) macro(arg) separator dkMetaImplJoin14(macro, separator, __VA_ARGS__)
#define dkMetaImplJoin16(macro, separator, arg, ...) macro(arg) separator dkMetaImplJoin15(macro, separator, __VA_ARGS__)


#if defined(__cplusplus)
}
#endif
