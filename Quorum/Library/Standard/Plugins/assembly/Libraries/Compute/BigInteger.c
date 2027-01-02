/*
    The system actions of Libraries.Compute.BigInteger.

    An object's data refers to a WholeNumber, or to nothing if it's 0. A
    WholeNumber never changes once it's finished, so objects can share one.

    The methods are the ones taught for working by hand, with digits in base
    2^32 instead of base 10. The bytecode target switches to faster methods for
    numbers with thousands of digits, but the results are the same.
*/
#include "SystemActions.h"
#include "Libraries/Compute/BigInteger.h"

#define BITS_IN_DIGIT 32
#define TOP_BIT 0x80000000u
#define LARGEST_DIGIT 0xFFFFFFFFu
/* The same limit as on the bytecode target: two billion bits. */
#define MOST_DIGITS (1 << 26)

#define SMALLEST_BASE 2
#define LARGEST_BASE 36
#define USUAL_BASE 10
#define LETTERS "0123456789abcdefghijklmnopqrstuvwxyz"

/* The most digits that a number can have and not be infinity. */
#define MOST_DIGITS_IN_NUMBER 32
#define DIGIT_VALUES 4294967296.0

typedef unsigned int Digit;
typedef unsigned long long TwoDigits;

typedef struct {
    /* -1, 0 or 1. */
    int sign;
    int size;
    /* The smallest is first, and the last one isn't 0. */
    Digit digits[];
} WholeNumber;

static const WholeNumber ZERO = {0, 0};
static const WholeNumber MINUS_ONE = {-1, 1, {1}};

static int GetLarger(int left, int right) {
    return left > right ? left : right;
}

/* Makes a number with every digit 0. Returns 0 and raises an error if it would
   be too large. */
static WholeNumber *MakeNumber(long long size, ErrorPlace *errorPlace) {
    if (size > MOST_DIGITS) {
        static const char MESSAGE[] = "The result is too large for a BigInteger.";
        errorPlace->kind = PLAIN_ERROR;
        errorPlace->message = Quorum_Make_Text_From(MESSAGE, sizeof(MESSAGE) - 1);
        return 0;
    }
    WholeNumber *made = Quorum_Make_Text(sizeof(WholeNumber) + (MemorySize) size * sizeof(Digit));
    made->size = (int) size;
    return made;
}

/* Finishes a number: drops any zeros in front, and sets its sign. */
static const WholeNumber *Finish(WholeNumber *number, int sign) {
    while (number->size > 0 && number->digits[number->size - 1] == 0) {
        number->size--;
    }
    number->sign = number->size == 0 ? 0 : sign;
    return number;
}

static Digit GetDigit(const WholeNumber *number, int place) {
    return place < number->size ? number->digits[place] : 0;
}

/* ---- Without signs ---- */

/* Compares two numbers as if neither were negative. */
static int CompareDigits(const WholeNumber *left, const WholeNumber *right) {
    if (left->size != right->size) {
        return left->size < right->size ? -1 : 1;
    }
    for (int i = left->size - 1; i >= 0; i--) {
        if (left->digits[i] != right->digits[i]) {
            return left->digits[i] < right->digits[i] ? -1 : 1;
        }
    }
    return 0;
}

static const WholeNumber *AddDigits(const WholeNumber *left, const WholeNumber *right, int sign, ErrorPlace *errorPlace) {
    WholeNumber *sum = MakeNumber(GetLarger(left->size, right->size) + 1LL, errorPlace);
    if (sum == 0) {
        return 0;
    }
    TwoDigits carry = 0;
    for (int i = 0; i < sum->size; i++) {
        carry += (TwoDigits) GetDigit(left, i) + GetDigit(right, i);
        sum->digits[i] = (Digit) carry;
        carry >>= BITS_IN_DIGIT;
    }
    return Finish(sum, sign);
}

