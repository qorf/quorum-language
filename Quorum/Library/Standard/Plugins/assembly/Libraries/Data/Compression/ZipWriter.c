/*
    The system actions of Libraries.Data.Compression.ZipWriter. ZipArchiveWriter
    holds the archive in memory, and Close writes it to the file.
*/
#include "../../System/WholeFile.h"
#include "Libraries/Data/Compression/ZipArchiveWriter.h"
#include "Libraries/Data/Formats/Images/PortableNetworkGraphicsEncoder.h"
#include "Libraries/Security/CryptographicHash.h"

#define BYTES_IN_PIXEL 4
#define LARGEST_COLOR 255
/* A little past the last piece, so that it isn't cut in half. */
#define EXTRA_START_BYTES 4

/* An entry that was added, and the one before it. */
typedef struct AddedEntry {
    struct AddedEntry *previous;
    const Text *name;
    /* What AddCopy copies, or 0 if AddFile added it. */
    void *bytes;
} AddedEntry;

/* What an object's data refers to. */
typedef struct {
    /* The ZipArchiveWriter, or 0 if no archive is open. */
    void *archive;
    const Text *path;
    FileHandle file;
    AddedEntry *lastEntry;
    /* The image's ByteArray, or 0 before BeginImage. */
    void *pixels;
    int width;
    int height;
} ZipData;

static ZipData *GetZipData(void *me, ObjectData *data) {
    if (data->reference == 0) {
        ZipData *made = Quorum_Make_Searched(sizeof(ZipData));
        KEEP_REFERENCE(keptMade, made);
        Quorum_Store_Reference(made, (void **) &made->path, Quorum_Make_Text_Of_Size(0));
        Quorum_Store_Reference(me, &data->reference, made);
    }
    return data->reference;
}

/* Raises an error, with a text in place of each % in the message. */
static void RaiseZipError(const char *message, const Text *first, const Text *second, const Text *third, ErrorPlace *errorPlace) {
    RaiseFileError(FillInText(message, first, second, third), errorPlace);
}

/* ---- Opening and closing ---- */

void Libraries_Data_Compression_ZipWriter_Close(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    ZipData *zip = GetZipData(me, data);
    void *archive = zip->archive;
    KEEP_REFERENCE(keptArchive, archive);
    Quorum_Store_Reference(zip, (void **) &zip->lastEntry, 0);
    Quorum_Store_Reference(zip, &zip->archive, 0);
    if (archive == 0) {
        return;
    }
    void *made = Call_Libraries_Data_Compression_ZipArchiveWriter_GetBytes(archive, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        CloseFile(zip->file);
        return;
    }
    KEEP_REFERENCE(keptBytes, made);
    const Bytes *bytes = GetBytes(made);
    Text *reason = WriteToFile(zip->file, bytes->items, bytes->size) ? 0 : DescribeFailure();
    KEEP_REFERENCE(keptReason, reason);
    if (!CloseFile(zip->file) && reason == 0) {
        reason = DescribeFailure();
    }
    if (reason != 0) {
        RaiseZipError("ZipWriter: could not finish %: %", zip->path, reason, 0, errorPlace);
    }
}

void Libraries_Data_Compression_ZipWriter_Open_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    Libraries_Data_Compression_ZipWriter_Close(me, data, errorPlace);
    if (errorPlace->kind != NO_ERROR || Quorum_Is_Undefined(path, errorPlace)) {
        return;
    }
    ZipData *zip = GetZipData(me, data);
    Text *place = MakeAbsolute(TidyPath(path));
    KEEP_REFERENCE(keptPlace, place);
#ifndef __wasm__
    /* The web has no folders. */
    Text *folder = GetParentPath(place);
    KEEP_REFERENCE(keptFolder, folder);
    if (folder != 0 && !GetFacts(folder).isFolder && !MakeFolders(folder)) {
        RaiseZipError("ZipWriter: could not create the folder %", folder, 0, 0, errorPlace);
        return;
    }
