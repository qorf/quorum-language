/*
    Finds out about files and folders, and changes them, on each platform. File
    and the readers use this. A function that changes something returns whether
    it worked.
*/
#ifndef QUORUM_FILE_FACTS
#define QUORUM_FILE_FACTS

#include "FilePaths.h"
#include "GrowingBlock.h"

/* What the platform says about a path. It's all 0 if nothing is there. */
typedef struct {
    _Bool exists;
    /* A file can also be neither, such as a device. */
    _Bool isFile;
    _Bool isFolder;
    _Bool isHidden;
    double size;
    /* When it last changed, in milliseconds from the start of 1970 in UTC. */
    double changed;
    unsigned int permissions;
    /* Together, these are different for every file. Windows leaves them 0. */
    unsigned long long disk;
    unsigned long long number;
} FileFacts;

/* How many bytes a disk has in all, and how many are free. */
typedef struct {
    double total;
    double free;
} DiskSpace;

/* Adds a name in a folder to a list, with the folder before it and a new line
   after it. */
static inline void AddToListing(GrowingBlock *listing, const Text *prefix, const Text *name, void *volatile *kept) {
    KEEP_REFERENCE(keptName, name);
    AddTextToBlock(listing, prefix, kept);
    AddTextToBlock(listing, name, kept);
    AddTextToBlock(listing, MakeNewLine(), kept);
}

#if defined(_WIN32)

typedef struct {
    unsigned int low;
    unsigned int high;
} WindowsTime;
typedef struct {
    unsigned int attributes;
    WindowsTime created, used, changed;
    unsigned int sizeHigh, sizeLow;
} WindowsFacts;
typedef struct {
    WindowsFacts facts;
    unsigned int unused[2];
    unsigned short name[260];
    unsigned short shortName[14];
} WindowsListing;
int GetFileAttributesExW(const unsigned short *path, int level, WindowsFacts *facts);
WindowsHandle FindFirstFileW(const unsigned short *pattern, WindowsListing *listing);
int FindNextFileW(WindowsHandle search, WindowsListing *listing);
int FindClose(WindowsHandle search);
int GetVolumePathNameW(const unsigned short *path, unsigned short *volume, unsigned int room);
int GetDiskFreeSpaceExW(const unsigned short *folder, unsigned long long *available, unsigned long long *total, unsigned long long *free);
int CreateDirectoryW(const unsigned short *path, void *security);
int RemoveDirectoryW(const unsigned short *path);
int DeleteFileW(const unsigned short *path);
int MoveFileExW(const unsigned short *from, const unsigned short *to, unsigned int flags);
int CopyFileW(const unsigned short *from, const unsigned short *to, int keepsExisting);

#define WINDOWS_HIDDEN 0x2u
#define WINDOWS_FOLDER 0x10u
#define WINDOWS_MOVE_TO_OTHER_DISK 0x2u
/* Windows counts a time in tenths of a microsecond, from the start of 1601. */
#define WINDOWS_UNITS_IN_MILLISECOND 10000
#define MILLISECONDS_FROM_1601_TO_1970 11644473600000LL
#define HIGH_HALF 4294967296.0

static inline FileFacts GetFacts(const Text *path) {
    FileFacts facts = {0};
    WindowsFacts found;
    if (!GetFileAttributesExW(MakePlatformPath(path), 0, &found)) {
        return facts;
    }
    unsigned long long time = (unsigned long long) found.changed.high << 32 | found.changed.low;
    facts.exists = 1;
    facts.isFolder = (found.attributes & WINDOWS_FOLDER) != 0;
    facts.isFile = !facts.isFolder;
    facts.isHidden = (found.attributes & WINDOWS_HIDDEN) != 0;
    facts.size = found.sizeHigh * HIGH_HALF + found.sizeLow;
    facts.changed = (double) ((long long) (time / WINDOWS_UNITS_IN_MILLISECOND) - MILLISECONDS_FROM_1601_TO_1970);
    return facts;
}

