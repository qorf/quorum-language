/*
    The system actions of Libraries.System.FileRandomAccess. It reads and writes
    anywhere in a file. The file itself keeps the place, in bytes, so nothing is
    gathered between actions.
*/
#include "FileFacts.h"

#define PART_SIZE 8192

/* What an object's data refers to. Without one, no file was opened yet. */
typedef struct {
    FileHandle file;
    /* The file's size when it was opened. */
    double size;
    _Bool isAtEnd;
} OpenAccess;

/* Gives what an object opened. Returns 0 and raises an error if it never opened
   a file, or closed it. */
static OpenAccess *GetAccess(const ObjectData *data, ErrorPlace *errorPlace) {
    OpenAccess *access = data->reference;
    if (access == 0) {
        errorPlace->kind = UNDEFINED_OBJECT_ERROR;
    } else if (access->file == NO_FILE) {
        RaiseFileError(MakeFileText("Stream Closed"), errorPlace);
        access = 0;
    }
    return access;
}

/* Makes a text from a block that holds bytes. */
static Text *MakeTextFromBytes(const GrowingBlock *block) {
    return DecodeText(block->contents, GetBlockSize(block));
}

/* Reads up to a number of bytes into a block. */
static void TakeBytes(const OpenAccess *access, GrowingBlock *block, long long most, void *volatile *kept, ErrorPlace *errorPlace) {
    while (most > 0) {
        int wanted = most < PART_SIZE ? (int) most : PART_SIZE;
        MakeRoom(block, (MemorySize) wanted, kept);
        int count = ReadFromFile(access->file, block->contents + block->size, wanted);
        if (count < 0) {
            RaiseFailure(errorPlace);
        }
        if (count <= 0) {
            return;
        }
        block->size += (MemorySize) count;
        most -= count;
    }
}

/* Adds a line to a block, without what ends it, and leaves the file just after
   it. Returns false if the file had nothing left. */
static _Bool TakeLine(const OpenAccess *access, GrowingBlock *line, void *volatile *kept, ErrorPlace *errorPlace) {
    Byte part[PART_SIZE];
    _Bool found = 0;
    _Bool endsWithReturn = 0;
    while (1) {
        int count = ReadFromFile(access->file, part, PART_SIZE);
        if (count < 0) {
            RaiseFailure(errorPlace);
        }
        if (count <= 0) {
            return found;
        }
        found = 1;
        int end = 0;
        while (!endsWithReturn && end < count && part[end] != '\n' && part[end] != '\r') {
            end++;
        }
        if (!endsWithReturn) {
            AddToBlock(line, part, (MemorySize) end, kept);
        }
        if (end == count) {
            continue;
        }
        int next = endsWithReturn ? 0 : end + 1;
        endsWithReturn = endsWithReturn || part[end] == '\r';
        if (endsWithReturn && next == count) {
            /* A \n may still be after the \r. */
            continue;
        }
        if (endsWithReturn && part[next] == '\n') {
            next++;
        }
        /* Goes back to just after the line. */
        if (MoveInFile(access->file, next - count, FROM_HERE) < 0) {
            RaiseFailure(errorPlace);
        }
        return 1;
    }
}

void Libraries_System_FileRandomAccess_OpenForRandomAccessNative_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    if (CannotDoOnWeb("read and write anywhere in a file", errorPlace) || Quorum_Is_Undefined(path, errorPlace)) {
        return;
    }
    KEEP_REFERENCE(keptPath, path);
    FileFacts facts = GetFacts(path);
    FileHandle opened = OpenFile(path, READ_AND_WRITE);
    if (opened == NO_FILE) {
        errorPlace->kind = FILE_NOT_FOUND_ERROR;
        return;
    }
    OpenAccess *access = Quorum_Make_Text(sizeof(OpenAccess));
    access->file = opened;
    access->size = facts.size;
    Quorum_Store_Reference(me, &data->reference, access);
}

void Libraries_System_FileRandomAccess_Close(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    OpenAccess *access = data->reference;
    if (access == 0 || access->file == NO_FILE) {
        return;
    }
    if (!CloseFile(access->file)) {
        RaiseFailure(errorPlace);
    }
    access->file = NO_FILE;
}

double Libraries_System_FileRandomAccess_GetPosition(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const OpenAccess *access = GetAccess(data, errorPlace);
    if (access == 0) {
        return 0;
    }
    long long position = MoveInFile(access->file, 0, FROM_HERE);
    if (position < 0) {
        RaiseFailure(errorPlace);
    }
    return (double) position;
}

