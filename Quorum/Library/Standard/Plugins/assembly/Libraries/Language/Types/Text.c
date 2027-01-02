/*
    The system actions of Libraries.Language.Types.Text. The data is a reference
    to the value.
*/
#include "SystemActions.h"
#include "LetterCases.h"
#include "../../System/Utf8.h"

/* What a search gives if there's nothing to find. */
#define NOT_FOUND -1
/* Trim removes this and every character before it, as on the bytecode target. */
#define LAST_TRIMMED_CHARACTER ' '
/* The only difference between a capital letter in "TRUE" and a small one. */
#define SMALL_LETTER_BIT 0x20
/* The bytecode target multiplies by this for each character of a hash code. */
#define HASH_MULTIPLIER 31
/* The Greek capital S, and its small letter at the end of a word. */
#define CAPITAL_SIGMA 0x03A3
#define SMALL_SIGMA_AT_END 0x03C2
/* The Turkish capital I with a dot becomes an i and then another dot. */
#define CAPITAL_I_WITH_DOT 0x0130
#define DOT_ABOVE 0x0307
/* Shows where a long word can be split between lines. */
#define SOFT_HYPHEN 0x00AD
/* Accents that are added to the letter before them. */
#define FIRST_ADDED_ACCENT 0x0300
#define LAST_ADDED_ACCENT 0x036F

/* The value of a Text that was never given one. */
static const Text emptyValue = {0};
/* Stands for undefined in the data, because 0 means that no value was given. */
static const Text undefinedValue = {0};

/* Gives an object's value, which is 0 if it's undefined. */
static const Text *GetValue(const ObjectData *data) {
    if (data->reference == 0) {
        return &emptyValue;
    }
    if (data->reference == &undefinedValue) {
        return 0;
    }
    return data->reference;
}

/* Raises an InvalidLocationError that names the location. */
static void PutLocationError(ErrorPlace *errorPlace, int location) {
    static const char message[] = "Text index out of range, ";
    const Text *start = Quorum_Make_Text_From(message, sizeof(message) - 1);
    KEEP_REFERENCE(keptStart, start);
    const Text *end = Quorum_Integer_To_Text(location);
    KEEP_REFERENCE(keptEnd, end);
    errorPlace->kind = INVALID_LOCATION_ERROR;
    errorPlace->message = Quorum_Join_Text(start, end);
}

/* Copies characters after the ones already in a text. Returns the new size. */
static int AddPieces(Text *made, int size, const unsigned short *added, int count) {
    __builtin_memcpy(made->pieces + size, added, count * sizeof(added[0]));
    return size + count;
}

/* Copies part of a text, from one place up to but not including another. */
static Text *CopyPart(const Text *whole, int start, int end, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(whole, errorPlace)) {
        return 0;
    }
    if (start < 0 || start > whole->size) {
        PutLocationError(errorPlace, start);
        return 0;
    }
    if (end < start || end > whole->size) {
        PutLocationError(errorPlace, end);
        return 0;
    }
    KEEP_REFERENCE(keptWhole, whole);
    Text *made = Quorum_Make_Text_Of_Size(end - start);
    AddPieces(made, 0, whole->pieces + start, end - start);
    return made;
}

/* Finds whether a text has another one at a place. */
static _Bool HasPart(const Text *whole, const Text *part, int place) {
    if (place < 0 || part->size > whole->size - place) {
        return 0;
    }
    for (int i = 0; i < part->size; i++) {
        if (whole->pieces[place + i] != part->pieces[i]) {
            return 0;
        }
    }
    return 1;
}

/* Finds the first place, from a start, where a text has another one. An empty
   text is found at every place, including the end. */
static int FindPart(const Text *whole, const Text *part, int start) {
    for (int place = start; part->size <= whole->size - place; place++) {
        if (HasPart(whole, part, place)) {
            return place;
        }
    }
    return NOT_FOUND;
}

void Libraries_Language_Types_Text_SetValueNative_text(void *me, ObjectData *data, Text *value, ErrorPlace *errorPlace) {
    data->reference = value == 0 ? (void *) &undefinedValue : value;
}

