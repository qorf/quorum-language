/*
    The system actions of Libraries.Data.Compression.Decompresser. ZipArchiveReader
    and ZipEntryDecompressor do the work. As on the bytecode target, unpacking a
    file that can't be read does nothing.
*/
#include "../../System/WholeFile.h"
#include "Libraries/Containers/Array.h"
#include "Libraries/Data/Compression/ZipArchiveEntry.h"
#include "Libraries/Data/Compression/ZipArchiveReader.h"
#include "Libraries/Data/Compression/ZipEntryDecompressor.h"
#include "Libraries/System/File.h"

/* ---- Gzip files, from RFC 1952 ---- */

#define GZIP_FIRST_BYTE 0x1F
#define GZIP_SECOND_BYTE 0x8B
#define GZIP_DEFLATED 8
#define GZIP_METHOD_PLACE 2
#define GZIP_FLAGS_PLACE 3
#define GZIP_HEADER_SIZE 10
/* After the data: a checksum, and then the size of what was compressed. */
#define GZIP_ENDING_SIZE 8
#define GZIP_SIZE_BYTES 4
/* Each flag says that the header has one more part. */
#define GZIP_HAS_CHECKSUM 0x02
#define GZIP_HAS_EXTRA 0x04
#define GZIP_HAS_NAME 0x08
#define GZIP_HAS_COMMENT 0x10
#define GZIP_CHECKSUM_SIZE 2
#define GZIP_EXTRA_LENGTH_SIZE 2
#define BITS_IN_BYTE 8

/* Finds the place after some letters that end with a 0. */
static int SkipLetters(const Byte *bytes, int place, int end) {
    while (place < end && bytes[place] != 0) {
        place++;
    }
    return place + 1;
}

/* Finds where the compressed data starts, or -1 if this isn't a gzip file. */
static int FindGzipData(const Byte *bytes, int size) {
    int end = size - GZIP_ENDING_SIZE;
    if (end < GZIP_HEADER_SIZE || bytes[0] != GZIP_FIRST_BYTE || bytes[1] != GZIP_SECOND_BYTE || bytes[GZIP_METHOD_PLACE] != GZIP_DEFLATED) {
        return -1;
    }
    Byte flags = bytes[GZIP_FLAGS_PLACE];
    int place = GZIP_HEADER_SIZE;
    if (flags & GZIP_HAS_EXTRA) {
        if (place + GZIP_EXTRA_LENGTH_SIZE > end) {
            return -1;
        }
        place += GZIP_EXTRA_LENGTH_SIZE + (bytes[place] | bytes[place + 1] << BITS_IN_BYTE);
    }
    if (flags & GZIP_HAS_NAME) {
        place = SkipLetters(bytes, place, end);
    }
    if (flags & GZIP_HAS_COMMENT) {
        place = SkipLetters(bytes, place, end);
    }
    if (flags & GZIP_HAS_CHECKSUM) {
        place += GZIP_CHECKSUM_SIZE;
    }
    return place < end ? place : -1;
}

/* Reads the size that the file's last bytes give, lowest byte first. */
static unsigned int ReadGzipSize(const Byte *bytes, int size) {
    unsigned int found = 0;
    for (int i = 1; i <= GZIP_SIZE_BYTES; i++) {
        found = found << BITS_IN_BYTE | bytes[size - i];
    }
    return found;
}

/* Returns 0 if it can't be decompressed, or if it raised an error. */
static void *DecompressGzipBytes(void *compressed, const Text *path, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptPath, path);
    KEEP_REFERENCE(keptCompressed, compressed);
    const Bytes *held = GetBytes(compressed);
    const Byte *bytes = (const Byte *) held->items;
    int start = FindGzipData(bytes, held->size);
    if (start < 0) {
        return 0;
    }
    void *decompressor = New_Libraries_Data_Compression_ZipEntryDecompressor(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptDecompressor, decompressor);
    void *result = Call_Libraries_Data_Compression_ZipEntryDecompressor_Decompress(decompressor, compressed, start, held->size - GZIP_ENDING_SIZE - start, 0, errorPlace);
    if (errorPlace->kind != NO_ERROR || result == 0) {
        return 0;
    }
    const Bytes *made = GetBytes(result);
    if ((made == 0 ? 0 : (unsigned int) made->size) != ReadGzipSize(bytes, held->size)) {
        RaiseFileError(FillInText("I cannot read all of %. It has more than one part, or it is damaged.", path, 0, 0), errorPlace);
        return 0;
    }
    return result;
}

