/*
    Finds what the objects in Libraries.Multitasking keep.
*/
#ifndef QUORUM_MULTITASKING_OBJECTS
#define QUORUM_MULTITASKING_OBJECTS

#include "TaskLines.h"
#include "Libraries/Multitasking/Line.h"
#include "Libraries/Multitasking/Task.h"

static inline TaskState *GetTaskState(void *task) {
    ObjectData *data = Quorum_Get_Data_Of_Libraries_Multitasking_Task(task);
    if (data->reference == 0) {
        data->reference = Quorum_Make_Searched(sizeof(TaskState));
    }
    return data->reference;
}

/* Gives the line that a Line object is for. A new object gets a new line. */
static inline TaskLine *GetTaskLine(void *object) {
    ObjectData *data = Quorum_Get_Data_Of_Libraries_Multitasking_Line(object);
    if (data->reference == 0) {
        TaskLine *line = Quorum_Make_Own_Line();
        line->object = object;
        data->reference = line;
    }
    return data->reference;
}

/* Gives a line's one Line object, so that lines can be compared. */
static inline void *GetLineObject(TaskLine *line, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptLine, line);
    if (line->object == 0) {
        void *object = New_Libraries_Multitasking_Line(errorPlace);
        if (errorPlace->kind != NO_ERROR) {
            return 0;
        }
        Quorum_Get_Data_Of_Libraries_Multitasking_Line(object)->reference = line;
        line->object = object;
    }
    return line->object;
}

#endif
