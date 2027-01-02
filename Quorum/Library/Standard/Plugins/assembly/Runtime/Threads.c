/*
    Threads that take turns. Threads.h says how to use them. Runtime.c includes
    this at its end. On WebAssembly, Shared.c does.
*/
#include "Threads.h"

/* How much stack each new thread has. Browsers have less memory to give. The
   other size is the same as on Java. */
#ifdef __wasm__
#define STACK_SIZE (256 * 1024)
#else
#define STACK_SIZE (2 * 1024 * 1024)
#endif

#ifdef _WIN32

/* On Windows, both start as zeros and need nothing else. */
typedef struct {
    void *state;
} PlatformLock;
typedef struct {
    void *state;
} PlatformSignal;
void AcquireSRWLockExclusive(PlatformLock *lock);
void ReleaseSRWLockExclusive(PlatformLock *lock);
int SleepConditionVariableSRW(PlatformSignal *signal, PlatformLock *lock, unsigned int milliseconds, unsigned int flags);
void WakeAllConditionVariable(PlatformSignal *signal);
/* Says that the stack's size is the most it can use, not what it starts with. */
#define SIZE_IS_MOST 0x10000
void *CreateThread(void *security, MemorySize stackSize, unsigned int (*start)(void *), void *data,
    unsigned int flags, unsigned int *identifier);
int CloseHandle(void *handle);

static PlatformLock lock;

static void PrepareSignal(PlatformSignal *signal) {
    (void) signal;
}

static void PrepareLock(void) {
}

static void Lock(void) {
    AcquireSRWLockExclusive(&lock);
}

static void Unlock(void) {
    ReleaseSRWLockExclusive(&lock);
}

static void WaitForSignal(PlatformSignal *signal, int milliseconds) {
    SleepConditionVariableSRW(signal, &lock, (unsigned int) milliseconds, 0);
}

static void SendSignal(PlatformSignal *signal) {
    WakeAllConditionVariable(signal);
}

static void RunThread(ProgramThread *thread);

static unsigned int StartThread(void *thread) {
    RunThread(thread);
    return 0;
}

static _Bool StartPlatformThread(ProgramThread *thread) {
    void *handle = CreateThread(0, STACK_SIZE, StartThread, thread, SIZE_IS_MOST, 0);
    if (handle == 0) {
        return 0;
    }
    CloseHandle(handle);
    return 1;
}

#elif defined(__wasm__)

/*
    A web page has one real thread, so each of ours is a call that the browser
    can pause. Runtime.js pauses and continues them. Only one runs at a time, so
    there's nothing to lock.

    The browser keeps a paused call's own variables, but LLVM keeps some of them
    in the program's memory instead, on a stack. Each call needs its own, and has
    to switch back to it after a pause.
*/

/* Only its address matters. */
typedef struct {
    char unused;
} PlatformSignal;

/* Pauses the call that is running until the signal comes, or until the time runs
   out. */
void Quorum_Pause_Call(const PlatformSignal *signal, int milliseconds);
/* Continues every call that is waiting for a signal, once this one pauses. */
void Quorum_Continue_Calls(const PlatformSignal *signal);
/* Starts a call that can be paused, once this one pauses. */
void Quorum_Start_Call(void (*start)(ProgramThread *, char *), ProgramThread *thread, char *stack);

/* Finds whether the browser has had to wait too long for this program. */
_Bool Quorum_Needs_Break(void);

int Quorum_Count_Processors(void) {
    return 1;
}

static void PrepareSignal(PlatformSignal *signal) {
    (void) signal;
}

static void PrepareLock(void) {
}

static void Lock(void) {
}

static void Unlock(void) {
}

static inline char *GetStackPointer(void) {
    char *pointer;
    __asm__ volatile("global.get __stack_pointer\n local.set %0" : "=r"(pointer));
    return pointer;
}

static inline void SetStackPointer(char *pointer) {
    __asm__ volatile("local.get %0\n global.set __stack_pointer" : : "r"(pointer));
}

static void WaitForSignal(PlatformSignal *signal, int milliseconds) {
    char *pointer = GetStackPointer();
    Quorum_Pause_Call(signal, milliseconds);
    SetStackPointer(pointer);
}

static void SendSignal(PlatformSignal *signal) {
    Quorum_Continue_Calls(signal);
}

/* Lets the browser draw, and lets timers go off, if it's been a while. No other
   thread gets this one's turn meanwhile. */
static void TakeBreak(void) {
    static PlatformSignal neverSent;
    if (Quorum_Needs_Break()) {
        WaitForSignal(&neverSent, 0);
    }
}

