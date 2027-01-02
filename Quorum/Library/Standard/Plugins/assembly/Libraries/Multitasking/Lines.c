/*
    The system actions of Libraries.Multitasking.Lines.
*/
#include "MultitaskingObjects.h"

/* The most tasks that the platform can have running. */
#ifdef __wasm__
#define MOST_AT_ONCE 1
#else
#define MOST_AT_ONCE 2147483647
#endif

/* Adds plain letters and then an integer to the end of a text. */
static Text *AddNumber(const Text *start, const char *letters, int number) {
    KEEP_REFERENCE(keptStart, start);
    const Text *middle = Quorum_Make_Text_From(letters, __builtin_strlen(letters));
    KEEP_REFERENCE(keptMiddle, middle);
    const Text *joined = Quorum_Join_Text(start, middle);
    KEEP_REFERENCE(keptJoined, joined);
    const Text *end = Quorum_Integer_To_Text(number);
    KEEP_REFERENCE(keptEnd, end);
    return Quorum_Join_Text(joined, end);
}

static LinesState *GetState(ObjectData *data) {
    if (data->reference == 0) {
        data->reference = Quorum_Make_Searched(sizeof(LinesState));
    }
    return data->reference;
}

static void RunTask(void *task, ErrorPlace *errorPlace) {
    Call_Libraries_Multitasking_Task_Run(task, errorPlace);
    if (errorPlace->kind == NO_ERROR) {
        Call_Libraries_Multitasking_Task_Then(task, errorPlace);
    }
}

/* Gets a task ready to line up, or raises an error and gives 0. */
static LinedUpTask *PrepareTask(ObjectData *data, void *task, TaskLine *line, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(task, errorPlace)) {
        return 0;
    }
    KEEP_REFERENCE(keptLine, line);
    LinedUpTask *prepared = Quorum_Make_Searched(sizeof(LinedUpTask));
    KEEP_REFERENCE(keptPrepared, prepared);
    prepared->task = task;
    prepared->state = GetTaskState(task);
    prepared->lines = GetState(data);
    prepared->line = line;
    prepared->run = RunTask;
    return prepared;
}

/* The same, for a line that the program chose. */
static LinedUpTask *PrepareOnLine(ObjectData *data, void *task, void *line, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(line, errorPlace)) {
        return 0;
    }
    return PrepareTask(data, task, GetTaskLine(line), errorPlace);
}

static void LineUp(LinedUpTask *task) {
    if (task != 0) {
        Quorum_Line_Up(task);
    }
}

static void LineUpAfter(LinedUpTask *task, double milliseconds) {
    if (task != 0) {
        Quorum_Line_Up_After(task, milliseconds);
    }
}

static void LineUpEvery(LinedUpTask *task, double milliseconds) {
    if (task != 0) {
        Quorum_Line_Up_Every(task, milliseconds);
    }
}

static void LineUpWhenDone(LinedUpTask *task, void *before, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptTask, task);
    if (task != 0 && !Quorum_Is_Undefined(before, errorPlace)) {
        Quorum_Line_Up_When_Done(task, GetTaskState(before));
    }
}

void Libraries_Multitasking_Lines_LineUp_Libraries_Multitasking_Task(void *me, ObjectData *data, void *task, ErrorPlace *errorPlace) {
    LineUp(PrepareTask(data, task, Quorum_Get_General_Line(), errorPlace));
}

void Libraries_Multitasking_Lines_LineUp_Libraries_Multitasking_Task_Libraries_Multitasking_Line(
    void *me, ObjectData *data, void *task, void *line, ErrorPlace *errorPlace) {
    LineUp(PrepareOnLine(data, task, line, errorPlace));
}

void Libraries_Multitasking_Lines_LineUpAfter_Libraries_Multitasking_Task_number(
    void *me, ObjectData *data, void *task, double milliseconds, ErrorPlace *errorPlace) {
    LineUpAfter(PrepareTask(data, task, Quorum_Get_General_Line(), errorPlace), milliseconds);
}

void Libraries_Multitasking_Lines_LineUpAfter_Libraries_Multitasking_Task_Libraries_Multitasking_Line_number(
    void *me, ObjectData *data, void *task, void *line, double milliseconds, ErrorPlace *errorPlace) {
    LineUpAfter(PrepareOnLine(data, task, line, errorPlace), milliseconds);
}

void Libraries_Multitasking_Lines_LineUpWhenDone_Libraries_Multitasking_Task_Libraries_Multitasking_Task(
    void *me, ObjectData *data, void *task, void *before, ErrorPlace *errorPlace) {
    LineUpWhenDone(PrepareTask(data, task, Quorum_Get_General_Line(), errorPlace), before, errorPlace);
}

void Libraries_Multitasking_Lines_LineUpWhenDone_Libraries_Multitasking_Task_Libraries_Multitasking_Line_Libraries_Multitasking_Task(
    void *me, ObjectData *data, void *task, void *line, void *before, ErrorPlace *errorPlace) {
    LineUpWhenDone(PrepareOnLine(data, task, line, errorPlace), before, errorPlace);
}

