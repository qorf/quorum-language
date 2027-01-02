/*
    Turns the bytes in files into text, and back. Files hold UTF-8, which uses
    one to four bytes for each character. Text holds UTF-16 pieces.
*/
#ifndef QUORUM_UTF8
#define QUORUM_UTF8

#include "SystemActions.h"

typedef unsigned char Byte;

/* A character takes at most this many bytes. */
#define MOST_BYTES_IN_CHARACTER 4
/* A piece of text takes at most this many. Two pieces that are a pair take 4. */
#define MOST_BYTES_IN_PIECE 3
/* Stands for bytes that aren't a character. */
#define REPLACEMENT_CHARACTER 0xFFFD
/* Stands for half of a pair, which isn't a character by itself. */
#define BROKEN_PAIR '?'

/* The first piece of a pair is from FIRST_HALF up to SECOND_HALF, and the second
   is from there up to AFTER_HALVES. Each holds 10 bits of the character. */
#define FIRST_HALF 0xD800
#define SECOND_HALF 0xDC00
#define AFTER_HALVES 0xE000
#define BITS_IN_HALF 10
#define FIRST_CHARACTER_WITH_PAIR 0x10000

/* A byte after the first has its top two bits set to 10, and holds 6 more. */
#define LATER_BYTE 0x80
#define LAST_LATER_BYTE 0xBF
#define BITS_IN_LATER_BYTE 6
#define LATER_BYTE_BITS 0x3F
#define ALL_BITS_IN_BYTE 0xFF

/* The first byte says how many there are. These are where each size starts. */
#define FIRST_OF_TWO_BYTES 0xC2
#define FIRST_OF_THREE_BYTES 0xE0
#define FIRST_OF_FOUR_BYTES 0xF0
#define LAST_FIRST_BYTE 0xF4
#define TWO_BYTE_MARK 0xC0
/* The first characters that need two bytes, and three. */
#define FIRST_TWO_BYTE_CHARACTER 0x80
#define FIRST_THREE_BYTE_CHARACTER 0x800

/* After these first bytes, the second byte has a smaller range. Anything else
   could have been written with fewer bytes, or is past the last character. */
#define LOWEST_SECOND_AFTER_E0 0xA0
#define LOWEST_SECOND_AFTER_F0 0x90
#define HIGHEST_SECOND_AFTER_F4 0x8F

/* Gives how many bytes a character has from its first byte, or 0 if no
   character starts with that byte. */
static inline int GetCharacterSize(Byte first) {
    if (first < FIRST_TWO_BYTE_CHARACTER) {
        return 1;
    }
    if (first < FIRST_OF_TWO_BYTES || first > LAST_FIRST_BYTE) {
        return 0;
    }
    return first < FIRST_OF_THREE_BYTES ? 2 : first < FIRST_OF_FOUR_BYTES ? 3 : 4;
}

/* Finds whether a byte can follow a character's first byte. */
static inline _Bool CanFollow(Byte first, int place, Byte next) {
    Byte lowest = LATER_BYTE;
    Byte highest = LAST_LATER_BYTE;
    if (place == 1 && first == FIRST_OF_THREE_BYTES) {
        lowest = LOWEST_SECOND_AFTER_E0;
    } else if (place == 1 && first == FIRST_OF_FOUR_BYTES) {
        lowest = LOWEST_SECOND_AFTER_F0;
    } else if (place == 1 && first == LAST_FIRST_BYTE) {
        highest = HIGHEST_SECOND_AFTER_F4;
    }
    return next >= lowest && next <= highest;
}

/* Joins a character's bytes. */
static inline unsigned int JoinCharacter(const Byte *bytes, int size) {
    if (size == 1) {
        return bytes[0];
    }
    /* The first byte starts with a 1 for each byte, and then a 0. The rest of its
       bits are part of the character. */
    unsigned int character = bytes[0] & (ALL_BITS_IN_BYTE >> (size + 1));
    for (int i = 1; i < size; i++) {
        character = character << BITS_IN_LATER_BYTE | (bytes[i] & LATER_BYTE_BITS);
    }
    return character;
}

static inline _Bool IsFirstHalf(unsigned int piece) {
    return piece >= FIRST_HALF && piece < SECOND_HALF;
}

static inline _Bool IsSecondHalf(unsigned int piece) {
    return piece >= SECOND_HALF && piece < AFTER_HALVES;
}

