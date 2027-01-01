/*
    The garbage collector, included by Collector.c. It stops the program, marks
    everything that can still be used, and frees the rest. Objects never move.

    Memory is divided into blocks, and each block into slots of one size.
    Anything too large for a slot gets its own memory from the platform. Two
    tables at the start of each block have a bit for each slot: one for the
    slots in use, and one for those marked by the last collection. Sweeping a
    block copies the marks over the slots in use, without touching the objects.

    A block is only swept when its space is needed, so most of a pause is spent
    marking.
*/

/* Blocks start at a multiple of this, so rounding an address down finds its
   block. */
#define BLOCK_SIZE 16384
#define SMALLEST_SLOT ALIGNMENT
#define LARGEST_SLOT 2048

/* Slot sizes go up by the smallest slot until here. After that, there are
   four between each power of two and the next. */
#define LAST_EVEN_SIZE 128
#define LAST_EVEN_POWER 7
#define EVEN_SIZES (LAST_EVEN_SIZE / SMALLEST_SLOT)
#define SIZES_BETWEEN_POWERS 4
#define POWERS_AFTER_EVEN 4
#define SIZE_COUNT (EVEN_SIZES + SIZES_BETWEEN_POWERS * POWERS_AFTER_EVEN)

/* The tables have one group of bits for each 64 slots. */
#define SLOTS_IN_GROUP 64
#define GROUP_COUNT (BLOCK_SIZE / SMALLEST_SLOT / SLOTS_IN_GROUP)

/* The first collection waits until this much was made, so that small programs
   never stop to collect. */
#define FIRST_COLLECTION (16 * 1024 * 1024)

/* How many entries a table has room for when it's first needed. */
#define FIRST_TABLE_ROOM 64

typedef unsigned long long SlotGroup;

/* What a block or a large piece of memory holds. Text has no references.
   Searched memory can have them anywhere. */
enum { OBJECTS, TEXT, SEARCHED, KIND_COUNT };

/* The start of each block. Its slots come after this. */
typedef struct Block {
    /* The next block with the same slot size and kind, or the next empty one. */
    struct Block *next;
    /* Both are 0 in a block that isn't used yet. */
    unsigned int slotSize;
    unsigned int slotCount;
    /* Every slot in the groups before this one is in use. */
    unsigned int searchFrom;
    unsigned char kind;
    unsigned char needsSweep;
    SlotGroup inUse[GROUP_COUNT];
    SlotGroup marked[GROUP_COUNT];
} Block;

#define FIRST_SLOT ((sizeof(Block) + ALIGNMENT - 1) / ALIGNMENT * ALIGNMENT)

/* Memory from the platform that is divided into blocks. */
typedef struct {
    char *start;
    char *end;
} Region;

/* An object or text that was too large for a slot. */
typedef struct {
    char *start;
    MemorySize size;
    unsigned char kind;
    unsigned char isMarked;
} LargeMemory;

/* A place where an object or text was found. Only one of block and large is
   set. */
typedef struct {
    Block *block;
    unsigned int slot;
    LargeMemory *large;
    char *start;
} FoundMemory;

static char *stackEnd;

/* The first block of each kind and slot size, and the one being filled. */
static Block *firstBlocks[KIND_COUNT][SIZE_COUNT];
static Block *currentBlocks[KIND_COUNT][SIZE_COUNT];
/* Blocks with nothing in them, which can take any slot size. */
static Block *emptyBlocks;
static int isSweepingDone = 1;

/* In order of address, so that an address can be found quickly. */
static Region *regions;
static int regionCount;
static int regionRoom;
/* The part of the newest region that hasn't been made into blocks. */
static char *nextBlock;
static char *lastBlockEnd;

/* Only in order of address during a collection. */
static LargeMemory *largeMemory;
static int largeCount;
static int largeRoom;

/* Something that is marked, but whose references haven't been followed. */
typedef struct {
    char *start;
    /* How much of it to search, or 0 for an object, whose class says where its
       references are. */
    MemorySize searchedSize;
} WaitingMemory;

/* A list is used because following references by recursion could overflow the
   stack. */
static WaitingMemory *waitingMemory;
static int waitingCount;
static int waitingRoom;

