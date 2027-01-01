/*
    The system actions of Libraries.Compute.BitwiseOperations. It keeps no data.
*/
#include "SystemActions.h"

/* Only the lowest 5 bits of an amount count, as on the bytecode target. So
   moving by 33 is the same as moving by 1. */
#define AMOUNT_BITS 31

int Libraries_Compute_BitwiseOperations_And_integer_integer(void *me, ObjectData *data, int left, int right, ErrorPlace *errorPlace) {
    return left & right;
}

int Libraries_Compute_BitwiseOperations_Or_integer_integer(void *me, ObjectData *data, int left, int right, ErrorPlace *errorPlace) {
    return left | right;
}

int Libraries_Compute_BitwiseOperations_ExclusiveOr_integer_integer(void *me, ObjectData *data, int left, int right, ErrorPlace *errorPlace) {
    return left ^ right;
}

int Libraries_Compute_BitwiseOperations_Negate_integer(void *me, ObjectData *data, int value, ErrorPlace *errorPlace) {
    return ~value;
}

/* C doesn't say what moving a negative integer to the left gives, so this moves
   its bits. */
int Libraries_Compute_BitwiseOperations_ShiftLeft_integer_integer(void *me, ObjectData *data, int value, int amount, ErrorPlace *errorPlace) {
    return (int) ((unsigned int) value << (amount & AMOUNT_BITS));
}

int Libraries_Compute_BitwiseOperations_ShiftRight_integer_integer(void *me, ObjectData *data, int value, int amount, ErrorPlace *errorPlace) {
    return value >> (amount & AMOUNT_BITS);
}

int Libraries_Compute_BitwiseOperations_ShiftRightPositive_integer_integer(void *me, ObjectData *data, int value, int amount, ErrorPlace *errorPlace) {
    return (int) ((unsigned int) value >> (amount & AMOUNT_BITS));
}
