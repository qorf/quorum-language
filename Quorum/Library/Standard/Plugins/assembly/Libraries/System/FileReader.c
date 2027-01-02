/*
    The system actions of Libraries.System.FileReader. It reads a file from start
    to end, a part at a time, so a large file doesn't have to fit in memory.
*/
#include "FileFacts.h"

ObjectData *Quorum_Get_Data_Of_Libraries_System_File(void *file);

#define PART_SIZE 8192

/* What an object's data refers to. Without one, no file was opened yet. */
typedef struct {
    FileHandle file;
    /* The file's size when it was opened, and how much has been read. The second
       counts pieces of text, as on the bytecode target. Both are only used to
       know when the end was reached. */
    double size;
    double readSoFar;
    _Bool isAtEnd;
    /* The last line ended with \r, so a \n right after it is part of that. */
    _Bool skipsNewLine;
    /* Bytes that don't make a whole character yet. */
    int byteCount;
    /* Text that was read from the file and not given to the program yet. */
    int nextPiece;
    int pieceCount;
    Byte bytes[PART_SIZE];
    unsigned short pieces[PART_SIZE];
} OpenReader;

/* Gives the reader for an object. Returns 0 and raises an error if it never
   opened a file, or closed it. */
static OpenReader *GetReader(const ObjectData *data, ErrorPlace *errorPlace) {
    OpenReader *reader = data->reference;
    if (reader == 0 || reader->file == NO_FILE) {
        errorPlace->kind = UNDEFINED_OBJECT_ERROR;
        return 0;
    }
    return reader;
}

/* Makes sure there's text to give, if the file has any left. Returns false at
   the end, or if it raised an error. */
static _Bool FillPieces(OpenReader *reader, ErrorPlace *errorPlace) {
    while (reader->nextPiece == reader->pieceCount) {
        int count = ReadFromFile(reader->file, reader->bytes + reader->byteCount, PART_SIZE - reader->byteCount);
        if (count < 0) {
            RaiseFailure(errorPlace);
            return 0;
        }
        int total = reader->byteCount + count;
        if (total == 0) {
            return 0;
        }
        int used = DecodeBytes(reader->bytes, total, count == 0, reader->pieces, &reader->pieceCount);
        reader->nextPiece = 0;
        reader->byteCount = total - used;
        __builtin_memmove(reader->bytes, reader->bytes + used, (MemorySize) reader->byteCount);
        if (reader->skipsNewLine && reader->pieceCount > 0) {
            reader->nextPiece = reader->pieces[0] == '\n';
            reader->skipsNewLine = 0;
        }
    }
    return 1;
}

/* Moves pieces from the reader to the end of a block. */
static void TakePieces(OpenReader *reader, int count, GrowingBlock *block, void *volatile *kept) {
    AddToBlock(block, reader->pieces + reader->nextPiece, (MemorySize) count * sizeof(unsigned short), kept);
    reader->nextPiece += count;
}

/* Adds the rest of a line to a block, without what ends it. Returns false if
   the file had nothing left. */
static _Bool TakeLine(OpenReader *reader, GrowingBlock *line, void *volatile *kept, ErrorPlace *errorPlace) {
    _Bool found = 0;
    while (FillPieces(reader, errorPlace)) {
        found = 1;
        int end = reader->nextPiece;
        while (end < reader->pieceCount && reader->pieces[end] != '\n' && reader->pieces[end] != '\r') {
            end++;
        }
        TakePieces(reader, end - reader->nextPiece, line, kept);
        if (end == reader->pieceCount) {
            continue;
        }
        reader->nextPiece++;
        if (reader->pieces[end] == '\r') {
            if (reader->nextPiece == reader->pieceCount) {
                reader->skipsNewLine = 1;
            } else if (reader->pieces[reader->nextPiece] == '\n') {
                reader->nextPiece++;
            }
        }
        break;
    }
    return found;
}

static void CloseReader(OpenReader *reader) {
    if (reader != 0 && reader->file != NO_FILE) {
        CloseFile(reader->file);
        reader->file = NO_FILE;
        reader->isAtEnd = 0;
    }
}

