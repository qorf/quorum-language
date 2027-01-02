/*
    The system actions of Libraries.System.SystemHelper, except
    OpenInDefaultTextEditor.
*/
#include "SystemActions.h"

#define MILLISECONDS_IN_SECOND 1000
#define MICROSECONDS_IN_MILLISECOND 1000
#define NANOSECONDS_IN_MILLISECOND 1000000

#if defined(_WIN32)

typedef struct {
    unsigned int size;
    unsigned int percentUsed;
    unsigned long long total;
    unsigned long long unused[6];
} WindowsMemory;
#define ALL_PROCESSOR_GROUPS 0xFFFF
void Sleep(unsigned int milliseconds);
int GlobalMemoryStatusEx(WindowsMemory *memory);
unsigned int GetActiveProcessorCount(unsigned short group);
void exit(int code);

static void Wait(int milliseconds) {
    Sleep((unsigned int) milliseconds);
}

static double GetComputerMemory(void) {
    WindowsMemory memory = {sizeof(WindowsMemory)};
    GlobalMemoryStatusEx(&memory);
    return (double) memory.total;
}

static int CountProcessors(void) {
    return (int) GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
}

#elif defined(__wasm__)

/* WebAssembly's addresses have 32 bits, so this is all it can ever use. */
#define MOST_WEB_MEMORY 4294967296.0

/* Runtime.js has this. */
_Noreturn void Quorum_Exit_Program(int code);
#define exit Quorum_Exit_Program

/* The web can't pause a program, so this keeps checking the time. */
static void Wait(int milliseconds) {
    double end = Quorum_Get_Clock_Microseconds() + (double) milliseconds * MICROSECONDS_IN_MILLISECOND;
    while (Quorum_Get_Clock_Microseconds() < end) {
    }
}

static double GetComputerMemory(void) {
    return MOST_WEB_MEMORY;
}

static int CountProcessors(void) {
    return 1;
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
#define PROCESSOR_COUNT 58
#define MEMORY_PAGE_COUNT 200
#elif defined(__ANDROID__)
#define MEMORY_PAGE_SIZE 39
#define PROCESSOR_COUNT 97
#define MEMORY_PAGE_COUNT 98
#else
#define MEMORY_PAGE_SIZE 30
#define PROCESSOR_COUNT 84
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

static int CountProcessors(void) {
    return (int) sysconf(PROCESSOR_COUNT);
}

#endif

void Libraries_System_SystemHelper_Sleep_integer(void *me, ObjectData *data, int milliseconds, ErrorPlace *errorPlace) {
    if (milliseconds > 0) {
        Wait(milliseconds);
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
    return CountProcessors();
}

/* There's only one thread so far. The bytecode target also calls its first 1. */
Text *Libraries_System_SystemHelper_GetThreadName(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Integer_To_Text(1);
}

void Libraries_System_SystemHelper_Exit_integer(void *me, ObjectData *data, int code, ErrorPlace *errorPlace) {
    exit(code);
}