#endif
    void *archive = New_Libraries_Data_Compression_ZipArchiveWriter(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    KEEP_REFERENCE(keptArchive, archive);
    FileHandle file = OpenFile(place, WRITE_NEW_FILE);
    if (file == NO_FILE) {
        RaiseZipError("ZipWriter: could not create %: %", place, DescribeOpenFailure(place), 0, errorPlace);
        return;
    }
    zip->file = file;
    Quorum_Store_Reference(zip, (void **) &zip->path, place);
    Quorum_Store_Reference(zip, &zip->archive, archive);
}

/* ---- Adding entries ---- */

static const AddedEntry *FindEntry(const ZipData *zip, const Text *name) {
    const AddedEntry *entry = zip->lastEntry;
    while (entry != 0 && Quorum_Compare_Text(entry->name, name) != 0) {
        entry = entry->previous;
    }
    return entry;
}

/* Finds whether an entry can be added. Raises an error if it can't. */
static _Bool CanAdd(const ZipData *zip, const Text *name, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(name, errorPlace)) {
        return 0;
    }
    if (zip->archive == 0) {
        RaiseZipError("ZipWriter: % was added before Open was called", name, 0, 0, errorPlace);
        return 0;
    }
    if (FindEntry(zip, name) != 0) {
        RaiseZipError("ZipWriter: % already has an entry named %", zip->path, name, 0, errorPlace);
        return 0;
    }
    return 1;
}

/* Adds an entry. Nothing may change its bytes afterward. */
static void AddEntry(ZipData *zip, Text *name, void *bytes, _Bool canCopy, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptName, name);
    KEEP_REFERENCE(keptBytes, bytes);
    if (!CanAdd(zip, name, errorPlace)) {
        return;
    }
    Call_Libraries_Data_Compression_ZipArchiveWriter_AddBytes(zip->archive, name, bytes, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    AddedEntry *added = Quorum_Make_Searched(sizeof(AddedEntry));
    Quorum_Store_Reference(added, (void **) &added->name, name);
    Quorum_Store_Reference(added, &added->bytes, canCopy ? bytes : 0);
    Quorum_Store_Reference(added, (void **) &added->previous, zip->lastEntry);
    Quorum_Store_Reference(zip, (void **) &zip->lastEntry, added);
}

/* Adds an entry that holds a text in UTF-8. */
static void AddTextEntry(ZipData *zip, Text *name, const Text *content, _Bool canCopy, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptName, name);
    void *bytes = EncodeToByteArray(content, errorPlace);
    if (errorPlace->kind == NO_ERROR) {
        AddEntry(zip, name, bytes, canCopy, errorPlace);
    }
}

/* Adds an entry that holds the MD5 checksum of a text in UTF-8. */
static void AddChecksumEntry(ZipData *zip, Text *name, const Text *content, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptName, name);
    void *bytes = EncodeToByteArray(content, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    KEEP_REFERENCE(keptBytes, bytes);
    void *hasher = New_Libraries_Security_CryptographicHash(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    KEEP_REFERENCE(keptHasher, hasher);
    void *hash = Call_Libraries_Security_CryptographicHash_MessageDigest5(hasher, bytes, errorPlace);
    if (errorPlace->kind == NO_ERROR) {
        AddTextEntry(zip, name, WriteHexadecimal(hash, CAPITAL_HEXADECIMAL_DIGITS), 1, errorPlace);
    }
}

void Libraries_Data_Compression_ZipWriter_AddText_text_text(void *me, ObjectData *data, Text *entryName, Text *content, ErrorPlace *errorPlace) {
    if (!Quorum_Is_Undefined(content, errorPlace)) {
        AddTextEntry(GetZipData(me, data), entryName, content, 1, errorPlace);
    }
}

void Libraries_Data_Compression_ZipWriter_AddBytes_text_Libraries_Containers_ByteArray(void *me, ObjectData *data, Text *entryName, void *array, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(entryName, errorPlace)) {
        return;
    }
    KEEP_REFERENCE(keptName, entryName);
    if (array == 0) {
        RaiseZipError("ZipWriter: AddBytes(%) was given an undefined ByteArray", entryName, 0, 0, errorPlace);
        return;
    }
    const Bytes *bytes = GetBytes(array);
    void *copy = bytes == 0 ? MakeZeroedByteArray(0, errorPlace) : CopyToByteArray(bytes->items, bytes->size, errorPlace);
    if (errorPlace->kind == NO_ERROR) {
        AddEntry(GetZipData(me, data), entryName, copy, 1, errorPlace);
    }
}