/* If the value is undefined, it's the object's own hash code. */
int Libraries_Language_Types_Text_GetHashCode(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const Text *value = GetValue(data);
    if (value == 0) {
        return Quorum_Get_Identity(me);
    }
    unsigned int code = 0;
    for (int i = 0; i < value->size; i++) {
        code = code * HASH_MULTIPLIER + value->pieces[i];
    }
    return (int) code;
}

int Libraries_Language_Types_Text_GetSize(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const Text *value = GetValue(data);
    if (Quorum_Is_Undefined(value, errorPlace)) {
        return 0;
    }
    return value->size;
}

int Libraries_Language_Types_Text_ParseInteger(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const Text *value = GetValue(data);
    int found = 0;
    if (!Quorum_Is_Undefined(value, errorPlace) && !Quorum_Find_Integer(value, &found)) {
        errorPlace->kind = PARSE_ERROR;
    }
    return found;
}

double Libraries_Language_Types_Text_ParseNumber(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const Text *value = GetValue(data);
    double found = 0;
    if (!Quorum_Is_Undefined(value, errorPlace) && !Quorum_Find_Number(value, &found)) {
        errorPlace->kind = PARSE_ERROR;
    }
    return found;
}

/* True for "true" in any mix of capital and small letters. Anything else is
   false, including undefined. */
_Bool Libraries_Language_Types_Text_ParseBoolean(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    static const char trueLetters[] = {'t', 'r', 'u', 'e'};
    const Text *value = GetValue(data);
    if (value == 0 || value->size != sizeof(trueLetters)) {
        return 0;
    }
    for (int i = 0; i < value->size; i++) {
        if ((value->pieces[i] | SMALL_LETTER_BIT) != trueLetters[i]) {
            return 0;
        }
    }
    return 1;
}

Text *Libraries_Language_Types_Text_GetLineFeed(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Make_Text_From("\n", 1);
}

Text *Libraries_Language_Types_Text_GetCarriageReturn(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Make_Text_From("\r", 1);
}

Text *Libraries_Language_Types_Text_GetTab(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Make_Text_From("\t", 1);
}

Text *Libraries_Language_Types_Text_GetDoubleQuote(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Make_Text_From("\"", 1);
}

/* Only the last 16 bits of the character are used, as on the bytecode target. */
Text *Libraries_Language_Types_Text_GetUnicodeValue_integer(void *me, ObjectData *data, int character, ErrorPlace *errorPlace) {
    Text *made = Quorum_Make_Text_Of_Size(1);
    made->pieces[0] = (unsigned short) character;
    return made;
}

int Libraries_Language_Types_Text_GetUnicodeInteger_integer(void *me, ObjectData *data, int place, ErrorPlace *errorPlace) {
    const Text *value = GetValue(data);
    if (Quorum_Is_Undefined(value, errorPlace)) {
        return 0;
    }
    if (place < 0 || place >= value->size) {
        PutLocationError(errorPlace, place);
        return 0;
    }
    return value->pieces[place];
}

/* GetCharacter checks the place before it calls this, but SplitIntoLines
   doesn't. */
Text *Libraries_Language_Types_Text_GetCharacterNative_integer(void *me, ObjectData *data, int place, ErrorPlace *errorPlace) {
    return CopyPart(GetValue(data), place, place + 1, errorPlace);
}

Text *Libraries_Language_Types_Text_GetSubtext_integer_integer(void *me, ObjectData *data, int start, int end, ErrorPlace *errorPlace) {
    return CopyPart(GetValue(data), start, end, errorPlace);
}

Text *Libraries_Language_Types_Text_GetSubstringNative_integer_integer(void *me, ObjectData *data, int start, int end, ErrorPlace *errorPlace) {
    return CopyPart(GetValue(data), start, end, errorPlace);
}

Text *Libraries_Language_Types_Text_GetSubtextNative_text_integer(void *me, ObjectData *data, Text *value, int start, ErrorPlace *errorPlace) {
    return CopyPart(value, start, value == 0 ? start : value->size, errorPlace);
}

