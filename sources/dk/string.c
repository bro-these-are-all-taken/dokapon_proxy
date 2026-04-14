#include "dk/string.h"

#include "dk/intrinsics.h"
#include "dk/platform.h"

#include <string.h>
#include <limits.h>

// === Constants ===

#define DK_STRING_VIEW_DEFAULT_ALIGNMENT 8ULL

// - Integer Limit Constants

#define DK_USIZE_MAX ULLONG_MAX

// - UTF-8 Constants

#define DK_UTF8_1BYTE_MASK  0x80
#define DK_UTF8_2BYTE_MASK  0xE0
#define DK_UTF8_2BYTE_LEAD  0xC0
#define DK_UTF8_3BYTE_MASK  0xF0
#define DK_UTF8_3BYTE_LEAD  0xE0
#define DK_UTF8_4BYTE_MASK  0xF8
#define DK_UTF8_4BYTE_LEAD  0xF0
#define DK_UTF8_CONT_MASK   0xC0
#define DK_UTF8_CONT_BYTE   0x80

#define DK_UTF8_1BYTE_MAX   0x7F
#define DK_UTF8_2BYTE_MAX   0x7FF
#define DK_UTF8_3BYTE_MAX   0xFFFF
#define DK_UTF8_ENCODE_MASK 0x3F

// - UTF-16 Constants

#define DK_UTF16_HIGH_SURROGATE_MIN  0xD800
#define DK_UTF16_HIGH_SURROGATE_MAX  0xDBFF
#define DK_UTF16_LOW_SURROGATE_MIN   0xDC00
#define DK_UTF16_LOW_SURROGATE_MAX   0xDFFF
#define DK_UTF16_SURROGATE_OFFSET    0x10000

// === Functions ===

// --- Raw Unicode Functions ---

// - Decode

dkCodepoint dkDecodeCodepointUTF8(const u8 *buffer, usize bufferSize, usize *bytesRead) {
    if (!buffer || !bufferSize) {
        dkSetResultToEnum(InvalidArgument);
        return DK_CODEPOINT_ERROR;
    }

    u8 byte0 = buffer[0];
    if ((byte0 & DK_UTF8_1BYTE_MASK) == 0) {
        if (bytesRead) *bytesRead = 1;
        return byte0;
    }

    u8 mask = 0;
    usize sequenceLength = 0;
    if ((byte0 & DK_UTF8_2BYTE_MASK) == DK_UTF8_2BYTE_LEAD) {
        sequenceLength = 2; mask = 0x1F;
    } else if ((byte0 & DK_UTF8_3BYTE_MASK) == DK_UTF8_3BYTE_LEAD) {
        sequenceLength = 3; mask = 0x0F;
    } else if ((byte0 & DK_UTF8_4BYTE_MASK) == DK_UTF8_4BYTE_LEAD) {
        sequenceLength = 4; mask = 0x07;
    } else {
        if (bytesRead) *bytesRead = 1;
        dkSetResultToEnum(InvalidEncoding);
        return DK_CODEPOINT_ERROR;
    }

    if (bufferSize < sequenceLength) {
        if (bytesRead) *bytesRead = 0;
        dkSetResultToEnum(IncompleteSequence);
        return DK_CODEPOINT_ERROR;
    }

    dkCodepoint codepoint = byte0 & mask;
    for (usize i = 1; i < sequenceLength; ++i) {
        u8 byte = buffer[i];
        if ((byte & DK_UTF8_CONT_MASK) != DK_UTF8_CONT_BYTE) {
            if (bytesRead) *bytesRead = i;
            dkSetResultToEnum(InvalidEncoding);
            return DK_CODEPOINT_ERROR;
        }
        codepoint = (codepoint << 6) | (byte & 0x3F);
    }

    if (bytesRead) *bytesRead = sequenceLength;
    return codepoint;
}