static void MakeParentFolders(const Text *path) {
    Text *parent = GetParentPath(path);
    if (parent != 0) {
        MakeFolders(parent);
    }
}

void Libraries_Data_Compression_Decompresser_DecompressGZip_Libraries_System_File_Libraries_System_File(void *me, ObjectData *data, void *input, void *output, ErrorPlace *errorPlace) {
    Text *path = Call_Libraries_System_File_GetAbsolutePath(input, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    KEEP_REFERENCE(keptPath, path);
    Text *outputPath = Call_Libraries_System_File_GetAbsolutePath(output, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    KEEP_REFERENCE(keptOutputPath, outputPath);
    void *compressed = ReadToByteArray(path, errorPlace);
    if (errorPlace->kind != NO_ERROR || compressed == 0) {
        return;
    }
    void *result = DecompressGzipBytes(compressed, path, errorPlace);
    if (result == 0) {
        return;
    }
    KEEP_REFERENCE(keptResult, result);
    MakeParentFolders(outputPath);
    WriteWholeFile(outputPath, result);
}

/* ---- Zip files ---- */

/* The Mac adds a folder with this name, which isn't part of what was zipped. */
#define MAC_FOLDER "__MACOSX"

static _Bool IsInMacFolder(const Text *name) {
    int size = (int) sizeof(MAC_FOLDER) - 1;
    if (name->size < size) {
        return 0;
    }
    for (int i = 0; i < size; i++) {
        if (name->pieces[i] != MAC_FOLDER[i]) {
            return 0;
        }
    }
    return 1;
}

/* Finds whether any part of an entry's name is "..". Unpacking it could write
   outside the archive's folder. */
static _Bool ClimbsOut(const Text *name) {
    int start = 0;
    for (int i = 0; i <= name->size; i++) {
        if (i < name->size && name->pieces[i] != '/' && name->pieces[i] != '\\') {
            continue;
        }
        if (i - start == 2 && name->pieces[start] == '.' && name->pieces[start + 1] == '.') {
            return 1;
        }
        start = i + 1;
    }
    return 0;
}

/* Unpacks one entry into a folder. Returns false if it couldn't. */
static _Bool UnpackEntry(void *reader, void *entry, const Text *folder, ErrorPlace *errorPlace) {
    Text *name = Call_Libraries_Data_Compression_ZipArchiveEntry_GetName(entry, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptName, name);
    if (IsInMacFolder(name) || ClimbsOut(name)) {
        return 1;
    }
    Text *path = JoinPath(folder, name);
    KEEP_REFERENCE(keptPath, path);
    _Bool isFolder = Call_Libraries_Data_Compression_ZipArchiveEntry_IsFolder(entry, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    if (isFolder) {
        MakeFolders(path);
        return 1;
    }
    void *bytes = Call_Libraries_Data_Compression_ZipArchiveReader_GetBytes_Libraries_Data_Compression_ZipArchiveEntry(reader, entry, errorPlace);
    if (errorPlace->kind != NO_ERROR || bytes == 0) {
        return 0;
    }
    KEEP_REFERENCE(keptBytes, bytes);
    MakeParentFolders(path);
    WriteWholeFile(path, bytes);
    return 1;
}

void Libraries_Data_Compression_Decompresser_DecompressZip_Libraries_System_File(void *me, ObjectData *data, void *input, ErrorPlace *errorPlace) {
    if (CannotDoOnWeb("unpack archives", errorPlace)) {
        return;
    }
    Text *path = Call_Libraries_System_File_GetAbsolutePath(input, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    Text *folder = GetParentPath(path);
    KEEP_REFERENCE(keptFolder, folder);
    void *reader = New_Libraries_Data_Compression_ZipArchiveReader(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    KEEP_REFERENCE(keptReader, reader);
    _Bool isRead = Call_Libraries_Data_Compression_ZipArchiveReader_Read_Libraries_System_File(reader, input, errorPlace);
    if (errorPlace->kind != NO_ERROR || !isRead) {
        return;
    }
    void *entries = Call_Libraries_Data_Compression_ZipArchiveReader_GetEntries(reader, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return;
    }
    KEEP_REFERENCE(keptEntries, entries);
    int count = Call_Libraries_Containers_Array_GetSize(entries, errorPlace);
    for (int i = 0; i < count && errorPlace->kind == NO_ERROR; i++) {
        GenericValue entry = {{0}, 0};
        Call_Libraries_Containers_Array_Get(entries, i, &entry, errorPlace);
        if (errorPlace->kind != NO_ERROR || !UnpackEntry(reader, entry.reference, folder, errorPlace)) {
            return;
        }
    }
}

/* Reads an archive's list of entries. Returns 0 if it raised an error. */
static void *OpenArchive(void *input, const Text *path, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptPath, path);
    if (!GetFacts(path).isFile) {
        errorPlace->kind = FILE_NOT_FOUND_ERROR;
        errorPlace->message = (Text *) path;
        return 0;
    }
    void *reader = New_Libraries_Data_Compression_ZipArchiveReader(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptReader, reader);
    _Bool isRead = Call_Libraries_Data_Compression_ZipArchiveReader_Read_Libraries_System_File(reader, input, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    if (!isRead) {
        Text *problem = Call_Libraries_Data_Compression_ZipArchiveReader_GetProblem(reader, errorPlace);
        if (errorPlace->kind == NO_ERROR) {
            RaiseFileError(FillInText("% is not a ZIP archive (%).", path, problem, 0), errorPlace);
        }
        return 0;
    }
    return reader;
}

/* Finds whether an open archive has a file with a name. Folders don't count. */
static _Bool HasFileEntry(void *reader, Text *name, ErrorPlace *errorPlace) {
    _Bool isFolder = name->size > 0 && name->pieces[name->size - 1] == '/';
    return !isFolder && Call_Libraries_Data_Compression_ZipArchiveReader_HasEntry(reader, name, errorPlace);
}

_Bool Libraries_Data_Compression_Decompresser_HasZipEntry_Libraries_System_File_text(void *me, ObjectData *data, void *input, Text *entryName, ErrorPlace *errorPlace) {
    Text *path = Call_Libraries_System_File_GetAbsolutePath(input, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    void *reader = OpenArchive(input, path, errorPlace);
    if (reader == 0 || Quorum_Is_Undefined(entryName, errorPlace)) {
        return 0;
    }
    KEEP_REFERENCE(keptReader, reader);
    return HasFileEntry(reader, entryName, errorPlace);
}

Text *Libraries_Data_Compression_Decompresser_ReadZipEntry_Libraries_System_File_text(void *me, ObjectData *data, void *input, Text *entryName, ErrorPlace *errorPlace) {
    Text *path = Call_Libraries_System_File_GetAbsolutePath(input, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptPath, path);
    void *reader = OpenArchive(input, path, errorPlace);
    if (reader == 0 || Quorum_Is_Undefined(entryName, errorPlace)) {
        return 0;
    }
    KEEP_REFERENCE(keptReader, reader);
    _Bool isThere = HasFileEntry(reader, entryName, errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    if (!isThere) {
        RaiseFileError(FillInText("% has no entry named %.", path, entryName, 0), errorPlace);
        return 0;
    }
    Text *found = Call_Libraries_Data_Compression_ZipArchiveReader_GetText(reader, entryName, errorPlace);
    if (errorPlace->kind != NO_ERROR || found != 0) {
        return found;
    }
    Text *problem = Call_Libraries_Data_Compression_ZipArchiveReader_GetProblem(reader, errorPlace);
    if (errorPlace->kind == NO_ERROR) {
        RaiseFileError(FillInText("Could not read % from %: %", entryName, path, problem), errorPlace);
    }
    return 0;
}