static inline DiskSpace GetDiskSpace(const Text *path) {
    DiskSpace space = {0, 0};
    unsigned short volume[MOST_FOLDER_PIECES];
    unsigned long long available, total, free;
    if (GetVolumePathNameW(MakePlatformPath(path), volume, MOST_FOLDER_PIECES)
        && GetDiskFreeSpaceExW(volume, &available, &total, &free)) {
        space.total = (double) total;
        space.free = (double) free;
    }
    return space;
}

static inline Text *ListFolder(const Text *folder, const Text *prefix) {
    KEEP_REFERENCE(keptPrefix, prefix);
    GrowingBlock listing = {0, 0, 0};
    KEEP_REFERENCE(keptListing, 0);
    WindowsListing found;
    WindowsHandle search = FindFirstFileW(MakePlatformPath(AddLettersToText(folder, "\\*")), &found);
    if ((FileHandle) search == NO_FILE) {
        return Quorum_Make_Text_Of_Size(0);
    }
    do {
        int size = 0;
        while (found.name[size] != 0) {
            size++;
        }
        /* Every folder lists itself as . and the one it's in as .. */
        if (found.name[0] == '.' && (size == 1 || (size == 2 && found.name[1] == '.'))) {
            continue;
        }
        Text *name = Quorum_Make_Text_Of_Size(size);
        __builtin_memcpy(name->pieces, found.name, (MemorySize) size * sizeof(unsigned short));
        AddToListing(&listing, prefix, name, &keptListing);
    } while (FindNextFileW(search, &found));
    FindClose(search);
    return MakeTextFromPieces(&listing);
}

static inline _Bool MakeFolder(const Text *path) {
    return CreateDirectoryW(MakePlatformPath(path), 0) != 0;
}

static inline _Bool RemovePath(const Text *path) {
    FileFacts facts = GetFacts(path);
    const unsigned short *platformPath = MakePlatformPath(path);
    return (facts.isFolder ? RemoveDirectoryW(platformPath) : DeleteFileW(platformPath)) != 0;
}

static inline _Bool MovePath(const Text *from, const Text *to) {
    KEEP_REFERENCE(keptTo, to);
    const unsigned short *platformFrom = MakePlatformPath(from);
    KEEP_REFERENCE(keptFrom, platformFrom);
    return MoveFileExW(platformFrom, MakePlatformPath(to), WINDOWS_MOVE_TO_OTHER_DISK) != 0;
}

/* Replaces any file that's already there. */
static inline _Bool CopyOneFile(const Text *from, const FileFacts *facts, const Text *to) {
    (void) facts;
    KEEP_REFERENCE(keptTo, to);
    const unsigned short *platformFrom = MakePlatformPath(from);
    KEEP_REFERENCE(keptFrom, platformFrom);
    return CopyFileW(platformFrom, MakePlatformPath(to), 0) != 0;
}

/* Windows decides what it can run from a file's name instead. */
static inline void SetCanRun(const Text *path, _Bool canRun) {
    (void) path;
    (void) canRun;
}

#elif defined(__wasm__)

/* Gives a file's size in bytes, or -1 if it isn't there. In Runtime.js. */
double Quorum_Get_File_Size(const Text *path);

static inline FileFacts GetFacts(const Text *path) {
    FileFacts facts = {0};
    double size = Quorum_Get_File_Size(path);
    if (size >= 0) {
        facts.exists = 1;
        facts.isFile = 1;
        facts.size = size;
    }
    return facts;
}

/* The web can't do the rest. File raises an error before it needs them. */
static inline DiskSpace GetDiskSpace(const Text *path) {
    DiskSpace space = {0, 0};
    return space;
}

static inline Text *ListFolder(const Text *folder, const Text *prefix) {
    return Quorum_Make_Text_Of_Size(0);
}

static inline _Bool MakeFolder(const Text *path) {
    return 0;
}

static inline _Bool RemovePath(const Text *path) {
    return 0;
}

static inline _Bool MovePath(const Text *from, const Text *to) {
    return 0;
}

static inline _Bool CopyOneFile(const Text *from, const FileFacts *facts, const Text *to) {
    return 0;
}