/* Subtracts the smaller number from the larger one. */
static const WholeNumber *SubtractDigits(const WholeNumber *larger, const WholeNumber *smaller, int sign, ErrorPlace *errorPlace) {
    WholeNumber *result = MakeNumber(larger->size, errorPlace);
    if (result == 0) {
        return 0;
    }
    Digit borrow = 0;
    for (int i = 0; i < result->size; i++) {
        TwoDigits taken = (TwoDigits) GetDigit(smaller, i) + borrow;
        borrow = larger->digits[i] < taken;
        result->digits[i] = (Digit) (larger->digits[i] - taken);
    }
    return Finish(result, sign);
}

/* Multiplies a number in place by a digit, and adds another. */
static void MultiplyAndAdd(WholeNumber *number, Digit factor, Digit added) {
    TwoDigits carry = added;
    for (int i = 0; i < number->size; i++) {
        carry += (TwoDigits) number->digits[i] * factor;
        number->digits[i] = (Digit) carry;
        carry >>= BITS_IN_DIGIT;
    }
}

/* Divides a number in place by a digit. Returns the remainder. */
static Digit DivideByDigit(WholeNumber *number, Digit divisor) {
    TwoDigits rest = 0;
    for (int i = number->size - 1; i >= 0; i--) {
        rest = rest << BITS_IN_DIGIT | number->digits[i];
        number->digits[i] = (Digit) (rest / divisor);
        rest = rest % divisor;
    }
    return (Digit) rest;
}

/* ---- With signs ---- */

/* Adds two numbers, or subtracts the right one if rightSign is the opposite of
   its own. */
static const WholeNumber *AddSigned(const WholeNumber *left, const WholeNumber *right, int rightSign, ErrorPlace *errorPlace) {
    if (right->sign == 0) {
        return left;
    }
    if (left->sign == 0 || left->sign == rightSign) {
        return AddDigits(left, right, rightSign, errorPlace);
    }
    if (CompareDigits(left, right) >= 0) {
        return SubtractDigits(left, right, left->sign, errorPlace);
    }
    return SubtractDigits(right, left, rightSign, errorPlace);
}

static int Compare(const WholeNumber *left, const WholeNumber *right) {
    if (left->sign != right->sign) {
        return left->sign < right->sign ? -1 : 1;
    }
    return left->sign * CompareDigits(left, right);
}

static const WholeNumber *Multiply(const WholeNumber *left, const WholeNumber *right, ErrorPlace *errorPlace) {
    if (left->sign == 0 || right->sign == 0) {
        return &ZERO;
    }
    WholeNumber *product = MakeNumber((long long) left->size + right->size, errorPlace);
    if (product == 0) {
        return 0;
    }
    for (int i = 0; i < left->size; i++) {
        TwoDigits carry = 0;
        for (int j = 0; j < right->size; j++) {
            carry += (TwoDigits) left->digits[i] * right->digits[j] + product->digits[i + j];
            product->digits[i + j] = (Digit) carry;
            carry >>= BITS_IN_DIGIT;
        }
        product->digits[i + right->size] = (Digit) carry;
    }
    return Finish(product, left->sign * right->sign);
}

/* Moves every bit to a higher place, as multiplying by a power of 2 does. */
static const WholeNumber *MoveBitsUp(const WholeNumber *number, long long positions, int extraDigits, ErrorPlace *errorPlace) {
    long long wholeDigits = positions / BITS_IN_DIGIT;
    int bits = (int) (positions % BITS_IN_DIGIT);
    WholeNumber *moved = MakeNumber(number->size + wholeDigits + extraDigits, errorPlace);
    if (moved == 0) {
        return 0;
    }
    TwoDigits carry = 0;
    for (int i = 0; i < number->size; i++) {
        carry |= (TwoDigits) number->digits[i] << bits;
        moved->digits[wholeDigits + i] = (Digit) carry;
        carry >>= BITS_IN_DIGIT;
    }
    if (carry != 0) {
        moved->digits[wholeDigits + number->size] = (Digit) carry;
    }
    moved->sign = number->sign;
    return moved;
}