static MemorySize madeSinceCollecting;
static MemorySize collectAfter = FIRST_COLLECTION;

static void StartCollector(void *end) {
    stackEnd = end;
}

/* Makes sure that a table has room for another entry. */
static void *MakeRoom(void *table, int count, int *room, MemorySize entrySize) {
    if (count < *room) {
        return table;
    }
    int newRoom = *room == 0 ? FIRST_TABLE_ROOM : *room * 2;
    void *larger = realloc(table, newRoom * entrySize);
    if (larger == 0) {
        Quorum_Stop_Without_Memory();
    }
    memoryUse.fromPlatform += (newRoom - *room) * entrySize;
    *room = newRoom;
    return larger;
}

/* ---- Slot sizes ---- */

/* Finds the position of the smallest slot size that fits. */
static int FindSizePosition(MemorySize size) {
    if (size <= LAST_EVEN_SIZE) {
        return size == 0 ? 0 : (int) ((size - 1) / SMALLEST_SLOT);
    }
    unsigned int last = (unsigned int) size - 1;
    int power = 31 - __builtin_clz(last);
    unsigned int step = (1u << power) / SIZES_BETWEEN_POWERS;
    int stepsAfterPower = (last - (1u << power)) / step;
    return EVEN_SIZES + (power - LAST_EVEN_POWER) * SIZES_BETWEEN_POWERS + stepsAfterPower;
}

static unsigned int GetSlotSize(int position) {
    if (position < EVEN_SIZES) {
        return (position + 1) * SMALLEST_SLOT;
    }
    int afterEven = position - EVEN_SIZES;
    unsigned int power = 1u << (LAST_EVEN_POWER + afterEven / SIZES_BETWEEN_POWERS);
    return power + (afterEven % SIZES_BETWEEN_POWERS + 1) * (power / SIZES_BETWEEN_POWERS);
}

/* ---- Slots in a block ---- */

static char *GetSlotStart(Block *block, unsigned int slot) {
    return (char *) block + FIRST_SLOT + (MemorySize) slot * block->slotSize;
}

static SlotGroup GetSlotBit(unsigned int slot) {
    return (SlotGroup) 1 << (slot % SLOTS_IN_GROUP);
}

static int IsSlotSet(const SlotGroup *groups, unsigned int slot) {
    return (groups[slot / SLOTS_IN_GROUP] & GetSlotBit(slot)) != 0;
}

/* Takes the first free slot and fills it with zeros, or returns 0 if the block
   is full. */
static void *TakeSlot(Block *block) {
    for (; block->searchFrom < GROUP_COUNT; block->searchFrom++) {
        SlotGroup open = ~block->inUse[block->searchFrom];
        if (open == 0) {
            continue;
        }
        unsigned int slot = block->searchFrom * SLOTS_IN_GROUP + __builtin_ctzll(open);
        if (slot >= block->slotCount) {
            return 0;
        }
        block->inUse[block->searchFrom] |= GetSlotBit(slot);
        char *start = GetSlotStart(block, slot);
        __builtin_memset(start, 0, block->slotSize);
        return start;
    }
    return 0;
}

/* ---- Checking for mistakes ---- */

#ifdef CHECK_MEMORY
#define FREED_PATTERN 0xDB

/* So that using freed memory fails instead of appearing to work. */
static void FillFreedMemory(char *start, MemorySize size) {
    __builtin_memset(start, FREED_PATTERN, size);
}

static void FillFreedSlots(Block *block) {
    for (unsigned int slot = 0; slot < block->slotCount; slot++) {
        if (IsSlotSet(block->inUse, slot) && !IsSlotSet(block->marked, slot)) {
            FillFreedMemory(GetSlotStart(block, slot), block->slotSize);
        }
    }
}
#endif

/* ---- Sweeping ---- */

/* Frees every slot that wasn't marked. Returns 1 if nothing is left. */
static int Sweep(Block *block) {
#ifdef CHECK_MEMORY
    FillFreedSlots(block);
#endif
    SlotGroup anyInUse = 0;
    for (int i = 0; i < GROUP_COUNT; i++) {
        block->inUse[i] = block->marked[i];
        block->marked[i] = 0;
        anyInUse |= block->inUse[i];
    }
    block->searchFrom = 0;
    block->needsSweep = 0;
    return anyInUse == 0;
}

