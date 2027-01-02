/*
    The system actions of Libraries.System.FileWriter. It gathers what the program
    writes, and sends it to the file when there's enough, or at PushToDisk or
    Close. Anything after that is lost if the program never calls one of them.
*/
#include "OpenFile.h"

#define PART_SIZE 8192

/* What an object's data refers to. Without one, no file was opened yet. */
typedef struct {
    FileHandle file;
    /* The last text ended with the first half of a pair, or this is 0. */
    unsigned short waitingHalf;
    int byteCount;
    Byte bytes[PART_SIZE];
} OpenWriter;

/* Gives the writer for an object. Returns 0 and raises an error if it never
   opened a file, or closed it. */
static OpenWriter *GetWriter(const ObjectData *data, ErrorPlace *errorPlace) {
    OpenWriter *writer = data->reference;
    if (writer == 0) {
        errorPlace->kind = UNDEFINED_OBJECT_ERROR;
    } else if (writer->file == NO_FILE) {
        RaiseFileError(MakeFileText("Stream closed"), errorPlace);
        writer = 0;
    }
    return writer;
}

static void SendToFile(OpenWriter *writer, ErrorPlace *errorPlace) {
    if (writer->byteCount > 0 && !WriteToFile(writer->file, writer->bytes, writer->byteCount)) {
        RaiseFailure(errorPlace);
    }
    writer->byteCount = 0;
}

static void WriteCharacter(OpenWriter *writer, unsigned int character, ErrorPlace *errorPlace) {
    if (writer->byteCount > PART_SIZE - MOST_BYTES_IN_CHARACTER) {
        SendToFile(writer, errorPlace);
    }
    writer->byteCount += EncodeCharacter(character, writer->bytes + writer->byteCount);
}

/* Writes the first half of a pair that no second half came after. */
static void FinishWaitingHalf(OpenWriter *writer, ErrorPlace *errorPlace) {
    if (writer->waitingHalf != 0) {
        writer->waitingHalf = 0;
        WriteCharacter(writer, BROKEN_PAIR, errorPlace);
    }
}

/* The two halves of a pair can be in two texts, one written after the other. */
static void WriteText(OpenWriter *writer, const Text *text, ErrorPlace *errorPlace) {
    for (int i = 0; i < text->size && errorPlace->kind == NO_ERROR; i++) {
        unsigned short piece = text->pieces[i];
        if (writer->waitingHalf != 0 && IsSecondHalf(piece)) {
            unsigned int first = (unsigned int) (writer->waitingHalf - FIRST_HALF);
            writer->waitingHalf = 0;
            WriteCharacter(writer, FIRST_CHARACTER_WITH_PAIR + (first << BITS_IN_HALF) + (piece - SECOND_HALF), errorPlace);
            continue;
        }
        FinishWaitingHalf(writer, errorPlace);
        if (IsFirstHalf(piece)) {
            writer->waitingHalf = piece;
        } else {
            WriteCharacter(writer, IsSecondHalf(piece) ? BROKEN_PAIR : piece, errorPlace);
        }
    }
}

static void CloseWriter(OpenWriter *writer, ErrorPlace *errorPlace) {
    if (writer == 0 || writer->file == NO_FILE) {
        return;
    }
    FinishWaitingHalf(writer, errorPlace);
    SendToFile(writer, errorPlace);
    if (!CloseFile(writer->file) && errorPlace->kind == NO_ERROR) {
        RaiseFailure(errorPlace);
    }
    writer->file = NO_FILE;
}

static void OpenWriterFor(void *me, ObjectData *data, const Text *path, OpenMode mode, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(path, errorPlace)) {
        return;
    }
    KEEP_REFERENCE(keptPath, path);
    FileHandle opened = OpenFile(path, mode);
    if (opened == NO_FILE) {
        RaiseFileError(DescribeOpenFailure(path), errorPlace);
        return;
    }
    OpenWriter *writer = Quorum_Make_Text(sizeof(OpenWriter));
    writer->file = opened;
    Quorum_Store_Reference(me, &data->reference, writer);
}

void Libraries_System_FileWriter_OpenForWriteNative_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    OpenWriterFor(me, data, path, WRITE_NEW_FILE, errorPlace);
}

void Libraries_System_FileWriter_OpenForWriteAppendNative_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    OpenWriterFor(me, data, path, WRITE_AT_END, errorPlace);
}

void Libraries_System_FileWriter_WriteNative_text(void *me, ObjectData *data, Text *text, ErrorPlace *errorPlace) {
    OpenWriter *writer = GetWriter(data, errorPlace);
    if (writer != 0 && !Quorum_Is_Undefined(text, errorPlace)) {
        WriteText(writer, text, errorPlace);
    }
}

void Libraries_System_FileWriter_WriteLineNative_text(void *me, ObjectData *data, Text *text, ErrorPlace *errorPlace) {
    OpenWriter *writer = GetWriter(data, errorPlace);
    if (writer != 0 && !Quorum_Is_Undefined(text, errorPlace)) {
        WriteText(writer, text, errorPlace);
        WriteText(writer, MakeNewLine(), errorPlace);
    }
}

void Libraries_System_FileWriter_PushToDisk(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    OpenWriter *writer = GetWriter(data, errorPlace);
    if (writer != 0) {
        SendToFile(writer, errorPlace);
    }
}

void Libraries_System_FileWriter_Close(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    CloseWriter(data->reference, errorPlace);
}
