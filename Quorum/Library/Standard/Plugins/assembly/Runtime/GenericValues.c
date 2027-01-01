/*
    Compares the values of generic classes. Every platform shares this,
    including WebAssembly.
*/

#include "SystemActions.h"

/* Finds whether a value is an integer or a number. */
static _Bool IsNumeric(const GenericValue *value) {
    return Quorum_Has_Mark(value, &Quorum_Integer_Mark) || Quorum_Has_Mark(value, &Quorum_Number_Mark);
}

/* Gives an integer or a number, as a number. */
static double GetNumber(const GenericValue *value) {
    return Quorum_Has_Mark(value, &Quorum_Integer_Mark) ? value->plain.integer : value->plain.number;
}

/* SystemActions.h says what this is for. */
_Bool Quorum_Is_Same_Value(const GenericValue *left, const GenericValue *right) {
    if (IsNumeric(left) && IsNumeric(right)) {
        return GetNumber(left) == GetNumber(right);
    }
    if (Quorum_Has_Mark(left, &Quorum_Boolean_Mark) && Quorum_Has_Mark(right, &Quorum_Boolean_Mark)) {
        return left->plain.boolean == right->plain.boolean;
    }
    if (Quorum_Is_Moved_Text(left->reference) && Quorum_Is_Moved_Text(right->reference)) {
        const Text *leftText = Quorum_Get_Moved_Text(left->reference);
        const Text *rightText = Quorum_Get_Moved_Text(right->reference);
        if (leftText == 0 || rightText == 0) {
            return leftText == rightText;
        }
        return Quorum_Compare_Text(leftText, rightText) == 0;
    }
    return left->reference == right->reference;
}
