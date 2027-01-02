/*
    The lines that tasks wait in, and the threads that run them. This is included
    after Threads.c.
*/
#include "TaskLines.h"

/* How long a thread of the general line waits for a task before it ends. */
#define LONGEST_IDLE 30000

/* Everything that has to be kept while tasks are waiting. */
typedef struct {
    TaskLine *mainLine;
    TaskLine *generalLine;
    int ownLineCount;
    /* The program's own lines that have a thread. */
    TaskLine *busyLines;
    /* Tasks to line up later, in order of time. */
    LinedUpTask *timedTasks;
    _Bool hasTimerThread;
} Schedule;

static SharedReference sharedSchedule;

/* ---- Lines ---- */

static TaskLine *MakeLine(LineKind kind, const char *name) {
    TaskLine *line = Quorum_Make_Searched(sizeof(TaskLine));
    KEEP_REFERENCE(keptLine, line);
    line->kind = kind;
    line->name = Quorum_Make_Text_From(name, __builtin_strlen(name));
    return line;
}

static Schedule *GetSchedule(void) {
    if (sharedSchedule.reference == 0) {
        Schedule *schedule = Quorum_Make_Searched(sizeof(Schedule));
        Quorum_Store_Shared_Reference(&sharedSchedule, schedule);
        schedule->mainLine = MakeLine(MAIN_LINE, "main");
        schedule->generalLine = MakeLine(GENERAL_LINE, "general");
        /* Leaves one for the main program. */
        int processors = Quorum_Count_Processors() - 1;
        schedule->generalLine->mostThreads = processors > 1 ? processors : 1;
    }
    return sharedSchedule.reference;
}

TaskLine *Quorum_Get_Main_Line(void) {
    return GetSchedule()->mainLine;
}

TaskLine *Quorum_Get_General_Line(void) {
    return GetSchedule()->generalLine;
}

TaskLine *Quorum_Make_Own_Line(void) {
    Schedule *schedule = GetSchedule();
    schedule->ownLineCount++;
    TaskLine *line = MakeLine(OWN_LINE, "line-");
    KEEP_REFERENCE(keptLine, line);
    const Text *number = Quorum_Integer_To_Text(schedule->ownLineCount);
    KEEP_REFERENCE(keptNumber, number);
    line->name = Quorum_Join_Text(line->name, number);
    return line;
}

static void AddToQueue(TaskQueue *queue, LinedUpTask *task) {
    task->next = 0;
    if (queue->last == 0) {
        queue->first = task;
    } else {
        queue->last->next = task;
    }
    queue->last = task;
    queue->count++;
}

LinedUpTask *Quorum_Take_From_Queue(TaskQueue *queue) {
    LinedUpTask *task = queue->first;
    if (task != 0) {
        queue->first = task->next;
        if (queue->first == 0) {
            queue->last = 0;
        }
        queue->count--;
        task->next = 0;
    }
    return task;
}

/* ---- Running tasks ---- */

static void AddToLine(LinedUpTask *task);
static void StopFollower(LinedUpTask *follower);

/* Records that a task is done, and lines up the tasks that waited for it. */
static void FinishTask(LinedUpTask *task, const ErrorPlace *failure) {
    KEEP_REFERENCE(keptTask, task);
    TaskState *state = task->state;
    LinesState *lines = task->lines;
    state->failure = *failure;
    state->stage = DONE;
    lines->unfinished--;
    lines->finishedCount++;
    AddToQueue(&lines->finished, task);
    _Bool hasFailed = state->failure.kind != NO_ERROR;
    if (hasFailed && lines->firstFailure.kind == NO_ERROR) {
        lines->firstFailure = state->failure;
    }

    LinedUpTask *follower;
    while ((follower = Quorum_Take_From_Queue(&state->followers)) != 0) {
        if (hasFailed) {
            StopFollower(follower);
        } else {
            AddToLine(follower);
        }
    }
}

/* Finishes a task that can't run, because the one before it failed. */
static void StopFollower(LinedUpTask *follower) {
    KEEP_REFERENCE(keptFollower, follower);
    static const char MESSAGE[] = "This task did not run, because the task it waited for stopped with an error.";
    ErrorPlace notRun = {PLAIN_ERROR, Quorum_Make_Text_From(MESSAGE, sizeof(MESSAGE) - 1), 0};
    FinishTask(follower, &notRun);
    Quorum_Report_Change();
}