dkCodepoint dkDecodeCodepointUTF16(const u16 *buffer, usize bufferSize, usize *unitsRead) {
    if (!buffer || !bufferSize) {
        dkSetResultToEnum(InvalidArgument);
        return DK_CODEPOINT_ERROR;
    }

    u16 unit0 = buffer[0];
    if (unit0 < DK_UTF16_SURROGATE_MIN || unit0 > DK_UTF16_SURROGATE_MAX) {
        if (unitsRead) *unitsRead = 1;
        return unit0;
    }

    if (unit0 >= DK_UTF16_LOW_SURROGATE_MIN && unit0 <= DK_UTF16_LOW_SURROGATE_MAX) {
        if (unitsRead) *unitsRead = 1;
        dkSetResultToEnum(UnpairedSurrogate);
        return unit0;
    }

    if (unit0 >= DK_UTF16_HIGH_SURROGATE_MIN && unit0 <= DK_UTF16_HIGH_SURROGATE_MAX) {
        if (bufferSize < 2) {
            if (unitsRead) *unitsRead = 0;
            dkSetResultToEnum(IncompleteSequence);
            return unit0;
        }

        u16 unit1 = buffer[1];
        if (unit1 < DK_UTF16_LOW_SURROGATE_MIN || unit1 > DK_UTF16_LOW_SURROGATE_MAX) {
            if (unitsRead) *unitsRead = 1;
            dkSetResultToEnum(UnpairedSurrogate);
            return unit0;
        }

        dkCodepoint codepoint = DK_UTF16_SURROGATE_OFFSET + (((unit0 & 0x3FF) << 10) | (unit1 & 0x3FF));
        if (unitsRead) *unitsRead = 2;
        return codepoint;
    }

    if (unitsRead) *unitsRead = 1;
    dkSetResultToEnum(Unreachable);
    return DK_CODEPOINT_ERROR;
}

dkCodepoint dkDecodeCodepointByteSwapUTF16(const u16 *buffer, usize bufferSize, usize *unitsRead) {
    if (!buffer || !bufferSize) {
        dkSetResultToEnum(InvalidArgument);
        return DK_CODEPOINT_ERROR;
    }

    u16 unit0 = dkByteSwap16(buffer[0]);
    if (unit0 < DK_UTF16_SURROGATE_MIN || unit0 > DK_UTF16_SURROGATE_MAX) {
        if (unitsRead) *unitsRead = 1;
        return unit0;
    }

    if (unit0 >= DK_UTF16_LOW_SURROGATE_MIN && unit0 <= DK_UTF16_LOW_SURROGATE_MAX) {
        if (unitsRead) *unitsRead = 1;
        dkSetResultToEnum(UnpairedSurrogate);
        return unit0;
    }

    if (unit0 >= DK_UTF16_HIGH_SURROGATE_MIN && unit0 <= DK_UTF16_HIGH_SURROGATE_MAX) {
        if (bufferSize < 2) {
            if (unitsRead) *unitsRead = 0;
            dkSetResultToEnum(IncompleteSequence);
            return unit0;
        }

        u16 unit1 = dkByteSwap16(buffer[1]);
        if (unit1 < DK_UTF16_LOW_SURROGATE_MIN || unit1 > DK_UTF16_LOW_SURROGATE_MAX) {
            if (unitsRead) *unitsRead = 1;
            dkSetResultToEnum(UnpairedSurrogate);
            return unit0;
        }

        dkCodepoint codepoint = DK_UTF16_SURROGATE_OFFSET + (((unit0 & 0x3FF) << 10) | (unit1 & 0x3FF));
        if (unitsRead) *unitsRead = 2;
        return codepoint;
    }

    if (unitsRead) *unitsRead = 1;
    dkSetResultToEnum(Unreachable);
    return DK_CODEPOINT_ERROR;
}

// - Encode

