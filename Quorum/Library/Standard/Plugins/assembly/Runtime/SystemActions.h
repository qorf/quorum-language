/*
    What a C file with system actions includes. Each system action is one
    function, named after its class, its action and the types of its parameters.
    It's passed the object, the data that its class keeps in the object, and
    then the action's parameters. For Add(integer amount) in Counter:

    void Counter_Add_integer(void *me, ObjectData *data, int amount)

    An integer is an int, a number is a double, a boolean is a _Bool, text is a
    Text * and an object is a void *. Text and objects can be 0, for undefined.
*/
#ifndef QUORUM_SYSTEM_ACTIONS
#define QUORUM_SYSTEM_ACTIONS

#include "Collector.h"

/* A text, as the compiler writes it: its size, then its characters in UTF-16.
   Most characters take one piece. Others, such as most emoji, take a pair. */
typedef struct {
    int size;
    unsigned short pieces[];
} Text;

/* What a class's system actions keep in each object. It starts as zeros, and
   holds one of these. If the reference is to something the collector made, the
   object keeps it from being freed. */
typedef union {
    _Alignas(8) void *reference;
    int integer;
    double number;
    _Bool boolean;
} ObjectData;

_Static_assert(sizeof(ObjectData) == 8, "ObjectLayout leaves 8 bytes for this.");

#endif
