/*
    The functions that a compiled Quorum program calls. Each is written once
    here and compiled for every platform except WebAssembly, where they're in
    Runtime.js. The garbage collector and the rules for text are in files of
    their own, and are shared.
*/
#include "Shared.c"

/* Declared by hand, so that no platform's C headers are needed. */
int printf(const char *format, ...);
int snprintf(char *text, __SIZE_TYPE__ size, const char *format, ...);
double strtod(const char *text, char **end);
void exit(int status);
int putchar(int character);

/* A number never needs more than 17 digits to be told apart from others. */
#define MOST_DIGITS 17
/* Java always writes at least two, such as 5.0. */
#define FEWEST_DIGITS 2
/* Numbers from the smallest up to, but not including, the largest are written
   out in full. Others are written with an exponent, such as 1.0E10. */
#define SMALLEST_PLAIN_NUMBER 0.001
#define LARGEST_PLAIN_NUMBER 10000000.0

/* The digits of a number that isn't negative. The first digit is worth
   10 to the power of the exponent, so 120.0 has digits 12 and exponent 2. */
typedef struct {
    char digits[MOST_DIGITS];
    int count;
    int exponent;
} Digits;

/* The first piece of a pair is from FIRST_OF_PAIR up to SECOND_OF_PAIR, and the
   second is from there to LAST_OF_PAIR. Each holds 10 bits of the character. */
#define FIRST_OF_PAIR 0xD800
#define SECOND_OF_PAIR 0xDC00
#define LAST_OF_PAIR 0xDFFF
#define BITS_IN_PIECE 10
/* The first character that needs a pair. */
#define FIRST_PAIRED_CHARACTER 0x10000

/* UTF-8 writes a character as one to four bytes. These are the first characters
   that need two and three. */
#define FIRST_WITH_TWO_BYTES 0x80
#define FIRST_WITH_THREE_BYTES 0x800
/* What the first byte starts with, which says how many bytes there are. */
#define START_OF_TWO_BYTES 0xC0
#define START_OF_THREE_BYTES 0xE0
#define START_OF_FOUR_BYTES 0xF0
/* What every later byte starts with. Each holds 6 bits of the character. */
#define START_OF_LATER_BYTE 0x80
#define BITS_IN_LATER_BYTE 6
#define LATER_BYTE_BITS 0x3F

/* Adds one to the last digit of a number such as 1.29e+02, giving 1.30e+02.
   Returns 0 if every digit is a 9. */
static int RaiseLastDigit(char *written, int count) {
    /* The point is after the first digit, so the last is at "count". */
    for (int i = count; i >= 0; i--) {
        if (written[i] == '.') {
            continue;
        }
        if (written[i] != '9') {
            written[i]++;
            return 1;
        }
        written[i] = '0';
    }
    return 0;
}

/* Finds the fewest digits that read back as exactly the same number. */
static Digits FindShortestDigits(double value) {
    char written[NUMBER_ROOM];
    int count = FEWEST_DIGITS;
    while (1) {
        snprintf(written, sizeof(written), "%.*e", count - 1, value);
        if (count == MOST_DIGITS || strtod(written, 0) == value) {
            break;
        }
        /* The nearest number with this many digits can be just too low to
           read back, when the next one up isn't. */
        if (RaiseLastDigit(written, count) && strtod(written, 0) == value) {
            break;
        }
        count++;
    }

    Digits result;
    result.digits[0] = written[0];
    for (int i = 1; i < count; i++) {
        result.digits[i] = written[i + 1];
    }
    result.count = count;
    /* The exponent comes after the digits, the point and the e. */
    result.exponent = (int) strtod(written + count + 2, 0);
    while (result.count > 1 && result.digits[result.count - 1] == '0') {
        result.count--;
    }
    return result;
}

/* Writes digits out in full, with at least one on each side of the point.
   Returns where the text ends. */
static char *WriteDigits(char *text, Digits number) {
    int first = number.exponent > 0 ? number.exponent : 0;
    int last = number.exponent - number.count + 1;
    if (last > -1) {
        last = -1;
    }
    for (int power = first; power >= last; power--) {
        if (power == -1) {
            *text++ = '.';
        }
        int i = number.exponent - power;
        *text++ = i >= 0 && i < number.count ? number.digits[i] : '0';
    }
    return text;
}

/* Outputs an integer and ends the line. */
void Quorum_Output_Integer(int value) {
    printf("%d\n", value);
}

/* Outputs true or false and ends the line. */
void Quorum_Output_Boolean(_Bool value) {
    printf("%s\n", value ? "true" : "false");
}

