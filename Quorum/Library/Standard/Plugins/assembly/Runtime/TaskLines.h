/*
    The lines that tasks wait in, for Libraries.Multitasking. Everything here
    needs the turn, which Threads.h explains, so it needs no locks of its own.
*/
#ifndef QUORUM_TASK_LINES
#define QUORUM_TASK_LINES

#include "Threads.h"

/* Any time below 0 means to wait for as long as it takes. */
#define NO_TIME_LIMIT (-1.0)

typedef enum {
    /* Only the main program runs these, while it waits. */
    MAIN_LINE,
    /* A line that the program made. It runs one task at a time. */
    OWN_LINE,
    /* The line for every other task. It runs several at a time. */
    GENERAL_LINE
} LineKind;

typedef enum { NEVER_LINED_UP, WAITING_IN_LINE, RUNNING, DONE } TaskStage;

/* Tasks in the order they were added. */
typedef struct {
    struct LinedUpTask *first;
    struct LinedUpTask *last;
    int count;
} TaskQueue;

typedef struct TaskLine {
    LineKind kind;
    Text *name;
    /* The program's Line object, or 0 if nothing has asked for it. */
    void *object;
    TaskQueue waiting;
    /* How many tasks are waiting or running. */
    int unfinished;
    /* How many threads it has, how many of them have nothing to do, and the
       most that the general line can have. */
    int threads;
    int idleThreads;
    int mostThreads;
    /* The next of the program's own lines that has a thread. */
    struct TaskLine *next;
} TaskLine;

/* What a Task object keeps. */
typedef struct {
    TaskStage stage;
    /* The error that stopped it. The kind is NO_ERROR if there wasn't one. */
    ErrorPlace failure;
    /* The line that it was last lined up on. */
    TaskLine *line;
    /* The tasks to line up when this one is done. */
    TaskQueue followers;
} TaskState;

/* A line that a Lines object has used. */
typedef struct UsedLine {
    struct UsedLine *next;
    TaskLine *line;
} UsedLine;

/* What a Lines object keeps. */
typedef struct {
    int unfinished;
    int finishedCount;
    /* The first error that no Wait has passed on yet. */
    ErrorPlace firstFailure;
    /* Finished tasks that WaitForAny hasn't returned yet. */
    TaskQueue finished;
    UsedLine *usedLines;
    int usedLineCount;
} LinesState;

/* One time that a task was lined up. Make it with Quorum_Make_Searched, and
   fill in everything but the last three. */
typedef struct LinedUpTask {
    void *task;
    TaskState *state;
    LinesState *lines;
    TaskLine *line;
    /* Runs the task. */
    void (*run)(void *task, ErrorPlace *errorPlace);
    struct LinedUpTask *next;
    /* When to line it up, and how long until the next time. The period is 0 if
       there's only one. Both are in milliseconds. */
    double due;
    double period;
} LinedUpTask;

TaskLine *Quorum_Get_Main_Line(void);
TaskLine *Quorum_Get_General_Line(void);
TaskLine *Quorum_Make_Own_Line(void);

/* Lines a task up: now, later, once another is done, or again and again. */
void Quorum_Line_Up(LinedUpTask *task);
void Quorum_Line_Up_After(LinedUpTask *task, double milliseconds);
void Quorum_Line_Up_When_Done(LinedUpTask *task, TaskState *before);
void Quorum_Line_Up_Every(LinedUpTask *task, double milliseconds);
void Quorum_Stop_Repeating(const LinesState *lines, const void *task);

/* Takes the first task out, or gives 0 if there are none. */
LinedUpTask *Quorum_Take_From_Queue(TaskQueue *queue);

/* Finds whether a task is waiting or running. */
_Bool Quorum_Is_Pending(const TaskState *state);

/* Waits until something is true, or until the time runs out. Returns whether it
   became true. Meanwhile, the main program runs tasks from the main line, and a
   task on the general line runs others from it. */
_Bool Quorum_Wait_Until(_Bool (*isTrue)(const void *subject), const void *subject, double milliseconds);

/* Waits for a while, running tasks in the same way. */
void Quorum_Pause(double milliseconds);

#endif
