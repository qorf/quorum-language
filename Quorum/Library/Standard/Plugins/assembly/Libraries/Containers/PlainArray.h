/*
    What Integer32BitArray, Number32BitArray and Number64BitArray share. Each
    object's data refers to one of these, or to nothing until SetSize. It only
    holds plain values, so the collector never searches it. An item's size is in
    bytes.
*/
#ifndef QUORUM_PLAIN_ARRAY
#define QUORUM_PLAIN_ARRAY

#include "SystemActions.h"

typedef struct {
    int size;
    _Alignas(8) char items[];
} PlainArray;

static inline int GetPlainSize(const ObjectData *data) {
    const PlainArray *array = data->reference;
    return array == 0 ? 0 : array->size;
}

static inline void *GetPlainItem(const ObjectData *data, int location, int itemSize) {
    PlainArray *array = data->reference;
    return array->items + (MemorySize) location * itemSize;
}

/* Finds an item. Returns 0 and raises an InvalidLocationError if there isn't one
   at that location. */
static inline void *FindPlainItem(const ObjectData *data, int location, int itemSize, ErrorPlace *errorPlace) {
    if (location < 0 || location >= GetPlainSize(data)) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return 0;
    }
    return GetPlainItem(data, location, itemSize);
}

/* Finds whether an array can be filled from one location up to another, which
   isn't filled. Raises an InvalidLocationError if it can't. */
static inline _Bool CanFillPlain(const ObjectData *data, int from, int to, ErrorPlace *errorPlace) {
    if (data->reference == 0 || from < 0 || to > GetPlainSize(data) || from >= to) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return 0;
    }
    return 1;
}

/* Changes an array's size. The items that fit are kept, and new ones are 0. */
static inline void SetPlainSize(void *me, ObjectData *data, int size, int itemSize, ErrorPlace *errorPlace) {
    if (size < 0) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return;
    }
    unsigned long long bytes = sizeof(PlainArray) + (unsigned long long) size * itemSize;
    if (bytes > (MemorySize) -1) {
        Quorum_Stop_Without_Memory();
    }
    PlainArray *made = Quorum_Make_Text((MemorySize) bytes);
    made->size = size;
    int kept = GetPlainSize(data);
    if (kept > size) {
        kept = size;
    }
    if (kept > 0) {
        __builtin_memcpy(made->items, GetPlainItem(data, 0, itemSize), (MemorySize) kept * itemSize);
    }
    Quorum_Store_Reference(me, &data->reference, made);
}

#endif
