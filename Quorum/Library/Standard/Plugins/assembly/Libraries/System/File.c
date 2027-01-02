/*
    The system actions of Libraries.System.File. They find out about files and
    change them. FileReader and FileWriter read and write what's inside.

    On the web, a path is an address, and only a file's name, size and whether
    it's there can be found. The rest raises an error.
*/
#include "FileFacts.h"

ObjectData *Quorum_Get_Data_Of_Libraries_System_File(void *file);

static _Bool HasPiece(const Text *text, unsigned short piece) {
    for (int i = 0; text != 0 && i < text->size; i++) {
        if (text->pieces[i] == piece) {
            return 1;
        }
    }
    return 0;
}

/*
    Works out which file the path names. A path saved on Windows may have \
    between folders. Elsewhere, \ can also be part of a name, so the path is
    tried as it's written first. If nothing is there, each \ is read as /.
*/
static void FindPlace(FileData *file, ErrorPlace *errorPlace) {
    Quorum_Store_Reference(file, (void **) &file->path, (void *) file->givenPath);
    Quorum_Store_Reference(file, (void **) &file->folder, (void *) file->givenFolder);
    if (Quorum_Is_Undefined(file->givenPath, errorPlace)) {
        return;
    }
    Quorum_Store_Reference(file, (void **) &file->place, JoinPath(file->folder, file->path));
#ifndef _WIN32
    if ((!HasPiece(file->folder, '\\') && !HasPiece(file->path, '\\')) || GetFacts(file->place).exists) {
        return;
    }
    Quorum_Store_Reference(file, (void **) &file->path, ReplaceSeparators(file->path, '\\'));
    if (file->folder != 0) {
        Quorum_Store_Reference(file, (void **) &file->folder, ReplaceSeparators(file->folder, '\\'));
    }
    Quorum_Store_Reference(file, (void **) &file->place, JoinPath(file->folder, file->path));
#endif
}

/* ---- Paths ---- */

Text *Libraries_System_File_GetPathNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return (Text *) GetFileData(me, data)->path;
}

void Libraries_System_File_SetPathNative_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    FileData *file = GetFileData(me, data);
    Quorum_Store_Reference(file, (void **) &file->givenPath, path);
    FindPlace(file, errorPlace);
}

Text *Libraries_System_File_GetWorkingDirectoryNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return (Text *) GetFileData(me, data)->folder;
}

_Bool Libraries_System_File_SetWorkingDirectoryNative_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    FileData *file = GetFileData(me, data);
    Quorum_Store_Reference(file, (void **) &file->givenFolder, path);
    FindPlace(file, errorPlace);
    return 1;
}

/* Where the program can save its own data. */
Text *Libraries_System_File_GetStorageDirectoryNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetStartFolder();
}

Text *Libraries_System_File_GetAbsolutePathNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return MakeAbsolute(GetFileData(me, data)->place);
}

Text *Libraries_System_File_GetParentDirectoryNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Text *parent = GetParentPath(GetFileData(me, data)->place);
    return parent == 0 ? Quorum_Make_Text_Of_Size(0) : parent;
}

Text *Libraries_System_File_GetFileName(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetNamePart(GetFileData(me, data)->place);
}

/* Gives the folder that a path from a listing is in. Only a root, such as /,
   isn't in one, and that gives the root itself. */
Text *Libraries_System_File_GetWorkingDirectoryFromPath_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(path, errorPlace)) {
        return 0;
    }
    Text *place = TidyPath(path);
    KEEP_REFERENCE(keptPlace, place);
    Text *parent = GetParentPath(place);
    if (parent == 0 && GetFacts(place).isFolder) {
        return MakeAbsolute(place);
    }
    return Quorum_Is_Undefined(parent, errorPlace) ? 0 : MakeAbsolute(parent);
}

/* Gives the name at the end of a path from a listing. A root has none. */
Text *Libraries_System_File_GetPathFromPath_text(void *me, ObjectData *data, Text *path, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(path, errorPlace)) {
        return 0;
    }
    Text *place = TidyPath(path);
    KEEP_REFERENCE(keptPlace, place);
    if (GetParentPath(place) == 0 && GetFacts(place).isFolder) {
        return Quorum_Make_Text_Of_Size(0);
    }
    return GetNamePart(place);
}

Text *Libraries_System_File_GetSystemNewline(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return MakeNewLine();
}

/* ---- Finding out about a file ---- */

static FileFacts GetFactsOfFile(void *me, ObjectData *data) {
    return GetFacts(GetFileData(me, data)->place);
}

_Bool Libraries_System_File_Exists(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetFactsOfFile(me, data).exists;
}

_Bool Libraries_System_File_IsFile(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetFactsOfFile(me, data).isFile;
}

_Bool Libraries_System_File_IsDirectory(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetFactsOfFile(me, data).isFolder;
}

