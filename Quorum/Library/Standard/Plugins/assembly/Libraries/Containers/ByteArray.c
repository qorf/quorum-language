/*
    The system actions of Libraries.Containers.ByteArray, except Decompress.
*/
#include "Bytes.h"
#include "Libraries/Containers/ByteArray.h"

#define BITS_IN_BYTE 8
#define DECIMAL_BASE 10
/* The most letters that a 64-bit integer needs, with its sign. */
#define MOST_INTEGER_LETTERS 20

typedef unsigned char Byte;

/* Finds a byte. Returns 0 and raises an InvalidLocationError if there isn't one
   at that location. */
static signed char *FindByte(const ObjectData *data, int location, ErrorPlace *errorPlace) {
    if (location < 0 || location >= GetSize(data)) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return 0;
    }
    return ((Bytes *) data->reference)->items + location;
}

int Libraries_Containers_ByteArray_Get_integer(void *me, ObjectData *data, int location, ErrorPlace *errorPlace) {
    const signed char *found = FindByte(data, location, errorPlace);
    return found == 0 ? 0 : *found;
}

void Libraries_Containers_ByteArray_Set_integer_integer(void *me, ObjectData *data, int location, int value, ErrorPlace *errorPlace) {
    signed char *found = FindByte(data, location, errorPlace);
    if (found != 0) {
        *found = (signed char) value;
    }
}

int Libraries_Containers_ByteArray_GetSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetSize(data);
}

void Libraries_Containers_ByteArray_SetSize_integer(void *me, ObjectData *data, int size, ErrorPlace *errorPlace) {
    if (size < 0) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return;
    }
    StoreNewBytes(me, data, size, 1);
}

_Bool Libraries_Containers_ByteArray_IsBigEndian(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return !IsLittleEndian(data);
}

void Libraries_Containers_ByteArray_SetBigEndian_boolean(void *me, ObjectData *data, _Bool isBigEndian, ErrorPlace *errorPlace) {
    Bytes *bytes = data->reference;
    if (bytes == 0) {
        bytes = StoreNewBytes(me, data, 0, 0);
    }
    bytes->isLittleEndian = !isBigEndian;
}

/* Copies the bytes from one location up to another, which isn't copied. If they
   aren't all in the array, the copy is empty. */
void *Libraries_Containers_ByteArray_GetSubArray_integer_integer(void *me, ObjectData *data, int begin, int finish, ErrorPlace *errorPlace) {
    const Bytes *bytes = data->reference;
    _Bool isForward = begin >= 0 && finish > begin;
    /* As on the bytecode target, an array needs a size before it's copied. */
    if (isForward && (bytes == 0 || !bytes->hasSize)) {
        errorPlace->kind = UNDEFINED_OBJECT_ERROR;
        return 0;
    }
    void *made = New_Libraries_Containers_ByteArray(errorPlace);
    if (made == 0) {
        return 0;
    }
    KEEP_REFERENCE(keptMade, made);
    int size = isForward && finish <= bytes->size ? finish - begin : 0;
    Bytes *copy = StoreNewBytes(made, Quorum_Get_Data_Of_Libraries_Containers_ByteArray(made), size, 1);
    if (size > 0) {
        __builtin_memcpy(copy->items, bytes->items + begin, (MemorySize) size);
    }
    return made;
}

/* ---- Turning bytes into other values ---- */

/* Joins bytes into one value, in the order that the array uses. */
static unsigned long long JoinBytes(const ObjectData *data, const Byte *bytes, int count) {
    _Bool isLittleEndian = IsLittleEndian(data);
    unsigned long long joined = 0;
    for (int i = 0; i < count; i++) {
        joined = joined << BITS_IN_BYTE | bytes[isLittleEndian ? count - 1 - i : i];
    }
    return joined;
}

static Text *MakeCharacter(unsigned short character) {
    Text *made = Quorum_Make_Text_Of_Size(1);
    made->pieces[0] = character;
    return made;
}

static Text *MakeIntegerText(long long value) {
    char letters[MOST_INTEGER_LETTERS];
    int start = MOST_INTEGER_LETTERS;
    unsigned long long rest = value < 0 ? 0 - (unsigned long long) value : (unsigned long long) value;
    do {
        start--;
        letters[start] = (char) ('0' + rest % DECIMAL_BASE);
        rest = rest / DECIMAL_BASE;
    } while (rest > 0);
    if (value < 0) {
        start--;
        letters[start] = '-';
    }
    return Quorum_Make_Text_From(letters + start, MOST_INTEGER_LETTERS - start);
}

int Libraries_Containers_ByteArray_IntegerFromByte_integer(void *me, ObjectData *data, int byte, ErrorPlace *errorPlace) {
    return byte;
}

