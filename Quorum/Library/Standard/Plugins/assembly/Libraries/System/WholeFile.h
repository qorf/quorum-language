/*
    Reads and writes whole files at once.
*/
#ifndef QUORUM_WHOLE_FILE
#define QUORUM_WHOLE_FILE

#include "FileFacts.h"
#include "../Containers/MakeByteArray.h"

/* Read from the disk at once. */
#define FILE_PART_SIZE 65536
/* One more byte than fits, so that a file that's too large is noticed. */
#define WHOLE_FILE (LARGEST_TEXT + 1)

/* Reads a file into a block, up to a number of bytes. Returns false if it
   couldn't. */
static inline _Bool ReadFileBytes(const Text *path, long long most, GrowingBlock *block, void *volatile *kept) {
    KEEP_REFERENCE(keptPath, path);
    FileHandle file = OpenFile(path, READ_FILE);
    if (file == NO_FILE) {
        return 0;
    }
    /* Most files don't change while they're read, so this is all the room it
       needs, and one more part to find the end. */
    double size = GetFacts(path).size;
    if (size < most) {
        MakeRoom(block, (MemorySize) size + FILE_PART_SIZE, kept);
    }
    int count;
    do {
        MakeRoom(block, FILE_PART_SIZE, kept);
        long long left = most - (long long) block->size;
        count = ReadFromFile(file, block->contents + block->size, left < FILE_PART_SIZE ? (int) left : FILE_PART_SIZE);
        if (count > 0) {
            block->size += (MemorySize) count;
        }
    } while (count > 0 && (long long) block->size < most);
    CloseFile(file);
    return count >= 0;
}

/* Returns 0 if the file can't be read. That isn't an error yet, so the caller
   has to raise one if it should be. */
static inline void *ReadToByteArray(const Text *path, ErrorPlace *errorPlace) {
    GrowingBlock block = {0, 0, 0};
    KEEP_REFERENCE(keptContents, 0);
    if (!ReadFileBytes(path, WHOLE_FILE, &block, &keptContents)) {
        return 0;
    }
    return CopyToByteArray(block.contents, GetBlockSize(&block), errorPlace);
}

/* Replaces a file with what a ByteArray holds. Returns false if it couldn't. */
static inline _Bool WriteWholeFile(const Text *path, void *array) {
    KEEP_REFERENCE(keptArray, array);
    FileHandle file = OpenFile(path, WRITE_NEW_FILE);
    if (file == NO_FILE) {
        return 0;
    }
    const Bytes *bytes = GetBytes(array);
    _Bool isWritten = bytes == 0 || WriteToFile(file, bytes->items, bytes->size);
    return CloseFile(file) && isWritten;
}

#endif
