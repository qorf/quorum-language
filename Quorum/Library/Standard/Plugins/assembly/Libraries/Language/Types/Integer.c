/*
    The system actions of Libraries.Language.Types.Integer. The data is the
    value.
*/
#include "SystemActions.h"

#define BITS_IN_INTEGER 32

/* How many bits each digit stands for. */
#define BITS_IN_BINARY_DIGIT 1
#define BITS_IN_OCTAL_DIGIT 3
#define BITS_IN_HEXADECIMAL_DIGIT 4

/* Writes the bits of an integer as digits, without zeros at the start. */
static Text *WriteBits(int value, int bitsInDigit) {
    char written[BITS_IN_INTEGER];
    int first = BITS_IN_INTEGER;
    unsigned int left = (unsigned int) value;
    unsigned int lastDigit = (1u << bitsInDigit) - 1;
    /* The last digit is found first, so they're written from the end. */
    do {
        first--;
        written[first] = "0123456789abcdef"[left & lastDigit];
        left >>= bitsInDigit;
    } while (left != 0);
    return Quorum_Make_Text_From(written + first, BITS_IN_INTEGER - first);
}

void Libraries_Language_Types_Integer_SetValueNative_integer(void *me, ObjectData *data, int value, ErrorPlace *errorPlace) {
    data->integer = value;
}

int Libraries_Language_Types_Integer_GetHashCode(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return data->integer;
}

int Libraries_Language_Types_Integer_BitCount(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return __builtin_popcount((unsigned int) data->integer);
}

/* C doesn't say what counting the zeros on either side of 0 gives, so 0 is
   checked first here and below. */
int Libraries_Language_Types_Integer_LeadingZeros(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return data->integer == 0 ? BITS_IN_INTEGER : __builtin_clz((unsigned int) data->integer);
}

int Libraries_Language_Types_Integer_TrailingZeros(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return data->integer == 0 ? BITS_IN_INTEGER : __builtin_ctz((unsigned int) data->integer);
}

int Libraries_Language_Types_Integer_HighestOneBit(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    if (data->integer == 0) {
        return 0;
    }
    return (int) (1u << (BITS_IN_INTEGER - 1 - __builtin_clz((unsigned int) data->integer)));
}

int Libraries_Language_Types_Integer_LowestOneBit(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    unsigned int value = (unsigned int) data->integer;
    return (int) (value & (0u - value));
}

int Libraries_Language_Types_Integer_Reverse(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return (int) __builtin_bitreverse32((unsigned int) data->integer);
}

int Libraries_Language_Types_Integer_RotateLeft_integer(void *me, ObjectData *data, int places, ErrorPlace *errorPlace) {
    return (int) __builtin_rotateleft32((unsigned int) data->integer, (unsigned int) places);
}

int Libraries_Language_Types_Integer_RotateRight_integer(void *me, ObjectData *data, int places, ErrorPlace *errorPlace) {
    return (int) __builtin_rotateright32((unsigned int) data->integer, (unsigned int) places);
}

Text *Libraries_Language_Types_Integer_GetBinary(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return WriteBits(data->integer, BITS_IN_BINARY_DIGIT);
}

Text *Libraries_Language_Types_Integer_GetHex(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return WriteBits(data->integer, BITS_IN_HEXADECIMAL_DIGIT);
}

Text *Libraries_Language_Types_Integer_GetOctal(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return WriteBits(data->integer, BITS_IN_OCTAL_DIGIT);
}