/* Moves every bit to a lower place. Any that are past the end are dropped. */
static WholeNumber *MoveBitsDown(const WholeNumber *number, long long positions, ErrorPlace *errorPlace) {
    long long wholeDigits = positions / BITS_IN_DIGIT;
    int bits = (int) (positions % BITS_IN_DIGIT);
    /* One more, in case rounding needs it. */
    WholeNumber *moved = MakeNumber(number->size - wholeDigits + 1, errorPlace);
    if (moved == 0) {
        return 0;
    }
    for (int i = 0; i < number->size - wholeDigits; i++) {
        int place = (int) wholeDigits + i;
        TwoDigits both = (TwoDigits) GetDigit(number, place + 1) << BITS_IN_DIGIT | number->digits[place];
        moved->digits[i] = (Digit) (both >> bits);
    }
    return moved;
}

/* ---- Dividing ---- */

/* What dividing gives. */
typedef struct {
    const WholeNumber *quotient;
    const WholeNumber *remainder;
} Division;

/* Guesses the next digit of the quotient from the first digits of each number.
   It's never too small, and since the divisor's top bit is set, at most 1 too
   large. */
static Digit GuessDigit(const Digit *rest, const WholeNumber *divisor) {
    int last = divisor->size - 1;
    TwoDigits start = (TwoDigits) rest[last + 1] << BITS_IN_DIGIT | rest[last];
    TwoDigits guess = start / divisor->digits[last];
    TwoDigits left = start % divisor->digits[last];
    while (guess > LARGEST_DIGIT || guess * divisor->digits[last - 1] > (left << BITS_IN_DIGIT | rest[last - 1])) {
        guess--;
        left += divisor->digits[last];
        if (left > LARGEST_DIGIT) {
            break;
        }
    }
    return (Digit) guess;
}

/* Subtracts a digit times the divisor from what's left. Returns whether that was
   too much. */
static _Bool TakeAway(Digit *rest, const WholeNumber *divisor, Digit times) {
    TwoDigits carry = 0;
    Digit borrow = 0;
    for (int i = 0; i <= divisor->size; i++) {
        carry += (TwoDigits) GetDigit(divisor, i) * times;
        TwoDigits taken = (carry & LARGEST_DIGIT) + borrow;
        carry >>= BITS_IN_DIGIT;
        borrow = rest[i] < taken;
        rest[i] = (Digit) (rest[i] - taken);
    }
    return borrow != 0;
}

static void PutBack(Digit *rest, const WholeNumber *divisor) {
    TwoDigits carry = 0;
    for (int i = 0; i <= divisor->size; i++) {
        carry += (TwoDigits) rest[i] + GetDigit(divisor, i);
        rest[i] = (Digit) carry;
        carry >>= BITS_IN_DIGIT;
    }
}

/* Divides by a number with at least two digits, as if neither were negative. */
static Division DivideLong(const WholeNumber *left, const WholeNumber *right, ErrorPlace *errorPlace) {
    Division failed = {0, 0};
    /* Moving both by the same number of bits doesn't change the quotient. */
    int positions = __builtin_clz(right->digits[right->size - 1]);
    const WholeNumber *divisor = MoveBitsUp(right, positions, 0, errorPlace);
    KEEP_REFERENCE(keptDivisor, divisor);
    WholeNumber *rest = (WholeNumber *) (divisor == 0 ? 0 : MoveBitsUp(left, positions, 1, errorPlace));
    KEEP_REFERENCE(keptRest, rest);
    WholeNumber *quotient = rest == 0 ? 0 : MakeNumber(left->size - right->size + 1LL, errorPlace);
    if (quotient == 0) {
        return failed;
    }
    KEEP_REFERENCE(keptQuotient, quotient);

    for (int i = quotient->size - 1; i >= 0; i--) {
        Digit digit = GuessDigit(rest->digits + i, divisor);
        if (TakeAway(rest->digits + i, divisor, digit)) {
            digit--;
            PutBack(rest->digits + i, divisor);
        }
        quotient->digits[i] = digit;
    }
    WholeNumber *remainder = MoveBitsDown(rest, positions, errorPlace);
    if (remainder == 0) {
        return failed;
    }
    Division division = {Finish(quotient, left->sign * right->sign), Finish(remainder, left->sign)};
    return division;
}

