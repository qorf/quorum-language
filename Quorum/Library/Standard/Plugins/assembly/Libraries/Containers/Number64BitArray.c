/*
    The system actions of Libraries.Containers.Number64BitArray.
*/
#include "PlainArray.h"

double Libraries_Containers_Number64BitArray_Get_integer(void *me, ObjectData *data, int location, ErrorPlace *errorPlace) {
    const double *item = FindPlainItem(data, location, sizeof(double), errorPlace);
    return item == 0 ? 0 : *item;
}

void Libraries_Containers_Number64BitArray_Set_integer_number(void *me, ObjectData *data, int location, double value, ErrorPlace *errorPlace) {
    double *item = FindPlainItem(data, location, sizeof(double), errorPlace);
    if (item != 0) {
        *item = value;
    }
}

int Libraries_Containers_Number64BitArray_GetSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetPlainSize(data);
}

void Libraries_Containers_Number64BitArray_SetSize_integer(void *me, ObjectData *data, int size, ErrorPlace *errorPlace) {
    SetPlainSize(me, data, size, sizeof(double), errorPlace);
}

static void FillItems(ObjectData *data, int from, int to, double value) {
    double *items = GetPlainItem(data, 0, sizeof(double));
    for (int i = from; i < to; i++) {
        items[i] = value;
    }
}

void Libraries_Containers_Number64BitArray_Fill_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    if (data->reference == 0) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return;
    }
    FillItems(data, 0, GetPlainSize(data), value);
}

void Libraries_Containers_Number64BitArray_Fill_integer_integer_number(void *me, ObjectData *data, int from, int to, double value, ErrorPlace *errorPlace) {
    if (CanFillPlain(data, from, to, errorPlace)) {
        FillItems(data, from, to, value);
    }
}