void Libraries_Data_Compression_ZipWriter_AddCopy_text_text(void *me, ObjectData *data, Text *entryName, Text *existingName, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(entryName, errorPlace) || Quorum_Is_Undefined(existingName, errorPlace)) {
        return;
    }
    ZipData *zip = GetZipData(me, data);
    const AddedEntry *existing = FindEntry(zip, existingName);
    if (existing == 0) {
        RaiseZipError("ZipWriter: AddCopy(%) needs %, which has not been added to % yet", entryName, existingName, zip->path, errorPlace);
    } else if (existing->bytes == 0) {
        RaiseZipError("ZipWriter: AddCopy(%) can't copy % in %: it was added with AddFile, so its bytes aren't kept", entryName, existingName, zip->path, errorPlace);
    } else {
        AddEntry(zip, entryName, existing->bytes, 1, errorPlace);
    }
}

void Libraries_Data_Compression_ZipWriter_AddMd5_text_text(void *me, ObjectData *data, Text *entryName, Text *content, ErrorPlace *errorPlace) {
    if (!Quorum_Is_Undefined(content, errorPlace)) {
        AddChecksumEntry(GetZipData(me, data), entryName, content, errorPlace);
    }
}

/* ---- Images ---- */

void Libraries_Data_Compression_ZipWriter_BeginImage_integer_integer(void *me, ObjectData *data, int width, int height, ErrorPlace *errorPlace) {
    ZipData *zip = GetZipData(me, data);
    width = width < 1 ? 1 : width;
    height = height < 1 ? 1 : height;
    if ((long long) width * height > LARGEST_TEXT / BYTES_IN_PIXEL) {
        RaiseFileError(MakeFileText("ZipWriter: the image is too large"), errorPlace);
        return;
    }
    void *pixels = MakeZeroedByteArray(width * height * BYTES_IN_PIXEL, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    Quorum_Store_Reference(zip, &zip->pixels, pixels);
    zip->width = width;
    zip->height = height;
}

static signed char LimitColor(int value) {
    return (signed char) (value < 0 ? 0 : value > LARGEST_COLOR ? LARGEST_COLOR : value);
}

void Libraries_Data_Compression_ZipWriter_SetPixel_integer_integer_integer_integer_integer_integer(void *me, ObjectData *data, int x, int y, int red, int green, int blue, int alpha, ErrorPlace *errorPlace) {
    ZipData *zip = GetZipData(me, data);
    if (zip->pixels == 0 || x < 0 || y < 0 || x >= zip->width || y >= zip->height) {
        return;
    }
    signed char *pixel = GetBytes(zip->pixels)->items + ((MemorySize) y * zip->width + x) * BYTES_IN_PIXEL;
    pixel[0] = LimitColor(red);
    pixel[1] = LimitColor(green);
    pixel[2] = LimitColor(blue);
    pixel[3] = LimitColor(alpha);
}

void Libraries_Data_Compression_ZipWriter_AddImage_text(void *me, ObjectData *data, Text *entryName, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(entryName, errorPlace)) {
        return;
    }
    KEEP_REFERENCE(keptName, entryName);
    ZipData *zip = GetZipData(me, data);
    if (zip->pixels == 0) {
        RaiseZipError("ZipWriter: AddImage(%) was called before BeginImage", entryName, 0, 0, errorPlace);
        return;
    }
    void *encoder = New_Libraries_Data_Formats_Images_PortableNetworkGraphicsEncoder(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    KEEP_REFERENCE(keptEncoder, encoder);
    void *picture = Call_Libraries_Data_Formats_Images_PortableNetworkGraphicsEncoder_Encode(encoder, zip->width, zip->height, zip->pixels, 1, errorPlace);
    if (errorPlace->kind == NO_ERROR) {
        AddEntry(zip, entryName, picture, 1, errorPlace);
    }
}

/* ---- Text files ---- */

/* Reads a text file, up to a number of bytes. Returns 0 if it couldn't. */
static Text *ReadTextFile(const Text *path, long long most) {
    GrowingBlock block = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    return ReadFileBytes(path, most, &block, &keptContents) ? DecodeText(block.contents, GetBlockSize(&block)) : 0;
}

static void RaiseRangeError(const char *message, int first, int end, const Text *last, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptLast, last);
    Text *firstText = Quorum_Integer_To_Text(first);
    KEEP_REFERENCE(keptFirst, firstText);
    RaiseZipError(message, firstText, Quorum_Integer_To_Text(end), last, errorPlace);
}