usize dkEncodeCodepointUTF8(dkCodepoint codepoint, u8 *buffer, usize bufferSize) {
    if (!buffer || !bufferSize) {
        dkSetResultToEnum(InvalidArgument);
        return 0;
    }

    usize encodingLength = 0;
    if (codepoint <= DK_UTF8_1BYTE_MAX) {
        encodingLength = 1;
    } else if (codepoint <= DK_UTF8_2BYTE_MAX) {
        encodingLength = 2;
    } else if (codepoint <= DK_UTF8_3BYTE_MAX) {
        encodingLength = 3;
    } else if (codepoint <= DK_UNICODE_MAX) {
        encodingLength = 4;
    } else {
        dkSetResultToEnum(InvalidUnicode);
        return 0;
    }

    if (bufferSize < encodingLength) {
        dkSetResultToEnum(BufferTooSmall);
        return 0;
    }

    u8 *output = buffer;
    switch (encodingLength) {
        case 1:
            output[0] = dkCast(u8) codepoint;
            break;
        case 2:
            output[0] = dkCast(u8) (DK_UTF8_2BYTE_LEAD | (codepoint >> 6));
            output[1] = dkCast(u8) (DK_UTF8_CONT_BYTE  | (codepoint & DK_UTF8_ENCODE_MASK));
            break;
        case 3:
            output[0] = dkCast(u8) (DK_UTF8_3BYTE_LEAD | (codepoint >> 12));
            output[1] = dkCast(u8) (DK_UTF8_CONT_BYTE  | ((codepoint >> 6) & DK_UTF8_ENCODE_MASK));
            output[2] = dkCast(u8) (DK_UTF8_CONT_BYTE  | (codepoint & DK_UTF8_ENCODE_MASK));
            break;
        case 4:
            output[0] = dkCast(u8) (DK_UTF8_4BYTE_LEAD | (codepoint >> 18));
            output[1] = dkCast(u8) (DK_UTF8_CONT_BYTE  | ((codepoint >> 12) & DK_UTF8_ENCODE_MASK));
            output[2] = dkCast(u8) (DK_UTF8_CONT_BYTE  | ((codepoint >> 6) & DK_UTF8_ENCODE_MASK));
            output[3] = dkCast(u8) (DK_UTF8_CONT_BYTE  | (codepoint & DK_UTF8_ENCODE_MASK));
            break;
    }

    return encodingLength;
}

usize dkEncodeCodepointUTF16(dkCodepoint codepoint, u16 *buffer, usize bufferSize) {
    if (!buffer || !bufferSize) {
        dkSetResultToEnum(InvalidArgument);
        return 0;
    }

    usize encodingLength = 0;
    if (codepoint <= 0xFFFF) {
        encodingLength = 1;
    } else if (codepoint <= DK_UNICODE_MAX) {
        encodingLength = 2;
    } else {
        dkSetResultToEnum(InvalidUnicode);
        return 0;
    }

    if (bufferSize < encodingLength) {
        dkSetResultToEnum(BufferTooSmall);
        return 0;
    }

    if (encodingLength == 1) {
        if (dkCodepoint_IsSurrogate(codepoint))
            dkSetResultToEnum(EncodedSurrogate);
        buffer[0] = dkCast(u16) codepoint;
    } else {
        codepoint -= DK_UTF16_SURROGATE_OFFSET;
        buffer[0] = dkCast(u16) (DK_UTF16_HIGH_SURROGATE_MIN | (codepoint >> 10));
        buffer[1] = dkCast(u16) (DK_UTF16_LOW_SURROGATE_MIN  | (codepoint & 0x3FF));
    }

    return encodingLength;
}