static inline void SetCanRun(const Text *path, _Bool canRun) {
}

#else

typedef struct {
    long seconds;
    long nanoseconds;
} FileTime;

/* What the platform's "struct stat", "struct dirent", and "struct statfs" or
   "struct statvfs" hold. Each has more room at the end, in case a newer platform
   adds to it. */
#define ROOM_TO_GROW 32
#ifdef __APPLE__
typedef struct {
    int device;
    unsigned short mode, links;
    unsigned long long number;
    unsigned int user, group;
    int specialDevice;
    FileTime used, changed, statusChanged, created;
    long long size;
    long long room[ROOM_TO_GROW];
} PlatformFacts;
typedef struct {
    unsigned long long number, place;
    unsigned short size, nameSize;
    Byte kind;
    char name[1024];
} FolderEntry;
typedef struct {
    unsigned int blockSize;
    int bestSize;
    unsigned long long total, free;
    /* It also holds two paths of 1,024 bytes each. */
    char rest[4096];
} PlatformDisk;
int statfs(const char *path, PlatformDisk *disk);
#define GET_DISK statfs
#else
#ifdef __x86_64__
typedef struct {
    unsigned long long device, number, links;
    unsigned int mode, user, group, unused;
    unsigned long long specialDevice;
    long long size, blockSize, blocks;
    FileTime used, changed, statusChanged;
    long long room[ROOM_TO_GROW];
} PlatformFacts;
#else
typedef struct {
    unsigned long long device, number;
    unsigned int mode, links, user, group;
    unsigned long long specialDevice, unused;
    long long size;
    int blockSize, unusedToo;
    long long blocks;
    FileTime used, changed, statusChanged;
    long long room[ROOM_TO_GROW];
} PlatformFacts;
#endif
typedef struct {
    unsigned long long number;
    long long place;
    unsigned short size;
    Byte kind;
    char name[256];
} FolderEntry;
typedef struct {
    unsigned long bestSize, blockSize, total, free;
    unsigned long rest[ROOM_TO_GROW];
} PlatformDisk;
int statvfs(const char *path, PlatformDisk *disk);
#define GET_DISK statvfs
#endif
typedef struct OpenFolder OpenFolder;

int stat(const char *path, PlatformFacts *facts);
int chmod(const char *path, unsigned int permissions);
int mkdir(const char *path, unsigned int permissions);
int remove(const char *path);
int rename(const char *from, const char *to);
OpenFolder *opendir(const char *path);
FolderEntry *readdir(OpenFolder *folder);
int closedir(OpenFolder *folder);

/* A mode is the kind of file, and then who can do what with it. */
#define KIND_BITS 0170000
#define FILE_KIND 0100000
#define FOLDER_KIND 0040000
#define PERMISSION_BITS 07777
#define OWNER_CAN_RUN 0100
/* Apart from what the user's own settings take away. */
#define NEW_FOLDER_PERMISSIONS 0777
#define MILLISECONDS_IN_SECOND 1000
#define NANOSECONDS_IN_MILLISECOND 1000000
#define COPY_PART_SIZE 65536

static inline FileFacts GetFacts(const Text *path) {
    FileFacts facts = {0};
    PlatformFacts found;
    if (stat(MakePlatformPath(path), &found) != 0) {
        return facts;
    }
    facts.exists = 1;
    facts.isFile = (found.mode & KIND_BITS) == FILE_KIND;
    facts.isFolder = (found.mode & KIND_BITS) == FOLDER_KIND;
    facts.size = (double) found.size;
    facts.changed = (double) (found.changed.seconds * MILLISECONDS_IN_SECOND + found.changed.nanoseconds / NANOSECONDS_IN_MILLISECOND);
    facts.permissions = found.mode & PERMISSION_BITS;
    facts.disk = (unsigned long long) found.device;
    facts.number = found.number;
    return facts;
}

static inline DiskSpace GetDiskSpace(const Text *path) {
    DiskSpace space = {0, 0};
    PlatformDisk disk;
    if (GET_DISK(MakePlatformPath(path), &disk) == 0) {
        space.total = (double) disk.total * disk.blockSize;
        space.free = (double) disk.free * disk.blockSize;
    }
    return space;
}

