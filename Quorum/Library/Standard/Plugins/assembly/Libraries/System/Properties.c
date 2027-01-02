/*
    The system actions of Libraries.System.Properties. They give facts about the
    computer and the program, and the settings that the computer passes to
    programs, which are called environment variables.

    The facts have the same names and values as on the bytecode target, where Java
    chooses them. Facts that are only about Java, such as its version, aren't here.
*/
#include "FilePaths.h"
#include "Libraries/Containers/HashTable.h"
#include "Libraries/System/File.h"

/* More than the longest path that each platform gives. */
#define MOST_PATH_PIECES 4096

#define RUNTIME_NAME "java.runtime.name"
#define IOS_SIMULATOR "IOS-Simulator"

/* The kind of processor, as Java names it. Java doesn't have a name for the web's. */
#if defined(__wasm__)
#define PROCESSOR "wasm32"
#elif defined(__aarch64__)
#define PROCESSOR "aarch64"
#elif defined(_WIN32) || (defined(__linux__) && !defined(__ANDROID__))
#define PROCESSOR "amd64"
#else
#define PROCESSOR "x86_64"
#endif

/* ---- Tables of names and values ---- */

/* A generic class, such as HashTable, holds a text as its address plus one. */
static GenericValue HoldText(const Text *text) {
    GenericValue held = {{0}, (char *) text + 1};
    return held;
}

static void SetInTable(void *table, const Text *name, const Text *value, ErrorPlace *errorPlace) {
    KEEP_REFERENCE(keptName, name);
    KEEP_REFERENCE(keptValue, value);
    GenericValue heldName = HoldText(name);
    GenericValue heldValue = HoldText(value);
    Call_Libraries_Containers_HashTable_Set(table, &heldName, &heldValue, errorPlace);
}

/* Adds a fact, unless an error was raised before it or the value is unknown. */
static void AddFact(void *table, const char *name, const Text *value, ErrorPlace *errorPlace) {
    if (errorPlace->kind != NO_ERROR || value == 0) {
        return;
    }
    KEEP_REFERENCE(keptValue, value);
    SetInTable(table, MakeFileText(name), value, errorPlace);
}

/* ---- What each platform knows ---- */

#if defined(_WIN32)

#define LINE_END "\r\n"
#define PATH_LIST_SEPARATOR ";"

/* The first build of Windows 11. Windows itself still calls it version 10. */
#define FIRST_WINDOWS_11_BUILD 22000
/* A server is named after the year of the newest of these that it reaches. */
#define FIRST_SERVER_2019_BUILD 17677
#define FIRST_SERVER_2022_BUILD 20348
#define FIRST_SERVER_2025_BUILD 26040
#define PERSONAL_COMPUTER 1

typedef struct {
    unsigned int size;
    unsigned int major;
    unsigned int minor;
    unsigned int build;
    unsigned int platform;
    unsigned short updateName[128];
    unsigned short updateMajor;
    unsigned short updateMinor;
    unsigned short products;
    unsigned char kind;
    unsigned char unused;
} WindowsVersion;

void *GetModuleHandleW(const unsigned short *name);
void *GetProcAddress(void *library, const char *name);
unsigned int GetModuleFileNameW(void *library, unsigned short *path, unsigned int room);
unsigned int GetTempPathW(unsigned int room, unsigned short *path);
unsigned int GetEnvironmentVariableW(const unsigned short *name, unsigned short *value, unsigned int room);
unsigned short *GetEnvironmentStringsW(void);
int FreeEnvironmentStringsW(unsigned short *variables);

static Text *MakeTextFromPiecesAt(const unsigned short *pieces, int size) {
    Text *made = Quorum_Make_Text_Of_Size(size);
    __builtin_memcpy(made->pieces, pieces, (MemorySize) size * sizeof(unsigned short));
    return made;
}

/* Windows wants a name that ends with a 0. */
static unsigned short *EndWithZero(const Text *text) {
    KEEP_REFERENCE(keptText, text);
    unsigned short *made = Quorum_Make_Text(((MemorySize) text->size + 1) * sizeof(unsigned short));
    __builtin_memcpy(made, text->pieces, (MemorySize) text->size * sizeof(unsigned short));
    made[text->size] = 0;
    return made;
}

