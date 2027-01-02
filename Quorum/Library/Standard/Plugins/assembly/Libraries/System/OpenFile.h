/*
    Opens, reads, writes and closes files on each platform, and says what went
    wrong. FileReader, FileWriter and the others use this.

    Each function that fails returns false, or NO_FILE. Call DescribeFailure
    right after it, before anything else can change the reason.

    If a program never closes a file, it stays open until the program ends.
*/
#ifndef QUORUM_OPEN_FILE
#define QUORUM_OPEN_FILE

#include "Utf8.h"

typedef long long FileHandle;
#define NO_FILE ((FileHandle) -1)

/* Runtime.js has the same numbers. */
typedef enum {
    READ_FILE = 0,
    WRITE_NEW_FILE = 1,
    WRITE_AT_END = 2,
    /* Read and write anywhere. It makes the file if there isn't one. */
    READ_AND_WRITE = 3
} OpenMode;

#if defined(_WIN32)

typedef void *WindowsHandle;
WindowsHandle CreateFileW(const unsigned short *path, unsigned int access, unsigned int sharing, void *security, unsigned int creation, unsigned int attributes, WindowsHandle template);
int ReadFile(WindowsHandle file, void *bytes, unsigned int count, unsigned int *done, void *overlapped);
int WriteFile(WindowsHandle file, const void *bytes, unsigned int count, unsigned int *done, void *overlapped);
int SetFilePointerEx(WindowsHandle file, long long distance, long long *position, unsigned int from);
int CloseHandle(WindowsHandle handle);
unsigned int GetLastError(void);
unsigned int FormatMessageW(unsigned int flags, const void *source, unsigned int message, unsigned int language, unsigned short *text, unsigned int room, void *arguments);

#define WINDOWS_READ 0x80000000u
#define WINDOWS_WRITE 0x40000000u
#define WINDOWS_APPEND 0x4u
/* Other programs can read and write the file at the same time. */
#define WINDOWS_SHARE_ALL 0x3u
#define WINDOWS_CREATE_ALWAYS 2
#define WINDOWS_OPEN_EXISTING 3
#define WINDOWS_OPEN_ALWAYS 4
#define WINDOWS_NORMAL_FILE 0x80u
/* Uses the message that Windows has for a number, without filling it in. */
#define WINDOWS_SYSTEM_MESSAGE 0x1200u
#define MOST_MESSAGE_PIECES 512

/* Windows limits a path to 260 pieces, unless it starts with this. */
#define LONG_PATH_START "\\\\?\\"
#define LONG_PATH_START_SIZE 4
#define LONGEST_SHORT_PATH 247

/* Makes a path that Windows accepts, which ends with a 0. */
static inline unsigned short *MakePlatformPath(const Text *path) {
    KEEP_REFERENCE(keptPath, path);
    _Bool isLong = path->size > LONGEST_SHORT_PATH && path->pieces[1] == ':';
    int start = isLong ? LONG_PATH_START_SIZE : 0;
    unsigned short *made = Quorum_Make_Text(((MemorySize) path->size + start + 1) * sizeof(unsigned short));
    for (int i = 0; i < start; i++) {
        made[i] = LONG_PATH_START[i];
    }
    __builtin_memcpy(made + start, path->pieces, (MemorySize) path->size * sizeof(unsigned short));
    return made;
}

static inline FileHandle OpenFile(const Text *path, OpenMode mode) {
    unsigned short *platformPath = MakePlatformPath(path);
    KEEP_REFERENCE(keptPath, platformPath);
    unsigned int access = mode == READ_FILE ? WINDOWS_READ : mode == WRITE_NEW_FILE ? WINDOWS_WRITE
        : mode == WRITE_AT_END ? WINDOWS_APPEND : WINDOWS_READ | WINDOWS_WRITE;
    unsigned int creation = mode == READ_FILE ? WINDOWS_OPEN_EXISTING : mode == WRITE_NEW_FILE ? WINDOWS_CREATE_ALWAYS : WINDOWS_OPEN_ALWAYS;
    return (FileHandle) CreateFileW(platformPath, access, WINDOWS_SHARE_ALL, 0, creation, WINDOWS_NORMAL_FILE, 0);
}

/* Returns how many bytes it read: 0 at the file's end, or -1 if it failed. */
static inline int ReadFromFile(FileHandle file, void *bytes, int count) {
    unsigned int done = 0;
    return ReadFile((WindowsHandle) file, bytes, (unsigned int) count, &done, 0) ? (int) done : -1;
}

