/*
    The system actions of Libraries.Multitasking.Task.
*/
#include "MultitaskingObjects.h"

static _Bool IsNotPending(const void *state) {
    return !Quorum_Is_Pending(state);
}

_Bool Libraries_Multitasking_Task_Wait_number(void *me, ObjectData *data, double milliseconds, ErrorPlace *errorPlace) {
    TaskState *state = GetTaskState(me);
    if (!Quorum_Wait_Until(IsNotPending, state, milliseconds)) {
        return 0;
    }
    *errorPlace = state->failure;
    return 1;
}

void Libraries_Multitasking_Task_Wait(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Libraries_Multitasking_Task_Wait_number(me, data, NO_TIME_LIMIT, errorPlace);
}

/* The next three let others run, so that a loop that keeps asking can't stop
   the task from finishing. */
_Bool Libraries_Multitasking_Task_IsFinished(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Quorum_Let_Others_Run();
    return GetTaskState(me)->stage == DONE;
}

_Bool Libraries_Multitasking_Task_IsRunning(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Quorum_Let_Others_Run();
    return GetTaskState(me)->stage == RUNNING;
}

_Bool Libraries_Multitasking_Task_HasError(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Quorum_Let_Others_Run();
    const TaskState *state = GetTaskState(me);
    return state->stage == DONE && state->failure.kind != NO_ERROR;
}

void Libraries_Multitasking_Task_Pause_number(void *me, ObjectData *data, double milliseconds, ErrorPlace *errorPlace) {
    Quorum_Pause(milliseconds);
}

void *Libraries_Multitasking_Task_GetLine(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    TaskLine *line = GetTaskState(me)->line;
    return line == 0 ? 0 : GetLineObject(line, errorPlace);
}