/* Reads a text file, with the characters from first up to end replaced. Returns
   0 if it raised an error. */
static Text *ReadReplacedText(const ZipData *zip, const Text *name, const Text *path, int first, int end, const Text *replacement, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptName, name);
    KEEP_REFERENCE(keptReplacement, replacement);
    if (!CanAdd(zip, name, errorPlace) || Quorum_Is_Undefined(path, errorPlace) || Quorum_Is_Undefined(replacement, errorPlace)) {
        return 0;
    }
    Text *place = MakeAbsolute(TidyPath(path));
    KEEP_REFERENCE(keptPlace, place);
    if (!GetFacts(place).isFile) {
        RaiseZipError("ZipWriter: % needs the file %, which does not exist", name, place, 0, errorPlace);
        return 0;
    }
    if (first < 0 || end < first) {
        RaiseRangeError("ZipWriter: can't replace characters % to % of %", first, end, place, errorPlace);
        return 0;
    }
    Text *text = ReadTextFile(place, WHOLE_FILE);
    if (text == 0) {
        RaiseZipError("ZipWriter: could not read % for %", place, name, 0, errorPlace);
        return 0;
    }
    KEEP_REFERENCE(keptText, text);
    if (end > text->size) {
        RaiseRangeError("ZipWriter: can't replace characters % to %: the text has only %", first, end, Quorum_Integer_To_Text(text->size), errorPlace);
        return 0;
    }
    Text *start = Quorum_Join_Text(CopyPathPart(text, 0, first), replacement);
    KEEP_REFERENCE(keptStart, start);
    return Quorum_Join_Text(start, CopyPathPart(text, end, text->size));
}

void Libraries_Data_Compression_ZipWriter_AddFile_text_text_integer_integer_text(void *me, ObjectData *data, Text *entryName, Text *path, int first, int end, Text *replacement, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptName, entryName);
    ZipData *zip = GetZipData(me, data);
    Text *content = ReadReplacedText(zip, entryName, path, first, end, replacement, errorPlace);
    if (content != 0) {
        AddTextEntry(zip, entryName, content, 0, errorPlace);
    }
}

void Libraries_Data_Compression_ZipWriter_AddMd5OfFile_text_text_integer_integer_text(void *me, ObjectData *data, Text *entryName, Text *path, int first, int end, Text *replacement, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptName, entryName);
    ZipData *zip = GetZipData(me, data);
    Text *content = ReadReplacedText(zip, entryName, path, first, end, replacement, errorPlace);
    if (content != 0) {
        AddChecksumEntry(zip, entryName, content, errorPlace);
    }
}

Text *Libraries_Data_Compression_ZipWriter_ReadStart_text_integer(void *me, ObjectData *data, Text *path, int count, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(path, errorPlace)) {
        return 0;
    }
    Text *place = MakeAbsolute(TidyPath(path));
    KEEP_REFERENCE(keptPlace, place);
    if (!GetFacts(place).isFile) {
        RaiseZipError("ZipWriter: ReadStart needs the file %, which does not exist", place, 0, 0, errorPlace);
        return 0;
    }
    count = count < 0 ? 0 : count;
    long long most = (long long) count * MOST_BYTES_IN_PIECE + EXTRA_START_BYTES;
    Text *text = ReadTextFile(place, most > WHOLE_FILE ? WHOLE_FILE : most);
    if (text == 0) {
        RaiseZipError("ZipWriter: could not read %", place, 0, 0, errorPlace);
        return 0;
    }
    return CopyPathPart(text, 0, count < text->size ? count : text->size);
}
