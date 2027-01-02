/*
    Works out paths, without asking the disk about them. It follows the same
    rules as the bytecode target.

    A path's root is what it starts with if it doesn't depend on the working
    folder: / on most platforms, C:\ or \\ on Windows, and an address's start,
    such as https://, on the web.
*/
#ifndef QUORUM_FILE_PATHS
#define QUORUM_FILE_PATHS

#include "OpenFile.h"

#ifdef _WIN32
#define SEPARATOR '\\'
/* C: and C:\ and \\ */
#define DRIVE_SIZE 2
#define DRIVE_ROOT_SIZE 3
#define NETWORK_ROOT_SIZE 2
unsigned int GetCurrentDirectoryW(unsigned int room, unsigned short *path);
#else
#define SEPARATOR '/'
#endif

#if defined(__wasm__)
/* Writes the folder that paths start from, such as https://quorumlanguage.com,
   and returns how many pieces it has. In Runtime.js. */
int Quorum_Get_Working_Folder(unsigned short *pieces, int room);
#elif !defined(_WIN32)
char *getcwd(char *path, MemorySize room);
#endif

/* More than any platform's longest working folder. */
#define MOST_FOLDER_PIECES 4096

static inline _Bool IsLetter(unsigned short piece) {
    return (piece >= 'a' && piece <= 'z') || (piece >= 'A' && piece <= 'Z');
}

/* Copies part of a text, from one place up to but not including another. */
static inline Text *CopyPathPart(const Text *path, int start, int end) {
    KEEP_REFERENCE(keptPath, path);
    Text *made = Quorum_Make_Text_Of_Size(end - start);
    __builtin_memcpy(made->pieces, path->pieces + start, (MemorySize) (end - start) * sizeof(unsigned short));
    return made;
}

/* Copies a path, with each of one kind of slash as this platform's separator. */
static inline Text *ReplaceSeparators(const Text *path, unsigned short other) {
    Text *made = CopyPathPart(path, 0, path->size);
    for (int i = 0; i < made->size; i++) {
        if (made->pieces[i] == other) {
            made->pieces[i] = SEPARATOR;
        }
    }
    return made;
}

/* Finds where each platform's root ends. It's 0 if the path has none. */
static inline int GetRootSize(const Text *path) {
#ifdef _WIN32
    if (path->size >= DRIVE_SIZE && IsLetter(path->pieces[0]) && path->pieces[1] == ':') {
        return path->size > DRIVE_SIZE && path->pieces[DRIVE_SIZE] == SEPARATOR ? DRIVE_ROOT_SIZE : DRIVE_SIZE;
    }
    if (path->size >= NETWORK_ROOT_SIZE && path->pieces[0] == SEPARATOR && path->pieces[1] == SEPARATOR) {
        return NETWORK_ROOT_SIZE;
    }
#endif
#ifdef __wasm__
    static const char AFTER_SCHEME[] = "://";
    const int size = sizeof(AFTER_SCHEME) - 1;
    int place = 0;
    while (place < path->size && IsLetter(path->pieces[place])) {
        place++;
    }
    if (place > 0 && place + size <= path->size && path->pieces[place] == AFTER_SCHEME[0]
        && path->pieces[place + 1] == AFTER_SCHEME[1] && path->pieces[place + 2] == AFTER_SCHEME[2]) {
        return place + size;
    }
#endif
    return path->size > 0 && path->pieces[0] == SEPARATOR ? 1 : 0;
}

/* Finds whether a path names the same place from any working folder. */
static inline _Bool IsAbsolute(const Text *path) {
    int root = GetRootSize(path);
#ifdef _WIN32
    return root == DRIVE_ROOT_SIZE || (root == NETWORK_ROOT_SIZE && path->pieces[0] == SEPARATOR);
#else
    return root > 0;
#endif
}

/* Removes separators that aren't needed: any after another one, and any at the
   end. On Windows, each / becomes a \. */
static inline Text *TidyPath(const Text *path) {
#ifdef _WIN32
    Text *made = ReplaceSeparators(path, '/');
#else
    Text *made = CopyPathPart(path, 0, path->size);
#endif
    int root = GetRootSize(made);
    int size = root;
    for (int i = root; i < made->size; i++) {
        if (made->pieces[i] != SEPARATOR || (size > 0 && made->pieces[size - 1] != SEPARATOR)) {
            made->pieces[size] = made->pieces[i];
            size++;
        }
    }
    while (size > root && made->pieces[size - 1] == SEPARATOR) {
        size--;
    }
    made->size = size;
    return made;
}