/* Divides, and drops any fraction. The remainder has the left number's sign.
   If there's an error, both are 0. */
static Division Divide(const WholeNumber *left, const WholeNumber *right, ErrorPlace *errorPlace) {
    Division division = {&ZERO, left};
    if (right->sign == 0) {
        errorPlace->kind = DIVIDE_BY_ZERO_ERROR;
        division.remainder = 0;
        division.quotient = 0;
        return division;
    }
    if (CompareDigits(left, right) < 0) {
        return division;
    }
    if (right->size > 1) {
        return DivideLong(left, right, errorPlace);
    }
    WholeNumber *quotient = MakeNumber(left->size, errorPlace);
    KEEP_REFERENCE(keptQuotient, quotient);
    WholeNumber *remainder = MakeNumber(1, errorPlace);
    __builtin_memcpy(quotient->digits, left->digits, (MemorySize) left->size * sizeof(Digit));
    remainder->digits[0] = DivideByDigit(quotient, right->digits[0]);
    division.quotient = Finish(quotient, left->sign * right->sign);
    division.remainder = Finish(remainder, left->sign);
    return division;
}

/* ---- Bits ---- */

/*
    Bitwise actions write a negative number as computers do: every bit of its
    digits is flipped, and then 1 is added. This reads a number's digits that
    way, from the smallest.
*/
typedef struct {
    const WholeNumber *number;
    int place;
    Digit carry;
} BitReader;

static BitReader StartReadingBits(const WholeNumber *number) {
    BitReader reader = {number, 0, 1};
    return reader;
}

static Digit ReadBits(BitReader *reader) {
    Digit digit = GetDigit(reader->number, reader->place);
    reader->place++;
    if (reader->number->sign >= 0) {
        return digit;
    }
    digit = ~digit + reader->carry;
    if (digit != 0) {
        reader->carry = 0;
    }
    return digit;
}

typedef enum { AND, AND_NOT, OR, EXCLUSIVE_OR } BitOperation;

static const WholeNumber *CombineBits(const WholeNumber *left, const WholeNumber *right, BitOperation operation, ErrorPlace *errorPlace) {
    /* One more, for the bits that say whether the result is negative. */
    WholeNumber *result = MakeNumber(GetLarger(left->size, right->size) + 1LL, errorPlace);
    if (result == 0) {
        return 0;
    }
    BitReader leftReader = StartReadingBits(left);
    BitReader rightReader = StartReadingBits(right);
    for (int i = 0; i < result->size; i++) {
        Digit leftBits = ReadBits(&leftReader);
        Digit rightBits = ReadBits(&rightReader);
        switch (operation) {
            case AND: result->digits[i] = leftBits & rightBits; break;
            case AND_NOT: result->digits[i] = leftBits & ~rightBits; break;
            case OR: result->digits[i] = leftBits | rightBits; break;
            case EXCLUSIVE_OR: result->digits[i] = leftBits ^ rightBits; break;
        }
    }
    if ((result->digits[result->size - 1] & TOP_BIT) == 0) {
        return Finish(result, 1);
    }
    /* Reading it as a negative number turns its bits back into digits. */
    result->sign = -1;
    BitReader reader = StartReadingBits(result);
    for (int i = 0; i < result->size; i++) {
        result->digits[i] = ReadBits(&reader);
    }
    return Finish(result, -1);
}

static const WholeNumber *ShiftLeft(const WholeNumber *number, long long positions, ErrorPlace *errorPlace) {
    if (number->sign == 0) {
        return number;
    }
    WholeNumber *moved = (WholeNumber *) MoveBitsUp(number, positions, 1, errorPlace);
    return moved == 0 ? 0 : Finish(moved, number->sign);
}

/* Finds whether any of a number's lowest bits are set. */
static _Bool HasLowBits(const WholeNumber *number, long long count) {
    long long wholeDigits = count / BITS_IN_DIGIT;
    for (int i = 0; i < wholeDigits; i++) {
        if (number->digits[i] != 0) {
            return 1;
        }
    }
    Digit lowBits = ((Digit) 1 << count % BITS_IN_DIGIT) - 1;
    return (number->digits[wholeDigits] & lowBits) != 0;
}

