/*
    Threads that take turns. Only the thread that has its turn can run Quorum
    code, use the collector, or change anything that threads share. A thread
    gives up its turn before it waits for anything, so that others can run.

    Keep any reference that's needed after giving up a turn with KEEP_REFERENCE,
    as for anything that makes an object.
*/
#ifndef QUORUM_THREADS
#define QUORUM_THREADS

#include "SystemActions.h"

/* The longest that a thread waits before it checks again: one hour. */
#define LONGEST_WAIT 3600000

typedef struct {
    PausedStack stack;
    /* For Libraries.Multitasking: the line whose task is running, or 0. */
    void *line;
    /* What a new thread runs. */
    void (*work)(void *);
    void *data;
} ProgramThread;

/* Gives the thread that has its turn. */
ProgramThread *Quorum_Get_Thread(void);

/* Starts a thread, which runs "work" once it gets a turn. The collector doesn't
   know about the data until then, so something else has to keep it. Returns
   false if the platform couldn't start one. */
_Bool Quorum_Start_Thread(void (*work)(void *), void *data);

/* Gives up the turn, such as before sleeping. Pass what it returns to
   Quorum_Take_Turn. Between the two, don't use anything that threads share. */
ProgramThread *Quorum_Give_Up_Turn(void);

/* Waits for a turn. Threads get turns in the order that they asked. */
void Quorum_Take_Turn(ProgramThread *thread);

/* Gives each thread that is waiting for a turn one before going on. */
void Quorum_Let_Others_Run(void);

/* Gives up the turn until another thread reports a change, or until the time
   runs out. It can return early, so check again what you were waiting for. */
void Quorum_Wait_For_Change(double milliseconds);

/* Wakes every thread in Quorum_Wait_For_Change. */
void Quorum_Report_Change(void);

#ifdef __wasm__
/* Waits without stopping the browser. Give up the turn first, so that other
   threads can run meanwhile. */
void Quorum_Sleep(int milliseconds);
#endif

#endif
