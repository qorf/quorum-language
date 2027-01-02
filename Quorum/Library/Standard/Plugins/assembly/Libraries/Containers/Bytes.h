/*
    What a ByteArray keeps. Other classes' C files include this to fill one, or to
    read its bytes.
*/
#ifndef QUORUM_BYTES
#define QUORUM_BYTES

#include "SystemActions.h"

/* What a ByteArray's data refers to. Without one, the array has no size yet, and
   numbers start with their most significant byte. */
typedef struct {
    int size;
    /* False until SetSize, or if it only holds the order of the bytes. */
    _Bool hasSize;
    _Bool isLittleEndian;
    signed char items[];
} Bytes;

static inline _Bool IsLittleEndian(const ObjectData *data) {
    const Bytes *bytes = data->reference;
    return bytes != 0 && bytes->isLittleEndian;
}

static inline int GetSize(const ObjectData *data) {
    const Bytes *bytes = data->reference;
    return bytes == 0 ? 0 : bytes->size;
}

/* Gives an object new bytes, all 0. It keeps the order of its bytes. */
static inline Bytes *StoreNewBytes(void *me, ObjectData *data, int size, _Bool hasSize) {
    Bytes *made = Quorum_Make_Text(sizeof(Bytes) + (MemorySize) size);
    made->size = size;
    made->hasSize = hasSize;
    made->isLittleEndian = IsLittleEndian(data);
    Quorum_Store_Reference(me, &data->reference, made);
    return made;
}

#endif