/* Sweeps the blocks that no one has needed yet. Any that turn out to be empty
   can then be used for another slot size. */
static void FinishSweeping(void) {
    if (isSweepingDone) {
        return;
    }
    isSweepingDone = 1;
    for (int kind = 0; kind < KIND_COUNT; kind++) {
        for (int position = 0; position < SIZE_COUNT; position++) {
            Block **link = &firstBlocks[kind][position];
            while (*link != 0) {
                Block *block = *link;
                int isEmpty = block->needsSweep && Sweep(block);
                if (isEmpty && block != currentBlocks[kind][position]) {
                    *link = block->next;
                    block->slotSize = 0;
                    block->slotCount = 0;
                    block->next = emptyBlocks;
                    emptyBlocks = block;
                } else {
                    link = &block->next;
                }
            }
        }
    }
}

/* After marking, every block has something to sweep. */
static void StartSweeping(void) {
    for (int kind = 0; kind < KIND_COUNT; kind++) {
        for (int position = 0; position < SIZE_COUNT; position++) {
            for (Block *block = firstBlocks[kind][position]; block != 0; block = block->next) {
                block->needsSweep = 1;
            }
            currentBlocks[kind][position] = firstBlocks[kind][position];
        }
    }
    isSweepingDone = 0;
#ifdef CHECK_MEMORY
    FinishSweeping();
#endif
}

/* ---- Getting memory ---- */

/* Adds a region to the table, which stays in order of address. */
static void AddRegion(char *start, char *end) {
    regions = MakeRoom(regions, regionCount, &regionRoom, sizeof(Region));
    int position = regionCount;
    while (position > 0 && regions[position - 1].start > start) {
        regions[position] = regions[position - 1];
        position--;
    }
    regions[position].start = start;
    regions[position].end = end;
    regionCount++;
}

/* Gets more memory for blocks. Returns 0 if the platform has none. */
static int GetRegion(void) {
    /* One extra block leaves room to start at a multiple of the block size. */
    MemorySize size = REGION_SIZE + BLOCK_SIZE;
    char *memory = calloc(1, size);
    if (memory == 0) {
        return 0;
    }
    memoryUse.fromPlatform += size;
    MemorySize past = (__UINTPTR_TYPE__) memory % BLOCK_SIZE;
    nextBlock = past == 0 ? memory : memory + (BLOCK_SIZE - past);
    lastBlockEnd = nextBlock + REGION_SIZE;
    AddRegion(nextBlock, lastBlockEnd);
    return 1;
}

/* Gets a block that nothing uses. Returns 0 if there's no memory. */
static Block *GetEmptyBlock(void) {
    if (emptyBlocks == 0) {
        FinishSweeping();
    }
    if (emptyBlocks != 0) {
        Block *block = emptyBlocks;
        emptyBlocks = block->next;
        return block;
    }
    if (nextBlock == lastBlockEnd && !GetRegion()) {
        return 0;
    }
    Block *block = (Block *) nextBlock;
    nextBlock += BLOCK_SIZE;
    return block;
}

/* Adds a block after the last one of its kind and slot size, which has to be
   the current one. Returns 0 if there's no memory. */
static int AddBlock(int kind, int position) {
    Block *block = GetEmptyBlock();
    if (block == 0) {
        return 0;
    }
    __builtin_memset(block, 0, sizeof(Block));
    block->kind = kind;
    block->slotSize = GetSlotSize(position);
    block->slotCount = (BLOCK_SIZE - FIRST_SLOT) / block->slotSize;
    Block *last = currentBlocks[kind][position];
    if (last == 0) {
        firstBlocks[kind][position] = block;
    } else {
        last->next = block;
    }
    currentBlocks[kind][position] = block;
    return 1;
}

/* ---- Finding what an address is inside ---- */

/* Finds the block an address is in, or 0 if it isn't in one. */
static Block *FindBlock(__UINTPTR_TYPE__ address) {
    int first = 0;
    int last = regionCount - 1;
    while (first <= last) {
        int middle = first + (last - first) / 2;
        if (address < (__UINTPTR_TYPE__) regions[middle].start) {
            last = middle - 1;
        } else if (address >= (__UINTPTR_TYPE__) regions[middle].end) {
            first = middle + 1;
        } else {
            return (Block *) (address - address % BLOCK_SIZE);
        }
    }
    return 0;
}