usize dkEncodeCodepointByteSwapUTF16(dkCodepoint codepoint, u16 *buffer, usize bufferSize) {
    if (!buffer || !bufferSize) {
        dkSetResultToEnum(InvalidArgument);
        return 0;
    }

    usize encodingLength = 0;
    if (codepoint <= 0xFFFF) {
        encodingLength = 1;
    } else if (codepoint <= DK_UNICODE_MAX) {
        encodingLength = 2;
    } else {
        dkSetResultToEnum(InvalidUnicode);
        return 0;
    }

    if (bufferSize < encodingLength) {
        dkSetResultToEnum(BufferTooSmall);
        return 0;
    }

    if (encodingLength == 1) {
        if (dkCodepoint_IsSurrogate(codepoint))
            dkSetResultToEnum(EncodedSurrogate);
        buffer[0] = dkByteSwap16(dkCast(u16) codepoint);
    } else {
        codepoint -= DK_UTF16_SURROGATE_OFFSET;
        u16 highSurrogate = dkCast(u16) (DK_UTF16_HIGH_SURROGATE_MIN | (codepoint >> 10));
        u16 lowSurrogate  = dkCast(u16) (DK_UTF16_LOW_SURROGATE_MIN | (codepoint & 0x3FF));
        buffer[0] = dkByteSwap16(highSurrogate);
        buffer[1] = dkByteSwap16(lowSurrogate);
    }

    return encodingLength;
}

// --- Initialization ---

dkString8 dkString8_FromRawCString(const char *string) {
    if (!string) return (dkString8) {0};
    return (dkString8) {.length = strlen(string), .data = dkCast(u8*) string};
}

dkString16 dkString16_FromRawWinString(const wchar_t *string) {
    if (!string) return (dkString16) {0};
    const wchar_t *temp = string;
    while (*temp) ++temp;
    usize length = dkCast(usize) (temp - string);
    return (dkString16) {.length = length, .data = string};
}

dkString8 dkCString_ToString8(dkCString cstring) {
    return (dkString8) {.length = cstring.length, .data = dkCast(u8*) cstring.data};
}

dkString16 dkString16_FromWinString(dkWinString winString) {
    return (dkString16) {.length = winString.length, .data = dkCast(u16*) winString.data};
}

// - Conversions

dkString16 dkString8_ToString16(dkAllocator allocator, dkString8 source) {
    if (dkString8_IsEmpty(source)) return (dkString16) {0};

    usize unitCount = 0;
    dkString8_ForEach(codepoint, source) {
        unitCount += codepoint <= 0xFFFF ? 1 : 2;
    }

    dkString16 result = dkString16_AllocateBuffer(allocator, unitCount);
    if (!dkResultIsSuccess()) return (dkString16) {0};

    usize currentUnitOffset = 0;
    dkString8_ForEach(codepoint, source) {
        usize unitsWritten = dkEncodeCodepointUTF16(
            codepoint,
            dkCast(u16*) (result.data + currentUnitOffset),
            unitCount - currentUnitOffset
        );

        currentUnitOffset += unitsWritten;
    }

    return result;
}

dkString8 dkString16_ToString8(dkAllocator allocator, dkString16 source) {
    if (dkString16_IsEmpty(source)) return (dkString8) {0};

    usize byteCount = 0;
    dkString16_ForEach(codepoint, source) {
        if (codepoint <= DK_UTF8_1BYTE_MAX) {
            byteCount += 1;
        } else if (codepoint <= DK_UTF8_2BYTE_MAX) {
            byteCount += 2;
        } else if (codepoint <= DK_UTF8_3BYTE_MAX) {
            byteCount += 3;
        } else if (codepoint <= DK_UNICODE_MAX) {
            byteCount += 4;
        } else {
            // NOTE: Technically unreachable but added for completeness
            dkSetResultToEnum(InvalidUnicode);
            return (dkString8) {0};
        }
    }

    dkString8 result = dkString8_AllocateBuffer(allocator, byteCount);
    if (!dkResultIsSuccess()) return (dkString8) {0};

    usize currentByteOffset = 0;
    dkString16_ForEach(codepoint, source) {
        usize bytesWritten = dkEncodeCodepointUTF8(
            codepoint,
            dkCast(u8*) (result.data + currentByteOffset),
            byteCount - currentByteOffset
        );

        currentByteOffset += bytesWritten;
    }

    return result;
}