static Text *FindVariable(const Text *name) {
    unsigned short *platformName = EndWithZero(name);
    KEEP_REFERENCE(keptName, platformName);
    /* This counts the 0 at the end, so it's only 0 if there's no variable. */
    unsigned int room = GetEnvironmentVariableW(platformName, 0, 0);
    if (room == 0) {
        return 0;
    }
    Text *value = Quorum_Make_Text_Of_Size(room);
    value->size = (int) GetEnvironmentVariableW(platformName, value->pieces, room);
    return value;
}

/* Each variable is its name, = and its value, and ends with a 0. Windows keeps
   a few whose names start with =, so that one doesn't end the name. */
static void AddVariables(void *table, ErrorPlace *errorPlace) {
    unsigned short *variables = GetEnvironmentStringsW();
    if (variables == 0) {
        return;
    }
    for (const unsigned short *variable = variables; *variable != 0 && errorPlace->kind == NO_ERROR;) {
        int nameSize = 1;
        int size = 1;
        while (variable[size] != 0) {
            size++;
        }
        while (nameSize < size && variable[nameSize] != '=') {
            nameSize++;
        }
        if (nameSize < size) {
            Text *name = MakeTextFromPiecesAt(variable, nameSize);
            KEEP_REFERENCE(keptName, name);
            SetInTable(table, name, MakeTextFromPiecesAt(variable + nameSize + 1, size - nameSize - 1), errorPlace);
        }
        variable += size + 1;
    }
    FreeEnvironmentStringsW(variables);
}

static const char *GetWindowsName(const WindowsVersion *version) {
    if (version->kind == PERSONAL_COMPUTER) {
        return version->build >= FIRST_WINDOWS_11_BUILD ? "Windows 11" : "Windows 10";
    }
    return version->build >= FIRST_SERVER_2025_BUILD ? "Windows Server 2025"
        : version->build >= FIRST_SERVER_2022_BUILD ? "Windows Server 2022"
        : version->build >= FIRST_SERVER_2019_BUILD ? "Windows Server 2019"
        : "Windows Server 2016";
}

/* GetVersion would be simpler, but it says that new versions are Windows 8. */
static void AddPlatformFacts(void *table, ErrorPlace *errorPlace) {
    WindowsVersion version = {.size = sizeof(WindowsVersion)};
    static const unsigned short LIBRARY_NAME[] = {'n', 't', 'd', 'l', 'l', 0};
    void *library = GetModuleHandleW(LIBRARY_NAME);
    int (*getVersion)(WindowsVersion *) = (int (*)(WindowsVersion *)) GetProcAddress(library, "RtlGetVersion");
    getVersion(&version);
    AddFact(table, "os.name", MakeFileText(GetWindowsName(&version)), errorPlace);
    Text *major = Quorum_Integer_To_Text((int) version.major);
    KEEP_REFERENCE(keptMajor, major);
    Text *dot = MakeFileText(".");
    KEEP_REFERENCE(keptDot, dot);
    Text *start = Quorum_Join_Text(major, dot);
    KEEP_REFERENCE(keptStart, start);
    Text *minor = Quorum_Integer_To_Text((int) version.minor);
    KEEP_REFERENCE(keptMinor, minor);
    AddFact(table, "os.version", Quorum_Join_Text(start, minor), errorPlace);

    Text *home = MakeFileText("USERPROFILE");
    AddFact(table, "user.home", FindVariable(home), errorPlace);
    Text *user = MakeFileText("USERNAME");
    AddFact(table, "user.name", FindVariable(user), errorPlace);
    unsigned short folder[MOST_PATH_PIECES];
    int size = (int) GetTempPathW(MOST_PATH_PIECES, folder);
    AddFact(table, "java.io.tmpdir", size > 0 && size < MOST_PATH_PIECES ? MakeTextFromPiecesAt(folder, size) : 0, errorPlace);
}