/* Finds the large memory an address is in, or 0 if it isn't in any. It has to
   be in order, as it is during a collection. */
static LargeMemory *FindLarge(__UINTPTR_TYPE__ address) {
    int first = 0;
    int last = largeCount - 1;
    while (first <= last) {
        int middle = first + (last - first) / 2;
        LargeMemory *large = &largeMemory[middle];
        if (address < (__UINTPTR_TYPE__) large->start) {
            last = middle - 1;
        } else if (address >= (__UINTPTR_TYPE__) large->start + large->size) {
            first = middle + 1;
        } else {
            return large;
        }
    }
    return 0;
}

/* Finds the slot in use that an address is inside. Returns 0 if it isn't in
   one. */
static int FindInSlots(__UINTPTR_TYPE__ address, FoundMemory *found) {
    Block *block = FindBlock(address);
    if (block == 0 || block->slotCount == 0) {
        return 0;
    }
    MemorySize fromBlock = address - (__UINTPTR_TYPE__) block;
    if (fromBlock < FIRST_SLOT) {
        return 0;
    }
    unsigned int slot = (unsigned int) (fromBlock - FIRST_SLOT) / block->slotSize;
    if (slot >= block->slotCount || !IsSlotSet(block->inUse, slot)) {
        return 0;
    }
    found->block = block;
    found->slot = slot;
    found->large = 0;
    found->start = GetSlotStart(block, slot);
    return 1;
}

/* ---- Marking ---- */

/* Remembers to follow the references in something that was just marked. */
static void AddWaiting(char *start, int kind, MemorySize size) {
    if (kind == TEXT) {
        return;
    }
    waitingMemory = MakeRoom(waitingMemory, waitingCount, &waitingRoom, sizeof(WaitingMemory));
    waitingMemory[waitingCount].start = start;
    waitingMemory[waitingCount].searchedSize = kind == SEARCHED ? size : 0;
    waitingCount++;
}

/* Marks the object or text that an address is inside. Most addresses found on
   the stack aren't in any. Returns 0 if this one isn't. */
static int MarkAddress(__UINTPTR_TYPE__ address) {
    FoundMemory found;
    if (FindInSlots(address, &found)) {
        Block *block = found.block;
        if (IsSlotSet(block->marked, found.slot)) {
            return 1;
        }
        block->marked[found.slot / SLOTS_IN_GROUP] |= GetSlotBit(found.slot);
        memoryUse.inUse += block->slotSize;
        AddWaiting(found.start, block->kind, block->slotSize);
        return 1;
    }
    LargeMemory *large = FindLarge(address);
    if (large == 0) {
        return 0;
    }
    if (!large->isMarked) {
        large->isMarked = 1;
        memoryUse.inUse += large->size;
        AddWaiting(large->start, large->kind, large->size);
    }
    return 1;
}

/* Marks what an object refers to. */
static void FollowObject(char *object) {
    const ClassDescription *description = *(const ClassDescription **) object;
    unsigned int count = description->referenceCount + description->dataCount;
    for (unsigned int i = 0; i < count; i++) {
        __UINTPTR_TYPE__ address = *(__UINTPTR_TYPE__ *) (object + description->places[i]);
        int isOurs = MarkAddress(address);
#ifdef CHECK_MEMORY
        /* An address outside our memory is text written in the program. One in
           a block has to be in a slot that is in use. A system action's data
           isn't checked, since a plain value can look like an address. */
        if (i < description->referenceCount && !isOurs && FindBlock(address) != 0) {
            StopWithMessage("An object refers to memory that was freed.");
        }
#else
        (void) isOurs;
#endif
    }
}

/* Marks anything that searched memory refers to. */
static void SearchMemory(const char *start, MemorySize size) {
    const __UINTPTR_TYPE__ *addresses = (const __UINTPTR_TYPE__ *) start;
    for (MemorySize i = 0; i < size / sizeof(*addresses); i++) {
        MarkAddress(addresses[i]);
    }
}