/* Rounds down, so -5 becomes -3 when it's shifted by 1. */
static const WholeNumber *ShiftRight(const WholeNumber *number, long long positions, ErrorPlace *errorPlace) {
    if (positions / BITS_IN_DIGIT >= number->size) {
        if (number->sign >= 0) {
            return &ZERO;
        }
        WholeNumber *last = MakeNumber(1, errorPlace);
        last->digits[0] = 1;
        return Finish(last, -1);
    }
    WholeNumber *moved = MoveBitsDown(number, positions, errorPlace);
    if (moved == 0) {
        return 0;
    }
    if (number->sign < 0 && HasLowBits(number, positions)) {
        MultiplyAndAdd(moved, 1, 1);
    }
    return Finish(moved, number->sign);
}

/* ---- Text ---- */

/* Gives what a letter is worth as a digit, or LARGEST_BASE if it isn't one. */
static int GetLetterValue(int letter) {
    if (letter >= '0' && letter <= '9') {
        return letter - '0';
    }
    if (letter >= 'a' && letter <= 'z') {
        return letter - 'a' + USUAL_BASE;
    }
    if (letter >= 'A' && letter <= 'Z') {
        return letter - 'A' + USUAL_BASE;
    }
    return LARGEST_BASE;
}

/* Says that a text isn't a whole number. */
static void RaiseParseError(const Text *text, ErrorPlace *errorPlace) {
    static const char START[] = "I could not turn this text into a BigInteger: ";
    Text *start = Quorum_Make_Text_From(START, sizeof(START) - 1);
    KEEP_REFERENCE(keptStart, start);
    errorPlace->kind = PARSE_ERROR;
    errorPlace->message = Quorum_Join_Text(start, text);
}

/* Reads a number. Returns 0 and raises an error if the text isn't one. */
static const WholeNumber *ReadNumber(const Text *text, int base, ErrorPlace *errorPlace) {
    _Bool hasSign = text->size > 0 && (text->pieces[0] == '-' || text->pieces[0] == '+');
    if (base < SMALLEST_BASE || base > LARGEST_BASE || text->size == hasSign) {
        RaiseParseError(text, errorPlace);
        return 0;
    }
    /* Each letter needs at most this many bits. */
    int bitsInLetter = BITS_IN_DIGIT - __builtin_clz(base - 1);
    WholeNumber *number = MakeNumber((long long) (text->size - hasSign) * bitsInLetter / BITS_IN_DIGIT + 1, errorPlace);
    if (number == 0) {
        return 0;
    }
    int roomFor = number->size;
    /* It grows as it's read, so that the first letters don't take as long. */
    number->size = 0;
    Digit gathered = 0;
    Digit factor = 1;
    for (int i = hasSign; i < text->size; i++) {
        int value = GetLetterValue(text->pieces[i]);
        if (value >= base) {
            RaiseParseError(text, errorPlace);
            return 0;
        }
        gathered = gathered * base + value;
        factor = factor * base;
        if (factor > LARGEST_DIGIT / base || i == text->size - 1) {
            if (number->size < roomFor) {
                number->size++;
            }
            MultiplyAndAdd(number, factor, gathered);
            gathered = 0;
            factor = 1;
        }
    }
    return Finish(number, text->pieces[0] == '-' ? -1 : 1);
}