static Text *FindProgramPath(void) {
    unsigned short path[MOST_PATH_PIECES];
    int size = (int) GetModuleFileNameW(0, path, MOST_PATH_PIECES);
    return size > 0 && size < MOST_PATH_PIECES ? MakeTextFromPiecesAt(path, size) : 0;
}

#elif defined(__wasm__)

#define LINE_END "\n"
#define PATH_LIST_SEPARATOR ":"

/* A web page has no environment variables, and no file of its own. */
static Text *FindVariable(const Text *name) {
    return 0;
}

static void AddVariables(void *table, ErrorPlace *errorPlace) {
}

static void AddPlatformFacts(void *table, ErrorPlace *errorPlace) {
    AddFact(table, "os.name", MakeFileText("Web Browser"), errorPlace);
}

static Text *FindProgramPath(void) {
    return 0;
}

#else

#define LINE_END "\n"
#define PATH_LIST_SEPARATOR ":"

char *getenv(const char *name);

#if defined(__APPLE__)
char ***_NSGetEnviron(void);
#define VARIABLES (*_NSGetEnviron())
#else
extern char **environ;
#define VARIABLES environ
#endif

static Text *MakeTextFromBytes(const char *bytes, MemorySize size) {
    return DecodeText((const Byte *) bytes, (int) size);
}

static Text *MakeTextFromLetters(const char *letters) {
    return letters == 0 ? 0 : MakeTextFromBytes(letters, __builtin_strlen(letters));
}

static Text *FindVariable(const Text *name) {
    /* No name has an = in it, but on Apple's platforms, getenv ignores one and
       everything after it. */
    for (int i = 0; i < name->size; i++) {
        if (name->pieces[i] == '=') {
            return 0;
        }
    }
    EncodedText *encoded = EncodeText(name);
    KEEP_REFERENCE(keptEncoded, encoded);
    return MakeTextFromLetters(getenv((const char *) encoded->bytes));
}

/* Each variable is its name, = and its value. If a name is there twice, the
   first one counts, as it does for FindVariable, so this starts from the last. */
static void AddVariables(void *table, ErrorPlace *errorPlace) {
    char **variables = VARIABLES;
    int count = 0;
    while (variables != 0 && variables[count] != 0) {
        count++;
    }
    for (int i = count - 1; i >= 0 && errorPlace->kind == NO_ERROR; i--) {
        const char *variable = variables[i];
        if (variable[0] == 0) {
            continue;
        }
        /* As on Windows, a name can start with =. */
        int nameSize = 1;
        while (variable[nameSize] != 0 && variable[nameSize] != '=') {
            nameSize++;
        }
        if (variable[nameSize] != 0) {
            Text *name = MakeTextFromBytes(variable, (MemorySize) nameSize);
            KEEP_REFERENCE(keptName, name);
            SetInTable(table, name, MakeTextFromLetters(variable + nameSize + 1), errorPlace);
        }
    }
}

/* What the computer keeps about each person who can use it. */
typedef struct {
    char *name;
    char *password;
    unsigned int user;
    unsigned int group;
#if defined(__APPLE__)
    long long passwordChanges;
    char *class;
#endif
    char *fullName;
    char *home;
} Person;
unsigned int getuid(void);
Person *getpwuid(unsigned int user);

#if defined(__APPLE__)

int sysctlbyname(const char *name, void *value, MemorySize *size, const void *newValue, MemorySize newSize);
MemorySize confstr(int name, char *value, MemorySize room);
int _NSGetExecutablePath(char *path, unsigned int *room);
#define TEMPORARY_FOLDER 65537
#define MOST_VERSION_BYTES 64

#if TARGET_OS_IPHONE
#define SYSTEM_NAME "iOS"
#else
#define SYSTEM_NAME "Mac OS X"
#endif

