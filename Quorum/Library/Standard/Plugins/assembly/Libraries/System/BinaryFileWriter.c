/*
    The system actions of Libraries.System.BinaryFileWriter. Each WriteBytes goes
    straight to the file.
*/
#include "OpenFile.h"
#include "../Containers/Bytes.h"

ObjectData *Quorum_Get_Data_Of_Libraries_Containers_ByteArray(void *object);

/* What an object's data refers to while a file is open. */
typedef struct {
    FileHandle file;
    const Text *path;
} OpenBinaryWriter;

/* Raises an error such as "I could not write to /tmp/a: No space left on
   device", for something that just failed. */
static void RaiseFailureFor(const char *what, const Text *path, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptPath, path);
    Text *reason = DescribeFailure();
    KEEP_REFERENCE(keptReason, reason);
    Text *start = MakeFileText(what);
    KEEP_REFERENCE(keptStart, start);
    Text *named = Quorum_Join_Text(start, path);
    Text *most = AddLettersToText(named, ": ");
    KEEP_REFERENCE(keptMost, most);
    RaiseFileError(Quorum_Join_Text(most, reason), errorPlace);
}

void Libraries_System_BinaryFileWriter_Close(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const OpenBinaryWriter *writer = data->reference;
    if (writer == 0) {
        return;
    }
    KEEP_REFERENCE(keptWriter, writer);
    Quorum_Store_Reference(me, &data->reference, 0);
    if (!CloseFile(writer->file)) {
        RaiseFailureFor("I could not finish writing ", writer->path, errorPlace);
    }
}

static void OpenFor(void *me, ObjectData *data, const Text *path, OpenMode mode, ErrorPlace *errorPlace) {
    Libraries_System_BinaryFileWriter_Close(me, data, errorPlace);
    if (errorPlace->kind != NO_ERROR || Quorum_Is_Undefined(path, errorPlace)) {
        return;
    }
    KEEP_REFERENCE(keptPath, path);
    FileHandle opened = OpenFile(path, mode);
    if (opened == NO_FILE) {
        /* The reason names the file too, as on the bytecode target. */
        Text *reason = DescribeOpenFailure(path);
        KEEP_REFERENCE(keptReason, reason);
        Text *start = MakeFileText("I could not open ");
        KEEP_REFERENCE(keptStart, start);
        Text *most = AddLettersToText(Quorum_Join_Text(start, path), " for writing: ");
        KEEP_REFERENCE(keptMost, most);
        RaiseFileError(Quorum_Join_Text(most, reason), errorPlace);
        return;
    }
    OpenBinaryWriter *writer = Quorum_Make_Searched(sizeof(OpenBinaryWriter));
    writer->file = opened;
    Quorum_Store_Reference(writer, (void **) &writer->path, (void *) path);
    Quorum_Store_Reference(me, &data->reference, writer);
}

void Libraries_System_BinaryFileWriter_OpenForWriteNative_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    OpenFor(me, data, path, WRITE_NEW_FILE, errorPlace);
}

void Libraries_System_BinaryFileWriter_OpenForWriteAppendNative_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    OpenFor(me, data, path, WRITE_AT_END, errorPlace);
}

void Libraries_System_BinaryFileWriter_WriteBytes_Libraries_Containers_ByteArray(void *me, ObjectData *data, void *array, ErrorPlace *errorPlace) {
    const OpenBinaryWriter *writer = data->reference;
    if (writer == 0) {
        RaiseFileError(MakeFileText("Open a file with OpenForWrite before writing bytes to it."), errorPlace);
        return;
    }
    if (array == 0) {
        RaiseFileError(MakeFileText("The ByteArray to write is undefined."), errorPlace);
        return;
    }
    const Bytes *bytes = Quorum_Get_Data_Of_Libraries_Containers_ByteArray(array)->reference;
    if (bytes != 0 && !WriteToFile(writer->file, bytes->items, bytes->size)) {
        RaiseFailureFor("I could not write to ", writer->path, errorPlace);
    }
}
