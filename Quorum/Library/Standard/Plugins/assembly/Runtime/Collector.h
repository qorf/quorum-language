/*
    Everything that compiled Quorum programs, and the rest of the runtime, may
    know about the garbage collector. Collector.c chooses which collector is
    behind these functions, so none of them says how it works.

    References are found by searching the stack, so any reference that is still
    needed when something is made has to be stored where LLVM can't remove it:
    "store volatile" in assembly language, or KEEP_REFERENCE in C. An address
    anywhere inside an object keeps the whole object.

    Only the thread that has its turn can use this. Threads.h says how threads
    take turns.
*/
#ifndef QUORUM_COLLECTOR
#define QUORUM_COLLECTOR

typedef __SIZE_TYPE__ MemorySize;

/* Lists what an object of a class is: the class itself and all of its parents.
   Each class has one list, so the list's address stands for the class. */
typedef struct ClassTypes {
    int count;
    const struct ClassTypes *types[];
} ClassTypes;

/* Describes a class. Every object starts with the address of its class's
   description. */
typedef struct {
    /* What an object of this class is. The collector doesn't use it. */
    const ClassTypes *types;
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

/* The stack of a thread that is waiting for its turn. */
typedef struct PausedStack {
    char *start;
    char *end;
    struct PausedStack *next;
} PausedStack;

/* Remembers the running thread's stack, before another thread takes a turn.
   Everything that it refers to is kept. */
void Quorum_Pause_Stack(PausedStack *stack);

/* Goes back to a thread's stack when it gets its turn. For a new thread, set
   the stack's end first, as for Quorum_Start_Collector. */
void Quorum_Continue_Stack(PausedStack *stack);

/* Makes an object with every field zero, apart from its class. */
void *Quorum_Make_Object(const ClassDescription *description);

/* Makes room for text, filled with zeros. It's never searched, so it can't
   hold references. */
void *Quorum_Make_Text(MemorySize size);

/* Makes memory for a system action's own use, filled with zeros. All of it is
   searched, so it can hold references anywhere that an address fits evenly,
   mixed with plain values. */
void *Quorum_Make_Searched(MemorySize size);

/* Outputs that there's no memory left, and ends the program. Use this if
   something would be too large to even ask for. */
void Quorum_Stop_Without_Memory(void);

/* Stores a reference in a field of an object. */
void Quorum_Store_Reference(void *object, void **field, void *value);

/* A reference that a C file keeps for the whole program, instead of in an
   object. Declare it as a static variable, which starts as zeros. Read its
   reference directly, but only store one with Quorum_Store_Shared_Reference. */
typedef struct SharedReference {
    void *reference;
    /* The collector uses these two. */
    struct SharedReference *next;
    _Bool isDeclared;
} SharedReference;

/* Stores a reference in a shared one. The first time, this also declares it to
   the collector, which keeps what it refers to until another is stored. Store
   0 to let go of it. */
void Quorum_Store_Shared_Reference(SharedReference *shared, void *value);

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
