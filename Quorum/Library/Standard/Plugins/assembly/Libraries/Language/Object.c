/*
    The system actions of Libraries.Language.Object. Object keeps no data in an
    object, so data is always 0 here.
*/
#include "SystemActions.h"

int Libraries_Language_Object_GetHashCode(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Get_Identity(me);
}