dkWinString dkString8_ToWinString(dkAllocator allocator, dkString8 source) {
    if (dkString8_IsEmpty(source)) {
        dkWinString result = dkWinString_AllocateBuffer(allocator, 0);
        if (!dkResultIsSuccess()) {
            dkSetResultToEnum(OutOfMemory);
            return (dkWinString) {0};
        }
        return result;
    }

    i32 outputStringLength = MultiByteToWideChar(
        CP_UTF8,
        0,
        dkCast(const char*) source.data,
        dkCast(i32) source.length,
        null,
        0
    );

    if (!outputStringLength) {
        dkSetResult(dkWin32GetLastError());
        return (dkWinString) {0};
    }

    dkWinString result = dkWinString_AllocateBuffer(allocator, outputStringLength);
    if (!dkResultIsSuccess()) return (dkWinString) {0};

    i32 written = MultiByteToWideChar(
        CP_UTF8,
        0,
        dkCast(const char*) source.data,
        dkCast(i32) source.length,
        dkCast(wchar_t*) result.data,
        outputStringLength
    );

    if (!written) {
        dkWinString_Free(allocator, &result);
        dkSetResult(dkWin32GetLastError());
        return (dkWinString) {0};
    }

    return result;
}

dkString8 dkWinString_ToString8(dkAllocator allocator, dkWinString source) {
    if (dkWinString_IsEmpty(source)) return (dkString8) {0};

    i32 outputStringLength = WideCharToMultiByte(
        CP_UTF8,
        0,
        source.data,
        dkCast(i32) source.length,
        null,
        0,
        null,
        null
    );

    if (!outputStringLength) {
        dkSetResult(dkWin32GetLastError());
        return (dkString8) {0};
    }

    dkString8 result = dkString8_AllocateBuffer(allocator, outputStringLength);
    if (!dkResultIsSuccess()) return (dkString8) {0};

    i32 written = WideCharToMultiByte(
        CP_UTF8,
        0,
        source.data,
        dkCast(i32) source.length,
        dkCast(char*) result.data,
        dkCast(i32) result.length,
        null,
        null
    );

    if (!written) {
        dkString8_Free(allocator, &result);
        dkSetResult(dkWin32GetLastError());
        return (dkString8) {0};
    }

    return result;
}

// - Buffer Allocation

dkString8 dkString8_AllocateBuffer(dkAllocator allocator, usize bufferSize) {
    if (!bufferSize) return (dkString8) {0};

    u8 *buffer = dkAllocator_Allocate(allocator, bufferSize, DK_STRING_VIEW_DEFAULT_ALIGNMENT);
    if (!buffer) {
        dkSetResultToEnum(OutOfMemory);
        return (dkString8) {0};
    }

    return (dkString8) {
        .length = bufferSize,
        .data = buffer
    };
}

dkString16 dkString16_AllocateBuffer(dkAllocator allocator, usize bufferSize) {
    const usize maxElements = DK_USIZE_MAX / sizeof(u16);
    if (bufferSize > maxElements) {
        dkSetResultToEnum(IntegerOverflow);
        return (dkString16) {0};
    }

    if (!bufferSize)
        return (dkString16) {0};

    u16 *buffer = dkAllocator_Allocate(allocator, bufferSize * sizeof(u16), DK_STRING_VIEW_DEFAULT_ALIGNMENT);
    if (!buffer) {
        dkSetResultToEnum(OutOfMemory);
        return (dkString16) {0};
    }

    return (dkString16) {
        .length = bufferSize,
        .data = buffer
    };
}

dkCString dkCString_AllocateBuffer(dkAllocator allocator, usize bufferSize) {
    if (bufferSize == DK_USIZE_MAX) {
        dkSetResultToEnum(IntegerOverflow);
        return (dkCString) {0};
    }

    char *buffer = dkAllocator_Allocate(allocator, bufferSize + 1, DK_STRING_VIEW_DEFAULT_ALIGNMENT);
    if (!buffer) {
        dkSetResultToEnum(OutOfMemory);
        return (dkCString) {0};
    }

    buffer[bufferSize] = 0;
    return (dkCString) {
        .length = bufferSize,
        .data = buffer
    };
}

