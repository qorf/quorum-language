/*
    The system actions of Libraries.Multitasking.Line.
*/
#include "MultitaskingObjects.h"

static _Bool IsLineFinished(const void *line) {
    return ((const TaskLine *) line)->unfinished == 0;
}

Text *Libraries_Multitasking_Line_GetName(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetTaskLine(me)->name;
}

_Bool Libraries_Multitasking_Line_IsMain(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetTaskLine(me)->kind == MAIN_LINE;
}

void Libraries_Multitasking_Line_Wait(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Quorum_Wait_Until(IsLineFinished, GetTaskLine(me), NO_TIME_LIMIT);
}

_Bool Libraries_Multitasking_Line_Wait_number(void *me, ObjectData *data, double milliseconds, ErrorPlace *errorPlace) {
    return Quorum_Wait_Until(IsLineFinished, GetTaskLine(me), milliseconds);
}

_Bool Libraries_Multitasking_Line_IsFinished(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Quorum_Let_Others_Run();
    return IsLineFinished(GetTaskLine(me));
}

int Libraries_Multitasking_Line_GetSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Quorum_Let_Others_Run();
    return GetTaskLine(me)->waiting.count;
}