/*
    Joins a folder and a path inside it. The path is inside the folder even if it
    starts with a separator. An undefined folder is left out, and an empty one
    stands for the root.
*/
static inline Text *JoinPath(const Text *folder, const Text *path) {
    KEEP_REFERENCE(keptFolder, folder);
    Text *child = TidyPath(path);
    KEEP_REFERENCE(keptChild, child);
#ifdef __wasm__
    /* A whole address isn't inside the folder. */
    if (GetRootSize(child) > 1) {
        return child;
    }
#endif
    if (folder == 0) {
        return child;
    }
    Text *parent = TidyPath(folder);
    KEEP_REFERENCE(keptParent, parent);
    _Bool needsSeparator = parent->size == 0 || parent->pieces[parent->size - 1] != SEPARATOR;
    int skipped = 0;
    while (skipped < child->size && child->pieces[skipped] == SEPARATOR) {
        skipped++;
    }
    int added = child->size - skipped;
    if (added == 0) {
        needsSeparator = parent->size == 0;
    }
    Text *made = Quorum_Make_Text_Of_Size((long long) parent->size + needsSeparator + added);
    __builtin_memcpy(made->pieces, parent->pieces, (MemorySize) parent->size * sizeof(unsigned short));
    if (needsSeparator) {
        made->pieces[parent->size] = SEPARATOR;
    }
    __builtin_memcpy(made->pieces + parent->size + needsSeparator, child->pieces + skipped, (MemorySize) added * sizeof(unsigned short));
    return made;
}

/* Gives the folder that the program was started in. */
static inline Text *GetStartFolder(void) {
#if defined(_WIN32)
    unsigned short pieces[MOST_FOLDER_PIECES];
    int size = (int) GetCurrentDirectoryW(MOST_FOLDER_PIECES, pieces);
    if (size > MOST_FOLDER_PIECES) {
        size = 0;
    }
#elif defined(__wasm__)
    unsigned short pieces[MOST_FOLDER_PIECES];
    int size = Quorum_Get_Working_Folder(pieces, MOST_FOLDER_PIECES);
#else
    char bytes[MOST_FOLDER_PIECES];
    if (getcwd(bytes, MOST_FOLDER_PIECES) == 0) {
        return MakeFileText("/");
    }
    return DecodeText((const Byte *) bytes, (int) __builtin_strlen(bytes));
#endif
#if defined(_WIN32) || defined(__wasm__)
    Text *made = Quorum_Make_Text_Of_Size(size);
    __builtin_memcpy(made->pieces, pieces, (MemorySize) size * sizeof(unsigned short));
    return made;
#endif
}

/* Makes a tidy path absolute. It starts from the folder that the program was
   started in. */
static inline Text *MakeAbsolute(const Text *path) {
    KEEP_REFERENCE(keptPath, path);
    if (IsAbsolute(path)) {
        return CopyPathPart(path, 0, path->size);
    }
    Text *start = GetStartFolder();
    KEEP_REFERENCE(keptStart, start);
#ifdef _WIN32
    int root = GetRootSize(path);
    if (root == DRIVE_SIZE && (path->pieces[0] | ' ') != (start->pieces[0] | ' ')) {
        /* Another drive has a folder of its own, but nothing here sets it. */
        Text *drive = CopyPathPart(path, 0, root);
        KEEP_REFERENCE(keptDrive, drive);
        Text *rest = CopyPathPart(path, root, path->size);
        KEEP_REFERENCE(keptRest, rest);
        return JoinPath(AddLettersToText(drive, "\\"), rest);
    }
    if (root == DRIVE_SIZE) {
        return JoinPath(start, CopyPathPart(path, root, path->size));
    }
    if (root == 1) {
        /* It starts at the root of whichever drive the program is on. */
        return JoinPath(CopyPathPart(start, 0, GetRootSize(start)), path);
    }
#endif
    return JoinPath(start, path);
}

/* Finds where the last separator is, or -1 if there isn't one. */
static inline int FindLastSeparator(const Text *path) {
    int place = path->size - 1;
    while (place >= 0 && path->pieces[place] != SEPARATOR) {
        place--;
    }
    return place;
}

/* Gives the folder that a tidy path is in, or 0 if the path doesn't say. */
static inline Text *GetParentPath(const Text *path) {
    int root = GetRootSize(path);
    int last = FindLastSeparator(path);
    if (last >= root) {
        return CopyPathPart(path, 0, last);
    }
    return root > 0 && path->size > root ? CopyPathPart(path, 0, root) : 0;
}

/* Gives a tidy path's last part. */
static inline Text *GetNamePart(const Text *path) {
    int root = GetRootSize(path);
    int last = FindLastSeparator(path);
    return CopyPathPart(path, last < root ? root : last + 1, path->size);
}

/* ---- What a File object keeps ---- */

typedef struct {
    /* What the program set. */
    const Text *givenPath;
    const Text *givenFolder;
    /* The same, unless each \ had to become a /. */
    const Text *path;
    const Text *folder;
    /* Both, joined. */
    const Text *place;
} FileData;

/* Gives a File's data. A new File is the folder that the program started in. */
static inline FileData *GetFileData(void *file, ObjectData *data) {
    if (data->reference != 0) {
        return data->reference;
    }
    FileData *made = Quorum_Make_Searched(sizeof(FileData));
    KEEP_REFERENCE(keptMade, made);
    Text *empty = Quorum_Make_Text_Of_Size(0);
    Quorum_Store_Reference(made, (void **) &made->givenPath, empty);
    Quorum_Store_Reference(made, (void **) &made->path, empty);
    Text *folder = GetStartFolder();
    Quorum_Store_Reference(made, (void **) &made->givenFolder, folder);
    Quorum_Store_Reference(made, (void **) &made->folder, folder);
    Quorum_Store_Reference(made, (void **) &made->place, TidyPath(folder));
    Quorum_Store_Reference(file, &data->reference, made);
    return made;
}

#endif