dkWinString dkWinString_AllocateBuffer(dkAllocator allocator, usize bufferSize) {
    const usize maxElements = DK_USIZE_MAX / sizeof(wchar_t);

    if (bufferSize >= maxElements) {
        dkSetResultToEnum(IntegerOverflow);
        return (dkWinString) {0};
    }

    wchar_t *buffer = dkAllocator_Allocate(allocator, (bufferSize + 1) * sizeof(wchar_t), DK_STRING_VIEW_DEFAULT_ALIGNMENT);
    if (!buffer) {
        dkSetResultToEnum(OutOfMemory);
        return (dkWinString) {0};
    }

    buffer[bufferSize] = 0;
    return (dkWinString) {
        .length = bufferSize,
        .data = buffer
    };
}

// - Freeing/Deinitialization

void dkString8_Free(dkAllocator allocator, dkString8 *string) {
    if (!string->length || !string->data) return;
    dkAllocator_Free(allocator, dkCast(void*) string->data, string->length, DK_STRING_VIEW_DEFAULT_ALIGNMENT);
    *string = (dkString8) {0};
}

void dkString16_Free(dkAllocator allocator, dkString16 *string) {
    if (!string->length || !string->data) return;
    dkAllocator_Free(allocator, dkCast(void*) string->data, string->length * sizeof(u16), DK_STRING_VIEW_DEFAULT_ALIGNMENT);
    *string = (dkString16) {0};
}

void dkCString_Free(dkAllocator allocator, dkCString *string) {
    if (!string->data) return;
    dkAllocator_Free(allocator, dkCast(void*) string->data, string->length + 1, DK_STRING_VIEW_DEFAULT_ALIGNMENT);
    *string = (dkCString) {0};
}

void dkWinString_Free(dkAllocator allocator, dkWinString *string) {
    if (!string->data) return;
    dkAllocator_Free(allocator, dkCast(void*) string->data, (string->length + 1) * sizeof(wchar_t), DK_STRING_VIEW_DEFAULT_ALIGNMENT);
    *string = (dkWinString) {0};
}

// --- Iterators ---

bool dkString8Iterator_Next(dkString8Iterator *iterator, dkCodepoint *out) {
    if (iterator->position >= iterator->string.length)
        return false;

    usize bytesRead = 0;
    *out = dkDecodeCodepointUTF8(
        iterator->string.data + iterator->position,
        iterator->string.length - iterator->position,
        &bytesRead
    );

    if (dkResultIsSuccess()) {
        iterator->position += bytesRead;
        return true;
    }

    return false;
}

bool dkString16Iterator_Next(dkString16Iterator *iterator, dkCodepoint *out) {
    if (iterator->position >= iterator->string.length)
        return false;

    usize unitsRead = 0;
    *out = dkDecodeCodepointUTF16(
        iterator->string.data + iterator->position,
        iterator->string.length - iterator->position,
        &unitsRead
    );

    // NOTE: That's on you if you iterate a string before validating it first:
    if (dkResultMatches(Success, UnpairedSurrogate)) {
        iterator->position += unitsRead;
        return true;
    }

    return false;
}

bool dkString8Iterator_Peek(dkString8Iterator *iterator, dkCodepoint *out) {
    if (iterator->position >= iterator->string.length)
        return false;

    usize bytesRead = 0;
    *out = dkDecodeCodepointUTF8(
        iterator->string.data + iterator->position,
        iterator->string.length - iterator->position,
        &bytesRead
    );

    if (dkResultIsSuccess())
        return true;

    return false;
}

