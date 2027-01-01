/*
    The system actions of Libraries.Containers.Array.

    An array of plain values or references takes far less memory if it doesn't
    store what each item is. So while every item is of one kind, such as
    integers, only the items themselves are stored. The first item of another
    kind changes the whole array to store GenericValues, which can be anything.

    Most places in an array may be unused, so it also keeps how many of them have
    been filled. The places after those are undefined, whatever they hold. That
    way an array of integers can have undefined items at its end.
*/
#include "SystemActions.h"

/* How many items there's room for at first. */
#define FIRST_LENGTH 10
/* How many times larger the array gets when it's full. */
#define GROWTH 2
#define LARGEST_LENGTH 0x7FFFFFFF

/* What an array's items are. */
typedef enum {
    NO_ITEMS = 0,
    INTEGERS,
    NUMBERS,
    BOOLEANS,
    /* Objects, moved texts and undefined, which is 0. */
    REFERENCES,
    /* Any mix of values, each a GenericValue. */
    MIXED
} ItemKind;

/* What an Array's data refers to. */
typedef struct {
    /* The items, in the type that the kind says, or 0 for NO_ITEMS. */
    void *items;
    ItemKind kind;
    /* How many items there's room for. The action GetMaxSize returns this. */
    int length;
    /* How many items the program sees. */
    int size;
    /* How many places from the start may hold an item. It can be less than the
       size, or more, since Empty(false) leaves the items where they are. */
    int filled;
    _Bool isFixedLength;
} ArrayItems;

static int GetSmaller(int left, int right) {
    return left < right ? left : right;
}

/* Gives the array's items. The first time, this makes them. */
static ArrayItems *GetItems(void *me, ObjectData *data) {
    if (data->reference == 0) {
        ArrayItems *made = Quorum_Make_Searched(sizeof(ArrayItems));
        made->length = FIRST_LENGTH;
        Quorum_Store_Reference(me, &data->reference, made);
    }
    return data->reference;
}

static MemorySize GetItemSize(ItemKind kind) {
    switch (kind) {
        case INTEGERS: return sizeof(int);
        case NUMBERS: return sizeof(double);
        case BOOLEANS: return sizeof(_Bool);
        case REFERENCES: return sizeof(void *);
        case MIXED: return sizeof(GenericValue);
        default: return 0;
    }
}

/* Finds what kind of array a value fits in, without the others changing. */
static ItemKind GetKindOf(const GenericValue *value) {
    if (Quorum_Has_Mark(value, &Quorum_Integer_Mark)) {
        return INTEGERS;
    }
    if (Quorum_Has_Mark(value, &Quorum_Number_Mark)) {
        return NUMBERS;
    }
    if (Quorum_Has_Mark(value, &Quorum_Boolean_Mark)) {
        return BOOLEANS;
    }
    return REFERENCES;
}

/* Makes room for items of a kind, filled with zeros. The collector only searches
   the kinds that can hold references. */
static void *MakeRoom(ItemKind kind, int length) {
    unsigned long long size = (unsigned long long) length * GetItemSize(kind);
    if (size > (MemorySize) -1) {
        Quorum_Stop_Without_Memory();
    }
    if (kind == REFERENCES || kind == MIXED) {
        return Quorum_Make_Searched((MemorySize) size);
    }
    return Quorum_Make_Text((MemorySize) size);
}

/* Gives the address of a place, which may be just past the end. */
static void *GetPlace(const ArrayItems *array, int location) {
    return (char *) array->items + (MemorySize) location * GetItemSize(array->kind);
}

/* Reads an item. The location has to be inside the array's length. */
static GenericValue ReadItem(const ArrayItems *array, int location) {
    GenericValue value = {{0}, 0};
    if (location >= array->filled) {
        return value;
    }
    const void *place = GetPlace(array, location);
    switch (array->kind) {
        case INTEGERS:
            value.plain.integer = *(const int *) place;
            value.reference = (void *) &Quorum_Integer_Mark;
            break;
        case NUMBERS:
            value.plain.number = *(const double *) place;
            value.reference = (void *) &Quorum_Number_Mark;
            break;
        case BOOLEANS:
            value.plain.boolean = *(const _Bool *) place;
            value.reference = (void *) &Quorum_Boolean_Mark;
            break;
        case REFERENCES:
            value.reference = *(void *const *) place;
            break;
        case MIXED:
            value = *(const GenericValue *) place;
            break;
        default:
            break;
    }
    return value;
}