static Text *WriteNumber(const WholeNumber *number, int base, ErrorPlace *errorPlace) {
    if (number->sign == 0) {
        return Quorum_Make_Text_From("0", 1);
    }
    /* Each letter stands for at least this many bits. */
    int bitsInLetter = BITS_IN_DIGIT - 1 - __builtin_clz(base);
    int most = (int) ((long long) number->size * BITS_IN_DIGIT / bitsInLetter) + 1;
    WholeNumber *rest = MakeNumber(number->size, errorPlace);
    KEEP_REFERENCE(keptRest, rest);
    __builtin_memcpy(rest->digits, number->digits, (MemorySize) number->size * sizeof(Digit));
    char *letters = Quorum_Make_Text((MemorySize) most + 1);
    KEEP_REFERENCE(keptLetters, letters);

    /* The largest power of the base in one digit gives many letters at once. */
    Digit power = base;
    int lettersInPower = 1;
    while (power <= LARGEST_DIGIT / base) {
        power = power * base;
        lettersInPower++;
    }
    int start = most + 1;
    while (rest->size > 0) {
        Digit part = DivideByDigit(rest, power);
        Finish(rest, 1);
        for (int i = 0; i < lettersInPower && (part > 0 || rest->size > 0); i++) {
            start--;
            letters[start] = LETTERS[part % base];
            part = part / base;
        }
    }
    if (number->sign < 0) {
        start--;
        letters[start] = '-';
    }
    return Quorum_Make_Text_From(letters + start, most + 1 - start);
}

/* ---- The actions ---- */

static const WholeNumber *GetNumber(const ObjectData *data) {
    return data->reference == 0 ? &ZERO : data->reference;
}

/* Gives the number in another BigInteger. Returns 0 and raises an error if it's
   undefined. */
static const WholeNumber *GetOther(void *object, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(object, errorPlace)) {
        return 0;
    }
    return GetNumber(Quorum_Get_Data_Of_Libraries_Compute_BigInteger(object));
}

static void StoreNumber(void *object, ObjectData *data, const WholeNumber *number) {
    Quorum_Store_Reference(object, &data->reference, number->sign == 0 ? 0 : (void *) number);
}

/* Makes a BigInteger for a result, or returns 0 if there was an error. */
static void *MakeBigInteger(const WholeNumber *number, ErrorPlace *errorPlace) {
    if (number == 0) {
        return 0;
    }
    KEEP_REFERENCE(keptNumber, number);
    void *made = New_Libraries_Compute_BigInteger(errorPlace);
    if (made != 0) {
        StoreNumber(made, Quorum_Get_Data_Of_Libraries_Compute_BigInteger(made), number);
    }
    return made;
}

void Libraries_Compute_BigInteger_SetValue_text_integer(void *me, ObjectData *data, Text *value, int base, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(value, errorPlace)) {
        return;
    }
    const WholeNumber *number = ReadNumber(value, base, errorPlace);
    if (number != 0) {
        StoreNumber(me, data, number);
    }
}

/* Any base that isn't from 2 to 36 is taken as 10. */
Text *Libraries_Compute_BigInteger_GetText_integer(void *me, ObjectData *data, int base, ErrorPlace *errorPlace) {
    if (base < SMALLEST_BASE || base > LARGEST_BASE) {
        base = USUAL_BASE;
    }
    return WriteNumber(GetNumber(data), base, errorPlace);
}

void *Libraries_Compute_BigInteger_Add_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *other = GetOther(value, errorPlace);
    return other == 0 ? 0 : MakeBigInteger(AddSigned(GetNumber(data), other, other->sign, errorPlace), errorPlace);
}

void *Libraries_Compute_BigInteger_Subtract_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *other = GetOther(value, errorPlace);
    return other == 0 ? 0 : MakeBigInteger(AddSigned(GetNumber(data), other, -other->sign, errorPlace), errorPlace);
}

void *Libraries_Compute_BigInteger_Negate(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const WholeNumber *number = GetNumber(data);
    return MakeBigInteger(AddSigned(&ZERO, number, -number->sign, errorPlace), errorPlace);
}

void *Libraries_Compute_BigInteger_Multiply_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *other = GetOther(value, errorPlace);
    return other == 0 ? 0 : MakeBigInteger(Multiply(GetNumber(data), other, errorPlace), errorPlace);
}

void *Libraries_Compute_BigInteger_Divide_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *other = GetOther(value, errorPlace);
    return other == 0 ? 0 : MakeBigInteger(Divide(GetNumber(data), other, errorPlace).quotient, errorPlace);
}

void *Libraries_Compute_BigInteger_Remainder_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *other = GetOther(value, errorPlace);
    return other == 0 ? 0 : MakeBigInteger(Divide(GetNumber(data), other, errorPlace).remainder, errorPlace);
}