_Bool Libraries_Language_Types_Text_ContainsNative_text_text(void *me, ObjectData *data, Text *whole, Text *part, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(whole, errorPlace) || Quorum_Is_Undefined(part, errorPlace)) {
        return 0;
    }
    return FindPart(whole, part, 0) != NOT_FOUND;
}

_Bool Libraries_Language_Types_Text_StartsWithNative_text_text(void *me, ObjectData *data, Text *whole, Text *part, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(whole, errorPlace) || Quorum_Is_Undefined(part, errorPlace)) {
        return 0;
    }
    return HasPart(whole, part, 0);
}

_Bool Libraries_Language_Types_Text_EndsWithNative_text_text(void *me, ObjectData *data, Text *whole, Text *part, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(whole, errorPlace) || Quorum_Is_Undefined(part, errorPlace)) {
        return 0;
    }
    return HasPart(whole, part, whole->size - part->size);
}

int Libraries_Language_Types_Text_IndexOfNative_text_text(void *me, ObjectData *data, Text *whole, Text *part, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(whole, errorPlace) || Quorum_Is_Undefined(part, errorPlace)) {
        return 0;
    }
    return FindPart(whole, part, 0);
}

/* A start before the text means its beginning, and one after it means its end,
   as on the bytecode target. */
int Libraries_Language_Types_Text_IndexOfNative_text_text_integer(void *me, ObjectData *data, Text *whole, Text *part, int start, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(whole, errorPlace) || Quorum_Is_Undefined(part, errorPlace)) {
        return 0;
    }
    if (start < 0) {
        start = 0;
    } else if (start > whole->size) {
        start = whole->size;
    }
    return FindPart(whole, part, start);
}

_Bool Libraries_Language_Types_Text_IsEmptyNative_text(void *me, ObjectData *data, Text *value, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(value, errorPlace)) {
        return 0;
    }
    return value->size == 0;
}

/* Replacing an empty text puts the replacement before every character, and at
   the end. */
Text *Libraries_Language_Types_Text_ReplaceNative_text_text_text(void *me, ObjectData *data, Text *whole, Text *old, Text *replacement, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(whole, errorPlace) || Quorum_Is_Undefined(old, errorPlace) || Quorum_Is_Undefined(replacement, errorPlace)) {
        return 0;
    }
    int step = old->size == 0 ? 1 : old->size;
    long long count = 0;
    for (int place = FindPart(whole, old, 0); place != NOT_FOUND; place = FindPart(whole, old, place + step)) {
        count++;
    }
    if (count == 0) {
        return whole;
    }

    Text *made = Quorum_Make_Text_Of_Size(whole->size + count * (replacement->size - old->size));
    int size = 0;
    int copied = 0;
    for (int place = FindPart(whole, old, 0); place != NOT_FOUND; place = FindPart(whole, old, place + step)) {
        size = AddPieces(made, size, whole->pieces + copied, place - copied);
        size = AddPieces(made, size, replacement->pieces, replacement->size);
        copied = place + old->size;
    }
    AddPieces(made, size, whole->pieces + copied, whole->size - copied);
    return made;
}

Text *Libraries_Language_Types_Text_TrimNative_text(void *me, ObjectData *data, Text *value, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(value, errorPlace)) {
        return 0;
    }
    int start = 0;
    int end = value->size;
    while (start < end && value->pieces[start] <= LAST_TRIMMED_CHARACTER) {
        start++;
    }
    while (end > start && value->pieces[end - 1] <= LAST_TRIMMED_CHARACTER) {
        end--;
    }
    return CopyPart(value, start, end, errorPlace);
}

/* Finds whether a character can be inside a word without being a letter. */
static _Bool CanBeInsideWord(int character) {
    return (character >= '0' && character <= '9') || (character >= FIRST_ADDED_ACCENT && character <= LAST_ADDED_ACCENT)
        || character == '\'' || character == '.' || character == '-' || character == '_' || character == SOFT_HYPHEN;
}