/* Lists everything in a folder, in the platform's own order. Each line has the
   prefix and then a name. */
static inline Text *ListFolder(const Text *folder, const Text *prefix) {
    KEEP_REFERENCE(keptPrefix, prefix);
    GrowingBlock listing = {0, 0, 0};
    KEEP_REFERENCE(keptListing, 0);
    OpenFolder *opened = opendir(MakePlatformPath(folder));
    if (opened == 0) {
        return Quorum_Make_Text_Of_Size(0);
    }
    FolderEntry *entry = readdir(opened);
    while (entry != 0) {
        /* Every folder lists itself as . and the one it's in as .. */
        const char *name = entry->name;
        if (__builtin_strcmp(name, ".") != 0 && __builtin_strcmp(name, "..") != 0) {
            AddToListing(&listing, prefix, DecodeText((const Byte *) name, (int) __builtin_strlen(name)), &keptListing);
        }
        entry = readdir(opened);
    }
    closedir(opened);
    return MakeTextFromPieces(&listing);
}

static inline _Bool MakeFolder(const Text *path) {
    return mkdir(MakePlatformPath(path), NEW_FOLDER_PERMISSIONS) == 0;
}

/* Removes a file, or a folder with nothing in it. */
static inline _Bool RemovePath(const Text *path) {
    return remove(MakePlatformPath(path)) == 0;
}

static inline _Bool MovePath(const Text *from, const Text *to) {
    KEEP_REFERENCE(keptTo, to);
    const char *platformFrom = MakePlatformPath(from);
    KEEP_REFERENCE(keptFrom, platformFrom);
    return rename(platformFrom, MakePlatformPath(to)) == 0;
}

/* Copies what's left in one open file to another. */
static inline _Bool CopyContents(FileHandle from, FileHandle to) {
    Byte *part = Quorum_Make_Text(COPY_PART_SIZE);
    KEEP_REFERENCE(keptPart, part);
    int count = ReadFromFile(from, part, COPY_PART_SIZE);
    while (count > 0) {
        if (!WriteToFile(to, part, count)) {
            return 0;
        }
        count = ReadFromFile(from, part, COPY_PART_SIZE);
    }
    return count == 0;
}

/* Replaces any file that's already there. The copy has the same permissions. */
static inline _Bool CopyOneFile(const Text *from, const FileFacts *facts, const Text *to) {
    KEEP_REFERENCE(keptTo, to);
    FileHandle source = OpenFile(from, READ_FILE);
    if (source == NO_FILE) {
        return 0;
    }
    /* This fails if there's nothing to replace, which is fine. */
    RemovePath(to);
    FileHandle copy = OpenFile(to, WRITE_NEW_FILE);
    _Bool worked = copy != NO_FILE && CopyContents(source, copy);
    CloseFile(source);
    if (copy != NO_FILE) {
        worked = CloseFile(copy) && worked;
        chmod(MakePlatformPath(to), facts->permissions);
    }
    return worked;
}

/* Sets whether the file's owner can run it as a program. */
static inline void SetCanRun(const Text *path, _Bool canRun) {
    KEEP_REFERENCE(keptPath, path);
    FileFacts facts = GetFacts(path);
    if (facts.exists) {
        unsigned int permissions = canRun ? facts.permissions | OWNER_CAN_RUN : facts.permissions & ~OWNER_CAN_RUN;
        chmod(MakePlatformPath(path), permissions);
    }
}

#endif

/* Makes a folder, and any it's in that aren't there. Returns false if it's
   already there. */
static inline _Bool MakeFolders(const Text *place) {
    KEEP_REFERENCE(keptPlace, place);
    if (GetFacts(place).exists) {
        return 0;
    }
    if (MakeFolder(place)) {
        return 1;
    }
    Text *parent = GetParentPath(place);
    KEEP_REFERENCE(keptParent, parent);
    return parent != 0 && (MakeFolders(parent) || GetFacts(parent).exists) && MakeFolder(place);
}

#endif
