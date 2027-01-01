/*
    A collector that never frees anything, included by Collector.c. It's for
    comparing with the others: if a program only works with this one, the other
    collector has a mistake.
*/

/* Anything larger gets its own memory, so that little of a region is wasted. */
#define LARGEST_SHARED (REGION_SIZE / 8)

static char *nextFree;
static char *regionEnd;

static void StartCollector(void *end) {
    (void) end;
}

static char *GetMemory(MemorySize size) {
    char *memory = calloc(1, size);
    if (memory == 0) {
        Quorum_Stop_Without_Memory();
    }
    memoryUse.fromPlatform += size;
    return memory;
}

static void *Make(MemorySize size) {
    if (size > (MemorySize) -ALIGNMENT) {
        Quorum_Stop_Without_Memory();
    }
    size = (size + ALIGNMENT - 1) / ALIGNMENT * ALIGNMENT;
    CountMade(size);
    if (size > LARGEST_SHARED) {
        return GetMemory(size);
    }
    if ((MemorySize) (regionEnd - nextFree) < size) {
        nextFree = GetMemory(REGION_SIZE);
        regionEnd = nextFree + REGION_SIZE;
    }
    void *made = nextFree;
    nextFree += size;
    return made;
}

void *Quorum_Make_Object(const ClassDescription *description) {
    const ClassDescription **object = Make(description->size);
    *object = description;
    return object;
}

void *Quorum_Make_Text(MemorySize size) {
    return Make(size);
}

void *Quorum_Make_Searched(MemorySize size) {
    return Make(size);
}

void Quorum_End_Object(void *object) {
    (void) object;
}

int Quorum_Get_Identity(void *object) {
    return GetIdentityOfAddress(object);
}

void Quorum_Collect(void) {
}
