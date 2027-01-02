/*
    The rules for text, shared by every platform, including WebAssembly.
*/

#include "SystemActions.h"

/* Room for the longest number that Quorum writes, and to spare. */
#define NUMBER_ROOM 64
/* Room for the longest integer, which is -2147483648. */
#define INTEGER_ROOM 11

/* Writes a number exactly as Java does, in memory with NUMBER_ROOM characters.
   Returns how many it wrote. It's in Runtime.c and in Runtime.js, because
   JavaScript already knows how to find a number's digits. */
int Quorum_Write_Number(double value, char *written);

/* Reads a number such as -2.5E10. The text ends with a 0, which isn't counted
   in the size. It's in Runtime.c and in Runtime.js too. */
double Quorum_Read_Number(const char *written, int size);

/* The most pieces that a text can have. Bytecode allows slightly more. This leaves
   room for the size in bytes to fit in 32 bits, as WebAssembly needs. */
#define LARGEST_TEXT 0x7FFF0000

/* Makes a text of a size. Its characters still have to be filled in. */
Text *Quorum_Make_Text_Of_Size(long long size) {
    if (size > LARGEST_TEXT) {
        Quorum_Stop_Without_Memory();
    }
    Text *made = Quorum_Make_Text(sizeof(Text) + (MemorySize) size * sizeof(made->pieces[0]));
    made->size = (int) size;
    return made;
}

/* Makes a text from digits, signs and plain letters. */
Text *Quorum_Make_Text_From(const char *characters, int size) {
    Text *made = Quorum_Make_Text_Of_Size(size);
    for (int i = 0; i < size; i++) {
        made->pieces[i] = characters[i];
    }
    return made;
}

/* Makes a text from an integer, such as "5". */
Text *Quorum_Integer_To_Text(int value) {
    char written[INTEGER_ROOM];
    int first = INTEGER_ROOM;
    /* The smallest integer has no positive twin, unless it's unsigned. */
    unsigned int left = value < 0 ? 0u - (unsigned int) value : (unsigned int) value;
    /* The last digit is found first, so they're written from the end. */
    do {
        first--;
        written[first] = '0' + left % 10;
        left /= 10;
    } while (left != 0);
    if (value < 0) {
        first--;
        written[first] = '-';
    }
    return Quorum_Make_Text_From(written + first, INTEGER_ROOM - first);
}

/* Makes a text from a number, such as "2.5". */
Text *Quorum_Number_To_Text(double value) {
    char written[NUMBER_ROOM];
    int size = Quorum_Write_Number(value, written);
    return Quorum_Make_Text_From(written, size);
}

/* Finds which of two texts comes first. It gives less than 0 if the left one
   does, 0 if they're the same, and more than 0 if the right one does. As on
   Java, the first pieces that differ decide. If none do, the shorter text comes
   first. Neither can be undefined. */
int Quorum_Compare_Text(const Text *left, const Text *right) {
    int shortest = left->size < right->size ? left->size : right->size;
    for (int i = 0; i < shortest; i++) {
        int difference = left->pieces[i] - right->pieces[i];
        if (difference != 0) {
            return difference;
        }
    }
    return left->size - right->size;
}

/* Makes a new text from two others, which can't be undefined. It keeps both while it makes the new one,
   so a C file can pass a text that it only just made. */
Text *Quorum_Join_Text(const Text *left, const Text *right) {
    KEEP_REFERENCE(keptLeft, left);
    KEEP_REFERENCE(keptRight, right);
    Text *joined = Quorum_Make_Text_Of_Size((long long) left->size + right->size);
    __builtin_memcpy(joined->pieces, left->pieces, left->size * sizeof(left->pieces[0]));
    __builtin_memcpy(joined->pieces + left->size, right->pieces, right->size * sizeof(right->pieces[0]));
    return joined;
}

/* Finds whether a character is a digit from 0 to 9. */
static _Bool IsDigit(unsigned short character) {
    return character >= '0' && character <= '9';
}

/* Finds whether a character is a plus or a minus sign. */
static _Bool IsSign(unsigned short character) {
    return character == '+' || character == '-';
}

/* Skips digits from a position on, and gives the position after them. */
static int SkipDigits(const Text *text, int position, int end) {
    while (position < end && IsDigit(text->pieces[position])) {
        position++;
    }
    return position;
}