static Text *FindSystemVersion(void) {
#if TARGET_OS_SIMULATOR
    /* Without this, it would be the version of the Mac that it's on. */
    return MakeTextFromLetters(getenv("SIMULATOR_RUNTIME_VERSION"));
#else
    char version[MOST_VERSION_BYTES];
    MemorySize size = sizeof(version);
    if (sysctlbyname("kern.osproductversion", version, &size, 0, 0) != 0) {
        return 0;
    }
    return MakeTextFromLetters(version);
#endif
}

static Text *FindTemporaryFolder(void) {
    char folder[MOST_PATH_PIECES];
    MemorySize size = confstr(TEMPORARY_FOLDER, folder, sizeof(folder));
    return size > 0 && size <= sizeof(folder) ? MakeTextFromLetters(folder) : MakeFileText("/tmp");
}

static _Bool FindLinkedProgram(char *path) {
    unsigned int room = MOST_PATH_PIECES;
    return _NSGetExecutablePath(path, &room) == 0;
}

#else

/* How the platform describes itself. Each part ends with a 0. */
#define MOST_SYSTEM_BYTES 65
typedef struct {
    char name[MOST_SYSTEM_BYTES];
    char computer[MOST_SYSTEM_BYTES];
    char release[MOST_SYSTEM_BYTES];
    char version[MOST_SYSTEM_BYTES];
    char processor[MOST_SYSTEM_BYTES];
    char domain[MOST_SYSTEM_BYTES];
} SystemDescription;
int uname(SystemDescription *description);
#define SYSTEM_NAME "Linux"

static Text *FindSystemVersion(void) {
    SystemDescription description;
    return uname(&description) < 0 ? 0 : MakeTextFromLetters(description.release);
}

/* Only Android gives each app a folder of its own for this. */
static Text *FindTemporaryFolder(void) {
#if defined(__ANDROID__)
    return MakeTextFromLetters(getenv("TMPDIR"));
#else
    return MakeFileText("/tmp");
#endif
}

/* On Android, the running program is the system's own, and not the app. */
static _Bool FindLinkedProgram(char *path) {
#if defined(__ANDROID__)
    return 0;
#else
    __builtin_memcpy(path, "/proc/self/exe", sizeof("/proc/self/exe"));
    return 1;
#endif
}

#endif

static void AddPlatformFacts(void *table, ErrorPlace *errorPlace) {
    AddFact(table, "os.name", MakeFileText(SYSTEM_NAME), errorPlace);
    AddFact(table, "os.version", FindSystemVersion(), errorPlace);
    AddFact(table, "java.io.tmpdir", FindTemporaryFolder(), errorPlace);
#if defined(__ANDROID__)
    /* An app on Android isn't a person with a home folder. */
    AddFact(table, RUNTIME_NAME, MakeFileText("Android Runtime"), errorPlace);
#else
    const Person *person = getpwuid(getuid());
    if (person != 0) {
        AddFact(table, "user.home", MakeTextFromLetters(person->home), errorPlace);
        AddFact(table, "user.name", MakeTextFromLetters(person->name), errorPlace);
    }
#endif
#if defined(__APPLE__) && TARGET_OS_SIMULATOR
    AddFact(table, IOS_SIMULATOR, MakeFileText("true"), errorPlace);
#endif
}

char *realpath(const char *path, char *found);

/* Gives the program's own file, past any links to it. */
static Text *FindProgramPath(void) {
    char linked[MOST_PATH_PIECES];
    char path[MOST_PATH_PIECES];
    if (!FindLinkedProgram(linked) || realpath(linked, path) == 0) {
        return 0;
    }
    return MakeTextFromLetters(path);
}

#endif

/* ---- The properties ---- */

/* Gives the table of properties, which starts with the facts. Returns 0 if an
   error was raised. */