/* Windows keeps this with each file. Elsewhere, it's in the file's name. */
_Bool Libraries_System_File_IsHidden(void *me, ObjectData *data, ErrorPlace *errorPlace) {
#ifdef _WIN32
    return GetFactsOfFile(me, data).isHidden;
#else
    Text *name = GetNamePart(GetFileData(me, data)->place);
    return name->size > 0 && name->pieces[0] == '.';
#endif
}

double Libraries_System_File_GetFileSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    FileFacts facts = GetFactsOfFile(me, data);
    return facts.isFile ? facts.size : 0;
}

double Libraries_System_File_GetLastModifiedNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    if (CannotDoOnWeb("find when a file changed", errorPlace)) {
        return 0;
    }
    return GetFactsOfFile(me, data).changed;
}

double Libraries_System_File_GetFreeDiskSpace(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    if (CannotDoOnWeb("find disk space", errorPlace)) {
        return 0;
    }
    return GetDiskSpace(GetFileData(me, data)->place).free;
}

double Libraries_System_File_GetTotalDiskSpace(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    if (CannotDoOnWeb("find disk space", errorPlace)) {
        return 0;
    }
    return GetDiskSpace(GetFileData(me, data)->place).total;
}

/* Lists the absolute path of everything in the folder, each ending in a new
   line. */
Text *Libraries_System_File_GetDirectoryListingNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    if (CannotDoOnWeb("list a folder", errorPlace)) {
        return 0;
    }
    FileData *file = GetFileData(me, data);
    Text *prefix = MakeAbsolute(file->place);
    KEEP_REFERENCE(keptPrefix, prefix);
    if (prefix->pieces[prefix->size - 1] != SEPARATOR) {
        static const char SEPARATOR_LETTERS[] = {SEPARATOR, 0};
        prefix = AddLettersToText(prefix, SEPARATOR_LETTERS);
    }
    return ListFolder(file->place, prefix);
}

/* ---- Changing files ---- */

_Bool Libraries_System_File_Delete(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return !CannotDoOnWeb("delete files", errorPlace) && RemovePath(GetFileData(me, data)->place);
}

_Bool Libraries_System_File_CreateDirectory(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return !CannotDoOnWeb("make folders", errorPlace) && MakeFolder(GetFileData(me, data)->place);
}

_Bool Libraries_System_File_CreateDirectories(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return !CannotDoOnWeb("make folders", errorPlace) && MakeFolders(MakeAbsolute(GetFileData(me, data)->place));
}

/* If it works, this File is then the file in its new place. */
_Bool Libraries_System_File_Move_text(void *me, ObjectData *data, Text *newPath, ErrorPlace *errorPlace) {
    if (CannotDoOnWeb("move files", errorPlace) || Quorum_Is_Undefined(newPath, errorPlace)) {
        return 0;
    }
    FileData *file = GetFileData(me, data);
    Text *place = TidyPath(newPath);
    KEEP_REFERENCE(keptPlace, place);
    if (!MovePath(file->place, place)) {
        return 0;
    }
    Quorum_Store_Reference(file, (void **) &file->givenPath, newPath);
    Quorum_Store_Reference(file, (void **) &file->path, newPath);
    Quorum_Store_Reference(file, (void **) &file->place, place);
    return 1;
}

/* Copies a file, and replaces any that's already there. For a folder, it only
   makes the new folder, and File copies what's inside. */
_Bool Libraries_System_File_Copy_Libraries_System_File(void *me, ObjectData *data, void *copy, ErrorPlace *errorPlace) {
    if (CannotDoOnWeb("copy files", errorPlace) || Quorum_Is_Undefined(copy, errorPlace)) {
        return 0;
    }
    const Text *from = GetFileData(me, data)->place;
    Text *to = MakeAbsolute(GetFileData(copy, Quorum_Get_Data_Of_Libraries_System_File(copy))->place);
    KEEP_REFERENCE(keptTo, to);
    Text *absoluteFrom = MakeAbsolute(from);
    KEEP_REFERENCE(keptFrom, absoluteFrom);
    FileFacts facts = GetFacts(from);
    FileFacts copyFacts = GetFacts(to);
    if (!facts.exists) {
        return 0;
    }
    _Bool isSameFile = facts.number != 0 && facts.number == copyFacts.number && facts.disk == copyFacts.disk;
    if (isSameFile || Quorum_Compare_Text(absoluteFrom, to) == 0) {
        return 1;
    }
    /* A folder that isn't empty is never replaced. */
    if (copyFacts.isFolder && !RemovePath(to)) {
        return 0;
    }
    if (!facts.isFolder) {
        return CopyOneFile(from, &facts, to);
    }
    return (!copyFacts.isFile || RemovePath(to)) && MakeFolder(to);
}

void Libraries_System_File_SetExecutable_boolean(void *me, ObjectData *data, _Bool value, ErrorPlace *errorPlace) {
    if (!CannotDoOnWeb("set whether a file can run", errorPlace)) {
        SetCanRun(GetFileData(me, data)->place, value);
    }
}
