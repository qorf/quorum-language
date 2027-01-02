/*
    Which letters have a capital and a small form, in every language. Letters are
    numbered as in Unicode. The tables are in LetterCaseTables.h, which
    GenerateLetterCases.quorum in quorum-llvm writes from Unicode's own files:

    - capitalRanges has the capitals whose small letter changes back to them.
    - otherSmallLetters has letters whose small letter has a different capital.
    - otherCapitals has letters whose capital has a different small letter.
    - severalCapitals has letters that become more than one capital.
*/
#ifndef QUORUM_LETTER_CASES
#define QUORUM_LETTER_CASES

/* Letters up to here are in English, and are quicker to change. */
#define LAST_ENGLISH_CHARACTER 0x7F
#define ENGLISH_DISTANCE ('a' - 'A')
/* A letter can become at most this many when it's made a capital. */
#define MOST_CAPITALS 3

#define COUNT_ITEMS(table) ((int) (sizeof(table) / sizeof((table)[0])))

/* Capital letters in a row. Adding the distance to one gives its small letter.
   A step of 2 means that only every second character is a capital. */
typedef struct {
    int first;
    int last;
    int step;
    int distance;
} CapitalRange;

/* A letter that changes, but doesn't change back to the same letter. */
typedef struct {
    int letter;
    int changed;
} LetterChange;

/* A letter that becomes more than one capital, such as SS. Unused ones are 0. */
typedef struct {
    int letter;
    unsigned short capitals[MOST_CAPITALS];
} SeveralCapitals;

#include "LetterCaseTables.h"

static inline _Bool IsInRange(const CapitalRange *range, int letter) {
    return letter >= range->first && letter <= range->last && (letter - range->first) % range->step == 0;
}

/* Finds a letter in a table. If it isn't there, the letter doesn't change. */
static inline int FindChange(const LetterChange *changes, int count, int letter) {
    for (int i = 0; i < count; i++) {
        if (changes[i].letter == letter) {
            return changes[i].changed;
        }
    }
    return letter;
}

/* Gives a capital's small letter. Any other character stays the same. */
static inline int GetSmallLetter(int letter) {
    if (letter <= LAST_ENGLISH_CHARACTER) {
        return letter >= 'A' && letter <= 'Z' ? letter + ENGLISH_DISTANCE : letter;
    }
    for (int i = 0; i < COUNT_ITEMS(capitalRanges); i++) {
        if (IsInRange(&capitalRanges[i], letter)) {
            return letter + capitalRanges[i].distance;
        }
    }
    return FindChange(otherSmallLetters, COUNT_ITEMS(otherSmallLetters), letter);
}

/* Gives a small letter's capital, if that's one letter. Any other character
   stays the same. */
static inline int GetCapitalLetter(int letter) {
    if (letter <= LAST_ENGLISH_CHARACTER) {
        return letter >= 'a' && letter <= 'z' ? letter - ENGLISH_DISTANCE : letter;
    }
    for (int i = 0; i < COUNT_ITEMS(capitalRanges); i++) {
        int capital = letter - capitalRanges[i].distance;
        if (IsInRange(&capitalRanges[i], capital)) {
            return capital;
        }
    }
    return FindChange(otherCapitals, COUNT_ITEMS(otherCapitals), letter);
}

/* Finds the capitals of a letter that becomes more than one. Returns 0 for any
   other character. */
static inline const SeveralCapitals *FindSeveralCapitals(int letter) {
    if (letter <= LAST_ENGLISH_CHARACTER) {
        return 0;
    }
    for (int i = 0; i < COUNT_ITEMS(severalCapitals); i++) {
        if (severalCapitals[i].letter == letter) {
            return &severalCapitals[i];
        }
    }
    return 0;
}

/* Finds whether a character is a letter that has capitals. */
static inline _Bool HasCapitals(int letter) {
    return GetSmallLetter(letter) != letter || GetCapitalLetter(letter) != letter || FindSeveralCapitals(letter) != 0;
}

/* Changes a letter so that it's the same whether it was a capital or not. Some
   letters share a capital but not a small letter, so this needs both steps. */
static inline int IgnoreCase(int letter) {
    return GetSmallLetter(GetCapitalLetter(letter));
}

#endif
