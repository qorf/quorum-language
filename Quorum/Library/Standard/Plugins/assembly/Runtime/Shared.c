/*
    The parts of the runtime that every platform shares. On WebAssembly this is
    compiled by itself. Elsewhere, Runtime.c includes it.
*/
#include "Collector.c"
#include "Text.c"
#include "Types.c"
#include "GenericValues.c"
#include "Errors.c"