void Libraries_System_FileReader_OpenForReadNative_Libraries_System_File(void *me, ObjectData *data, void *file, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(file, errorPlace)) {
        return;
    }
    Text *path = MakeAbsolute(GetFileData(file, Quorum_Get_Data_Of_Libraries_System_File(file))->place);
    KEEP_REFERENCE(keptPath, path);
    FileFacts facts = GetFacts(path);
    FileHandle opened = facts.isFolder ? NO_FILE : OpenFile(path, READ_FILE);
    if (opened == NO_FILE) {
        errorPlace->kind = FILE_NOT_FOUND_ERROR;
        errorPlace->message = path;
        return;
    }
    CloseReader(data->reference);
    OpenReader *reader = Quorum_Make_Text(sizeof(OpenReader));
    reader->file = opened;
    reader->size = facts.size;
    reader->isAtEnd = facts.size == 0;
    Quorum_Store_Reference(me, &data->reference, reader);
}

void Libraries_System_FileReader_Close(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    CloseReader(data->reference);
}

_Bool Libraries_System_FileReader_IsAtEndOfFile(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const OpenReader *reader = data->reference;
    return reader != 0 && reader->isAtEnd;
}

/* Reads the rest of the file. At the end, that's an empty text. */
Text *Libraries_System_FileReader_ReadNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    OpenReader *reader = data->reference;
    if (reader != 0 && reader->isAtEnd) {
        return Quorum_Make_Text_Of_Size(0);
    }
    reader = GetReader(data, errorPlace);
    if (reader == 0) {
        return 0;
    }
    GrowingBlock block = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    while (FillPieces(reader, errorPlace)) {
        TakePieces(reader, reader->pieceCount - reader->nextPiece, &block, &keptContents);
    }
    if (block.size > 0) {
        reader->isAtEnd = 1;
    }
    return MakeTextFromPieces(&block);
}

/* Reads up to a number of pieces of text, which is the same as bytes if the file
   only has plain letters. */
Text *Libraries_System_FileReader_ReadNative_integer(void *me, ObjectData *data, int count, ErrorPlace *errorPlace) {
    OpenReader *reader = data->reference;
    if (reader != 0 && reader->isAtEnd) {
        errorPlace->kind = END_OF_FILE_ERROR;
        return 0;
    }
    reader = GetReader(data, errorPlace);
    if (reader == 0) {
        return 0;
    }
    GrowingBlock block = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    int wanted = count;
    while (wanted > 0 && FillPieces(reader, errorPlace)) {
        int available = reader->pieceCount - reader->nextPiece;
        int taken = available < wanted ? available : wanted;
        TakePieces(reader, taken, &block, &keptContents);
        wanted -= taken;
    }
    if (block.size == 0 && errorPlace->kind == NO_ERROR) {
        reader->isAtEnd = 1;
        errorPlace->kind = END_OF_FILE_ERROR;
    }
    reader->readSoFar += count - wanted;
    if (reader->readSoFar >= reader->size) {
        reader->isAtEnd = 1;
    }
    return MakeTextFromPieces(&block);
}

/* Reads a line. The first time there isn't one, it's an empty text, and then
   it's an EndOfFileError. */
Text *Libraries_System_FileReader_ReadLineNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    OpenReader *reader = GetReader(data, errorPlace);
    if (reader == 0) {
        return 0;
    }
    GrowingBlock line = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    if (!TakeLine(reader, &line, &keptContents, errorPlace)) {
        if (reader->isAtEnd && errorPlace->kind == NO_ERROR) {
            errorPlace->kind = END_OF_FILE_ERROR;
        }
        reader->isAtEnd = 1;
    }
    reader->readSoFar += (double) (line.size / sizeof(unsigned short)) + NEW_LINE_SIZE;
    return MakeTextFromPieces(&line);
}

/* Reads the rest of the lines. Each ends with this platform's new line. */
Text *Libraries_System_FileReader_ReadLinesNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    OpenReader *reader = data->reference;
    if (reader != 0 && reader->isAtEnd) {
        errorPlace->kind = END_OF_FILE_ERROR;
        return 0;
    }
    reader = GetReader(data, errorPlace);
    if (reader == 0) {
        return 0;
    }
    Text *newLine = MakeNewLine();
    KEEP_REFERENCE(keptNewLine, newLine);
    GrowingBlock lines = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    while (TakeLine(reader, &lines, &keptContents, errorPlace)) {
        AddTextToBlock(&lines, newLine, &keptContents);
    }
    reader->isAtEnd = 1;
    return MakeTextFromPieces(&lines);
}

Text *Libraries_System_FileReader_GetSystemNewline(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return MakeNewLine();
}
