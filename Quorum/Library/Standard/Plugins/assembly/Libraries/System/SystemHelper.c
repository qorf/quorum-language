/*
    The system actions of Libraries.System.SystemHelper, except
    OpenInDefaultTextEditor.
*/
#include "Threads.h"

#define MILLISECONDS_IN_SECOND 1000
#define NANOSECONDS_IN_MILLISECOND 1000000

#if defined(_WIN32)

typedef struct {
    unsigned int size;
    unsigned int percentUsed;
    unsigned long long total;
    unsigned long long unused[6];
} WindowsMemory;
void Sleep(unsigned int milliseconds);
int GlobalMemoryStatusEx(WindowsMemory *memory);
void exit(int code);

static void Wait(int milliseconds) {
    Sleep((unsigned int) milliseconds);
}

static double GetComputerMemory(void) {
    WindowsMemory memory = {sizeof(WindowsMemory)};
    GlobalMemoryStatusEx(&memory);
    return (double) memory.total;
}

#elif defined(__wasm__)

/* WebAssembly's addresses have 32 bits, so this is all it can ever use. */
#define MOST_WEB_MEMORY 4294967296.0

/* Runtime.js has this. */
_Noreturn void Quorum_Exit_Program(int code);
#define exit Quorum_Exit_Program

static void Wait(int milliseconds) {
    Quorum_Sleep(milliseconds);
}

static double GetComputerMemory(void) {
    return MOST_WEB_MEMORY;
}

#else

typedef struct {
    long seconds;
    long nanoseconds;
} PlatformTime;
int nanosleep(const PlatformTime *time, PlatformTime *left);
long sysconf(int name);
void exit(int code);

#if defined(__APPLE__)
#define MEMORY_PAGE_SIZE 29
#define MEMORY_PAGE_COUNT 200
#elif defined(__ANDROID__)
#define MEMORY_PAGE_SIZE 39
#define MEMORY_PAGE_COUNT 98
#else
#define MEMORY_PAGE_SIZE 30
#define MEMORY_PAGE_COUNT 85
#endif

static void Wait(int milliseconds) {
    PlatformTime left = {milliseconds / MILLISECONDS_IN_SECOND, (long) (milliseconds % MILLISECONDS_IN_SECOND) * NANOSECONDS_IN_MILLISECOND};
    /* It can stop early, and then says how much is left. */
    while (nanosleep(&left, &left) != 0) {
    }
}

static double GetComputerMemory(void) {
    return (double) sysconf(MEMORY_PAGE_COUNT) * (double) sysconf(MEMORY_PAGE_SIZE);
}

#endif

void Libraries_System_SystemHelper_Sleep_integer(void *me, ObjectData *data, int milliseconds, ErrorPlace *errorPlace) {
    if (milliseconds > 0) {
        ProgramThread *thread = Quorum_Give_Up_Turn();
        Wait(milliseconds);
        Quorum_Take_Turn(thread);
    }
}

void Libraries_System_SystemHelper_RequestGarbageCollection(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Quorum_Collect();
}

/* What the collector has from the platform and isn't using. */
double Libraries_System_SystemHelper_GetFreeMemory(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    MemoryUse use = Quorum_Get_Memory_Use();
    return (double) use.fromPlatform - (double) use.inUse;
}

double Libraries_System_SystemHelper_GetMaximumMemory(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetComputerMemory();
}

double Libraries_System_SystemHelper_GetTotalMemory(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return (double) Quorum_Get_Memory_Use().fromPlatform;
}

int Libraries_System_SystemHelper_GetAvailableProcessors(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Count_Processors();
}

/* There's only one thread so far. The bytecode target also calls its first 1. */
Text *Libraries_System_SystemHelper_GetThreadName(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Integer_To_Text(1);
}

void Libraries_System_SystemHelper_Exit_integer(void *me, ObjectData *data, int code, ErrorPlace *errorPlace) {
    exit(code);
}
