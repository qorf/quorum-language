/*
    The rules for text, shared by every platform, including WebAssembly.
*/

#include "SystemActions.h"

/* Outputs Java's error for using something undefined, and ends the program.
   It's in Runtime.c and in Runtime.js, because WebAssembly can't output by
   itself. */
_Noreturn void Quorum_Stop_For_Undefined(int line);

/* Room for the longest number that Quorum writes, and to spare. */
#define NUMBER_ROOM 64
/* Room for the longest integer, which is -2147483648. */
#define INTEGER_ROOM 11

/* Writes a number exactly as Java does, in memory with NUMBER_ROOM characters.
   Returns how many it wrote. It's in Runtime.c and in Runtime.js, because
   JavaScript already knows how to find a number's digits. */
int Quorum_Write_Number(double value, char *written);

/* Makes a text of a size. Its characters still have to be filled in. */
static Text *MakeText(int size) {
    Text *made = Quorum_Make_Text(sizeof(Text) + (MemorySize) size * sizeof(made->pieces[0]));
    made->size = size;
    return made;
}

/* Makes a text from digits, signs and plain letters. */
static Text *MakeTextFrom(const char *characters, int size) {
    Text *made = MakeText(size);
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
    return MakeTextFrom(written + first, INTEGER_ROOM - first);
}

/* Makes a text from a number, such as "2.5". */
Text *Quorum_Number_To_Text(double value) {
    char written[NUMBER_ROOM];
    int size = Quorum_Write_Number(value, written);
    return MakeTextFrom(written, size);
}

/* Finds which of two texts comes first. It gives less than 0 if the left one
   does, 0 if they're the same, and more than 0 if the right one does. As on
   Java, the first pieces that differ decide. If none do, the shorter text comes
   first. */
int Quorum_Compare_Text(const Text *left, const Text *right, int line) {
    if (left == 0 || right == 0) {
        Quorum_Stop_For_Undefined(line);
    }
    int shortest = left->size < right->size ? left->size : right->size;
    for (int i = 0; i < shortest; i++) {
        int difference = left->pieces[i] - right->pieces[i];
        if (difference != 0) {
            return difference;
        }
    }
    return left->size - right->size;
}

/* The most pieces that a text can have. Java allows slightly more. This leaves
   room for the size in bytes to fit in 32 bits, as WebAssembly needs. */
#define LARGEST_TEXT 0x7FFF0000

/* Makes a new text from two others. The program has already stored both where
   the garbage collector can find them, so making the new one can't free them. */
Text *Quorum_Join_Text(const Text *left, const Text *right, int line) {
    if (left == 0 || right == 0) {
        Quorum_Stop_For_Undefined(line);
    }
    if (right->size > LARGEST_TEXT - left->size) {
        StopWithoutMemory();
    }
    Text *joined = MakeText(left->size + right->size);
    __builtin_memcpy(joined->pieces, left->pieces, left->size * sizeof(left->pieces[0]));
    __builtin_memcpy(joined->pieces + left->size, right->pieces, right->size * sizeof(right->pieces[0]));
    return joined;
}
