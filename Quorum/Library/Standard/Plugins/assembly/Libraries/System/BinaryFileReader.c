/*
    The system actions of Libraries.System.BinaryFileReader. ReadBytes opens the file, reads all of it, and closes it.
*/
#include "WholeFile.h"
#include "Libraries/Interface/Events/FileLoadEvent.h"
#include "Libraries/Interface/Events/FileLoadListener.h"
#include "Libraries/System/File.h"

/* The data refers to the file's path. */
void Libraries_System_BinaryFileReader_OpenForReadNative_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    if (!Quorum_Is_Undefined(path, errorPlace)) {
        Quorum_Store_Reference(me, &data->reference, path);
    }
}

/* If the file can't be read, the array has no size, as on the bytecode
   target. */
void *Libraries_System_BinaryFileReader_ReadBytes(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const Text *path = data->reference;
    if (Quorum_Is_Undefined(path, errorPlace)) {
        return 0;
    }
    GrowingBlock block = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    _Bool worked = ReadFileBytes(path, WHOLE_FILE, &block, &keptContents);
    void *made = New_Libraries_Containers_ByteArray(errorPlace);
    if (made == 0) {
        return 0;
    }
    KEEP_REFERENCE(keptMade, made);
    if (worked) {
        Bytes *bytes = StoreNewBytes(made, Quorum_Get_Data_Of_Libraries_Containers_ByteArray(made), GetBlockSize(&block), 1);
        __builtin_memcpy(bytes->items, block.contents, block.size);
    }
    return made;
}

/* Opens a file, and then tells the listener, before this returns. */
void Libraries_System_BinaryFileReader_OpenForRead_Libraries_System_File_Libraries_Interface_Events_FileLoadListener(void *me, ObjectData *data, void *file, void *listener, ErrorPlace *errorPlace) {
    Text *path = Call_Libraries_System_File_GetAbsolutePath(file, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    Libraries_System_BinaryFileReader_OpenForReadNative_text(me, data, path, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    void *event = New_Libraries_Interface_Events_FileLoadEvent(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    KEEP_REFERENCE(keptEvent, event);
    Call_Libraries_Interface_Events_FileLoadEvent_Set(event, file, me, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    Call_Libraries_Interface_Events_FileLoadListener_OnLoad(listener, event, errorPlace);
}