/* Finds whether a part of a text is the same as some plain letters. */
static _Bool HasLetters(const Text *text, int start, int end, const char *letters) {
    for (int i = start; i < end; i++, letters++) {
        if (*letters == 0 || text->pieces[i] != *letters) {
            return 0;
        }
    }
    return *letters == 0;
}

_Bool Quorum_Find_Integer(const Text *text, int *found) {
    int first = text->size > 0 && IsSign(text->pieces[0]) ? 1 : 0;
    if (first == text->size || SkipDigits(text, first, text->size) != text->size) {
        return 0;
    }
    _Bool isNegative = text->pieces[0] == '-';
    /* This has room for one digit too many, which is enough to notice. */
    long long value = 0;
    for (int i = first; i < text->size; i++) {
        value = value * 10 + (text->pieces[i] - '0');
        if (value > 0x7FFFFFFFLL + isNegative) {
            return 0;
        }
    }
    *found = (int) (isNegative ? -value : value);
    return 1;
}

/* Finds whether a part of a text is a number, after its sign: digits with at
   most one point, and then an exponent if there is one, such as 1.5E10. */
static _Bool IsNumber(const Text *text, int start, int end) {
    if (HasLetters(text, start, end, "NaN") || HasLetters(text, start, end, "Infinity")) {
        return 1;
    }
    int position = SkipDigits(text, start, end);
    int digits = position - start;
    if (position < end && text->pieces[position] == '.') {
        int fraction = position + 1;
        position = SkipDigits(text, fraction, end);
        digits += position - fraction;
    }
    if (digits == 0) {
        return 0;
    }
    if (position < end && (text->pieces[position] == 'e' || text->pieces[position] == 'E')) {
        position++;
        if (position < end && IsSign(text->pieces[position])) {
            position++;
        }
        int exponent = position;
        position = SkipDigits(text, exponent, end);
        if (position == exponent) {
            return 0;
        }
    }
    return position == end;
}

/* Finds whether a number ends with a letter that says what kind it is, as in
   2.5f or 2.5D. The bytecode target allows one. */
static _Bool HasKindLetter(const Text *text, int start, int end) {
    if (end - start < 2 || !(IsDigit(text->pieces[end - 2]) || text->pieces[end - 2] == '.')) {
        return 0;
    }
    unsigned short last = text->pieces[end - 1];
    return last == 'f' || last == 'F' || last == 'd' || last == 'D';
}

_Bool Quorum_Find_Number(const Text *text, double *found) {
    int start = 0;
    int end = text->size;
    while (start < end && text->pieces[start] <= ' ') {
        start++;
    }
    while (end > start && text->pieces[end - 1] <= ' ') {
        end--;
    }
    if (HasKindLetter(text, start, end)) {
        end--;
    }
    int first = start < end && IsSign(text->pieces[start]) ? start + 1 : start;
    if (!IsNumber(text, first, end)) {
        return 0;
    }

    /* It only has plain letters, so one byte is enough for each. The memory
       starts as zeros, so there's one at the end. */
    KEEP_REFERENCE(keptText, text);
    char *written = Quorum_Make_Text(end - start + 1);
    for (int i = start; i < end; i++) {
        written[i - start] = (char) text->pieces[i];
    }
    *found = Quorum_Read_Number(written, end - start);
    return 1;
}

/* Casts a text to an integer. */
int Quorum_Text_To_Integer(const Text *text, ErrorPlace *errorPlace) {
    int found = 0;
    if (text == 0 || !Quorum_Find_Integer(text, &found)) {
        errorPlace->kind = CAST_ERROR;
    }
    return found;
}

/* Casts a text to a number. The bytecode target gives a different error for an
   undefined text here than it does for the other two. */
double Quorum_Text_To_Number(const Text *text, ErrorPlace *errorPlace) {
    double found = 0;
    if (!Quorum_Is_Undefined(text, errorPlace) && !Quorum_Find_Number(text, &found)) {
        errorPlace->kind = CAST_ERROR;
    }
    return found;
}

/* Casts a text to a boolean. It has to be exactly true or false. */
_Bool Quorum_Text_To_Boolean(const Text *text, ErrorPlace *errorPlace) {
    if (text != 0 && HasLetters(text, 0, text->size, "true")) {
        return 1;
    }
    if (text == 0 || !HasLetters(text, 0, text->size, "false")) {
        errorPlace->kind = CAST_ERROR;
    }
    return 0;
}