bool dkString16Iterator_Peek(dkString16Iterator *iterator, dkCodepoint *out) {
    if (iterator->position >= iterator->string.length)
        return false;

    usize unitsRead = 0;
    *out = dkDecodeCodepointUTF16(
        iterator->string.data + iterator->position,
        iterator->string.length - iterator->position,
        &unitsRead
    );

    // NOTE: That's on you if you iterate a string before validating it first:
    if (dkResultMatches(Success, UnpairedSurrogate))
        return true;

    return false;
}

// --- Validation & Properties ---

bool dkString8_Validate(dkString8 string) {
    if (dkString8_IsEmpty(string))
        return true;

    usize position = 0;
    while (position < string.length) {
        u8 byte0 = string.data[position];
        if ((byte0 & DK_UTF8_1BYTE_MASK) == 0) {
            position += 1;
            continue;
        }

        u8 mask = 0;
        u32 minCodepoint = 0;
        usize sequenceLength = 0;
        if ((byte0 & DK_UTF8_2BYTE_MASK) == DK_UTF8_2BYTE_LEAD) {
            sequenceLength = 2; mask = 0x1F; minCodepoint = 0x80;
        } else if ((byte0 & DK_UTF8_3BYTE_MASK) == DK_UTF8_3BYTE_LEAD) {
            sequenceLength = 3; mask = 0x0F; minCodepoint = 0x800;
        } else if ((byte0 & DK_UTF8_4BYTE_MASK) == DK_UTF8_4BYTE_LEAD) {
            sequenceLength = 4; mask = 0x07; minCodepoint = 0x10000;
        } else {
            return false;
        }

        if (position + sequenceLength > string.length)
            return false;

        dkCodepoint codepoint = byte0 & mask;
        for (usize i = 1; i < sequenceLength; ++i) {
            u8 byte = string.data[position + i];
            if ((byte & DK_UTF8_CONT_MASK) != DK_UTF8_CONT_BYTE)
                return false;
            codepoint = (codepoint << 6) | (byte & 0x3F);
        }

        if (codepoint < minCodepoint)
            return false;
        if (codepoint > 0x10FFFF) // Max character check
            return false;
        if (codepoint >= 0xD800 && codepoint <= 0xDFFF) // Not surrogate check
            return false;
        position += sequenceLength;
    }

    return true;
}

bool dkString16_Validate(dkString16 string) {
    if (dkString16_IsEmpty(string))
        return true;

    usize position = 0;
    while (position < string.length) {
        u16 unit0 = string.data[position];
        if (unit0 < DK_UTF16_SURROGATE_MIN || unit0 > DK_UTF16_SURROGATE_MAX) {
            position += 1;
            continue;
        }

        if (unit0 >= DK_UTF16_LOW_SURROGATE_MIN && unit0 <= DK_UTF16_LOW_SURROGATE_MAX)
            return false;

        if (unit0 >= DK_UTF16_HIGH_SURROGATE_MIN && unit0 <= DK_UTF16_HIGH_SURROGATE_MAX) {
            if (position + 1 >= string.length)
                return false;

            u16 unit1 = string.data[position + 1];
            if (unit1 < DK_UTF16_LOW_SURROGATE_MIN || unit1 > DK_UTF16_LOW_SURROGATE_MAX)
                return false;

            position += 2;
            continue;
        }
        // NOTE: Unreachable
        return false;
    }
    return true;
}

usize dkString8_CodepointCount(dkString8 string) {
    usize count = 0;
    dkString8_ForEach(ignored, string) ++count;
    return count;
}

usize dkString16_CodepointCount(dkString16 string) {
    usize count = 0;
    dkString16_ForEach(ignored, string) ++count;
    return count;
}

DK_IMPL bool dkString8_Equals(dkString8 a, dkString8 b) {
    if (a.length != b.length) {
        return false;
    }

    for (usize i = 0; i < a.length; i++) {
        if (a.data[i] != b.data[i]) return false;
    }

    return true;
}

