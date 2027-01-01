/*
    The system actions of Libraries.Language.Types.Number. The data is the
    value.
*/
#include "SystemActions.h"

#define BITS_IN_NUMBER 64
/* A number is a sign, then an exponent, then the digits after the point. */
#define FRACTION_BITS 52
#define FRACTION_MASK ((1ull << FRACTION_BITS) - 1)
#define EXPONENT_MASK 2047
/* This is added to every exponent, so that none are stored as negative. */
#define EXPONENT_BIAS 1023
/* The exponent of the numbers closest to 0, which are stored without one. */
#define SMALLEST_EXPONENT (1 - EXPONENT_BIAS)
/* The exponent that means infinity, or not a number. */
#define SPECIAL_EXPONENT EXPONENT_MASK

#define LARGEST_NUMBER 0x1.fffffffffffffp1023
#define SMALLEST_POSITIVE_NUMBER 0x0.0000000000001p-1022

#define BITS_IN_HEXADECIMAL_DIGIT 4
/* Room for the longest, which is like -0x1.fffffffffffffp-1022. */
#define HEXADECIMAL_ROOM 32

/* Every value that is not a number gives the same bits, as on the bytecode
   target. */
static unsigned long long GetBits(double value) {
    if (value != value) {
        value = __builtin_nan("");
    }
    unsigned long long bits;
    __builtin_memcpy(&bits, &value, sizeof(bits));
    return bits;
}

/* Copies characters after the ones already written. Returns the new size. */
static int Add(char *written, int size, const char *added) {
    while (*added != 0) {
        written[size] = *added;
        size++;
        added++;
    }
    return size;
}

/* Adds an integer after the characters already written. Returns the new size. */
static int AddInteger(char *written, int size, int value) {
    if (value < 0) {
        written[size] = '-';
        size++;
        value = -value;
    }
    int place = 1;
    while (value / place >= 10) {
        place *= 10;
    }
    while (place > 0) {
        written[size] = '0' + value / place % 10;
        size++;
        place /= 10;
    }
    return size;
}

void Libraries_Language_Types_Number_SetValueNative_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    data->number = value;
}

int Libraries_Language_Types_Number_GetHashCode(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    unsigned long long bits = GetBits(data->number);
    return (int) (unsigned int) (bits ^ (bits >> 32));
}

double Libraries_Language_Types_Number_GetMaximumValue(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return LARGEST_NUMBER;
}

double Libraries_Language_Types_Number_GetMinimumValue(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return -LARGEST_NUMBER;
}

double Libraries_Language_Types_Number_GetMinimumPositiveValue(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return SMALLEST_POSITIVE_NUMBER;
}

double Libraries_Language_Types_Number_GetPositiveInfinityValue(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return __builtin_inf();
}

double Libraries_Language_Types_Number_GetNegativeInfinityValue(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return -__builtin_inf();
}

double Libraries_Language_Types_Number_GetNotANumberValue(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return __builtin_nan("");
}

int Libraries_Language_Types_Number_GetNumberOfBits(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return BITS_IN_NUMBER;
}

_Bool Libraries_Language_Types_Number_IsInfinite(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return data->number == __builtin_inf() || data->number == -__builtin_inf();
}

_Bool Libraries_Language_Types_Number_IsNotANumber(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return data->number != data->number;
}

/* Writes a number as the bytecode target does, such as 0x1.4p1 for 2.5. The
   digits are hexadecimal, and the p1 means times 2 to the power of 1. */
Text *Libraries_Language_Types_Number_GetHex(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    char written[HEXADECIMAL_ROOM];
    int size = 0;
    unsigned long long bits = GetBits(data->number);
    int storedExponent = (int) (bits >> FRACTION_BITS) & EXPONENT_MASK;
    unsigned long long fraction = bits & FRACTION_MASK;

    if (data->number != data->number) {
        size = Add(written, size, "NaN");
        return Quorum_Make_Text_From(written, size);
    }
    if (bits >> (BITS_IN_NUMBER - 1) != 0) {
        size = Add(written, size, "-");
    }
    if (storedExponent == SPECIAL_EXPONENT) {
        size = Add(written, size, "Infinity");
        return Quorum_Make_Text_From(written, size);
    }

    int exponent = storedExponent - EXPONENT_BIAS;
    if (storedExponent != 0) {
        size = Add(written, size, "0x1.");
    } else {
        size = Add(written, size, "0x0.");
        exponent = fraction == 0 ? 0 : SMALLEST_EXPONENT;
    }
    do {
        written[size] = "0123456789abcdef"[fraction >> (FRACTION_BITS - BITS_IN_HEXADECIMAL_DIGIT)];
        size++;
        fraction = (fraction << BITS_IN_HEXADECIMAL_DIGIT) & FRACTION_MASK;
    } while (fraction != 0);
    size = Add(written, size, "p");
    size = AddInteger(written, size, exponent);
    return Quorum_Make_Text_From(written, size);
}