/* Runs the next task in a line on this thread. Returns false if there isn't
   one. */
static _Bool RunNextTask(TaskLine *line) {
    LinedUpTask *task = Quorum_Take_From_Queue(&line->waiting);
    if (task == 0) {
        return 0;
    }
    KEEP_REFERENCE(keptTask, task);
    ProgramThread *thread = Quorum_Get_Thread();
    void *previousLine = thread->line;
    thread->line = line;
    task->state->stage = RUNNING;
    ErrorPlace failure = {NO_ERROR, 0, 0};
    task->run(task->task, &failure);
    FinishTask(task, &failure);
    line->unfinished--;
    thread->line = previousLine;
    Quorum_Report_Change();
    /* So that a long line can't keep other threads from their turns. */
    Quorum_Let_Others_Run();
    return 1;
}

/* What the thread of one of the program's own lines does. It ends when the line
   is empty. */
static void ServeOwnLine(void *data) {
    TaskLine *line = data;
    while (RunNextTask(line)) {
    }
    line->threads = 0;
    TaskLine **link = &GetSchedule()->busyLines;
    while (*link != line) {
        link = &(*link)->next;
    }
    *link = line->next;
    line->next = 0;
}

/* What each thread of the general line does. It ends after a while with nothing
   to do, or if there are now too many. */
static void ServeGeneralLine(void *data) {
    TaskLine *line = data;
    /* So that a task that waits knows which line to help. */
    Quorum_Get_Thread()->line = line;
    double end = Quorum_Get_Milliseconds() + LONGEST_IDLE;
    while (line->threads <= line->mostThreads) {
        if (RunNextTask(line)) {
            end = Quorum_Get_Milliseconds() + LONGEST_IDLE;
            continue;
        }
        double left = end - Quorum_Get_Milliseconds();
        if (left <= 0) {
            break;
        }
        line->idleThreads++;
        Quorum_Wait_For_Change(left);
        line->idleThreads--;
    }
    line->threads--;
}

static void StopWithoutThread(void) {
    StopWithMessage("The computer could not start another thread.");
}

/* Starts another thread for a line. If there can't be one, the line makes do
   with those it has. */
static void AddThread(TaskLine *line, void (*serve)(void *)) {
    line->threads++;
    if (!Quorum_Start_Thread(serve, line)) {
        line->threads--;
        if (line->threads == 0) {
            StopWithoutThread();
        }
    }
}

static void AddToLine(LinedUpTask *task) {
    TaskLine *line = task->line;
    line->unfinished++;
    AddToQueue(&line->waiting, task);
    if (line->kind == OWN_LINE && line->threads == 0) {
        Schedule *schedule = GetSchedule();
        line->next = schedule->busyLines;
        schedule->busyLines = line;
        AddThread(line, ServeOwnLine);
    } else if (line->kind == GENERAL_LINE && line->threads < line->mostThreads
        && line->waiting.count > line->idleThreads) {
        AddThread(line, ServeGeneralLine);
    }
    Quorum_Report_Change();
}

/* ---- Lining up ---- */

/* Adds a line to those that a Lines object has used, if it's new. */
static void AddUsedLine(LinesState *lines, TaskLine *line) {
    UsedLine **link = &lines->usedLines;
    while (*link != 0) {
        if ((*link)->line == line) {
            return;
        }
        link = &(*link)->next;
    }
    UsedLine *used = Quorum_Make_Searched(sizeof(UsedLine));
    used->line = line;
    *link = used;
    lines->usedLineCount++;
}

/* Marks a task as lined up, even if it can't join its line yet. */
static void StartWaiting(LinedUpTask *task) {
    AddUsedLine(task->lines, task->line);
    TaskState *state = task->state;
    state->failure = (ErrorPlace) {NO_ERROR, 0, 0};
    state->line = task->line;
    state->stage = WAITING_IN_LINE;
    task->lines->unfinished++;
}

void Quorum_Line_Up(LinedUpTask *task) {
    KEEP_REFERENCE(keptTask, task);
    StartWaiting(task);
    AddToLine(task);
}