static inline _Bool WriteToFile(FileHandle file, const void *bytes, int count) {
    const Byte *next = bytes;
    while (count > 0) {
        unsigned int done = 0;
        if (!WriteFile((WindowsHandle) file, next, (unsigned int) count, &done, 0)) {
            return 0;
        }
        next += done;
        count -= (int) done;
    }
    return 1;
}

typedef enum { FROM_START = 0, FROM_HERE = 1 } SeekStart;

/* Moves to a place in the file. Returns the new place, or -1 if it failed. */
static inline long long MoveInFile(FileHandle file, long long distance, SeekStart from) {
    long long position;
    return SetFilePointerEx((WindowsHandle) file, distance, &position, from) ? position : -1;
}

static inline _Bool CloseFile(FileHandle file) {
    return CloseHandle((WindowsHandle) file) != 0;
}

static inline Text *DescribeFailure(void) {
    unsigned short pieces[MOST_MESSAGE_PIECES];
    int size = (int) FormatMessageW(WINDOWS_SYSTEM_MESSAGE, 0, GetLastError(), 0, pieces, MOST_MESSAGE_PIECES, 0);
    /* Windows ends each message with a period and a new line. */
    while (size > 0 && (pieces[size - 1] <= ' ' || pieces[size - 1] == '.')) {
        size--;
    }
    Text *made = Quorum_Make_Text_Of_Size(size);
    __builtin_memcpy(made->pieces, pieces, (MemorySize) size * sizeof(unsigned short));
    return made;
}

#elif defined(__wasm__)

/* These are in Runtime.js. A web page reads files from its website, and a file
   that it writes is downloaded. Node.js uses the computer's own files. */
int Quorum_Open_File(const Text *path, int mode);
int Quorum_Read_File(int file, void *bytes, int count);
_Bool Quorum_Write_File(int file, const void *bytes, int count);
_Bool Quorum_Close_File(int file);

static inline FileHandle OpenFile(const Text *path, OpenMode mode) {
    return Quorum_Open_File(path, mode);
}

static inline int ReadFromFile(FileHandle file, void *bytes, int count) {
    return Quorum_Read_File((int) file, bytes, count);
}

static inline _Bool WriteToFile(FileHandle file, const void *bytes, int count) {
    return Quorum_Write_File((int) file, bytes, count);
}

static inline _Bool CloseFile(FileHandle file) {
    return Quorum_Close_File((int) file);
}

typedef enum { FROM_START = 0, FROM_HERE = 1 } SeekStart;

/* The web can only read or write a file from its start to its end. */
static inline long long MoveInFile(FileHandle file, long long distance, SeekStart from) {
    return -1;
}

static inline Text *DescribeFailure(void) {
    static const char REASON[] = "The file could not be used";
    return Quorum_Make_Text_From(REASON, sizeof(REASON) - 1);
}

#else

int open(const char *path, int flags, ...);
long read(int file, void *bytes, MemorySize count);
long write(int file, const void *bytes, MemorySize count);
long lseek(int file, long distance, int from);
int close(int file);
char *strerror(int reason);

#define OPEN_TO_READ 0
#define OPEN_TO_WRITE 1
#define OPEN_TO_READ_AND_WRITE 2
/* Other programs that this one starts don't get the file. */
#ifdef __APPLE__
#define OPEN_AT_END 0x8
#define OPEN_OR_MAKE 0x200
#define OPEN_AND_EMPTY 0x400
#define OPEN_PRIVATELY 0x1000000
int *__error(void);
#define GET_FAILURE() (*__error())
#else
#define OPEN_AT_END 0x400
#define OPEN_OR_MAKE 0x40
#define OPEN_AND_EMPTY 0x200
#define OPEN_PRIVATELY 0x80000
#ifdef __ANDROID__
int *__errno(void);
#define GET_FAILURE() (*__errno())
#else
int *__errno_location(void);
#define GET_FAILURE() (*__errno_location())
#endif
#endif
/* Everyone can read and write a new file, apart from what the user's own
   settings take away. */
#define NEW_FILE_PERMISSIONS 0666

/* A path in UTF-8, which ends with a 0. */
static inline const char *MakePlatformPath(const Text *path) {
    return (const char *) EncodeText(path)->bytes;
}

