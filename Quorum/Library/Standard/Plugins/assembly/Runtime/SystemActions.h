/*
    What a C file with system actions includes. Each system action is one
    function, named after its class, its action and the types of its parameters.
    It's passed the object, the data that its class keeps in the object, the
    action's parameters, and a place to put an error. For Add(integer amount) in
    Counter:

    void Counter_Add_integer(void *me, ObjectData *data, int amount, ErrorPlace *errorPlace)

    An integer is an int, a number is a double, a boolean is a _Bool, text is a
    Text * and an object is a void *. Text and objects can be 0, for undefined.

    A generic class's Type is a const GenericValue *, which is only there until
    the function returns. A function that returns a Type returns nothing here.
    Instead, it's passed a GenericValue * before the error's place, and puts the
    value there. In a function's name, a Type parameter is
    Libraries_Language_Object.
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
    PARSE_ERROR = 6,
    INPUT_OUTPUT_ERROR = 7,
    END_OF_FILE_ERROR = 8,
    /* For this one, the message is only the file's path. */
    FILE_NOT_FOUND_ERROR = 9,
    /* A Quorum action raised the error, so there's already an object for it. */
    RAISED_ERROR = 10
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
    /* The error's object if the kind is RAISED_ERROR, or 0. */
    void *raised;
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

/* Gives the time now on the computer's clock, in microseconds from the start of
   1970 in UTC. It's always a whole number. */
double Quorum_Get_Clock_Microseconds(void);

/* Gives the time on a clock that never goes backward, in milliseconds. It's only
   for measuring how long something takes. */
double Quorum_Get_Milliseconds(void);

/* Counts the computer's processors that are available. */
int Quorum_Count_Processors(void);

/* Gives how many seconds the computer's time zone is ahead of UTC at a moment,
   with any daylight savings. The moment is in seconds from the start of 1970. */
int Quorum_Get_Zone_Offset(double seconds);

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
    A value in a generic class, such as Array. It can be anything, so the
    reference says what it is:

    - 0 means that it's undefined.
    - The address of one of the marks below means that it's a plain value.
    - An odd address is a text, moved one byte forward. If the text is undefined,
      that's 1. The value itself is then defined, as a Text that holds undefined
      is.
    - Anything else is an object.
*/
typedef struct {
    union {
        long long bits;
        int integer;
        double number;
        _Bool boolean;
    } plain;
    void *reference;
} GenericValue;

_Static_assert(sizeof(GenericValue) == 16, "ObjectLayout leaves 16 bytes for this.");

/* Each program defines these. Each holds its class's description. */
extern const ClassDescription *const Quorum_Integer_Mark;
extern const ClassDescription *const Quorum_Number_Mark;
extern const ClassDescription *const Quorum_Boolean_Mark;

/* Finds whether a generic class's value is a plain value, given its mark. */
static inline _Bool Quorum_Has_Mark(const GenericValue *value, const ClassDescription *const *mark) {
    return value->reference == (const void *) mark;
}

/* Finds whether a reference in a generic class's value is a moved text. */
static inline _Bool Quorum_Is_Moved_Text(const void *reference) {
    return ((MemorySize) reference & 1) != 0;
}

/* Gives the text that a moved reference is for, or 0 if the text is undefined. */
static inline const Text *Quorum_Get_Moved_Text(const void *reference) {
    return (const Text *) ((MemorySize) reference - 1);
}

/* Finds whether two values of a generic class are the same. Integers, numbers,
   booleans and texts are compared by what they hold. Anything else has to be the
   same object. An Integer, Number, Boolean or Text object counts as an object
   here, so the program takes out what it holds first. */
_Bool Quorum_Is_Same_Value(const GenericValue *left, const GenericValue *right);

/*
    The compiler writes a header for each class, so that C can use its objects.
    Include it by its package, such as "Libraries/System/File.h". The class with
    the system action also needs a "use" line for the other class. The header
    has:

    New_...                  Makes an object. A class with blueprints has none.
                             For a shared class, it gives the program's only one.
    Call_...                 Calls an action. If a child of the class replaces
                             it, the object's own version runs. The types are in
                             the name only if the class has two actions with the
                             same name. Private actions aren't here.
    Quorum_Get_Data_Of_...   Finds the data of the class's system actions. The
                             object can't be 0. If the data refers to a struct,
                             put the struct in a header that both files include.

    After New_ or Call_, check the error's place. If its kind isn't NO_ERROR,
    free what has to be freed and return. Both can make the collector run, so use
    KEEP_REFERENCE for anything that's needed afterward.
*/

#endif
