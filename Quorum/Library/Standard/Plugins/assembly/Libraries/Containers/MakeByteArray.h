/*
    Makes ByteArrays for other classes' system actions, and writes one as
    hexadecimal digits. Each function that makes one returns 0 if it raised an
    error.
*/
#ifndef QUORUM_MAKE_BYTE_ARRAY
#define QUORUM_MAKE_BYTE_ARRAY

#include "Bytes.h"
#include "../System/Utf8.h"
#include "Libraries/Containers/ByteArray.h"

#define BITS_IN_HEXADECIMAL_DIGIT 4
#define HEXADECIMAL_DIGIT_BITS 0xF
#define SMALL_HEXADECIMAL_DIGITS "0123456789abcdef"
#define CAPITAL_HEXADECIMAL_DIGITS "0123456789ABCDEF"

/* Gives what a ByteArray holds, or 0 if it was never given a size. */
static inline Bytes *GetBytes(void *array) {
    return Quorum_Get_Data_Of_Libraries_Containers_ByteArray(array)->reference;
}

/* Makes a ByteArray where every byte is 0. */
static inline void *MakeZeroedByteArray(int size, ErrorPlace *errorPlace) {
    void *made = New_Libraries_Containers_ByteArray(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptMade, made);
    StoreNewBytes(made, Quorum_Get_Data_Of_Libraries_Containers_ByteArray(made), size, 1);
    return made;
}

static inline void *CopyToByteArray(const void *bytes, int count, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptBytes, bytes);
    void *made = MakeZeroedByteArray(count, errorPlace);
    if (made != 0 && count > 0) {
        __builtin_memcpy(GetBytes(made)->items, bytes, (MemorySize) count);
    }
    return made;
}

/* Makes a ByteArray that holds a text in UTF-8. */
static inline void *EncodeToByteArray(const Text *text, ErrorPlace *errorPlace) {
    EncodedText *encoded = EncodeText(text);
    return CopyToByteArray(encoded->bytes, encoded->count, errorPlace);
}

/* Writes two digits for each byte, using one of the lists of digits above. */
static inline Text *WriteHexadecimal(void *array, const char *digits) {
    KEEP_REFERENCE(keptArray, array);
    const Bytes *bytes = GetBytes(array);
    int size = bytes == 0 ? 0 : bytes->size;
    Text *made = Quorum_Make_Text_Of_Size((long long) size * 2);
    for (int i = 0; i < size; i++) {
        Byte value = (Byte) bytes->items[i];
        made->pieces[i * 2] = digits[value >> BITS_IN_HEXADECIMAL_DIGIT];
        made->pieces[i * 2 + 1] = digits[value & HEXADECIMAL_DIGIT_BITS];
    }
    return made;
}

#endif
