/*
    What a C file with system actions includes. Each system action is one
    function, named after its class, its action and the types of its parameters.
    It's passed the object, the data that its class keeps in the object, the
    action's parameters, and a place to put an error. For Add(integer amount) in
    Counter:

    void Counter_Add_integer(void *me, ObjectData *data, int amount, ErrorPlace *errorPlace)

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

/* The kinds of errors that C can raise. AssemblyLibrary.quorum has the same
   numbers, and lists the class for each. */
typedef enum {
    NO_ERROR = 0,
    PLAIN_ERROR = 1,
    UNDEFINED_OBJECT_ERROR = 2,
    DIVIDE_BY_ZERO_ERROR = 3,
    CAST_ERROR = 4,
    INVALID_LOCATION_ERROR = 5,
    PARSE_ERROR = 6
} ErrorKind;

/*
    Where a system action puts an error. It starts empty. To raise an error, set
    its kind and return. What the function returns is then ignored. Nothing else
    stops, so free anything that has to be freed first, and if a helper raised
    the error, return right after it too.
*/
typedef struct {
    ErrorKind kind;
    /* The error's message, or 0 for the one that its class gives it. */
    Text *message;
} ErrorPlace;

/* Raises an UndefinedObjectError if an object or a text is undefined, and says
   whether it is. If so, the function that called this has to return. */
static inline _Bool Quorum_Is_Undefined(const void *value, ErrorPlace *errorPlace) {
    if (value != 0) {
        return 0;
    }
    errorPlace->kind = UNDEFINED_OBJECT_ERROR;
    return 1;
}

/* Makes a text from digits, signs and plain letters. */
Text *Quorum_Make_Text_From(const char *characters, int size);

/* Makes a text of a size. Its characters still have to be filled in. If it
   would be too long, the program outputs an error and ends. */
Text *Quorum_Make_Text_Of_Size(long long size);

/* Makes a text from an integer, such as "5". */
Text *Quorum_Integer_To_Text(int value);

/* Outputs a text and ends the line. */
void Quorum_Output_Text(const Text *text);

/* Finds which of two texts comes first. It gives less than 0 if the left one
   does, 0 if they're the same, and more than 0 if the right one does. Neither
   can be undefined. */
int Quorum_Compare_Text(const Text *left, const Text *right);

/* Makes a new text from two others. Neither can be undefined. */
Text *Quorum_Join_Text(const Text *left, const Text *right);

/* Finds the integer that a text holds, such as -5. Returns false if it doesn't
   hold one, or if it's too large. The text can't be undefined. */
_Bool Quorum_Find_Integer(const Text *text, int *found);

/* Finds the number that a text holds, such as 2.5 or 1E10. Spaces around it are
   ignored. Returns false if it doesn't hold one. The text can't be undefined. */
_Bool Quorum_Find_Number(const Text *text, double *found);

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

/*
    To use the data of another object, declare the function that the compiler
    writes for its class. For an Array, that's:

    ObjectData *Quorum_Get_Data_Of_Libraries_Containers_Array(void *object);

    The object can also be of a child of the class. It can't be 0, so check for
    undefined first. If the data refers to a struct, put the struct in a header
    that both C files include.
*/

#endif