/* Marks everything that the marked memory refers to. */
static void FollowReferences(void) {
    while (waitingCount > 0) {
        waitingCount--;
        WaitingMemory next = waitingMemory[waitingCount];
        if (next.searchedSize > 0) {
            SearchMemory(next.start, next.searchedSize);
        } else {
            FollowObject(next.start);
        }
    }
}

/* Marks everything that running actions refer to. This has to be a function of
   its own, so that its frame is past the frames being searched. */
static __attribute__((noinline)) void SearchStack(void) {
    __UINTPTR_TYPE__ *place = __builtin_frame_address(0);
    for (; (char *) place < stackEnd; place++) {
        MarkAddress(*place);
    }
}

/* Marks what the shared references in C files refer to. */
static void MarkSharedReferences(void) {
    for (const SharedReference *shared = sharedReferences; shared != 0; shared = shared->next) {
        MarkAddress((__UINTPTR_TYPE__) shared->reference);
    }
}

/* ---- Large objects and text ---- */

/* Moves one entry down until the ones under it are in order (heap sort). */
static void MoveLargeDown(int position, int count) {
    LargeMemory moving = largeMemory[position];
    while (position * 2 + 1 < count) {
        int next = position * 2 + 1;
        if (next + 1 < count && largeMemory[next + 1].start > largeMemory[next].start) {
            next++;
        }
        if (largeMemory[next].start <= moving.start) {
            break;
        }
        largeMemory[position] = largeMemory[next];
        position = next;
    }
    largeMemory[position] = moving;
}

/* Puts large memory in order of address, without needing more memory. */
static void SortLargeMemory(void) {
    for (int i = largeCount / 2 - 1; i >= 0; i--) {
        MoveLargeDown(i, largeCount);
    }
    for (int last = largeCount - 1; last > 0; last--) {
        LargeMemory highest = largeMemory[0];
        largeMemory[0] = largeMemory[last];
        largeMemory[last] = highest;
        MoveLargeDown(0, last);
    }
}

static void FreeLarge(LargeMemory *large) {
#ifdef CHECK_MEMORY
    FillFreedMemory(large->start, large->size);
#endif
    memoryUse.fromPlatform -= large->size;
    free(large->start);
}

static void FreeUnmarkedLarge(void) {
    int kept = 0;
    for (int i = 0; i < largeCount; i++) {
        if (largeMemory[i].isMarked) {
            largeMemory[kept] = largeMemory[i];
            largeMemory[kept].isMarked = 0;
            kept++;
        } else {
            FreeLarge(&largeMemory[i]);
        }
    }
    largeCount = kept;
}

/* ---- Collecting ---- */

#ifdef REPORT_MEMORY
#if defined(__wasm__)
static double GetMilliseconds(void) {
    return Quorum_Get_Milliseconds();
}
#elif defined(_WIN32)
int QueryPerformanceCounter(long long *count);
int QueryPerformanceFrequency(long long *countEachSecond);

static double GetMilliseconds(void) {
    long long count;
    long long countEachSecond;
    QueryPerformanceCounter(&count);
    QueryPerformanceFrequency(&countEachSecond);
    return count * 1000.0 / countEachSecond;
}
#else
/* A clock that never goes backward. Its number depends on the platform. */
#ifdef __APPLE__
#define STEADY_CLOCK 6
#else
#define STEADY_CLOCK 1
#endif
typedef struct {
    long seconds;
    long nanoseconds;
} ClockTime;
int clock_gettime(int clock, ClockTime *time);

static double GetMilliseconds(void) {
    ClockTime time;
    clock_gettime(STEADY_CLOCK, &time);
    return time.seconds * 1000.0 + time.nanoseconds / 1000000.0;
}
#endif
#endif

void Quorum_Collect(void) {
#ifdef REPORT_MEMORY
    double start = GetMilliseconds();
#endif
    /* The marks from last time have to be used before making new ones. */
    FinishSweeping();
    SortLargeMemory();
    memoryUse.inUse = 0;
    SearchStack();
    MarkSharedReferences();
    FollowReferences();
    FreeUnmarkedLarge();
    StartSweeping();
    collectAfter = memoryUse.inUse > FIRST_COLLECTION ? memoryUse.inUse : FIRST_COLLECTION;
    madeSinceCollecting = 0;
    memoryUse.collections++;
#ifdef REPORT_MEMORY
    double pause = GetMilliseconds() - start;
    if (pause > memoryUse.longestPause) {
        memoryUse.longestPause = pause;
    }
#endif
}

