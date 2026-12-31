/*
    Everything that compiled Quorum programs, and the rest of the runtime, may
    know about the garbage collector. Collector.c chooses which collector is
    behind these functions, so none of them says how it works.

    References are found by searching the stack, so any reference that is still
    needed when something is made has to be stored where LLVM can't remove it:
    "store volatile" in assembly language, or KEEP_REFERENCE in C. An address
    anywhere inside an object keeps the whole object.

    None of this can be used from more than one thread yet.
*/
#ifndef QUORUM_COLLECTOR
#define QUORUM_COLLECTOR

typedef __SIZE_TYPE__ MemorySize;

/* Describes a class. Every object starts with the address of its class's
   description. */
typedef struct {
    /* How many bytes an object needs, including that address. */
    unsigned int size;
    unsigned int referenceCount;
    /* How many places hold data for system actions, which may be a reference or
       a plain value. */
    unsigned int dataCount;
    /* How many bytes each is from the object's start: the references, and then
       the data. */
    unsigned int places[];
} ClassDescription;

/* How much memory the program has used, in bytes. */
typedef struct {
    /* What has been made and not freed yet. Just after a collection, that's
       only what the program can still use. */
    MemorySize inUse;
    MemorySize mostInUse;
    /* What came from the platform, including gaps and our own tables. */
    MemorySize fromPlatform;
    MemorySize totalMade;
    int collections;
    /* In milliseconds. Only measured when REPORT_MEMORY is set. */
    double longestPause;
} MemoryUse;

/* Makes a variable that keeps a reference while the action runs. */
#define KEEP_REFERENCE(name, value) \
    void *volatile name = (void *) (value); \
    (void) name

/* Has to be called first. Only the stack from here on is searched, so the
   program has to run in a function that the caller calls afterward. Pass
   __builtin_frame_address(0). */
void Quorum_Start_Collector(void *stackEnd);

/* Makes an object with every field zero, apart from its class. */
void *Quorum_Make_Object(const ClassDescription *description);

/* Makes room for text, filled with zeros. It's never searched, so it can't
   hold references. */
void *Quorum_Make_Text(MemorySize size);

/* Makes memory for a system action's own use, filled with zeros. All of it is
   searched, so it can hold references anywhere that an address fits evenly,
   mixed with plain values. */
void *Quorum_Make_Searched(MemorySize size);

/* Stores a reference in a field of an object. */
void Quorum_Store_Reference(void *object, void **field, void *value);

/* Says that nothing will use an object or text again. A collector may ignore
   this. */
void Quorum_End_Object(void *object);

/* Gives a number that stays the same for as long as the object exists. */
int Quorum_Get_Identity(void *object);

/* Frees whatever the program can't use any more. */
void Quorum_Collect(void);

MemoryUse Quorum_Get_Memory_Use(void);

/* Outputs how much memory the program has used. */
void Quorum_Report_Memory(void);

#endif