/* Finds whether a word has a letter before a place. */
static _Bool HasLetterBefore(const Text *text, int place) {
    while (place > 0) {
        place--;
        if (place > 0 && IsSecondHalf(text->pieces[place]) && IsFirstHalf(text->pieces[place - 1])) {
            place--;
        }
        int next = place;
        int character = (int) ReadCharacter(text, &next);
        if (!CanBeInsideWord(character)) {
            return HasCapitals(character);
        }
    }
    return 0;
}

/* Finds whether a word goes on, with a letter at a place or after it. */
static _Bool HasLetterFrom(const Text *text, int place) {
    while (place < text->size) {
        int character = (int) ReadCharacter(text, &place);
        if (!CanBeInsideWord(character)) {
            return HasCapitals(character);
        }
    }
    return 0;
}

Text *Libraries_Language_Types_Text_ToLowerCase(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const Text *value = GetValue(data);
    if (Quorum_Is_Undefined(value, errorPlace)) {
        return 0;
    }
    KEEP_REFERENCE(keptValue, value);
    /* at most, each piece becomes two */
    Text *made = Quorum_Make_Text_Of_Size(2LL * value->size);
    int size = 0;
    int place = 0;
    while (place < value->size) {
        int start = place;
        int letter = (int) ReadCharacter(value, &place);
        int small = GetSmallLetter(letter);
        if (letter == CAPITAL_SIGMA && HasLetterBefore(value, start) && !HasLetterFrom(value, place)) {
            small = SMALL_SIGMA_AT_END;
        }
        size += WriteCharacterPieces(small, made->pieces + size);
        if (letter == CAPITAL_I_WITH_DOT) {
            size += WriteCharacterPieces(DOT_ABOVE, made->pieces + size);
        }
    }
    return CopyPart(made, 0, size, errorPlace);
}

Text *Libraries_Language_Types_Text_ToUpperCase(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const Text *value = GetValue(data);
    if (Quorum_Is_Undefined(value, errorPlace)) {
        return 0;
    }
    KEEP_REFERENCE(keptValue, value);
    Text *made = Quorum_Make_Text_Of_Size((long long) MOST_CAPITALS * value->size);
    int size = 0;
    int place = 0;
    while (place < value->size) {
        int letter = (int) ReadCharacter(value, &place);
        const SeveralCapitals *several = FindSeveralCapitals(letter);
        if (several == 0) {
            size += WriteCharacterPieces(GetCapitalLetter(letter), made->pieces + size);
        } else {
            for (int i = 0; i < MOST_CAPITALS && several->capitals[i] != 0; i++) {
                size += WriteCharacterPieces(several->capitals[i], made->pieces + size);
            }
        }
    }
    return CopyPart(made, 0, size, errorPlace);
}

/* Finds which of two texts comes first, as Quorum_Compare_Text does, but
   capital and small letters count as the same. */
static int CompareIgnoringCase(const Text *left, const Text *right) {
    int leftPlace = 0;
    int rightPlace = 0;
    while (leftPlace < left->size && rightPlace < right->size) {
        int leftLetter = IgnoreCase((int) ReadCharacter(left, &leftPlace));
        int rightLetter = IgnoreCase((int) ReadCharacter(right, &rightPlace));
        if (leftLetter != rightLetter) {
            return leftLetter - rightLetter;
        }
    }
    return (left->size - leftPlace) - (right->size - rightPlace);
}

/* Nothing is equal to an undefined text on the right, but one on the left is an
   error, as on the bytecode target. */
_Bool Libraries_Language_Types_Text_EqualsIgnoringCaseNative_text_text(void *me, ObjectData *data, Text *left, Text *right, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(left, errorPlace) || right == 0) {
        return 0;
    }
    return CompareIgnoringCase(left, right) == 0;
}

int Libraries_Language_Types_Text_CompareInt_text_text_boolean(void *me, ObjectData *data, Text *left, Text *right, _Bool isIgnoringCase, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(left, errorPlace) || Quorum_Is_Undefined(right, errorPlace)) {
        return 0;
    }
    return isIgnoringCase ? CompareIgnoringCase(left, right) : Quorum_Compare_Text(left, right);
}