static inline FileHandle OpenFile(const Text *path, OpenMode mode) {
    const char *platformPath = MakePlatformPath(path);
    KEEP_REFERENCE(keptPath, platformPath);
    int flags = mode == READ_FILE ? OPEN_TO_READ
        : mode == WRITE_NEW_FILE ? OPEN_TO_WRITE | OPEN_OR_MAKE | OPEN_AND_EMPTY
        : mode == WRITE_AT_END ? OPEN_TO_WRITE | OPEN_OR_MAKE | OPEN_AT_END
        : OPEN_TO_READ_AND_WRITE | OPEN_OR_MAKE;
    return open(platformPath, flags | OPEN_PRIVATELY, NEW_FILE_PERMISSIONS);
}

/* Returns how many bytes it read: 0 at the file's end, or -1 if it failed. */
static inline int ReadFromFile(FileHandle file, void *bytes, int count) {
    return (int) read((int) file, bytes, (MemorySize) count);
}

static inline _Bool WriteToFile(FileHandle file, const void *bytes, int count) {
    const Byte *next = bytes;
    while (count > 0) {
        int done = (int) write((int) file, next, (MemorySize) count);
        if (done < 0) {
            return 0;
        }
        next += done;
        count -= done;
    }
    return 1;
}

typedef enum { FROM_START = 0, FROM_HERE = 1 } SeekStart;

/* Moves to a place in the file. Returns the new place, or -1 if it failed. */
static inline long long MoveInFile(FileHandle file, long long distance, SeekStart from) {
    return lseek((int) file, distance, from);
}

static inline _Bool CloseFile(FileHandle file) {
    return close((int) file) == 0;
}

static inline Text *DescribeFailure(void) {
    const Byte *reason = (const Byte *) strerror(GET_FAILURE());
    return DecodeText(reason, (int) __builtin_strlen((const char *) reason));
}

#endif

/* Raises an InputOutputError with a message, or with its class's own if the
   message is 0. */
static inline void RaiseFileError(Text *message, ErrorPlace *errorPlace) {
    errorPlace->kind = INPUT_OUTPUT_ERROR;
    errorPlace->message = message;
}

static inline Text *MakeFileText(const char *letters) {
    return Quorum_Make_Text_From(letters, (int) __builtin_strlen(letters));
}

/* Joins a text and letters. */
static inline Text *AddLettersToText(const Text *start, const char *letters) {
    KEEP_REFERENCE(keptStart, start);
    return Quorum_Join_Text(start, MakeFileText(letters));
}

/* Finds whether a text is the same as some small letters, ignoring capitals. */
static inline _Bool MatchesLetters(const Text *text, const char *letters) {
    if (text->size != (int) __builtin_strlen(letters)) {
        return 0;
    }
    for (int i = 0; i < text->size; i++) {
        unsigned short piece = text->pieces[i];
        if (piece >= 'A' && piece <= 'Z') {
            piece += 'a' - 'A';
        }
        if (piece != letters[i]) {
            return 0;
        }
    }
    return 1;
}

/* Raises an InputOutputError for something that just failed. */
static inline void RaiseFailure(ErrorPlace *errorPlace) {
    RaiseFileError(DescribeFailure(), errorPlace);
}

/* Describes why a path just couldn't be opened, such as
   "/tmp/none/x (No such file or directory)". */
static inline Text *DescribeOpenFailure(const Text *path) {
    KEEP_REFERENCE(keptPath, path);
    Text *reason = DescribeFailure();
    KEEP_REFERENCE(keptReason, reason);
    Text *start = AddLettersToText(path, " (");
    KEEP_REFERENCE(keptStart, start);
    Text *most = Quorum_Join_Text(start, reason);
    return AddLettersToText(most, ")");
}

/* Raises an error on the web, and says whether it did. */
static inline _Bool CannotDoOnWeb(const char *what, ErrorPlace *errorPlace) {
#ifdef __wasm__
    Text *start = MakeFileText("I cannot ");
    KEEP_REFERENCE(keptStart, start);
    errorPlace->message = AddLettersToText(AddLettersToText(start, what), " on the web.");
    errorPlace->kind = PLAIN_ERROR;
    return 1;
#else
    (void) what;
    (void) errorPlace;
    return 0;
#endif
}

/* What ends each line on this platform. */
#ifdef _WIN32
#define NEW_LINE "\r\n"
#else
#define NEW_LINE "\n"
#endif
#define NEW_LINE_SIZE ((int) sizeof(NEW_LINE) - 1)

static inline Text *MakeNewLine(void) {
    return Quorum_Make_Text_From(NEW_LINE, NEW_LINE_SIZE);
}

#endif
