/*
    The list of calls that each error keeps, and the output for an error that
    nothing detected. Every platform shares this, including WebAssembly.
*/

#include "SystemActions.h"

/* An action's names, which the compiler writes. */
typedef struct {
    const Text *file;
    const Text *className;
    const Text *action;
} ActionNames;

/* One action that an error passed through, and the line it was on. */
typedef struct {
    const ActionNames *names;
    int line;
} Call;

/* An error's calls, starting with the action that raised it. */
typedef struct {
    int count;
    /* How many calls fit before the list has to be replaced. */
    int room;
    Call calls[];
} CallList;

/* How many calls fit in a new list. Each larger one has twice the room. */
#define FIRST_ROOM 8
/* Any more calls are left out, as on the bytecode target. */
#define MOST_CALLS 1024

/* The compiler writes this. It finds where an error keeps its list. */
ObjectData *Quorum_Get_Data_Of_Libraries_Language_Errors_Error(void *error);

/* Replaces an error's list with one that has more room. */
static CallList *MakeLongerList(void *error, ObjectData *data) {
    KEEP_REFERENCE(keptError, error);
    const CallList *old = data->reference;
    int room = old == 0 ? FIRST_ROOM : old->room * 2;
    /* The names aren't the collector's, so it needn't search the list. */
    CallList *made = Quorum_Make_Text(sizeof(CallList) + room * sizeof(Call));
    if (old != 0) {
        __builtin_memcpy(made, old, sizeof(CallList) + old->count * sizeof(Call));
    }
    made->room = room;
    data->reference = made;
    return made;
}

/* Adds an action to an error's list of calls, as the error passes through. */
void Quorum_Add_Call(void *error, const ActionNames *names, int line) {
    ObjectData *data = Quorum_Get_Data_Of_Libraries_Language_Errors_Error(error);
    CallList *list = data->reference;
    if (list != 0 && list->count == MOST_CALLS) {
        return;
    }
    if (list == 0 || list->count == list->room) {
        list = MakeLongerList(error, data);
    }
    list->calls[list->count] = (Call) {names, line};
    list->count++;
}

/* Starts an error's list with the action that raises it. If that action just
   detected the same error, it's only passing it on, so the list stays. */
void Quorum_Start_Calls(void *error, const ActionNames *names, int line) {
    CallList *list = Quorum_Get_Data_Of_Libraries_Language_Errors_Error(error)->reference;
    if (list != 0 && list->count > 0) {
        if (list->calls[list->count - 1].names == names) {
            return;
        }
        list->count = 0;
    }
    Quorum_Add_Call(error, names, line);
}

/* Adds letters to a line, and gives the line's new size. If there's no line
   yet, it only counts them. */
static int AddLetters(Text *line, int size, const char *letters) {
    for (; *letters != 0; letters++) {
        if (line != 0) {
            line->pieces[size] = *letters;
        }
        size++;
    }
    return size;
}

/* Does the same with a text. */
static int AddText(Text *line, int size, const Text *added) {
    if (added == 0) {
        return AddLetters(line, size, "null");
    }
    if (line != 0) {
        __builtin_memcpy(line->pieces + size, added->pieces, added->size * sizeof(added->pieces[0]));
    }
    return size + added->size;
}

/* Writes the line for one call. Returns the line's size. */
static int WriteCall(Text *line, const Call *call, const Text *lineNumber) {
    int size = AddLetters(line, 0, "   file: ");
    size = AddText(line, size, call->names->file);
    size = AddLetters(line, size, ",  class: ");
    size = AddText(line, size, call->names->className);
    size = AddLetters(line, size, ",  action: ");
    size = AddText(line, size, call->names->action);
    size = AddLetters(line, size, ",  line: ");
    size = AddText(line, size, lineNumber);
    return AddLetters(line, size, " ");
}

/* Outputs an error that nothing detected: its message, and then its calls. */
void Quorum_Output_Error(void *error, const Text *message) {
    KEEP_REFERENCE(keptError, error);
    KEEP_REFERENCE(keptMessage, message);
    Text *first = Quorum_Make_Text_Of_Size(AddText(0, AddLetters(0, 0, "Error: "), message));
    AddText(first, AddLetters(first, 0, "Error: "), message);
    Quorum_Output_Text(first);

    const CallList *list = Quorum_Get_Data_Of_Libraries_Language_Errors_Error(error)->reference;
    for (int i = 0; list != 0 && i < list->count; i++) {
        const Text *lineNumber = Quorum_Integer_To_Text(list->calls[i].line);
        KEEP_REFERENCE(keptNumber, lineNumber);
        Text *line = Quorum_Make_Text_Of_Size(WriteCall(0, &list->calls[i], lineNumber));
        WriteCall(line, &list->calls[i], lineNumber);
        Quorum_Output_Text(line);
    }
}