void Quorum_Line_Up_When_Done(LinedUpTask *task, TaskState *before) {
    KEEP_REFERENCE(keptTask, task);
    KEEP_REFERENCE(keptBefore, before);
    StartWaiting(task);
    AddToQueue(&before->followers, task);
    if (before->stage == DONE) {
        /* Nothing is left to finish it, so this does what finishing would. */
        LinedUpTask *follower = Quorum_Take_From_Queue(&before->followers);
        if (before->failure.kind == NO_ERROR) {
            AddToLine(follower);
        } else {
            StopFollower(follower);
        }
    }
}

_Bool Quorum_Is_Pending(const TaskState *state) {
    return state->stage == WAITING_IN_LINE || state->stage == RUNNING;
}

/* ---- Timers ---- */

/* Adds a task in order of time, after any with the same time. */
static void AddTimed(Schedule *schedule, LinedUpTask *task) {
    LinedUpTask **link = &schedule->timedTasks;
    while (*link != 0 && (*link)->due <= task->due) {
        link = &(*link)->next;
    }
    task->next = *link;
    *link = task;
}

/* Lines up a task that repeats, unless its last time isn't done yet. */
static void LineUpAgain(const LinedUpTask *task) {
    if (!Quorum_Is_Pending(task->state)) {
        LinedUpTask *again = Quorum_Make_Searched(sizeof(LinedUpTask));
        *again = *task;
        again->next = 0;
        Quorum_Line_Up(again);
    }
}

/* What the one thread for timers does. It only lines tasks up, and ends when
   there are none left. */
static void ServeTimers(void *data) {
    Schedule *schedule = data;
    LinedUpTask *task;
    while ((task = schedule->timedTasks) != 0) {
        double left = task->due - Quorum_Get_Milliseconds();
        if (left > 0) {
            Quorum_Wait_For_Change(left);
            continue;
        }
        KEEP_REFERENCE(keptTask, task);
        schedule->timedTasks = task->next;
        if (task->period == 0) {
            AddToLine(task);
        } else {
            task->due += task->period;
            AddTimed(schedule, task);
            LineUpAgain(task);
        }
    }
    schedule->hasTimerThread = 0;
}

static void StartTimer(LinedUpTask *task, double milliseconds) {
    Schedule *schedule = GetSchedule();
    task->due = Quorum_Get_Milliseconds() + milliseconds;
    AddTimed(schedule, task);
    if (schedule->hasTimerThread) {
        /* It may have to wake earlier now. */
        Quorum_Report_Change();
        return;
    }
    schedule->hasTimerThread = 1;
    if (!Quorum_Start_Thread(ServeTimers, schedule)) {
        StopWithoutThread();
    }
}

void Quorum_Line_Up_After(LinedUpTask *task, double milliseconds) {
    KEEP_REFERENCE(keptTask, task);
    StartWaiting(task);
    StartTimer(task, milliseconds > 0 ? milliseconds : 0);
}

void Quorum_Line_Up_Every(LinedUpTask *task, double milliseconds) {
    KEEP_REFERENCE(keptTask, task);
    Quorum_Stop_Repeating(task->lines, task->task);
    task->period = milliseconds > 1 ? milliseconds : 1;
    StartTimer(task, task->period);
}

void Quorum_Stop_Repeating(const LinesState *lines, const void *task) {
    LinedUpTask **link = &GetSchedule()->timedTasks;
    while (*link != 0) {
        LinedUpTask *timed = *link;
        if (timed->period > 0 && timed->lines == lines && timed->task == task) {
            *link = timed->next;
        } else {
            link = &timed->next;
        }
    }
}

/* ---- Waiting ---- */

_Bool Quorum_Wait_Until(_Bool (*isTrue)(const void *subject), const void *subject, double milliseconds) {
    KEEP_REFERENCE(keptSubject, subject);
    TaskLine *line = Quorum_Get_Thread()->line;
    if (line == 0) {
        line = Quorum_Get_Main_Line();
    }
    double end = Quorum_Get_Milliseconds() + milliseconds;
    while (!isTrue(subject)) {
        if (line->kind != OWN_LINE && RunNextTask(line)) {
            continue;
        }
        double left = milliseconds < 0 ? LONGEST_WAIT : end - Quorum_Get_Milliseconds();
        if (!(left > 0)) {
            return 0;
        }
        Quorum_Wait_For_Change(left);
    }
    return 1;
}

static _Bool IsNever(const void *subject) {
    return 0;
}

void Quorum_Pause(double milliseconds) {
    if (milliseconds > 0) {
        Quorum_Wait_Until(IsNever, 0, milliseconds);
    }
}