/* Text.c says what this is for. */
int Quorum_Write_Number(double value, char *written) {
    if (value != value) {
        return snprintf(written, NUMBER_ROOM, "NaN");
    }
    const char *sign = __builtin_signbit(value) ? "-" : "";
    double size = __builtin_fabs(value);
    if (size == __builtin_inf()) {
        return snprintf(written, NUMBER_ROOM, "%sInfinity", sign);
    }

    Digits number = FindShortestDigits(size);
    char digits[NUMBER_ROOM];
    if (size == 0 || (size >= SMALLEST_PLAIN_NUMBER && size < LARGEST_PLAIN_NUMBER)) {
        *WriteDigits(digits, number) = 0;
        return snprintf(written, NUMBER_ROOM, "%s%s", sign, digits);
    }
    int exponent = number.exponent;
    number.exponent = 0;
    *WriteDigits(digits, number) = 0;
    return snprintf(written, NUMBER_ROOM, "%s%sE%d", sign, digits, exponent);
}

/* Outputs a number, written exactly as on Java, and ends the line. */
void Quorum_Output_Number(double value) {
    char written[NUMBER_ROOM];
    Quorum_Write_Number(value, written);
    printf("%s\n", written);
}

/* Outputs one of the later bytes of a character. The position counts from the
   character's last byte, which is 0. */
static void OutputLaterByte(unsigned int character, int position) {
    unsigned int bits = character >> (position * BITS_IN_LATER_BYTE);
    putchar(START_OF_LATER_BYTE | (bits & LATER_BYTE_BITS));
}

/* Outputs a character in UTF-8. */
static void OutputCharacter(unsigned int character) {
    int laterBytes = 0;
    unsigned int start = 0;
    if (character >= FIRST_PAIRED_CHARACTER) {
        laterBytes = 3;
        start = START_OF_FOUR_BYTES;
    } else if (character >= FIRST_WITH_THREE_BYTES) {
        laterBytes = 2;
        start = START_OF_THREE_BYTES;
    } else if (character >= FIRST_WITH_TWO_BYTES) {
        laterBytes = 1;
        start = START_OF_TWO_BYTES;
    }
    putchar(start | character >> (laterBytes * BITS_IN_LATER_BYTE));
    for (int position = laterBytes - 1; position >= 0; position--) {
        OutputLaterByte(character, position);
    }
}

/* Finds whether a pair of pieces starts at a position in a text. */
static int IsPair(const Text *text, int position) {
    if (position + 1 >= text->size) {
        return 0;
    }
    unsigned int first = text->pieces[position];
    unsigned int second = text->pieces[position + 1];
    return first >= FIRST_OF_PAIR && first < SECOND_OF_PAIR
        && second >= SECOND_OF_PAIR && second <= LAST_OF_PAIR;
}

/* Outputs a text and ends the line. Undefined text is output as null, as on
   Java. Half of a pair by itself isn't a character, so it's output as a
   question mark, also as on Java. */
void Quorum_Output_Text(const Text *text) {
    if (text == 0) {
        printf("null\n");
        return;
    }
    for (int i = 0; i < text->size; i++) {
        unsigned int character = text->pieces[i];
        if (IsPair(text, i)) {
            i++;
            character = FIRST_PAIRED_CHARACTER
                + ((character - FIRST_OF_PAIR) << BITS_IN_PIECE)
                + (text->pieces[i] - SECOND_OF_PAIR);
        } else if (character >= FIRST_OF_PAIR && character <= LAST_OF_PAIR) {
            character = '?';
        }
        OutputCharacter(character);
    }
    putchar('\n');
}

/* Outputs an error as Java does, and ends the program. Java also ends with 0
   after an error. */
_Noreturn static void StopWithError(const char *message, int line) {
    printf("Error: %s\n", message);
    printf("   line: %d\n", line);
    exit(0);
}

static void StopDividingByZero(int line) {
    StopWithError("Divide By Zero Error: An error occurred while attempting to divide by zero.", line);
}

/* Text.c says what this is for. */
_Noreturn void Quorum_Stop_For_Undefined(int line) {
    StopWithError("The object being referenced is undefined.", line);
}

/* Divides integers and drops any fraction, so -7 / 2 is -3. */
int Quorum_Divide_Integers(int left, int right, int line) {
    if (right == 0) {
        StopDividingByZero(line);
    }
    if (right == -1) {
        /* The smallest integer has no positive twin, so it wraps to itself.
           C only allows that for unsigned integers. */
        return (int) (0u - (unsigned int) left);
    }
    return left / right;
}

/* Finds what is left after dividing integers. It has the sign of the left
   one, so -7 mod 3 is -1. */
int Quorum_Modulus_Integers(int left, int right, int line) {
    if (right == 0) {
        StopDividingByZero(line);
    }
    if (right == -1) {
        /* Always 0, but C doesn't allow it for the smallest integer. */
        return 0;
    }
    return left % right;
}