/* The last byte already counts as the end, as on the bytecode target. */
void Libraries_System_FileRandomAccess_SetPositionNative_number(void *me, ObjectData *data, double position, ErrorPlace *errorPlace) {
    OpenAccess *access = GetAccess(data, errorPlace);
    if (access == 0) {
        return;
    }
    /* A value that isn't a number goes to the start. */
    long long place = position > 0 ? (long long) position : 0;
    if (MoveInFile(access->file, place, FROM_START) < 0) {
        RaiseFailure(errorPlace);
        return;
    }
    access->isAtEnd = (double) place >= access->size - 1;
}

_Bool Libraries_System_FileRandomAccess_IsAtEndOfFile(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const OpenAccess *access = data->reference;
    return access != 0 && access->isAtEnd;
}

/* Reads the rest of the file. */
Text *Libraries_System_FileRandomAccess_ReadNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    OpenAccess *access = GetAccess(data, errorPlace);
    if (access == 0) {
        return 0;
    }
    GrowingBlock block = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    TakeBytes(access, &block, LARGEST_TEXT + 1, &keptContents, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    if (block.size == 0) {
        RaiseFileError(MakeFileText("Read() could not read any data from the file."), errorPlace);
        return 0;
    }
    access->isAtEnd = 1;
    return MakeTextFromBytes(&block);
}

Text *Libraries_System_FileRandomAccess_ReadNative_integer(void *me, ObjectData *data, int count, ErrorPlace *errorPlace) {
    OpenAccess *access = GetAccess(data, errorPlace);
    if (access == 0) {
        return 0;
    }
    if (count < 0) {
        errorPlace->kind = INVALID_LOCATION_ERROR;
        return 0;
    }
    GrowingBlock block = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    TakeBytes(access, &block, count, &keptContents, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    if (block.size == 0) {
        access->isAtEnd = 1;
        errorPlace->kind = END_OF_FILE_ERROR;
        return 0;
    }
    /* It's only the end if this read the whole file, as on the bytecode target. */
    if ((double) block.size >= access->size) {
        access->isAtEnd = 1;
    }
    return MakeTextFromBytes(&block);
}

/* Reads a line. The first time there isn't one, it's an empty text, and then
   it's an error. */
Text *Libraries_System_FileRandomAccess_ReadLineNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    OpenAccess *access = GetAccess(data, errorPlace);
    if (access == 0) {
        return 0;
    }
    GrowingBlock line = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    if (!TakeLine(access, &line, &keptContents, errorPlace)) {
        if (access->isAtEnd && errorPlace->kind == NO_ERROR) {
            RaiseFileError(0, errorPlace);
        }
        access->isAtEnd = 1;
    }
    return MakeTextFromBytes(&line);
}

/* Reads the rest of the lines. Each ends with this platform's new line. */
Text *Libraries_System_FileRandomAccess_ReadLinesNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    OpenAccess *access = data->reference;
    if (access != 0 && access->isAtEnd) {
        errorPlace->kind = END_OF_FILE_ERROR;
        return 0;
    }
    access = GetAccess(data, errorPlace);
    if (access == 0) {
        return 0;
    }
    GrowingBlock lines = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    while (TakeLine(access, &lines, &keptContents, errorPlace)) {
        AddToBlock(&lines, NEW_LINE, NEW_LINE_SIZE, &keptContents);
    }
    access->isAtEnd = 1;
    return MakeTextFromBytes(&lines);
}

static void WriteText(const OpenAccess *access, const Text *text, ErrorPlace *errorPlace) {
    const EncodedText *encoded = EncodeText(text);
    KEEP_REFERENCE(keptBytes, encoded);
    if (!WriteToFile(access->file, encoded->bytes, encoded->count)) {
        RaiseFailure(errorPlace);
    }
}

void Libraries_System_FileRandomAccess_WriteNative_text(void *me, ObjectData *data, Text *text, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(text, errorPlace)) {
        return;
    }
    const OpenAccess *access = GetAccess(data, errorPlace);
    if (access != 0) {
        WriteText(access, text, errorPlace);
    }
}

void Libraries_System_FileRandomAccess_WriteLineNative_text(void *me, ObjectData *data, Text *text, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(text, errorPlace)) {
        return;
    }
    const OpenAccess *access = GetAccess(data, errorPlace);
    if (access != 0) {
        WriteText(access, text, errorPlace);
        WriteText(access, MakeNewLine(), errorPlace);
    }
}

Text *Libraries_System_FileRandomAccess_GetSystemNewline(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return MakeNewLine();
}