/* Puts an item in a place. The array's kind has to fit it already. */
static void WriteItem(ArrayItems *array, int location, const GenericValue *value) {
    void *place = GetPlace(array, location);
    switch (array->kind) {
        case INTEGERS:
            *(int *) place = value->plain.integer;
            break;
        case NUMBERS:
            *(double *) place = value->plain.number;
            break;
        case BOOLEANS:
            *(_Bool *) place = value->plain.boolean;
            break;
        case REFERENCES:
            Quorum_Store_Reference(array->items, place, value->reference);
            break;
        case MIXED: {
            GenericValue *item = place;
            item->plain = value->plain;
            Quorum_Store_Reference(array->items, &item->reference, value->reference);
            break;
        }
        default:
            break;
    }
}

/* Uses new room in place of the old, which nothing else refers to. */
static void ReplaceRoom(ArrayItems *array, void *items) {
    void *old = array->items;
    Quorum_Store_Reference(array, &array->items, items);
    if (old != 0) {
        Quorum_End_Object(old);
    }
}

/* Changes the kind of an array, and keeps its items. */
static void ChangeKind(ArrayItems *array, ItemKind kind) {
    ArrayItems changed = *array;
    changed.kind = kind;
    KEEP_REFERENCE(items, MakeRoom(kind, array->length));
    changed.items = items;
    for (int i = 0; i < array->filled; i++) {
        GenericValue value = ReadItem(array, i);
        WriteItem(&changed, i, &value);
    }
    array->kind = kind;
    ReplaceRoom(array, items);
}

/* Puts any value in a place, and changes the array's kind if it has to. */
static void StoreItem(ArrayItems *array, int location, const GenericValue *value) {
    _Bool isUndefined = value->reference == 0;
    if (isUndefined && location >= array->filled) {
        return;
    }
    ItemKind needed = GetKindOf(value);
    if (array->kind != MIXED) {
        /* An array of plain values can't have an undefined item before others. */
        _Bool leavesGap = needed != REFERENCES && location > array->filled;
        if (leavesGap || (array->kind != needed && array->filled > 0)) {
            ChangeKind(array, MIXED);
        } else if (array->kind != needed) {
            ChangeKind(array, needed);
        }
    }
    WriteItem(array, location, value);
    if (location >= array->filled) {
        array->filled = location + 1;
    }
}

/* Makes one place undefined. */
static void ClearItem(ArrayItems *array, int location) {
    GenericValue undefined = {{0}, 0};
    if (location >= array->filled) {
        return;
    }
    if (location < array->filled - 1) {
        StoreItem(array, location, &undefined);
        return;
    }
    /* Otherwise the collector would keep what a reference here refers to. Places
       that aren't filled also have to be zeros, as StoreItem may skip some. */
    if (array->kind == REFERENCES || array->kind == MIXED) {
        WriteItem(array, location, &undefined);
    }
    array->filled--;
}

/* Changes how many items there's room for. If that's fewer, the last ones are
   lost. */
static void ChangeLength(ArrayItems *array, int length) {
    array->filled = GetSmaller(array->filled, length);
    if (array->items != 0) {
        KEEP_REFERENCE(items, MakeRoom(array->kind, length));
        __builtin_memcpy(items, array->items, array->filled * GetItemSize(array->kind));
        ReplaceRoom(array, items);
    }
    array->length = length;
}

/* Lets go of every item, and leaves room for some number of new ones. */
static void RemoveEverything(ArrayItems *array, int length) {
    ReplaceRoom(array, 0);
    array->kind = NO_ITEMS;
    array->filled = 0;
    array->length = length;
}

/* Makes the array larger if it's full. Returns false, after raising an error, if
   it's full and the program said not to. */
static _Bool MakeRoomForOne(ArrayItems *array, ErrorPlace *errorPlace) {
    if (array->size < array->length) {
        return 1;
    }
    if (array->isFixedLength) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return 0;
    }
    if (array->length == LARGEST_LENGTH) {
        Quorum_Stop_Without_Memory();
    }
    int length = array->length > LARGEST_LENGTH / GROWTH ? LARGEST_LENGTH : array->length * GROWTH;
    ChangeLength(array, length < FIRST_LENGTH ? FIRST_LENGTH : length);
    return 1;
}

/* Array.quorum checks the location before it calls this, and the others that end
   with Native. */
