#pragma once

#include "dk/defines.h"
#include "dk/allocator.h"

#include <uchar.h>

// === Constants ===

#define DK_CODEPOINT_ERROR 0xFFFD

#define DK_UNICODE_MAX 0x10FFFF

#define DK_UTF16_SURROGATE_MIN 0xD800
#define DK_UTF16_SURROGATE_MAX 0xDFFF

// === Types ===

typedef u32 dkCodepoint;

// Length is the length of the string in bytes, not codepoints.
// dkString8 and dkString16 are not guaranteed to be null-terminated.
// Convert them to dkCString or dkWinString first if you need to use them in C APIs.

typedef struct {
    usize length;
    const u8 *data;
} dkString8;

typedef struct {
    usize length;
    const u16 *data;
} dkString16;

typedef struct {
    usize length;
    const char *data;
} dkCString;

typedef struct {
    usize length;
    const wchar_t *data;
} dkWinString;

// - Iterators

typedef struct {
    dkString8 string;
    usize position;
} dkString8Iterator;

typedef struct {
    dkString16 string;
    usize position;
} dkString16Iterator;

// --- Macros ---

// - C-String Literal Initializers

#define dkString8_Literal(stringLiteral) \
    ((dkString8){.length=sizeof(u8##stringLiteral)-1,.data=dkCast(u8*)u8##stringLiteral})

#define dkString16_Literal(stringLiteral) \
    ((dkString16){.length=(sizeof(u##stringLiteral)/sizeof(u16))-1,.data=u##stringLiteral})

#define dkCString_Literal(stringLiteral) \
    ((dkCString){.length=sizeof(stringLiteral)-1,.data=stringLiteral})

#define dkWinString_Literal(stringLiteral) \
        ((dkWinString){.length=(sizeof(L##stringLiteral)/sizeof(wchar_t))-1,.data=L##stringLiteral})

// - For-Each Style Codepoint Iterators

#define dkString8_ForEach(variableName, stringToIterate)                                                 \
    dkString8Iterator dkMacroVar(string8Iterator)={.string=stringToIterate};                             \
    for(dkCodepoint variableName=0;dkString8Iterator_Next(&dkMacroVar(string8Iterator),&variableName);)

#define dkString16_ForEach(variableName, stringToIterate)                                                  \
    dkString16Iterator dkMacroVar(string16Iterator)={.string=stringToIterate};                             \
    for(dkCodepoint variableName=0;dkString16Iterator_Next(&dkMacroVar(string16Iterator),&variableName);)

// === Functions ===

// --- ASCII Functions ---

DK_INLINE u8 dkASCII_ToLower(u8 c) {
    return (c >= 'A' && c <= 'Z') ? (c + ('a' - 'A')) : c;
}

DK_INLINE u16 dkASCII_ToLower16(u16 c) {
    return (c >= u'A' && c <= u'Z') ? (c + (u'a' - u'A')) : c;
}

// --- Raw Unicode Functions ---

DK_INLINE bool dkCodepoint_IsSurrogate(dkCodepoint codepoint) {
    return codepoint >= DK_UTF16_SURROGATE_MIN && codepoint <= DK_UTF16_SURROGATE_MAX;
}

DK_INLINE bool dkCodepoint_IsScalar(dkCodepoint codepoint) {
    return codepoint <= DK_UNICODE_MAX && !dkCodepoint_IsSurrogate(codepoint);
}

// - Decode

// Decode functions only make sure that the encoding is correct and not if the codepoint is a valid Unicode character.
// They do however check things like continuation bytes to make sure the correct bits are set.

DK_IMPL DK_RAISE dkCodepoint dkDecodeCodepointUTF8(const u8 *buffer, usize bufferSize, usize *bytesRead);
DK_IMPL DK_RAISE dkCodepoint dkDecodeCodepointUTF16(const u16 *buffer, usize bufferSize, usize *unitsRead);
DK_IMPL DK_RAISE dkCodepoint dkDecodeCodepointByteSwapUTF16(const u16 *buffer, usize bufferSize, usize *unitsRead);

// - Encode

// Return value is bytes/units written to the output buffer.

DK_IMPL DK_RAISE usize dkEncodeCodepointUTF8(dkCodepoint codepoint, u8 *buffer, usize bufferSize);
DK_IMPL DK_RAISE usize dkEncodeCodepointUTF16(dkCodepoint codepoint, u16 *buffer, usize bufferSize);
DK_IMPL DK_RAISE usize dkEncodeCodepointByteSwapUTF16(dkCodepoint codepoint, u16 *buffer, usize bufferSize);

// --- Initialization ---

DK_IMPL dkString8 dkString8_FromRawCString(const char *string);
DK_IMPL dkString16 dkString16_FromRawWinString(const wchar_t *string);

DK_IMPL dkString8 dkCString_ToString8(dkCString cstring);
DK_IMPL dkString16 dkString16_FromWinString(dkWinString winString);

DK_IMPL DK_RAISE dkString16 dkString8_ToString16(dkAllocator allocator, dkString8 source);
DK_IMPL DK_RAISE dkString8 dkString16_ToString8(dkAllocator allocator, dkString16 source);

DK_IMPL DK_RAISE dkWinString dkString8_ToWinString(dkAllocator allocator, dkString8 source);
DK_IMPL DK_RAISE dkString8 dkWinString_ToString8(dkAllocator allocator, dkWinString source);

// - Buffer Allocation

DK_IMPL DK_RAISE dkString8 dkString8_AllocateBuffer(dkAllocator allocator, usize bufferSize);
DK_IMPL DK_RAISE dkString16 dkString16_AllocateBuffer(dkAllocator allocator, usize bufferSize);
DK_IMPL DK_RAISE dkCString dkCString_AllocateBuffer(dkAllocator allocator, usize bufferSize);
DK_IMPL DK_RAISE dkWinString dkWinString_AllocateBuffer(dkAllocator allocator, usize bufferSize);

// - Freeing/Deinitialization

DK_IMPL void dkString8_Free(dkAllocator allocator, dkString8 *string);
DK_IMPL void dkString16_Free(dkAllocator allocator, dkString16 *string);
DK_IMPL void dkCString_Free(dkAllocator allocator, dkCString *string);
DK_IMPL void dkWinString_Free(dkAllocator allocator, dkWinString *string);

// --- Iterators ---

DK_IMPL bool dkString8Iterator_Next(dkString8Iterator *iterator, dkCodepoint *out);
DK_IMPL bool dkString16Iterator_Next(dkString16Iterator *iterator, dkCodepoint *out);

DK_IMPL bool dkString8Iterator_Peek(dkString8Iterator *iterator, dkCodepoint *out);
DK_IMPL bool dkString16Iterator_Peek(dkString16Iterator *iterator, dkCodepoint *out);

// --- Validation & Properties ---

DK_IMPL bool dkString8_Validate(dkString8 string);
DK_IMPL bool dkString16_Validate(dkString16 string);

DK_IMPL usize dkString8_CodepointCount(dkString8 string);
DK_IMPL usize dkString16_CodepointCount(dkString16 string);

DK_INLINE bool dkString8_IsEmpty(dkString8 string) {
    return string.length == 0 || !string.data;
}

DK_INLINE bool dkCString_IsEmpty(dkCString string) {
    // `!string.data` is to protect from malformed input, could just error instead.
    return string.length == 0 || !string.data || !string.data[0];
}

DK_INLINE bool dkString16_IsEmpty(dkString16 string) {
    return string.length == 0 || !string.data;
}

DK_INLINE bool dkWinString_IsEmpty(dkWinString string) {
    // `!string.data` is to protect from malformed input, could just error instead.
    return string.length == 0 || !string.data || !string.data[0];
}

DK_IMPL bool dkString8_Equals(dkString8 a, dkString8 b);
DK_IMPL bool dkString16_Equals(dkString16 a, dkString16 b);
DK_IMPL bool dkCString_Equals(dkCString a, dkCString b);
DK_IMPL bool dkWinString_Equals(dkWinString a, dkWinString b);

DK_IMPL bool dkString8_EqualsIgnoreCase(dkString8 a, dkString8 b);
DK_IMPL bool dkString16_EqualsIgnoreCase(dkString16 a, dkString16 b);
DK_IMPL bool dkCString_EqualsIgnoreCase(dkCString a, dkCString b);
DK_IMPL bool dkWinString_EqualsIgnoreCase(dkWinString a, dkWinString b);

// --- Manipulation & Algorithms ---

DK_API DK_RAISE dkString8   dkString8_Join(dkAllocator allocator, dkString8 a, dkString8 b);
DK_API DK_RAISE dkString16  dkString16_Join(dkAllocator allocator, dkString16 a, dkString16 b);
DK_API DK_RAISE dkCString   dkCString_Join(dkAllocator allocator, dkCString a, dkCString b);
DK_API DK_RAISE dkWinString dkWinString_Join(dkAllocator allocator, dkWinString a, dkWinString b);
