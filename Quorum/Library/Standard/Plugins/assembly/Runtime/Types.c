/*
    Finds what class an object is, for "is" and for casts. Every platform shares
    this, including WebAssembly.
*/

#include "SystemActions.h"

/* Finds whether an object is of a class, or of one of its children. Undefined
   is not of any class. The class is given by the address of its list. A generic
   class's value can also be checked. A mark is of its plain value's class, and a
   moved text isn't of any class. */
_Bool Quorum_Check_Type(void *object, const ClassTypes *wanted) {
    if (object == 0 || Quorum_Is_Moved_Text(object)) {
        return 0;
    }
    const ClassDescription *description = *(const ClassDescription **) object;
    const ClassTypes *types = description->types;
    for (int i = 0; i < types->count; i++) {
        if (types->types[i] == wanted) {
            return 1;
        }
    }
    return 0;
}

/* Finds whether an object can't be cast to a class. Undefined can be cast to
   any class. */
_Bool Quorum_Cannot_Cast(void *object, const ClassTypes *wanted) {
    return object != 0 && !Quorum_Check_Type(object, wanted);
}
