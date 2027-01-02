/*
    The system actions of Libraries.Containers.Integer32BitArray.
*/
#include "PlainArray.h"

int Libraries_Containers_Integer32BitArray_Get_integer(void *me, ObjectData *data, int location, ErrorPlace *errorPlace) {
    const int *item = FindPlainItem(data, location, sizeof(int), errorPlace);
    return item == 0 ? 0 : *item;
}

void Libraries_Containers_Integer32BitArray_Set_integer_integer(void *me, ObjectData *data, int location, int value, ErrorPlace *errorPlace) {
    int *item = FindPlainItem(data, location, sizeof(int), errorPlace);
    if (item != 0) {
        *item = value;
    }
}

int Libraries_Containers_Integer32BitArray_GetSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetPlainSize(data);
}

void Libraries_Containers_Integer32BitArray_SetSize_integer(void *me, ObjectData *data, int size, ErrorPlace *errorPlace) {
    SetPlainSize(me, data, size, sizeof(int), errorPlace);
}

static void FillItems(ObjectData *data, int from, int to, int value) {
    int *items = GetPlainItem(data, 0, sizeof(int));
    for (int i = from; i < to; i++) {
        items[i] = value;
    }
}

void Libraries_Containers_Integer32BitArray_Fill_integer(void *me, ObjectData *data, int value, ErrorPlace *errorPlace) {
    if (data->reference == 0) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return;
    }
    FillItems(data, 0, GetPlainSize(data), value);
}

void Libraries_Containers_Integer32BitArray_Fill_integer_integer_integer(void *me, ObjectData *data, int from, int to, int value, ErrorPlace *errorPlace) {
    if (CanFillPlain(data, from, to, errorPlace)) {
        FillItems(data, from, to, value);
    }
}
