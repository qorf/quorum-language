/*
    The system action of Libraries.Culture.Support.CultureSettings. It lists the
    languages in the computer's settings, with commas between them, or gives an
    empty text if it can't find any.
*/
#include "../../System/GrowingBlock.h"

/* CultureSettings.quorum has the same one. */
#define LANGUAGE_TAG_SEPARATOR ','

static void AddTag(GrowingBlock *tags, const Text *tag, void *volatile *kept) {
    KEEP_REFERENCE(keptTag, tag);
    if (tags->size > 0) {
        unsigned short separator = LANGUAGE_TAG_SEPARATOR;
        AddToBlock(tags, &separator, sizeof(separator), kept);
    }
    AddTextToBlock(tags, tag, kept);
}

#if defined(__APPLE__)

typedef const void *AppleObject;
typedef struct {
    long start;
    long count;
} AppleRange;
void *dlopen(const char *path, int mode);
void *dlsym(void *library, const char *name);
#define LOAD_WHEN_USED 1
#define APPLE_LIBRARY "/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation"

/* The library is only loaded here, so other programs don't start slower. */
static void AddLanguages(GrowingBlock *tags, void *volatile *kept) {
    void *library = dlopen(APPLE_LIBRARY, LOAD_WHEN_USED);
    if (library == 0) {
        return;
    }
    AppleObject (*copyLanguages)(void) = (AppleObject (*)(void)) dlsym(library, "CFLocaleCopyPreferredLanguages");
    long (*getCount)(AppleObject) = (long (*)(AppleObject)) dlsym(library, "CFArrayGetCount");
    AppleObject (*getItem)(AppleObject, long) = (AppleObject (*)(AppleObject, long)) dlsym(library, "CFArrayGetValueAtIndex");
    long (*getLength)(AppleObject) = (long (*)(AppleObject)) dlsym(library, "CFStringGetLength");
    void (*getPieces)(AppleObject, AppleRange, unsigned short *) = (void (*)(AppleObject, AppleRange, unsigned short *)) dlsym(library, "CFStringGetCharacters");
    void (*release)(AppleObject) = (void (*)(AppleObject)) dlsym(library, "CFRelease");
    AppleObject languages = copyLanguages();
    if (languages == 0) {
        return;
    }
    long count = getCount(languages);
    for (long i = 0; i < count; i++) {
        AppleObject language = getItem(languages, i);
        AppleRange all = {0, getLength(language)};
        Text *tag = Quorum_Make_Text_Of_Size(all.count);
        getPieces(language, all, tag->pieces);
        AddTag(tags, tag, kept);
    }
    release(languages);
}

#elif defined(_WIN32)

int GetUserPreferredUILanguages(unsigned int flags, unsigned int *count, unsigned short *names, unsigned int *size);
/* Asks for names such as en-US, instead of numbers. */
#define WINDOWS_LANGUAGE_NAMES 0x8
#define MOST_LANGUAGE_PIECES 1024

static void AddLanguages(GrowingBlock *tags, void *volatile *kept) {
    unsigned short names[MOST_LANGUAGE_PIECES];
    unsigned int count = 0;
    unsigned int size = MOST_LANGUAGE_PIECES;
    if (!GetUserPreferredUILanguages(WINDOWS_LANGUAGE_NAMES, &count, names, &size)) {
        return;
    }
    /* Each name ends with a 0. */
    const unsigned short *name = names;
    for (unsigned int i = 0; i < count; i++) {
        int length = 0;
        while (name[length] != 0) {
            length++;
        }
        Text *tag = Quorum_Make_Text_Of_Size(length);
        __builtin_memcpy(tag->pieces, name, (MemorySize) length * sizeof(unsigned short));
        AddTag(tags, tag, kept);
        name += length + 1;
    }
}

#elif defined(__wasm__)

/* Runtime.js has this. */
int Quorum_Get_Languages(unsigned short *pieces, int room);
#define MOST_LANGUAGE_PIECES 1024

static void AddLanguages(GrowingBlock *tags, void *volatile *kept) {
    unsigned short pieces[MOST_LANGUAGE_PIECES];
    int size = Quorum_Get_Languages(pieces, MOST_LANGUAGE_PIECES);
    AddToBlock(tags, pieces, (MemorySize) size * sizeof(unsigned short), kept);
}

#elif defined(__ANDROID__)

int __system_property_get(const char *name, char *value);
#define MOST_PROPERTY_BYTES 92

/* The first is the person's choice, and the second is what the phone came with. */
static void AddLanguages(GrowingBlock *tags, void *volatile *kept) {
    char value[MOST_PROPERTY_BYTES];
    int size = __system_property_get("persist.sys.locale", value);
    if (size <= 0) {
        size = __system_property_get("ro.product.locale", value);
    }
    if (size > 0) {
        AddTag(tags, DecodeText((const Byte *) value, size), kept);
    }
}

#else

char *getenv(const char *name);
#define LANGUAGE_LIST_SEPARATOR ':'

static _Bool IsSameName(const char *name, int size, const char *other) {
    return size == (int) __builtin_strlen(other) && __builtin_memcmp(name, other, (MemorySize) size) == 0;
}

/* C and POSIX mean no language. Either can have an ending, as in C.UTF-8. */
static _Bool IsPlainLocale(const char *name, int size) {
    int end = 0;
    while (end < size && name[end] != '.') {
        end++;
    }
    return IsSameName(name, end, "C") || IsSameName(name, end, "POSIX");
}

/* Gives the first of these settings that isn't empty, or 0. */
static const char *FindLocale(void) {
    static const char *const SETTINGS[] = {"LC_ALL", "LC_MESSAGES", "LANG"};
    for (int i = 0; i < (int) (sizeof(SETTINGS) / sizeof(SETTINGS[0])); i++) {
        const char *value = getenv(SETTINGS[i]);
        if (value != 0 && value[0] != 0) {
            return value;
        }
    }
    return 0;
}

/* LANGUAGE lists languages, such as fr_CA:fr:en. It only counts if the locale
   isn't plain, and the locale itself comes after it. */
static void AddLanguages(GrowingBlock *tags, void *volatile *kept) {
    const char *locale = FindLocale();
    if (locale == 0 || IsPlainLocale(locale, (int) __builtin_strlen(locale))) {
        return;
    }
    const char *name = getenv("LANGUAGE");
    while (name != 0 && *name != 0) {
        int size = 0;
        while (name[size] != 0 && name[size] != LANGUAGE_LIST_SEPARATOR) {
            size++;
        }
        if (size > 0 && !IsPlainLocale(name, size)) {
            AddTag(tags, DecodeText((const Byte *) name, size), kept);
        }
        name += name[size] == 0 ? size : size + 1;
    }
    AddTag(tags, DecodeText((const Byte *) locale, (int) __builtin_strlen(locale)), kept);
}

#endif

Text *Libraries_Culture_Support_CultureSettings_GetPreferredLanguageTags(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    GrowingBlock tags = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    AddLanguages(&tags, &keptContents);
    return MakeTextFromPieces(&tags);
}
