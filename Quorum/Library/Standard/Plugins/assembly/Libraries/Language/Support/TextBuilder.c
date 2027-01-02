/*
    The system actions of Libraries.Language.Support.TextBuilder.
*/
#include "SystemActions.h"

/* How many pieces fit at first, as on the bytecode target. */
#define FIRST_ROOM 16

/* What an object's data refers to. */
typedef struct {
    /* Holds what was added. Its size is how many pieces fit, not how many
       there are. */
    Text *contents;
    int count;
} Buffer;

/* Gives an object's buffer, and makes it the first time. */
static Buffer *GetBuffer(void *me, ObjectData *data) {
    if (data->reference == 0) {
        Quorum_Store_Reference(me, &data->reference, Quorum_Make_Searched(sizeof(Buffer)));
        Buffer *made = data->reference;
        Quorum_Store_Reference(made, (void **) &made->contents, Quorum_Make_Text_Of_Size(FIRST_ROOM));
    }
    return data->reference;
}

/* Makes sure that a number of pieces fit. It grows by the same rule as on the
   bytecode target, so that GetMaxSize gives the same answer. */
static void MakeRoom(Buffer *buffer, long long needed) {
    int room = buffer->contents->size;
    if (needed <= room) {
        return;
    }
    long long doubled = 2LL * room + 2;
    Text *made = Quorum_Make_Text_Of_Size(needed > doubled ? needed : doubled);
    __builtin_memcpy(made->pieces, buffer->contents->pieces, (MemorySize) buffer->count * sizeof(unsigned short));
    Quorum_Store_Reference(buffer, (void **) &buffer->contents, made);
}

static void AddPieces(Buffer *buffer, const unsigned short *added, int count) {
    MakeRoom(buffer, (long long) buffer->count + count);
    __builtin_memcpy(buffer->contents->pieces + buffer->count, added, (MemorySize) count * sizeof(unsigned short));
    buffer->count += count;
}

/* An undefined text is added as "null", as on the bytecode target. */
void Libraries_Language_Support_TextBuilder_Append_text(void *me, ObjectData *data, Text *value, ErrorPlace *errorPlace) {
    static const unsigned short undefinedPieces[] = {'n', 'u', 'l', 'l'};
    KEEP_REFERENCE(keptValue, value);
    Buffer *buffer = GetBuffer(me, data);
    if (value == 0) {
        AddPieces(buffer, undefinedPieces, sizeof(undefinedPieces) / sizeof(undefinedPieces[0]));
    } else {
        AddPieces(buffer, value->pieces, value->size);
    }
}

int Libraries_Language_Support_TextBuilder_GetMaxSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetBuffer(me, data)->contents->size;
}

void Libraries_Language_Support_TextBuilder_SetMaxSize_integer(void *me, ObjectData *data, int size, ErrorPlace *errorPlace) {
    MakeRoom(GetBuffer(me, data), size);
}

int Libraries_Language_Support_TextBuilder_GetSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetBuffer(me, data)->count;
}

Text *Libraries_Language_Support_TextBuilder_ToText(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Buffer *buffer = GetBuffer(me, data);
    Text *made = Quorum_Make_Text_Of_Size(buffer->count);
    __builtin_memcpy(made->pieces, buffer->contents->pieces, (MemorySize) buffer->count * sizeof(unsigned short));
    return made;
}
