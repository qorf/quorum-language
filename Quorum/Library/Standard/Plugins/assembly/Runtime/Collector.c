/*
    Chooses the garbage collector, and has what every collector shares.
    Shared.c includes it.

    These settings are chosen when building, such as -DREPORT_MEMORY:

    NEVER_FREE     Uses NeverFree.c instead of Slots.c.
    REPORT_MEMORY  Times each collection, and outputs the memory used when the
                   program ends.
    CHECK_MEMORY   Collects each time something is made, and fills freed memory
                   with a pattern, so that mistakes show at once. Very slow.
*/
#include "Collector.h"

/* Declared by hand, so that no platform's C headers are needed. */
void *calloc(MemorySize count, MemorySize size);
void *realloc(void *memory, MemorySize size);
void free(void *memory);

/* The start of each object is a multiple of this. */
#define ALIGNMENT 16
/* Memory comes from the platform this much at a time. */
#define REGION_SIZE (1024 * 1024)

static MemoryUse memoryUse;

double Quorum_Get_Milliseconds(void);

#ifdef __wasm__
/* These are in Runtime.js, because WebAssembly can't output by itself. */
void Quorum_Stop_With_Message(const char *message, int size);
void Quorum_Output_Memory_Use(double inUse, double mostInUse, double fromPlatform,
    double totalMade, int collections, double longestPause);

static void StopWithMessage(const char *message) {
    Quorum_Stop_With_Message(message, __builtin_strlen(message));
    __builtin_unreachable();
}
#else
int printf(const char *format, ...);
void exit(int status);
int atexit(void (*function)(void));

/* Java also ends with 0 after an error. */
static void StopWithMessage(const char *message) {
    printf("Error: %s\n", message);
    exit(0);
}
#endif

void Quorum_Stop_Without_Memory(void) {
    StopWithMessage("The program ran out of memory.");
}

/* Counts something that was just made. */
static void CountMade(MemorySize size) {
    memoryUse.inUse += size;
    memoryUse.totalMade += size;
    if (memoryUse.inUse > memoryUse.mostInUse) {
        memoryUse.mostInUse = memoryUse.inUse;
    }
}

/* Turns an address into an identity. Two objects could only get the same one
   if they were 64 GB apart. */
static int GetIdentityOfAddress(const void *address) {
    return (int) ((__UINTPTR_TYPE__) address / ALIGNMENT);
}

/* The shared references that C files have declared, newest first. */
static SharedReference *sharedReferences;

/* Where the running thread's stack ends, and the stacks of all the others. */
static char *stackEnd;
static PausedStack *pausedStacks;

/* This has to be a function of its own, so that its frame is past the frames
   that hold references. */
__attribute__((noinline)) void Quorum_Pause_Stack(PausedStack *stack) {
    stack->start = __builtin_frame_address(0);
    stack->end = stackEnd;
    stack->next = pausedStacks;
    pausedStacks = stack;
}

void Quorum_Continue_Stack(PausedStack *stack) {
    PausedStack **link = &pausedStacks;
    while (*link != 0 && *link != stack) {
        link = &(*link)->next;
    }
    /* A new thread's stack was never paused, so it isn't in the list. */
    if (*link != 0) {
        *link = stack->next;
    }
    stackEnd = stack->end;
}

#ifdef NEVER_FREE
#include "NeverFree.c"
#else
#include "Slots.c"
#endif

void Quorum_Store_Reference(void *object, void **field, void *value) {
    /* A collector that runs beside the program will need to know the object
       and the reference being replaced. These don't. */
    (void) object;
    *field = value;
}

void Quorum_Store_Shared_Reference(SharedReference *shared, void *value) {
    if (!shared->isDeclared) {
        shared->isDeclared = 1;
        shared->next = sharedReferences;
        sharedReferences = shared;
    }
    shared->reference = value;
}

MemoryUse Quorum_Get_Memory_Use(void) {
    return memoryUse;
}

void Quorum_Report_Memory(void) {
#ifdef __wasm__
    Quorum_Output_Memory_Use(memoryUse.inUse, memoryUse.mostInUse, memoryUse.fromPlatform,
        memoryUse.totalMade, memoryUse.collections, memoryUse.longestPause);
#else
    printf("Memory in use at the end: %.0f bytes\n", (double) memoryUse.inUse);
    printf("Most memory in use: %.0f bytes\n", (double) memoryUse.mostInUse);
    printf("Memory from the platform: %.0f bytes\n", (double) memoryUse.fromPlatform);
    printf("Memory made in total: %.0f bytes\n", (double) memoryUse.totalMade);
    printf("Collections: %d\n", memoryUse.collections);
    printf("Longest pause: %.3f milliseconds\n", memoryUse.longestPause);
#endif
}

void Quorum_Start_Collector(void *end) {
    stackEnd = end;
#if defined(REPORT_MEMORY) && !defined(__wasm__)
    /* On WebAssembly, Runtime.js asks for the report. */
    atexit(Quorum_Report_Memory);
#endif
}