void Libraries_Containers_Array_SetNative_integer_Libraries_Language_Object(void *me, ObjectData *data, int location, const GenericValue *value, ErrorPlace *errorPlace) {
    StoreItem(GetItems(me, data), location, value);
}

void Libraries_Containers_Array_GetNative_integer(void *me, ObjectData *data, int location, GenericValue *result, ErrorPlace *errorPlace) {
    *result = ReadItem(GetItems(me, data), location);
}

void Libraries_Containers_Array_SetSizeNative_integer(void *me, ObjectData *data, int size, ErrorPlace *errorPlace) {
    ArrayItems *array = GetItems(me, data);
    if (size != array->length) {
        ChangeLength(array, size);
    }
    array->size = size;
}

void Libraries_Containers_Array_SetSizeNoFillNative_integer(void *me, ObjectData *data, int size, ErrorPlace *errorPlace) {
    ArrayItems *array = GetItems(me, data);
    RemoveEverything(array, size);
    array->size = size;
}

void Libraries_Containers_Array_AddNative_integer_Libraries_Language_Object(void *me, ObjectData *data, int location, const GenericValue *value, ErrorPlace *errorPlace) {
    ArrayItems *array = GetItems(me, data);
    if (!MakeRoomForOne(array, errorPlace)) {
        return;
    }
    int used = GetSmaller(array->filled, array->size);
    if (location < used) {
        __builtin_memmove(GetPlace(array, location + 1), GetPlace(array, location), (used - location) * GetItemSize(array->kind));
        if (array->filled == used) {
            array->filled++;
        }
    }
    StoreItem(array, location, value);
    array->size++;
}

void Libraries_Containers_Array_AddNative_Libraries_Language_Object(void *me, ObjectData *data, const GenericValue *value, ErrorPlace *errorPlace) {
    ArrayItems *array = GetItems(me, data);
    if (!MakeRoomForOne(array, errorPlace)) {
        return;
    }
    StoreItem(array, array->size, value);
    array->size++;
}

void Libraries_Containers_Array_RemoveAtNative_integer(void *me, ObjectData *data, int location, GenericValue *result, ErrorPlace *errorPlace) {
    ArrayItems *array = GetItems(me, data);
    *result = ReadItem(array, location);
    int used = GetSmaller(array->filled, array->size);
    if (location < used) {
        __builtin_memmove(GetPlace(array, location), GetPlace(array, location + 1), (used - location - 1) * GetItemSize(array->kind));
        ClearItem(array, used - 1);
    }
    array->size--;
}

int Libraries_Containers_Array_GetMaxSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetItems(me, data)->length;
}

void Libraries_Containers_Array_SetMaxSize_integer(void *me, ObjectData *data, int size, ErrorPlace *errorPlace) {
    if (size < 0) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return;
    }
    ArrayItems *array = GetItems(me, data);
    if (size == array->length) {
        return;
    }
    array->size = GetSmaller(array->size, size);
    ChangeLength(array, size);
}

int Libraries_Containers_Array_GetSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetItems(me, data)->size;
}

_Bool Libraries_Containers_Array_GetAutoResize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return !GetItems(me, data)->isFixedLength;
}

void Libraries_Containers_Array_SetAutoResize_boolean(void *me, ObjectData *data, _Bool resizable, ErrorPlace *errorPlace) {
    GetItems(me, data)->isFixedLength = !resizable;
}

_Bool Libraries_Containers_Array_IsEmpty(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetItems(me, data)->size == 0;
}

void Libraries_Containers_Array_Empty(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    ArrayItems *array = GetItems(me, data);
    RemoveEverything(array, array->length);
    array->size = 0;
}

/* If the value is false, the items stay where they are until others replace
   them, which is faster. */
void Libraries_Containers_Array_Empty_boolean(void *me, ObjectData *data, _Bool value, ErrorPlace *errorPlace) {
    if (value) {
        Libraries_Containers_Array_Empty(me, data, errorPlace);
    } else {
        GetItems(me, data)->size = 0;
    }
}

void Libraries_Containers_Array_ClearContents_integer_integer(void *me, ObjectData *data, int start, int stop, ErrorPlace *errorPlace) {
    ArrayItems *array = GetItems(me, data);
    if (start >= stop) {
        return;
    }
    if (start < 0 || stop > array->length) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return;
    }
    /* From the end, so that clearing the last items only makes fewer filled. */
    for (int i = stop - 1; i >= start; i--) {
        ClearItem(array, i);
    }
}