static void *GetProperties(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    if (data->reference != 0) {
        return data->reference;
    }
    void *table = New_Libraries_Containers_HashTable(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptTable, table);
    AddPlatformFacts(table, errorPlace);
    AddFact(table, "os.arch", MakeFileText(PROCESSOR), errorPlace);
    AddFact(table, "user.dir", GetStartFolder(), errorPlace);
    const char separator[] = {SEPARATOR, 0};
    AddFact(table, "file.separator", MakeFileText(separator), errorPlace);
    AddFact(table, "path.separator", MakeFileText(PATH_LIST_SEPARATOR), errorPlace);
    AddFact(table, "line.separator", MakeFileText(LINE_END), errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    Quorum_Store_Reference(me, &data->reference, table);
    return table;
}

/* Raises an error if a property can't have this name, and says whether it did. */
static _Bool IsBadName(const Text *name, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(name, errorPlace)) {
        return 1;
    }
    if (name->size > 0) {
        return 0;
    }
    errorPlace->kind = PLAIN_ERROR;
    errorPlace->message = MakeFileText("A property's name can't be empty.");
    return 1;
}

/* ---- The system actions ---- */

void *Libraries_System_Properties_GetRunLocation(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Text *path = FindProgramPath();
    if (path == 0) {
        return 0;
    }
    KEEP_REFERENCE(keptPath, path);
    void *file = New_Libraries_System_File(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptFile, file);
    Text *folder = GetParentPath(path);
    KEEP_REFERENCE(keptFolder, folder);
    Text *name = GetNamePart(path);
    KEEP_REFERENCE(keptName, name);
    Call_Libraries_System_File_SetWorkingDirectory(file, folder, errorPlace);
    if (errorPlace->kind == NO_ERROR) {
        Call_Libraries_System_File_SetPath(file, name, errorPlace);
    }
    return file;
}

/* A program that changes this table doesn't change the properties. */
void *Libraries_System_Properties_GetPropertiesNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    void *table = GetProperties(me, data, errorPlace);
    return table == 0 ? 0 : Call_Libraries_Containers_HashTable_Copy(table, errorPlace);
}

void Libraries_System_Properties_SetPropertyNative_text_text(void *me, ObjectData *data, Text *name, Text *value, ErrorPlace *errorPlace) {
    if (IsBadName(name, errorPlace) || Quorum_Is_Undefined(value, errorPlace)) {
        return;
    }
    void *table = GetProperties(me, data, errorPlace);
    if (table != 0) {
        SetInTable(table, name, value, errorPlace);
    }
}

_Bool Libraries_System_Properties_HasPropertyNative_text(void *me, ObjectData *data, Text *name, ErrorPlace *errorPlace) {
    if (IsBadName(name, errorPlace)) {
        return 0;
    }
    void *table = GetProperties(me, data, errorPlace);
    GenericValue held = HoldText(name);
    return table != 0 && Call_Libraries_Containers_HashTable_HasKey(table, &held, errorPlace);
}

/* Properties.quorum only calls this for a property that is there. */
Text *Libraries_System_Properties_GetPropertyNative_text(void *me, ObjectData *data, Text *name, ErrorPlace *errorPlace) {
    if (!Libraries_System_Properties_HasPropertyNative_text(me, data, name, errorPlace) || errorPlace->kind != NO_ERROR) {
        return 0;
    }
    GenericValue held = HoldText(name);
    GenericValue value = {{0}, 0};
    Call_Libraries_Containers_HashTable_GetValue(data->reference, &held, &value, errorPlace);
    return errorPlace->kind == NO_ERROR ? (Text *) Quorum_Get_Moved_Text(value.reference) : 0;
}

void *Libraries_System_Properties_GetEnvironmentVariablesNative(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    void *table = New_Libraries_Containers_HashTable(errorPlace);
    if (errorPlace->kind != NO_ERROR) {
        return 0;
    }
    KEEP_REFERENCE(keptTable, table);
    AddVariables(table, errorPlace);
    return table;
}

Text *Libraries_System_Properties_GetEnvironmentVariableNative_text(void *me, ObjectData *data, Text *name, ErrorPlace *errorPlace) {
    return Quorum_Is_Undefined(name, errorPlace) ? 0 : FindVariable(name);
}

_Bool Libraries_System_Properties_HasEnvironmentVariableNative_text(void *me, ObjectData *data, Text *name, ErrorPlace *errorPlace) {
    return !Quorum_Is_Undefined(name, errorPlace) && FindVariable(name) != 0;
}
