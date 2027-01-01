/*
    The system actions of Libraries.Language.Types.Boolean. The data is the
    value.
*/
#include "SystemActions.h"

/* The same hash codes as on the bytecode target. */
#define TRUE_HASH_CODE 1231
#define FALSE_HASH_CODE 1237

void Libraries_Language_Types_Boolean_SetValueNative_boolean(void *me, ObjectData *data, _Bool value, ErrorPlace *errorPlace) {
    data->boolean = value;
}

int Libraries_Language_Types_Boolean_GetHashCode(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return data->boolean ? TRUE_HASH_CODE : FALSE_HASH_CODE;
}