DK_IMPL bool dkString16_Equals(dkString16 a, dkString16 b) {
    if (a.length != b.length) {
        return false;
    }

    for (usize i = 0; i < a.length; i++) {
        if (a.data[i] != b.data[i]) return false;
    }

    return true;
}

DK_IMPL bool dkCString_Equals(dkCString a, dkCString b) {
    dkString8 viewA = dkCString_ToString8(a);
    dkString8 viewB = dkCString_ToString8(b);
    return dkString8_Equals(viewA, viewB);
}

DK_IMPL bool dkWinString_Equals(dkWinString a, dkWinString b) {
    dkString16 viewA = dkString16_FromWinString(a);
    dkString16 viewB = dkString16_FromWinString(b);
    return dkString16_Equals(viewA, viewB);
}

DK_IMPL bool dkString8_EqualsIgnoreCase(dkString8 a, dkString8 b) {
    if (a.length != b.length) {
        return false;
    }

    for (usize i = 0; i < a.length; i++) {
        if (dkASCII_ToLower(a.data[i]) != dkASCII_ToLower(b.data[i])) {
            return false;
        }
    }

    return true;
}

DK_IMPL bool dkString16_EqualsIgnoreCase(dkString16 a, dkString16 b) {
    if (a.length != b.length) {
        return false;
    }

    for (usize i = 0; i < a.length; i++) {
        if (dkASCII_ToLower16(a.data[i]) != dkASCII_ToLower16(b.data[i])) {
            return false;
        }
    }

    return true;
}

DK_IMPL bool dkCString_EqualsIgnoreCase(dkCString a, dkCString b) {
    dkString8 viewA = dkCString_ToString8(a);
    dkString8 viewB = dkCString_ToString8(b);
    return dkString8_EqualsIgnoreCase(viewA, viewB);
}

DK_IMPL bool dkWinString_EqualsIgnoreCase(dkWinString a, dkWinString b) {
    dkString16 viewA = dkString16_FromWinString(a);
    dkString16 viewB = dkString16_FromWinString(b);
    return dkString16_EqualsIgnoreCase(viewA, viewB);
}

// --- Manipulation & Algorithms ---

dkString8 dkString8_Join(dkAllocator allocator, dkString8 a, dkString8 b) {
    dkString8 result = dkString8_AllocateBuffer(allocator, a.length + b.length);
    if (!dkResultIsSuccess()) return (dkString8) {};
    dkMemoryCopy(dkCast(void*) result.data, a.data, a.length);
    dkMemoryCopy(dkCast(void*) (result.data + a.length), b.data, b.length);
    return result;
}

dkString16 dkString16_Join(dkAllocator allocator, dkString16 a, dkString16 b) {
    dkString16 result = dkString16_AllocateBuffer(allocator, a.length + b.length);
    if (!dkResultIsSuccess()) return (dkString16) {};
    dkMemoryCopy(dkCast(void*) result.data, a.data, a.length * sizeof(u16));
    dkMemoryCopy(dkCast(void*) (result.data + a.length), b.data, b.length * sizeof(u16));
    return result;
}

dkCString dkCString_Join(dkAllocator allocator, dkCString a, dkCString b) {
    dkCString result = dkCString_AllocateBuffer(allocator, a.length + b.length);
    if (!dkResultIsSuccess()) return (dkCString) {};
    dkMemoryCopy(dkCast(void*) result.data, a.data, a.length);
    dkMemoryCopy(dkCast(void*) (result.data + a.length), b.data, b.length);
    return result;
}

dkWinString dkWinString_Join(dkAllocator allocator, dkWinString a, dkWinString b) {
    dkWinString result = dkWinString_AllocateBuffer(allocator, a.length + b.length);
    if (!dkResultIsSuccess()) return (dkWinString) {};
    dkMemoryCopy(dkCast(void*) result.data, a.data, a.length * sizeof(wchar_t));
    dkMemoryCopy(dkCast(void*) (result.data + a.length), b.data, b.length * sizeof(wchar_t));
    return result;
}