void Quorum_Sleep(int milliseconds) {
    static PlatformSignal neverSent;
    double end = Quorum_Get_Milliseconds() + milliseconds;
    double left = milliseconds;
    /* A browser's timer can go off slightly early, so this checks the time. */
    while (left > 0) {
        WaitForSignal(&neverSent, left < LONGEST_WAIT ? (int) left + 1 : LONGEST_WAIT);
        left = end - Quorum_Get_Milliseconds();
    }
}

/* Stacks that ended threads have left for others to use. Each starts with the
   address of the next. */
static char *spareStacks;

static void RunThread(ProgramThread *thread);

/* What Quorum_Start_Call runs. It can't keep anything on the stack itself. */
static __attribute__((noinline)) void StartThread(ProgramThread *thread, char *stack) {
    SetStackPointer(stack + STACK_SIZE);
    RunThread(thread);
    *(char **) stack = spareStacks;
    spareStacks = stack;
}

static _Bool StartPlatformThread(ProgramThread *thread) {
    char *stack = spareStacks;
    if (stack != 0) {
        spareStacks = *(char **) stack;
    } else {
        stack = calloc(1, STACK_SIZE);
        if (stack == 0) {
            return 0;
        }
    }
    Quorum_Start_Call(StartThread, thread, stack);
    return 1;
}

#else

/* The platforms' own types have different sizes. The largest is 64 bytes, so
   this leaves plenty of room. */
#define PLATFORM_TYPE_SIZE 128
typedef struct {
    _Alignas(16) char bytes[PLATFORM_TYPE_SIZE];
} PlatformType;
typedef PlatformType PlatformLock;
typedef PlatformType PlatformSignal;
int pthread_mutex_init(PlatformLock *lock, const void *settings);
int pthread_mutex_lock(PlatformLock *lock);
int pthread_mutex_unlock(PlatformLock *lock);
int pthread_cond_init(PlatformSignal *signal, const PlatformType *settings);
int pthread_cond_broadcast(PlatformSignal *signal);
int pthread_attr_init(PlatformType *settings);
int pthread_attr_setstacksize(PlatformType *settings, MemorySize size);
int pthread_attr_destroy(PlatformType *settings);
int pthread_create(void **handle, const PlatformType *settings, void *(*start)(void *), void *data);
int pthread_detach(void *handle);
#ifdef __APPLE__
int pthread_cond_timedwait_relative_np(PlatformSignal *signal, PlatformLock *lock, const ClockTime *length);
#else
int pthread_condattr_init(PlatformType *settings);
int pthread_condattr_setclock(PlatformType *settings, int clock);
int pthread_cond_timedwait(PlatformSignal *signal, PlatformLock *lock, const ClockTime *end);
#endif

static PlatformLock lock;

static void PrepareSignal(PlatformSignal *signal) {
#ifdef __APPLE__
    pthread_cond_init(signal, 0);
#else
    /* So that changing the computer's time doesn't change how long it waits. */
    PlatformType settings;
    pthread_condattr_init(&settings);
    pthread_condattr_setclock(&settings, STEADY_CLOCK);
    pthread_cond_init(signal, &settings);
#endif
}

static void PrepareLock(void) {
    pthread_mutex_init(&lock, 0);
}

static void Lock(void) {
    pthread_mutex_lock(&lock);
}

static void Unlock(void) {
    pthread_mutex_unlock(&lock);
}

static void WaitForSignal(PlatformSignal *signal, int milliseconds) {
    ClockTime time = {milliseconds / MILLISECONDS_IN_SECOND,
        (long) (milliseconds % MILLISECONDS_IN_SECOND) * NANOSECONDS_IN_MILLISECOND};
#ifdef __APPLE__
    pthread_cond_timedwait_relative_np(signal, &lock, &time);
#else
    /* These platforms ask when to stop waiting, not how long to wait. */
    ClockTime now;
    clock_gettime(STEADY_CLOCK, &now);
    time.seconds += now.seconds;
    time.nanoseconds += now.nanoseconds;
    if (time.nanoseconds >= NANOSECONDS_IN_SECOND) {
        time.seconds++;
        time.nanoseconds -= NANOSECONDS_IN_SECOND;
    }
    pthread_cond_timedwait(signal, &lock, &time);
#endif
}

static void SendSignal(PlatformSignal *signal) {
    pthread_cond_broadcast(signal);
}

static void RunThread(ProgramThread *thread);

static void *StartThread(void *thread) {
    RunThread(thread);
    return 0;
}

static _Bool StartPlatformThread(ProgramThread *thread) {
    PlatformType settings;
    pthread_attr_init(&settings);
    pthread_attr_setstacksize(&settings, STACK_SIZE);
    void *handle;
    _Bool hasStarted = pthread_create(&handle, &settings, StartThread, thread) == 0;
    pthread_attr_destroy(&settings);
    if (hasStarted) {
        /* Nothing waits for the thread itself to end. */
        pthread_detach(handle);
    }
    return hasStarted;
}