int Libraries_Containers_ByteArray_UnsignedIntegerFromByte_integer(void *me, ObjectData *data, int byte, ErrorPlace *errorPlace) {
    return (Byte) byte;
}

/* A negative byte gives a character from the end of Unicode's first 65,536, as
   on the bytecode target. */
Text *Libraries_Containers_ByteArray_CharacterFromByte_integer(void *me, ObjectData *data, int byte, ErrorPlace *errorPlace) {
    return MakeCharacter((unsigned short) byte);
}

Text *Libraries_Containers_ByteArray_CharacterFromTwoBytes_integer_integer(void *me, ObjectData *data, int byte1, int byte2, ErrorPlace *errorPlace) {
    const Byte bytes[] = {(Byte) byte1, (Byte) byte2};
    return MakeCharacter((unsigned short) JoinBytes(data, bytes, sizeof(bytes)));
}

int Libraries_Containers_ByteArray_IntegerFromTwoBytes_integer_integer(void *me, ObjectData *data, int byte1, int byte2, ErrorPlace *errorPlace) {
    const Byte bytes[] = {(Byte) byte1, (Byte) byte2};
    return (short) JoinBytes(data, bytes, sizeof(bytes));
}

int Libraries_Containers_ByteArray_UnsignedIntegerFromTwoBytes_integer_integer(void *me, ObjectData *data, int byte1, int byte2, ErrorPlace *errorPlace) {
    const Byte bytes[] = {(Byte) byte1, (Byte) byte2};
    return (unsigned short) JoinBytes(data, bytes, sizeof(bytes));
}

int Libraries_Containers_ByteArray_IntegerFromFourBytes_integer_integer_integer_integer(void *me, ObjectData *data, int byte1, int byte2, int byte3, int byte4, ErrorPlace *errorPlace) {
    const Byte bytes[] = {(Byte) byte1, (Byte) byte2, (Byte) byte3, (Byte) byte4};
    return (int) JoinBytes(data, bytes, sizeof(bytes));
}

int Libraries_Containers_ByteArray_SignedIntegerFromFourUnsignedBytes_integer_integer_integer_integer(void *me, ObjectData *data, int byte1, int byte2, int byte3, int byte4, ErrorPlace *errorPlace) {
    const Byte bytes[] = {(Byte) byte1, (Byte) byte2, (Byte) byte3, (Byte) byte4};
    return (int) JoinBytes(data, bytes, sizeof(bytes));
}

Text *Libraries_Containers_ByteArray_TextFromFourBytes_integer_integer_integer_integer(void *me, ObjectData *data, int byte1, int byte2, int byte3, int byte4, ErrorPlace *errorPlace) {
    const Byte bytes[] = {(Byte) byte1, (Byte) byte2, (Byte) byte3, (Byte) byte4};
    return MakeIntegerText((int) JoinBytes(data, bytes, sizeof(bytes)));
}

Text *Libraries_Containers_ByteArray_TextFromEightBytes_integer_integer_integer_integer_integer_integer_integer_integer(void *me, ObjectData *data, int byte1, int byte2, int byte3, int byte4, int byte5, int byte6, int byte7, int byte8, ErrorPlace *errorPlace) {
    const Byte bytes[] = {(Byte) byte1, (Byte) byte2, (Byte) byte3, (Byte) byte4, (Byte) byte5, (Byte) byte6, (Byte) byte7, (Byte) byte8};
    return MakeIntegerText((long long) JoinBytes(data, bytes, sizeof(bytes)));
}

double Libraries_Containers_ByteArray_NumberFromFourBytes_integer_integer_integer_integer(void *me, ObjectData *data, int byte1, int byte2, int byte3, int byte4, ErrorPlace *errorPlace) {
    const Byte bytes[] = {(Byte) byte1, (Byte) byte2, (Byte) byte3, (Byte) byte4};
    unsigned int joined = (unsigned int) JoinBytes(data, bytes, sizeof(bytes));
    float value;
    __builtin_memcpy(&value, &joined, sizeof(value));
    return value;
}

double Libraries_Containers_ByteArray_NumberFromEightBytes_integer_integer_integer_integer_integer_integer_integer_integer(void *me, ObjectData *data, int byte1, int byte2, int byte3, int byte4, int byte5, int byte6, int byte7, int byte8, ErrorPlace *errorPlace) {
    const Byte bytes[] = {(Byte) byte1, (Byte) byte2, (Byte) byte3, (Byte) byte4, (Byte) byte5, (Byte) byte6, (Byte) byte7, (Byte) byte8};
    unsigned long long joined = JoinBytes(data, bytes, sizeof(bytes));
    double value;
    __builtin_memcpy(&value, &joined, sizeof(value));
    return value;
}
