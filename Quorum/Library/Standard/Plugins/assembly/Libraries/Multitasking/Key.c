/*
    The system actions of Libraries.Multitasking.Key.
*/
#include "TaskLines.h"

/* What a Key object keeps. */
typedef struct {
    /* The thread that has the key, or 0, and how many times it took it. */
    const ProgramThread *holder;
    int timesTaken;
    /* How many times it has been returned. */
    unsigned int returns;
    /* How many threads are waiting for the key, or for someone to use it. */
    int waiting;
} KeyState;

/* What ReturnAndWait waits for: more returns than it has seen. */
typedef struct {
    const KeyState *key;
    unsigned int seen;
} ReturnWait;

static KeyState *GetState(ObjectData *data) {
    if (data->reference == 0) {
        data->reference = Quorum_Make_Searched(sizeof(KeyState));
    }
    return data->reference;
}

/* Waits for the key, without running other tasks meanwhile. */
static void TakeKey(KeyState *key, int times) {
    const ProgramThread *thread = Quorum_Get_Thread();
    key->waiting++;
    while (key->holder != 0 && key->holder != thread) {
        Quorum_Wait_For_Change(LONGEST_WAIT);
    }
    key->waiting--;
    key->holder = thread;
    key->timesTaken += times;
}

/* Raises an error if this line doesn't have the key, and says whether it has. */
static _Bool HasKey(const KeyState *key, const char *message, ErrorPlace *errorPlace) {
    if (key->holder == Quorum_Get_Thread()) {
        return 1;
    }
    errorPlace->kind = PLAIN_ERROR;
    errorPlace->message = Quorum_Make_Text_From(message, __builtin_strlen(message));
    return 0;
}

static void ReportReturn(const KeyState *key) {
    if (key->waiting > 0) {
        Quorum_Report_Change();
    }
}

static _Bool WasUsed(const void *subject) {
    const ReturnWait *wait = subject;
    return wait->key->returns != wait->seen;
}

void Libraries_Multitasking_Key_Take(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    TakeKey(GetState(data), 1);
}

void Libraries_Multitasking_Key_Return(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    KeyState *key = GetState(data);
    if (!HasKey(key, "This line can't return the key, because it doesn't have it.", errorPlace)) {
        return;
    }
    key->returns++;
    key->timesTaken--;
    if (key->timesTaken == 0) {
        key->holder = 0;
        ReportReturn(key);
        /* So that a loop that keeps taking the key can't keep it from others. */
        Quorum_Let_Others_Run();
    }
}

_Bool Libraries_Multitasking_Key_ReturnAndWait_number(void *me, ObjectData *data, double milliseconds, ErrorPlace *errorPlace) {
    KeyState *key = GetState(data);
    if (!HasKey(key, "ReturnAndWait needs the key: call Take first.", errorPlace)) {
        return 0;
    }
    int times = key->timesTaken;
    ReturnWait wait = {key, key->returns};
    key->timesTaken = 0;
    key->holder = 0;
    ReportReturn(key);
    key->waiting++;
    _Bool wasUsed = Quorum_Wait_Until(WasUsed, &wait, milliseconds);
    key->waiting--;
    TakeKey(key, times);
    return wasUsed;
}

void Libraries_Multitasking_Key_ReturnAndWait(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Libraries_Multitasking_Key_ReturnAndWait_number(me, data, NO_TIME_LIMIT, errorPlace);
}