#endif

/* ---- Turns ---- */

/* What turns need for each thread. It starts with what the rest of the runtime
   uses, so that one address stands for both. */
typedef struct WaitingThread {
    ProgramThread thread;
    /* The thread whose turn is after this one's. */
    struct WaitingThread *next;
    PlatformSignal turnCame;
    _Bool hasTurn;
} WaitingThread;

/* The program starts on this thread, during its turn. */
static WaitingThread mainThread;
static ProgramThread *currentThread = &mainThread.thread;

/* The threads that want a turn, in the order that they asked. */
static WaitingThread *firstWaiting;
static WaitingThread *lastWaiting;
static _Bool isTurnTaken = 1;

static PlatformSignal somethingChanged;
static _Bool isPrepared;

/* Gets ready the first time it's needed. Nothing else is running then, since
   starting a thread does this too. */
static void Prepare(void) {
    if (!isPrepared) {
        isPrepared = 1;
        PrepareLock();
        PrepareSignal(&mainThread.turnCame);
        PrepareSignal(&somethingChanged);
    }
}

/* The next two need the lock. */
static void PassTurn(void) {
    WaitingThread *next = firstWaiting;
    if (next == 0) {
        isTurnTaken = 0;
        return;
    }
    firstWaiting = next->next;
    next->hasTurn = 1;
    SendSignal(&next->turnCame);
}

static void WaitForTurn(ProgramThread *thread) {
    if (isTurnTaken) {
        WaitingThread *waiting = (WaitingThread *) thread;
        waiting->next = 0;
        waiting->hasTurn = 0;
        if (firstWaiting == 0) {
            firstWaiting = waiting;
        } else {
            lastWaiting->next = waiting;
        }
        lastWaiting = waiting;
        while (!waiting->hasTurn) {
            WaitForSignal(&waiting->turnCame, LONGEST_WAIT);
        }
    }
    isTurnTaken = 1;
    currentThread = thread;
    Quorum_Continue_Stack(&thread->stack);
}

ProgramThread *Quorum_Get_Thread(void) {
    return currentThread;
}

ProgramThread *Quorum_Give_Up_Turn(void) {
    Prepare();
    ProgramThread *thread = currentThread;
    Quorum_Pause_Stack(&thread->stack);
    Lock();
    PassTurn();
    Unlock();
    return thread;
}

void Quorum_Take_Turn(ProgramThread *thread) {
    Lock();
    WaitForTurn(thread);
    Unlock();
}

void Quorum_Let_Others_Run(void) {
    Prepare();
    Lock();
    _Bool isAnyWaiting = firstWaiting != 0;
    Unlock();
    if (isAnyWaiting) {
        Quorum_Take_Turn(Quorum_Give_Up_Turn());
    }
#ifdef __wasm__
    /* A task in a timed wait can't ask for its turn until the timer goes off. */
    TakeBreak();
#endif
}

void Quorum_Wait_For_Change(double milliseconds) {
    if (milliseconds <= 0) {
        return;
    }
    Prepare();
    /* Rounded up, so that it doesn't keep waking just before the end. */
    int length = milliseconds < LONGEST_WAIT ? (int) milliseconds + 1 : LONGEST_WAIT;
    ProgramThread *thread = currentThread;
    Quorum_Pause_Stack(&thread->stack);
    Lock();
    PassTurn();
    /* Only a thread with a turn can change anything. None can get one until
       this lets go of the lock, so no change can be missed. */
    WaitForSignal(&somethingChanged, length);
    WaitForTurn(thread);
    Unlock();
}

void Quorum_Report_Change(void) {
    Prepare();
    Lock();
    SendSignal(&somethingChanged);
    Unlock();
}

/* ---- Starting a thread ---- */

/* What a new thread does, from start to end. */
static __attribute__((noinline)) void RunThread(ProgramThread *thread) {
    thread->stack.end = __builtin_frame_address(0);
    Quorum_Take_Turn(thread);
    thread->work(thread->data);
    free(thread);
    Lock();
    PassTurn();
    Unlock();
}

_Bool Quorum_Start_Thread(void (*work)(void *), void *data) {
    Prepare();
    WaitingThread *made = calloc(1, sizeof(WaitingThread));
    if (made == 0) {
        return 0;
    }
    PrepareSignal(&made->turnCame);
    ProgramThread *thread = &made->thread;
    thread->work = work;
    thread->data = data;
    if (!StartPlatformThread(thread)) {
        free(thread);
        return 0;
    }
    return 1;
}