/* ---- Making objects and text ---- */

static void *MakeSmall(int kind, int position) {
    int hasTriedCollecting = 0;
    while (1) {
        Block *block = currentBlocks[kind][position];
        if (block != 0) {
            if (block->needsSweep) {
                Sweep(block);
            }
            void *made = TakeSlot(block);
            if (made != 0) {
                CountMade(block->slotSize);
                madeSinceCollecting += block->slotSize;
                return made;
            }
            if (block->next != 0) {
                currentBlocks[kind][position] = block->next;
                continue;
            }
        }
        if (madeSinceCollecting >= collectAfter) {
            Quorum_Collect();
        } else if (!AddBlock(kind, position)) {
            if (hasTriedCollecting) {
                Quorum_Stop_Without_Memory();
            }
            hasTriedCollecting = 1;
            Quorum_Collect();
        }
    }
}

static void *MakeLarge(int kind, MemorySize size) {
    largeMemory = MakeRoom(largeMemory, largeCount, &largeRoom, sizeof(LargeMemory));
    if (madeSinceCollecting >= collectAfter) {
        Quorum_Collect();
    }
    char *start = calloc(1, size);
    if (start == 0) {
        Quorum_Collect();
        start = calloc(1, size);
        if (start == 0) {
            Quorum_Stop_Without_Memory();
        }
    }
    LargeMemory *large = &largeMemory[largeCount];
    large->start = start;
    large->size = size;
    large->kind = kind;
    large->isMarked = 0;
    largeCount++;
    memoryUse.fromPlatform += size;
    CountMade(size);
    madeSinceCollecting += size;
    return start;
}

static void *Make(int kind, MemorySize size) {
#ifdef CHECK_MEMORY
    Quorum_Collect();
#endif
    if (size > LARGEST_SLOT) {
        return MakeLarge(kind, size);
    }
    return MakeSmall(kind, FindSizePosition(size));
}

void *Quorum_Make_Object(const ClassDescription *description) {
    const ClassDescription **object = Make(OBJECTS, description->size);
    *object = description;
    return object;
}

void *Quorum_Make_Text(MemorySize size) {
    return Make(TEXT, size);
}

void *Quorum_Make_Searched(MemorySize size) {
    return Make(SEARCHED, size);
}

/* ---- Ending an object early ---- */

/* Counts memory that was freed without a collection. */
static void CountEnded(MemorySize size) {
    memoryUse.inUse -= size;
    madeSinceCollecting = madeSinceCollecting > size ? madeSinceCollecting - size : 0;
}

static void EndSlot(FoundMemory *found) {
    Block *block = found->block;
    unsigned int group = found->slot / SLOTS_IN_GROUP;
    /* The mark matters if this block hasn't been swept yet. */
    int wasCounted = !block->needsSweep || IsSlotSet(block->marked, found->slot);
#ifdef CHECK_MEMORY
    FillFreedMemory(found->start, block->slotSize);
#endif
    block->inUse[group] &= ~GetSlotBit(found->slot);
    block->marked[group] &= ~GetSlotBit(found->slot);
    if (group < block->searchFrom) {
        block->searchFrom = group;
    }
    if (wasCounted) {
        CountEnded(block->slotSize);
    }
}

void Quorum_End_Object(void *object) {
    FoundMemory found;
    if (FindInSlots((__UINTPTR_TYPE__) object, &found)) {
        EndSlot(&found);
        return;
    }
    /* The newest are last, and are the most likely to end early. */
    for (int i = largeCount - 1; i >= 0; i--) {
        if (largeMemory[i].start == object) {
            CountEnded(largeMemory[i].size);
            FreeLarge(&largeMemory[i]);
            largeCount--;
            largeMemory[i] = largeMemory[largeCount];
            return;
        }
    }
}

int Quorum_Get_Identity(void *object) {
    FoundMemory found;
    if (FindInSlots((__UINTPTR_TYPE__) object, &found)) {
        return GetIdentityOfAddress(found.start);
    }
    return GetIdentityOfAddress(object);
}