void Libraries_Multitasking_Lines_LineUpEvery_Libraries_Multitasking_Task_number(
    void *me, ObjectData *data, void *task, double milliseconds, ErrorPlace *errorPlace) {
    LineUpEvery(PrepareTask(data, task, Quorum_Get_General_Line(), errorPlace), milliseconds);
}

void Libraries_Multitasking_Lines_LineUpEvery_Libraries_Multitasking_Task_Libraries_Multitasking_Line_number(
    void *me, ObjectData *data, void *task, void *line, double milliseconds, ErrorPlace *errorPlace) {
    LineUpEvery(PrepareOnLine(data, task, line, errorPlace), milliseconds);
}

void Libraries_Multitasking_Lines_StopRepeating_Libraries_Multitasking_Task(void *me, ObjectData *data, void *task, ErrorPlace *errorPlace) {
    if (!Quorum_Is_Undefined(task, errorPlace)) {
        Quorum_Stop_Repeating(GetState(data), task);
    }
}

void *Libraries_Multitasking_Lines_GetMain(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetLineObject(Quorum_Get_Main_Line(), errorPlace);
}

void *Libraries_Multitasking_Lines_GetLine_integer(void *me, ObjectData *data, int location, ErrorPlace *errorPlace) {
    const LinesState *state = GetState(data);
    if (location < 0 || location >= state->usedLineCount) {
        Text *message = AddNumber(Quorum_Make_Text_From("", 0), "There is no line ", location);
        message = AddNumber(message, "; this Lines object has used ", state->usedLineCount);
        KEEP_REFERENCE(keptMessage, message);
        errorPlace->kind = INVALID_LOCATION_ERROR;
        const Text *end = Quorum_Make_Text_From(".", 1);
        KEEP_REFERENCE(keptEnd, end);
        errorPlace->message = Quorum_Join_Text(message, end);
        return 0;
    }
    const UsedLine *used = state->usedLines;
    for (int i = 0; i < location; i++) {
        used = used->next;
    }
    return GetLineObject(used->line, errorPlace);
}

int Libraries_Multitasking_Lines_GetSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetState(data)->usedLineCount;
}

static _Bool AreAllFinished(const void *state) {
    return ((const LinesState *) state)->unfinished == 0;
}

static _Bool IsAnyFinished(const void *state) {
    return ((const LinesState *) state)->finished.first != 0 || AreAllFinished(state);
}

_Bool Libraries_Multitasking_Lines_Wait_number(void *me, ObjectData *data, double milliseconds, ErrorPlace *errorPlace) {
    LinesState *state = GetState(data);
    if (!Quorum_Wait_Until(AreAllFinished, state, milliseconds)) {
        return 0;
    }
    /* Passes the first error on only once. */
    *errorPlace = state->firstFailure;
    state->firstFailure = (ErrorPlace) {NO_ERROR, 0, 0};
    return 1;
}

void Libraries_Multitasking_Lines_Wait(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Libraries_Multitasking_Lines_Wait_number(me, data, NO_TIME_LIMIT, errorPlace);
}

_Bool Libraries_Multitasking_Lines_IsFinished(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Quorum_Let_Others_Run();
    return AreAllFinished(GetState(data));
}

int Libraries_Multitasking_Lines_GetFinishedCount(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Quorum_Let_Others_Run();
    return GetState(data)->finishedCount;
}

void *Libraries_Multitasking_Lines_WaitForAny_number(void *me, ObjectData *data, double milliseconds, ErrorPlace *errorPlace) {
    LinesState *state = GetState(data);
    Quorum_Wait_Until(IsAnyFinished, state, milliseconds);
    const LinedUpTask *finished = Quorum_Take_From_Queue(&state->finished);
    return finished == 0 ? 0 : finished->task;
}

void *Libraries_Multitasking_Lines_WaitForAny(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Libraries_Multitasking_Lines_WaitForAny_number(me, data, NO_TIME_LIMIT, errorPlace);
}

void Libraries_Multitasking_Lines_Pause_number(void *me, ObjectData *data, double milliseconds, ErrorPlace *errorPlace) {
    Quorum_Pause(milliseconds);
}

void Libraries_Multitasking_Lines_SetMaximumAtOnce_integer(void *me, ObjectData *data, int count, ErrorPlace *errorPlace) {
    if (count > MOST_AT_ONCE) {
        count = MOST_AT_ONCE;
    }
    Quorum_Get_General_Line()->mostThreads = count > 1 ? count : 1;
    /* Threads that aren't needed any more can end. */
    Quorum_Report_Change();
}

int Libraries_Multitasking_Lines_GetMaximumAtOnce(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Get_General_Line()->mostThreads;
}

int Libraries_Multitasking_Lines_GetPlatformMaximumAtOnce(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return MOST_AT_ONCE;
}