/* The result is never negative. */
void *Libraries_Compute_BigInteger_Mod_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *other = GetOther(value, errorPlace);
    if (other == 0) {
        return 0;
    }
    if (other->sign < 0) {
        static const char MESSAGE[] = "Mod needs a BigInteger that isn't negative to divide by.";
        errorPlace->kind = PLAIN_ERROR;
        errorPlace->message = Quorum_Make_Text_From(MESSAGE, sizeof(MESSAGE) - 1);
        return 0;
    }
    const WholeNumber *remainder = Divide(GetNumber(data), other, errorPlace).remainder;
    KEEP_REFERENCE(keptRemainder, remainder);
    if (remainder != 0 && remainder->sign < 0) {
        remainder = AddSigned(remainder, other, other->sign, errorPlace);
    }
    return MakeBigInteger(remainder, errorPlace);
}

void *Libraries_Compute_BigInteger_GreatestCommonDivisor_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *larger = GetNumber(data);
    const WholeNumber *smaller = GetOther(value, errorPlace);
    if (smaller == 0) {
        return 0;
    }
    KEEP_REFERENCE(keptLarger, larger);
    KEEP_REFERENCE(keptSmaller, smaller);
    /* Both can be divided by whatever divides the remainder too. */
    while (smaller->sign != 0) {
        const WholeNumber *remainder = Divide(larger, smaller, errorPlace).remainder;
        if (remainder == 0) {
            return 0;
        }
        larger = smaller;
        keptLarger = (void *) larger;
        smaller = remainder;
        keptSmaller = (void *) smaller;
    }
    /* Adding it to 0 makes it positive. */
    return MakeBigInteger(larger->sign < 0 ? AddSigned(&ZERO, larger, 1, errorPlace) : larger, errorPlace);
}

/* Each bit of the power says whether to multiply by the next square. */
static const WholeNumber *RaiseToPower(const WholeNumber *number, int power, ErrorPlace *errorPlace) {
    WholeNumber *one = MakeNumber(1, errorPlace);
    one->digits[0] = 1;
    const WholeNumber *result = Finish(one, 1);
    const WholeNumber *square = number;
    KEEP_REFERENCE(keptResult, result);
    KEEP_REFERENCE(keptSquare, square);
    while (power > 0) {
        if ((power & 1) != 0) {
            result = Multiply(result, square, errorPlace);
            if (result == 0) {
                return 0;
            }
            keptResult = (void *) result;
        }
        power >>= 1;
        if (power > 0) {
            square = Multiply(square, square, errorPlace);
            if (square == 0) {
                return 0;
            }
            keptSquare = (void *) square;
        }
    }
    return result;
}

void *Libraries_Compute_BigInteger_RaiseToPower_integer(void *me, ObjectData *data, int power, ErrorPlace *errorPlace) {
    if (power < 0) {
        static const char MESSAGE[] = "I cannot raise a BigInteger to a negative power.";
        errorPlace->kind = PLAIN_ERROR;
        errorPlace->message = Quorum_Make_Text_From(MESSAGE, sizeof(MESSAGE) - 1);
        return 0;
    }
    return MakeBigInteger(RaiseToPower(GetNumber(data), power, errorPlace), errorPlace);
}

/* Combines the bits of an object's number with another's. */
static void *MakeFromBits(const ObjectData *data, void *value, BitOperation operation, ErrorPlace *errorPlace) {
    const WholeNumber *other = GetOther(value, errorPlace);
    return other == 0 ? 0 : MakeBigInteger(CombineBits(GetNumber(data), other, operation, errorPlace), errorPlace);
}

void *Libraries_Compute_BigInteger_And_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    return MakeFromBits(data, value, AND, errorPlace);
}

void *Libraries_Compute_BigInteger_AndNot_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    return MakeFromBits(data, value, AND_NOT, errorPlace);
}

void *Libraries_Compute_BigInteger_Or_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    return MakeFromBits(data, value, OR, errorPlace);
}

void *Libraries_Compute_BigInteger_ExclusiveOr_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    return MakeFromBits(data, value, EXCLUSIVE_OR, errorPlace);
}