/* Reads the character at a place in a text, and moves the place past it. */
static inline unsigned int ReadCharacter(const Text *text, int *place) {
    unsigned int character = text->pieces[*place];
    (*place)++;
    if (IsFirstHalf(character) && *place < text->size && IsSecondHalf(text->pieces[*place])) {
        character = FIRST_CHARACTER_WITH_PAIR + ((character - FIRST_HALF) << BITS_IN_HALF) + (text->pieces[*place] - SECOND_HALF);
        (*place)++;
    }
    return character;
}

/* Writes a character as one piece or two. Returns how many it wrote. */
static inline int WriteCharacterPieces(unsigned int character, unsigned short *pieces) {
    if (character < FIRST_CHARACTER_WITH_PAIR) {
        pieces[0] = (unsigned short) character;
        return 1;
    }
    character -= FIRST_CHARACTER_WITH_PAIR;
    pieces[0] = (unsigned short) (FIRST_HALF + (character >> BITS_IN_HALF));
    pieces[1] = (unsigned short) (SECOND_HALF + (character & ((1 << BITS_IN_HALF) - 1)));
    return 2;
}

/*
    Turns bytes into pieces of text. There must be room for as many pieces as
    there are bytes. If the last character isn't complete, it's left for later,
    unless there are no more bytes. Returns how many bytes it used.
*/
static inline int DecodeBytes(const Byte *bytes, int count, _Bool isEnd, unsigned short *pieces, int *pieceCount) {
    int used = 0;
    int made = 0;
    while (used < count) {
        Byte first = bytes[used];
        int size = GetCharacterSize(first);
        int good = 1;
        while (good < size && used + good < count && CanFollow(first, good, bytes[used + good])) {
            good++;
        }
        if (good < size && used + good == count && !isEnd) {
            break;
        }
        unsigned int character = good == size ? JoinCharacter(bytes + used, size) : REPLACEMENT_CHARACTER;
        if (character >= FIRST_HALF && character < AFTER_HALVES) {
            character = REPLACEMENT_CHARACTER;
        }
        made += WriteCharacterPieces(character, pieces + made);
        used += good;
    }
    *pieceCount = made;
    return used;
}

/* Writes a character as bytes. Returns how many it wrote. */
static inline int EncodeCharacter(unsigned int character, Byte *bytes) {
    if (character < FIRST_TWO_BYTE_CHARACTER) {
        bytes[0] = (Byte) character;
        return 1;
    }
    int size = character < FIRST_THREE_BYTE_CHARACTER ? 2 : character < FIRST_CHARACTER_WITH_PAIR ? 3 : 4;
    for (int i = size - 1; i > 0; i--) {
        bytes[i] = (Byte) (LATER_BYTE | (character & LATER_BYTE_BITS));
        character >>= BITS_IN_LATER_BYTE;
    }
    Byte mark = size == 2 ? TWO_BYTE_MARK : size == 3 ? FIRST_OF_THREE_BYTES : FIRST_OF_FOUR_BYTES;
    bytes[0] = (Byte) (mark | character);
    return size;
}

/* Writes the character at a place in a text as bytes, and moves the place past
   it. Returns how many bytes it wrote. */
static inline int EncodeNext(const Text *text, int *place, Byte *bytes) {
    unsigned int character = ReadCharacter(text, place);
    if (character >= FIRST_HALF && character < AFTER_HALVES) {
        character = BROKEN_PAIR;
    }
    return EncodeCharacter(character, bytes);
}

/* Bytes that the collector made, with a 0 after the last one. */
typedef struct {
    int count;
    Byte bytes[];
} EncodedText;

static inline EncodedText *EncodeText(const Text *text) {
    KEEP_REFERENCE(keptText, text);
    EncodedText *made = Quorum_Make_Text(sizeof(EncodedText) + (MemorySize) text->size * MOST_BYTES_IN_PIECE + 1);
    for (int i = 0; i < text->size;) {
        made->count += EncodeNext(text, &i, made->bytes + made->count);
    }
    return made;
}

/* Makes a text from bytes. Something else has to keep the bytes. */
static inline Text *DecodeText(const Byte *bytes, int count) {
    unsigned short *pieces = Quorum_Make_Text((MemorySize) count * sizeof(unsigned short) + 1);
    KEEP_REFERENCE(keptPieces, pieces);
    int size;
    DecodeBytes(bytes, count, 1, pieces, &size);
    Text *made = Quorum_Make_Text_Of_Size(size);
    __builtin_memcpy(made->pieces, pieces, (MemorySize) size * sizeof(unsigned short));
    return made;
}

#endif
