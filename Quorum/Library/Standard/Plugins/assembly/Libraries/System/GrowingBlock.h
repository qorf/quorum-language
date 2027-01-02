/*
    Gathers bytes or pieces of text when nobody knows how many there will be.
    The function that uses one has to keep its contents, in a variable that it
    sets again after each call to AddToBlock:

    GrowingBlock block = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    AddToBlock(&block, bytes, count, &keptContents);
*/
#ifndef QUORUM_GROWING_BLOCK
#define QUORUM_GROWING_BLOCK

#include "Utf8.h"

/* How much room a block has at first, in bytes. */
#define FIRST_ROOM 256
/* The most bytes that one text or array can come from. */
#define LARGEST_TEXT 2147483647LL

typedef struct {
    Byte *contents;
    /* Both in bytes. */
    MemorySize size;
    MemorySize room;
} GrowingBlock;

/* Makes sure that there's room for more bytes. */
static inline void MakeRoom(GrowingBlock *block, MemorySize added, void *volatile *kept) {
    MemorySize needed = block->size + added;
    if (needed < added) {
        Quorum_Stop_Without_Memory();
    }
    if (needed <= block->room) {
        return;
    }
    MemorySize room = block->room == 0 ? FIRST_ROOM : block->room;
    while (room < needed) {
        room = room > (MemorySize) -1 / 2 ? needed : room * 2;
    }
    Byte *made = Quorum_Make_Text(room);
    if (block->size > 0) {
        __builtin_memcpy(made, block->contents, block->size);
    }
    block->contents = made;
    block->room = room;
    *kept = made;
}

/* Gives a block's size. It stops the program if that's more than one text or
   array can come from, as when there's no memory left. */
static inline int GetBlockSize(const GrowingBlock *block) {
    if (block->size > LARGEST_TEXT) {
        Quorum_Stop_Without_Memory();
    }
    return (int) block->size;
}

/* Adds bytes to the end of a block. Something else has to keep them. */
static inline void AddToBlock(GrowingBlock *block, const void *added, MemorySize count, void *volatile *kept) {
    if (count == 0) {
        return;
    }
    MakeRoom(block, count, kept);
    __builtin_memcpy(block->contents + block->size, added, count);
    block->size += count;
}

/* Adds a text's pieces to the end of a block. */
static inline void AddTextToBlock(GrowingBlock *block, const Text *text, void *volatile *kept) {
    KEEP_REFERENCE(keptText, text);
    AddToBlock(block, text->pieces, (MemorySize) text->size * sizeof(unsigned short), kept);
}

/* Makes a text from a block that holds pieces. */
static inline Text *MakeTextFromPieces(const GrowingBlock *block) {
    Text *made = Quorum_Make_Text_Of_Size((long long) (block->size / sizeof(unsigned short)));
    if (block->size > 0) {
        __builtin_memcpy(made->pieces, block->contents, block->size);
    }
    return made;
}

/* Stands for a text in a pattern. */
#define TEXT_MARK '%'

/* Makes a text from a pattern such as "% has no entry named %.", with a text in
   place of each mark. Pass 0 for those that it doesn't have. */
static inline Text *FillInText(const char *pattern, const Text *first, const Text *second, const Text *third) {
    KEEP_REFERENCE(keptFirst, first);
    KEEP_REFERENCE(keptSecond, second);
    KEEP_REFERENCE(keptThird, third);
    const Text *texts[] = {first, second, third};
    int used = 0;
    GrowingBlock block = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    for (; *pattern != 0; pattern++) {
        if (*pattern == TEXT_MARK) {
            AddTextToBlock(&block, texts[used], &keptContents);
            used++;
        } else {
            unsigned short piece = (Byte) *pattern;
            AddToBlock(&block, &piece, sizeof(piece), &keptContents);
        }
    }
    return MakeTextFromPieces(&block);
}

#endif