/* Flipping the bits of a number gives -1 minus it, and so does this. */
void *Libraries_Compute_BigInteger_BitwiseNot(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return MakeBigInteger(CombineBits(&MINUS_ONE, GetNumber(data), AND_NOT, errorPlace), errorPlace);
}

/* A negative number of positions shifts the other way. */
void *Libraries_Compute_BigInteger_ShiftLeft_integer(void *me, ObjectData *data, int positions, ErrorPlace *errorPlace) {
    const WholeNumber *number = GetNumber(data);
    const WholeNumber *result = positions < 0
        ? ShiftRight(number, -(long long) positions, errorPlace)
        : ShiftLeft(number, positions, errorPlace);
    return MakeBigInteger(result, errorPlace);
}

void *Libraries_Compute_BigInteger_ShiftRight_integer(void *me, ObjectData *data, int positions, ErrorPlace *errorPlace) {
    const WholeNumber *number = GetNumber(data);
    const WholeNumber *result = positions < 0
        ? ShiftLeft(number, -(long long) positions, errorPlace)
        : ShiftRight(number, positions, errorPlace);
    return MakeBigInteger(result, errorPlace);
}

int Libraries_Compute_BigInteger_CompareResult_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *other = GetOther(value, errorPlace);
    return other == 0 ? 0 : Compare(GetNumber(data), other);
}

_Bool Libraries_Compute_BigInteger_Equals_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *other = GetOther(value, errorPlace);
    return other != 0 && Compare(GetNumber(data), other) == 0;
}

void *Libraries_Compute_BigInteger_GetMaximumValue_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *number = GetNumber(data);
    const WholeNumber *other = GetOther(value, errorPlace);
    return other == 0 ? 0 : MakeBigInteger(Compare(number, other) >= 0 ? number : other, errorPlace);
}

void *Libraries_Compute_BigInteger_GetMinimumValue_Libraries_Compute_BigInteger(void *me, ObjectData *data, void *value, ErrorPlace *errorPlace) {
    const WholeNumber *number = GetNumber(data);
    const WholeNumber *other = GetOther(value, errorPlace);
    return other == 0 ? 0 : MakeBigInteger(Compare(number, other) <= 0 ? number : other, errorPlace);
}

int Libraries_Compute_BigInteger_GetSignValue(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return GetNumber(data)->sign;
}

/* Keeps the lowest 32 bits, as the bytecode target does. */
int Libraries_Compute_BigInteger_ToInteger(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    BitReader reader = StartReadingBits(GetNumber(data));
    return (int) ReadBits(&reader);
}

/*
    Finds the nearest number. The processor rounds correctly from the top 64 bits
    if the last of them also says whether any bit after them was set.
*/
double Libraries_Compute_BigInteger_ToNumber(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    const WholeNumber *number = GetNumber(data);
    if (number->size > MOST_DIGITS_IN_NUMBER) {
        return number->sign * __builtin_inf();
    }
    if (number->sign == 0) {
        return 0;
    }
    int last = number->size - 1;
    int emptyBits = __builtin_clz(number->digits[last]);
    TwoDigits top = (TwoDigits) number->digits[last] << BITS_IN_DIGIT | (last > 0 ? number->digits[last - 1] : 0);
    Digit next = last > 1 ? number->digits[last - 2] : 0;
    top = top << emptyBits | (TwoDigits) next >> (BITS_IN_DIGIT - emptyBits);
    _Bool isExact = (Digit) ((TwoDigits) next << emptyBits) == 0;
    for (int i = 0; i < last - 2; i++) {
        isExact = isExact && number->digits[i] == 0;
    }
    double result = (double) (isExact ? top : top | 1);
    /* Each of these only changes the exponent, so neither rounds. */
    for (int i = 0; i < emptyBits; i++) {
        result = result / 2;
    }
    for (int i = 1; i < last; i++) {
        result = result * DIGIT_VALUES;
    }
    return last == 0 ? number->sign * (result / DIGIT_VALUES) : number->sign * result;
}
