/*
    The system actions of Libraries.System.DateTime.

    A DateTime holds a moment and a time zone. The time zone is the computer's
    own, with its daylight savings, until SetTimeZone gives a fixed one. The
    moment is the time now, until an action sets or changes it. Names of months
    and days are always in English.

    Dates here follow today's calendar rules, even for years long ago.
*/
#include "SystemActions.h"

#define NANOSECONDS_IN_MICROSECOND 1000
#define NANOSECONDS_IN_MILLISECOND 1000000
#define MICROSECONDS_IN_SECOND 1000000
#define MILLISECONDS_IN_SECOND 1000
#define SECONDS_IN_MINUTE 60
#define SECONDS_IN_HOUR 3600
#define SECONDS_IN_DAY 86400
#define MINUTES_IN_HOUR 60
#define DAYS_IN_WEEK 7
#define MONTHS_IN_YEAR 12
#define FEBRUARY 2
#define JULY 7
/* The day of the week, from Monday as 0, of the day that days count from. */
#define FIRST_DAY_OF_WEEK 3
/* How many digits a fraction of a second can have. */
#define FRACTION_DIGITS 9
#define DECIMAL_BASE 10
#define MOST_DAYS_IN_MONTH 31
#define LAST_HOUR 23
/* The last minute of an hour, and the last second of a minute. */
#define LAST_IN_SIXTY 59

/* The same limits as on the bytecode target. */
#define LARGEST_YEAR 999999999
#define LARGEST_ZONE_HOURS 18
/* More than any time zone has, for a time that was read without one. */
#define NO_OFFSET SECONDS_IN_DAY
/* The largest number of milliseconds that fits in a long long. */
#define MOST_MILLISECONDS 9223372036854774784.0

/* A year is written with at least this many digits. */
#define YEAR_DIGITS 4
#define MOST_YEAR_DIGITS 10
/* The last year that is written without a sign. */
#define LAST_PLAIN_YEAR 9999
#define TWO_DIGITS 2
/* A year with two digits is in the century that starts here. */
#define CENTURY_OF_SHORT_YEARS 2000
/* More letters than any date or time that an action writes. */
#define MOST_LETTERS 64
/* How many letters a short name has. */
#define SHORT_NAME_SIZE 3

/* What a DateTime's data refers to. Without one, it's the time now, in the
   computer's own time zone. */
typedef struct {
    /* The moment, from the start of 1970 in UTC. */
    long long seconds;
    int nanoseconds;
    int zoneHours;
    _Bool hasZone;
    /* Whether the moment was set, so that it isn't the time now. */
    _Bool isSet;
} Moment;

/* A moment, as a calendar and a clock in a time zone show it. */
typedef struct {
    long long year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
    int nanoseconds;
    /* Monday is 1. */
    int dayOfWeek;
    /* Days from the start of 1970. */
    long long days;
    /* Seconds that the time zone is ahead of UTC. */
    int offset;
} LocalTime;

/* A text as it's being written, or read. */
typedef struct {
    char letters[MOST_LETTERS];
    int size;
} Writing;

typedef struct {
    const Text *text;
    int place;
} Reading;

static const char *const MONTH_NAMES[] = {"January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December"};
static const char *const DAY_NAMES[] = {"Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday"};

/* Divides, and rounds down even for a negative number. */
static long long DivideDown(long long left, long long right) {
    long long result = left / right;
    return left % right < 0 ? result - 1 : result;
}

/*
    The calendar. The two conversions count years from March, so that a leap day
    is the last day of its year. The pattern of leap years repeats every 400
    years. MARCH_MONTHS and MARCH_DAYS spread the months' lengths evenly: every
    5 months from March have 153 days.
*/
#define YEARS_IN_CYCLE 400
#define DAYS_IN_CYCLE 146097
#define DAYS_IN_YEAR 365
#define YEARS_BETWEEN_LEAPS 4
#define YEARS_IN_CENTURY 100
#define DAYS_IN_FOUR_YEARS 1460
#define DAYS_IN_CENTURY 36524
/* From March 1 in year 0 to January 1 in 1970. */
#define DAYS_TO_START 719468
#define MARCH_MONTHS 5
#define MARCH_DAYS 153
/* How many months of a year that starts in March are before the new year. */
#define MONTHS_BEFORE_NEW_YEAR 10
#define MARCH 3

static long long GetDays(long long year, int month, int day) {
    long long marchYear = month < MARCH ? year - 1 : year;
    long long cycle = DivideDown(marchYear, YEARS_IN_CYCLE);
    long long yearInCycle = marchYear - cycle * YEARS_IN_CYCLE;
    int marchMonth = month < MARCH ? month - MARCH + MONTHS_IN_YEAR : month - MARCH;
    int dayInYear = (MARCH_DAYS * marchMonth + 2) / MARCH_MONTHS + day - 1;
    long long dayInCycle = yearInCycle * DAYS_IN_YEAR + yearInCycle / YEARS_BETWEEN_LEAPS - yearInCycle / YEARS_IN_CENTURY + dayInYear;
    return cycle * DAYS_IN_CYCLE + dayInCycle - DAYS_TO_START;
}

static void SetDate(LocalTime *local, long long days) {
    long long daysFromMarch = days + DAYS_TO_START;
    long long cycle = DivideDown(daysFromMarch, DAYS_IN_CYCLE);
    int dayInCycle = (int) (daysFromMarch - cycle * DAYS_IN_CYCLE);
    int leapDays = dayInCycle / DAYS_IN_FOUR_YEARS - dayInCycle / DAYS_IN_CENTURY + dayInCycle / (DAYS_IN_CYCLE - 1);
    int yearInCycle = (dayInCycle - leapDays) / DAYS_IN_YEAR;
    int dayInYear = dayInCycle - (yearInCycle * DAYS_IN_YEAR + yearInCycle / YEARS_BETWEEN_LEAPS - yearInCycle / YEARS_IN_CENTURY);
    int marchMonth = (MARCH_MONTHS * dayInYear + 2) / MARCH_DAYS;
    local->day = dayInYear - (MARCH_DAYS * marchMonth + 2) / MARCH_MONTHS + 1;
    local->month = marchMonth < MONTHS_BEFORE_NEW_YEAR ? marchMonth + MARCH : marchMonth + MARCH - MONTHS_IN_YEAR;
    local->year = cycle * YEARS_IN_CYCLE + yearInCycle + (local->month < MARCH ? 1 : 0);
    local->days = days;
    local->dayOfWeek = (int) (days + FIRST_DAY_OF_WEEK - DivideDown(days + FIRST_DAY_OF_WEEK, DAYS_IN_WEEK) * DAYS_IN_WEEK) + 1;
}

static int GetMonthLength(long long year, int month) {
    if (month == MONTHS_IN_YEAR) {
        return MOST_DAYS_IN_MONTH;
    }
    return (int) (GetDays(year, month + 1, 1) - GetDays(year, month, 1));
}

/* Gives how many seconds the DateTime's time zone is ahead of UTC at a moment. */
static int GetOffset(const Moment *moment, long long seconds) {
    if (moment->hasZone) {
        return moment->zoneHours * SECONDS_IN_HOUR;
    }
    return Quorum_Get_Zone_Offset(seconds);
}

/* Sets a moment to the time now. */
static void SetToNow(Moment *moment) {
    long long microseconds = (long long) Quorum_Get_Clock_Microseconds();
    moment->seconds = DivideDown(microseconds, MICROSECONDS_IN_SECOND);
    moment->nanoseconds = (int) (microseconds - moment->seconds * MICROSECONDS_IN_SECOND) * NANOSECONDS_IN_MICROSECOND;
}

/* Gives a copy of a DateTime's moment. If none was set, it's the time now. */
static Moment GetMoment(const ObjectData *data) {
    Moment moment = {0, 0, 0, 0, 0};
    if (data->reference != 0) {
        moment = *(const Moment *) data->reference;
    }
    if (!moment.isSet) {
        SetToNow(&moment);
    }
    return moment;
}

/* Changes a DateTime's moment. */
static void StoreMoment(void *me, ObjectData *data, const Moment *moment) {
    if (data->reference == 0) {
        Quorum_Store_Reference(me, &data->reference, Quorum_Make_Text(sizeof(Moment)));
    }
    *(Moment *) data->reference = *moment;
}

static LocalTime GetLocalTime(const Moment *moment) {
    LocalTime local;
    local.offset = GetOffset(moment, moment->seconds);
    long long seconds = moment->seconds + local.offset;
    long long days = DivideDown(seconds, SECONDS_IN_DAY);
    int secondInDay = (int) (seconds - days * SECONDS_IN_DAY);
    SetDate(&local, days);
    local.hour = secondInDay / SECONDS_IN_HOUR;
    local.minute = secondInDay / SECONDS_IN_MINUTE % MINUTES_IN_HOUR;
    local.second = secondInDay % SECONDS_IN_MINUTE;
    local.nanoseconds = moment->nanoseconds;
    return local;
}

static LocalTime ReadLocalTime(const ObjectData *data) {
    Moment moment = GetMoment(data);
    return GetLocalTime(&moment);
}

/*
    Sets a moment to what a clock shows in its time zone. When daylight savings
    starts, the clock skips an hour, and a time in that hour moves later by as
    much. When it ends, an hour happens twice. That gives the first one, unless
    local.offset is the second one's.
*/
static void SetToLocalTime(Moment *moment, const LocalTime *local) {
    long long seconds = GetDays(local->year, local->month, local->day) * SECONDS_IN_DAY
        + local->hour * SECONDS_IN_HOUR + local->minute * SECONDS_IN_MINUTE + local->second;
    int before = GetOffset(moment, seconds - SECONDS_IN_DAY);
    int after = GetOffset(moment, seconds + SECONDS_IN_DAY);
    _Bool isBefore = GetOffset(moment, seconds - before) == before;
    _Bool isAfter = GetOffset(moment, seconds - after) == after;
    _Bool useAfter = isAfter && (!isBefore || local->offset == after);
    moment->seconds = seconds - (useAfter ? after : before);
    moment->nanoseconds = local->nanoseconds;
    moment->isSet = 1;
}

/* Changes a DateTime to what a clock shows in its time zone. */
static void StoreLocalTime(void *me, ObjectData *data, const LocalTime *local) {
    Moment moment = GetMoment(data);
    SetToLocalTime(&moment, local);
    StoreMoment(me, data, &moment);
}

/* The parts of a date and time. */

int Libraries_System_DateTime_GetYear(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return (int) ReadLocalTime(data).year;
}

int Libraries_System_DateTime_GetMonth(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return ReadLocalTime(data).month;
}

int Libraries_System_DateTime_GetDayOfMonth(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return ReadLocalTime(data).day;
}

int Libraries_System_DateTime_GetDayOfWeek(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return ReadLocalTime(data).dayOfWeek;
}

int Libraries_System_DateTime_GetHour(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return ReadLocalTime(data).hour;
}

int Libraries_System_DateTime_GetMinute(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return ReadLocalTime(data).minute;
}

int Libraries_System_DateTime_GetSecond(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return ReadLocalTime(data).second;
}

/* The time zone, and the moment itself. */

/* This is the offset now, even if the DateTime holds another moment. */
int Libraries_System_DateTime_GetTimeZone(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Moment moment = GetMoment(data);
    SetToNow(&moment);
    return GetOffset(&moment, moment.seconds) / SECONDS_IN_HOUR;
}

/* The smaller of January's and July's offsets is the one without daylight
   savings, both north and south of the equator. */
_Bool Libraries_System_DateTime_IsDaylightSavings(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Moment moment = GetMoment(data);
    if (moment.hasZone) {
        return 0;
    }
    LocalTime local = GetLocalTime(&moment);
    int january = GetOffset(&moment, GetDays(local.year, 1, 1) * SECONDS_IN_DAY);
    int july = GetOffset(&moment, GetDays(local.year, JULY, 1) * SECONDS_IN_DAY);
    return local.offset > (january < july ? january : july);
}

static double GetMilliseconds(const Moment *moment) {
    return (double) (moment->seconds * MILLISECONDS_IN_SECOND + moment->nanoseconds / NANOSECONDS_IN_MILLISECOND);
}

double Libraries_System_DateTime_GetEpochTime(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Moment moment = GetMoment(data);
    return GetMilliseconds(&moment);
}

double Libraries_System_DateTime_Now(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    Moment moment;
    SetToNow(&moment);
    return GetMilliseconds(&moment);
}

/* Drops any fraction of a millisecond. Anything that isn't a number is 0. */
static long long GetWholeMilliseconds(double value) {
    if (value != value) {
        return 0;
    }
    if (value > MOST_MILLISECONDS) {
        value = MOST_MILLISECONDS;
    } else if (value < -MOST_MILLISECONDS) {
        value = -MOST_MILLISECONDS;
    }
    return (long long) value;
}

void Libraries_System_DateTime_SetEpochTime_number(void *me, ObjectData *data, double value, ErrorPlace *errorPlace) {
    long long milliseconds = GetWholeMilliseconds(value);
    Moment moment = GetMoment(data);
    moment.seconds = DivideDown(milliseconds, MILLISECONDS_IN_SECOND);
    moment.nanoseconds = (int) (milliseconds - moment.seconds * MILLISECONDS_IN_SECOND) * NANOSECONDS_IN_MILLISECOND;
    moment.isSet = 1;
    StoreMoment(me, data, &moment);
}

/* Joins a text between two others, for an error's message. */
static Text *MakeMessage(const char *start, const Text *middle, const char *end) {
    KEEP_REFERENCE(keptMiddle, middle);
    Text *first = Quorum_Make_Text_From(start, (int) __builtin_strlen(start));
    KEEP_REFERENCE(keptFirst, first);
    Text *joined = Quorum_Join_Text(first, middle);
    KEEP_REFERENCE(keptJoined, joined);
    return Quorum_Join_Text(joined, Quorum_Make_Text_From(end, (int) __builtin_strlen(end)));
}

/* A moment that was already set stays the same, and only looks different. */
void Libraries_System_DateTime_SetTimeZone_integer(void *me, ObjectData *data, int hours, ErrorPlace *errorPlace) {
    if (hours < -LARGEST_ZONE_HOURS || hours > LARGEST_ZONE_HOURS) {
        errorPlace->kind = PLAIN_ERROR;
        errorPlace->message = MakeMessage("The time zone offset ", Quorum_Integer_To_Text(hours), " is not from -18 to 18.");
        return;
    }
    Moment moment = GetMoment(data);
    moment.zoneHours = hours;
    moment.hasZone = 1;
    StoreMoment(me, data, &moment);
}

/* Writing. */

static void AddLetter(Writing *writing, char letter) {
    writing->letters[writing->size] = letter;
    writing->size++;
}

static void AddLetters(Writing *writing, const char *letters, int size) {
    for (int i = 0; i < size; i++) {
        AddLetter(writing, letters[i]);
    }
}

/* Writes a number that isn't negative, with zeros in front if it needs them. */
static void AddDigits(Writing *writing, long long number, int fewest) {
    char digits[MOST_LETTERS];
    int count = 0;
    while (number > 0 || count < fewest) {
        digits[count] = (char) ('0' + number % DECIMAL_BASE);
        number = number / DECIMAL_BASE;
        count++;
    }
    for (int i = count - 1; i >= 0; i--) {
        AddLetter(writing, digits[i]);
    }
}

static void AddDate(Writing *writing, const LocalTime *local) {
    long long year = local->year;
    if (year < 0) {
        AddLetter(writing, '-');
        year = -year;
    } else if (year > LAST_PLAIN_YEAR) {
        AddLetter(writing, '+');
    }
    AddDigits(writing, year, YEAR_DIGITS);
    AddLetter(writing, '-');
    AddDigits(writing, local->month, TWO_DIGITS);
    AddLetter(writing, '-');
    AddDigits(writing, local->day, TWO_DIGITS);
}

static void AddClock(Writing *writing, const LocalTime *local) {
    AddDigits(writing, local->hour, TWO_DIGITS);
    AddLetter(writing, ':');
    AddDigits(writing, local->minute, TWO_DIGITS);
    AddLetter(writing, ':');
    AddDigits(writing, local->second, TWO_DIGITS);
}

/* Adds the fraction of a second, without zeros at its end. */
static void AddFraction(Writing *writing, int nanoseconds) {
    if (nanoseconds == 0) {
        return;
    }
    AddLetter(writing, '.');
    AddDigits(writing, nanoseconds, FRACTION_DIGITS);
    while (writing->letters[writing->size - 1] == '0') {
        writing->size--;
    }
}

static Text *FinishWriting(const Writing *writing) {
    return Quorum_Make_Text_From(writing->letters, writing->size);
}

/* Such as 2024-03-15T13:45:30. */
Text *Libraries_System_DateTime_GetTimestamp(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    LocalTime local = ReadLocalTime(data);
    Writing writing = {{0}, 0};
    AddDate(&writing, &local);
    AddLetter(&writing, 'T');
    AddClock(&writing, &local);
    AddFraction(&writing, local.nanoseconds);
    return FinishWriting(&writing);
}

Text *Libraries_System_DateTime_DateToText(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    LocalTime local = ReadLocalTime(data);
    Writing writing = {{0}, 0};
    AddDate(&writing, &local);
    return FinishWriting(&writing);
}

Text *Libraries_System_DateTime_TimeToText(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    LocalTime local = ReadLocalTime(data);
    Writing writing = {{0}, 0};
    AddClock(&writing, &local);
    AddFraction(&writing, local.nanoseconds);
    return FinishWriting(&writing);
}

/* Adds how far a time zone is from UTC, such as -0700, or GMT if it's the same. */
static void AddZone(Writing *writing, int offset) {
    int minutes = offset / SECONDS_IN_MINUTE;
    if (minutes == 0) {
        AddLetters(writing, "GMT", SHORT_NAME_SIZE);
        return;
    }
    AddLetter(writing, minutes < 0 ? '-' : '+');
    if (minutes < 0) {
        minutes = -minutes;
    }
    AddDigits(writing, minutes / MINUTES_IN_HOUR, TWO_DIGITS);
    AddDigits(writing, minutes % MINUTES_IN_HOUR, TWO_DIGITS);
}

/* Such as Fri, 15 Mar 2024 13:45:30 -0700. */
Text *Libraries_System_DateTime_ToText(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    LocalTime local = ReadLocalTime(data);
    /* This way of writing a date only has room for a year with four digits. */
    if (local.year < 0 || local.year > LAST_PLAIN_YEAR) {
        static const char MESSAGE[] = "ToText needs a year from 0 to 9999.";
        errorPlace->kind = PLAIN_ERROR;
        errorPlace->message = Quorum_Make_Text_From(MESSAGE, sizeof(MESSAGE) - 1);
        return 0;
    }
    Writing writing = {{0}, 0};
    AddLetters(&writing, DAY_NAMES[local.dayOfWeek - 1], SHORT_NAME_SIZE);
    AddLetters(&writing, ", ", 2);
    AddDigits(&writing, local.day, 1);
    AddLetter(&writing, ' ');
    AddLetters(&writing, MONTH_NAMES[local.month - 1], SHORT_NAME_SIZE);
    AddLetter(&writing, ' ');
    AddDigits(&writing, local.year, YEAR_DIGITS);
    AddLetter(&writing, ' ');
    AddClock(&writing, &local);
    AddLetter(&writing, ' ');
    AddZone(&writing, local.offset);
    return FinishWriting(&writing);
}

static Text *MakeName(const char *name) {
    return Quorum_Make_Text_From(name, (int) __builtin_strlen(name));
}

Text *Libraries_System_DateTime_GetMonthName(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return MakeName(MONTH_NAMES[ReadLocalTime(data).month - 1]);
}

Text *Libraries_System_DateTime_GetShortMonthName(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Make_Text_From(MONTH_NAMES[ReadLocalTime(data).month - 1], SHORT_NAME_SIZE);
}

Text *Libraries_System_DateTime_GetDayOfWeekName(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return MakeName(DAY_NAMES[ReadLocalTime(data).dayOfWeek - 1]);
}

Text *Libraries_System_DateTime_GetShortDayofWeekName(void *me, ObjectData *data, ErrorPlace *errorPlace) {
    return Quorum_Make_Text_From(DAY_NAMES[ReadLocalTime(data).dayOfWeek - 1], SHORT_NAME_SIZE);
}

/*
    Reading. Each of these reads from a place in the text and moves it forward.
    They return false if the text has something else there.
*/

static _Bool IsAtEnd(const Reading *reading) {
    return reading->place == reading->text->size;
}

static _Bool ReadLetter(Reading *reading, char letter) {
    if (IsAtEnd(reading) || reading->text->pieces[reading->place] != letter) {
        return 0;
    }
    reading->place++;
    return 1;
}

/* Reads as many digits as there are, up to a limit. Returns how many. */
static int ReadDigits(Reading *reading, int most, long long *number) {
    int count = 0;
    *number = 0;
    while (count < most && !IsAtEnd(reading)) {
        int piece = reading->text->pieces[reading->place];
        if (piece < '0' || piece > '9') {
            break;
        }
        *number = *number * DECIMAL_BASE + piece - '0';
        reading->place++;
        count++;
    }
    return count;
}

/* Reads exactly two digits, for a number up to a limit. */
static _Bool ReadTwoDigits(Reading *reading, int largest, int *number) {
    long long found;
    if (ReadDigits(reading, TWO_DIGITS, &found) != TWO_DIGITS || found > largest) {
        return 0;
    }
    *number = (int) found;
    return 1;
}

/* Reads a date such as 2024-03-15. A year past 9999 has to start with a plus. */
static _Bool ReadDate(Reading *reading, LocalTime *local) {
    _Bool isNegative = ReadLetter(reading, '-');
    _Bool isPositive = !isNegative && ReadLetter(reading, '+');
    int digits = ReadDigits(reading, MOST_YEAR_DIGITS, &local->year);
    if (digits < YEAR_DIGITS || local->year > LARGEST_YEAR) {
        return 0;
    }
    if ((digits == YEAR_DIGITS && isPositive) || (digits > YEAR_DIGITS && !isPositive && !isNegative)) {
        return 0;
    }
    if (isNegative) {
        local->year = -local->year;
    }
    return ReadLetter(reading, '-') && ReadTwoDigits(reading, MONTHS_IN_YEAR, &local->month) && local->month > 0
        && ReadLetter(reading, '-') && ReadTwoDigits(reading, GetMonthLength(local->year, local->month), &local->day) && local->day > 0;
}

/* Reads a time such as 13:45, 13:45:30 or 13:45:30.5. */
static _Bool ReadTime(Reading *reading, LocalTime *local) {
    local->second = 0;
    local->nanoseconds = 0;
    if (!ReadTwoDigits(reading, LAST_HOUR, &local->hour) || !ReadLetter(reading, ':') || !ReadTwoDigits(reading, LAST_IN_SIXTY, &local->minute)) {
        return 0;
    }
    if (!ReadLetter(reading, ':')) {
        return 1;
    }
    if (!ReadTwoDigits(reading, LAST_IN_SIXTY, &local->second)) {
        return 0;
    }
    if (!ReadLetter(reading, '.')) {
        return 1;
    }
    long long fraction;
    int digits = ReadDigits(reading, FRACTION_DIGITS, &fraction);
    for (int i = digits; i < FRACTION_DIGITS; i++) {
        fraction = fraction * DECIMAL_BASE;
    }
    local->nanoseconds = (int) fraction;
    return digits > 0;
}

/* Says that a text couldn't be read. */
static void RaiseParseError(const Text *text, const char *end, ErrorPlace *errorPlace) {
    errorPlace->kind = PARSE_ERROR;
    errorPlace->message = MakeMessage("Could not parse '", text, end);
}

void Libraries_System_DateTime_ParseTimestamp_text(void *me, ObjectData *data, Text *text, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(text, errorPlace)) {
        return;
    }
    Reading reading = {text, 0};
    LocalTime local = {0};
    _Bool isRead = ReadDate(&reading, &local)
        && (ReadLetter(&reading, 'T') || ReadLetter(&reading, 't') || ReadLetter(&reading, ' '))
        && ReadTime(&reading, &local) && IsAtEnd(&reading);
    if (!isRead) {
        RaiseParseError(text, "' as a timestamp.", errorPlace);
        return;
    }
    local.offset = NO_OFFSET;
    StoreLocalTime(me, data, &local);
}

void Libraries_System_DateTime_ParseDate_text(void *me, ObjectData *data, Text *text, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(text, errorPlace)) {
        return;
    }
    Reading reading = {text, 0};
    LocalTime local = {0};
    if (!ReadDate(&reading, &local) || !IsAtEnd(&reading)) {
        RaiseParseError(text, "' as a date.", errorPlace);
        return;
    }
    local.offset = NO_OFFSET;
    StoreLocalTime(me, data, &local);
}

/* Reads a date such as 3/15/2024 or 3/15/24. */
static _Bool ReadAmericanDate(Reading *reading, LocalTime *local) {
    long long month;
    long long day;
    if (ReadDigits(reading, MOST_YEAR_DIGITS, &month) == 0 || !ReadLetter(reading, '/')
        || ReadDigits(reading, MOST_YEAR_DIGITS, &day) == 0 || !ReadLetter(reading, '/')) {
        return 0;
    }
    int digits = ReadDigits(reading, MOST_YEAR_DIGITS, &local->year);
    if ((digits != TWO_DIGITS && digits != YEAR_DIGITS) || !IsAtEnd(reading)) {
        return 0;
    }
    if (digits == TWO_DIGITS) {
        local->year += CENTURY_OF_SHORT_YEARS;
    }
    if (month < 1 || month > MONTHS_IN_YEAR || day < 1 || day > MOST_DAYS_IN_MONTH) {
        return 0;
    }
    local->month = (int) month;
    local->day = (int) day;
    return 1;
}

/* Keeps a day inside its month, so February 30 is February's last day. */
static void KeepInMonth(LocalTime *local) {
    int length = GetMonthLength(local->year, local->month);
    if (local->day > length) {
        local->day = length;
    }
}

void Libraries_System_DateTime_ParseAmericanDate_text(void *me, ObjectData *data, Text *text, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(text, errorPlace)) {
        return;
    }
    Reading reading = {text, 0};
    LocalTime local = {0};
    if (!ReadAmericanDate(&reading, &local)) {
        RaiseParseError(text, "' as a date.", errorPlace);
        return;
    }
    KeepInMonth(&local);
    local.offset = NO_OFFSET;
    StoreLocalTime(me, data, &local);
}

/* The date is today's, unless the DateTime's own should be kept. */
void Libraries_System_DateTime_ParseTime_text_boolean(void *me, ObjectData *data, Text *text, _Bool keepsDate, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(text, errorPlace)) {
        return;
    }
    Moment moment = GetMoment(data);
    if (!keepsDate) {
        SetToNow(&moment);
    }
    LocalTime local = GetLocalTime(&moment);
    Reading reading = {text, 0};
    if (!ReadTime(&reading, &local) || !IsAtEnd(&reading)) {
        RaiseParseError(text, "' as a time.", errorPlace);
        return;
    }
    local.offset = NO_OFFSET;
    StoreLocalTime(me, data, &local);
}

/* Comparing. */

ObjectData *Quorum_Get_Data_Of_Libraries_System_DateTime(void *dateTime);

static _Bool IsFollowingClock(const ObjectData *data) {
    return data->reference == 0 || !((const Moment *) data->reference)->isSet;
}

/* Gives less than 0 if this moment is first, and more than 0 if the other is.
   Two that are both the time now are the same. */
static int CompareMoments(const ObjectData *data, void *other, ErrorPlace *errorPlace) {
    if (Quorum_Is_Undefined(other, errorPlace)) {
        return 0;
    }
    const ObjectData *otherData = Quorum_Get_Data_Of_Libraries_System_DateTime(other);
    if (IsFollowingClock(data) && IsFollowingClock(otherData)) {
        return 0;
    }
    Moment left = GetMoment(data);
    Moment right = GetMoment(otherData);
    if (left.seconds != right.seconds) {
        return left.seconds < right.seconds ? -1 : 1;
    }
    return left.nanoseconds - right.nanoseconds;
}

_Bool Libraries_System_DateTime_IsBefore_Libraries_System_DateTime(void *me, ObjectData *data, void *other, ErrorPlace *errorPlace) {
    return CompareMoments(data, other, errorPlace) < 0;
}

_Bool Libraries_System_DateTime_IsAfter_Libraries_System_DateTime(void *me, ObjectData *data, void *other, ErrorPlace *errorPlace) {
    return CompareMoments(data, other, errorPlace) > 0;
}

/*
    Adding. Years, months, weeks and days change the date, and the clock stays at
    the same time. Hours, minutes and seconds change the moment itself.
*/

/* Changes a DateTime, unless its year would be too large. */
static void StoreNewDate(void *me, ObjectData *data, const LocalTime *local, ErrorPlace *errorPlace) {
    if (local->year > LARGEST_YEAR || local->year < -LARGEST_YEAR) {
        static const char MESSAGE[] = "A year has to be from -999999999 to 999999999.";
        errorPlace->kind = PLAIN_ERROR;
        errorPlace->message = Quorum_Make_Text_From(MESSAGE, sizeof(MESSAGE) - 1);
        return;
    }
    StoreLocalTime(me, data, local);
}

static void AddMonths(void *me, ObjectData *data, long long months, ErrorPlace *errorPlace) {
    LocalTime local = ReadLocalTime(data);
    long long total = local.year * MONTHS_IN_YEAR + local.month - 1 + months;
    local.year = DivideDown(total, MONTHS_IN_YEAR);
    local.month = (int) (total - local.year * MONTHS_IN_YEAR) + 1;
    KeepInMonth(&local);
    StoreNewDate(me, data, &local, errorPlace);
}

static void AddDays(void *me, ObjectData *data, long long days, ErrorPlace *errorPlace) {
    LocalTime local = ReadLocalTime(data);
    SetDate(&local, local.days + days);
    StoreNewDate(me, data, &local, errorPlace);
}

static void AddSeconds(void *me, ObjectData *data, long long seconds) {
    Moment moment = GetMoment(data);
    moment.seconds += seconds;
    moment.isSet = 1;
    StoreMoment(me, data, &moment);
}

void Libraries_System_DateTime_AddYears_integer(void *me, ObjectData *data, int years, ErrorPlace *errorPlace) {
    AddMonths(me, data, (long long) years * MONTHS_IN_YEAR, errorPlace);
}

void Libraries_System_DateTime_AddMonths_integer(void *me, ObjectData *data, int months, ErrorPlace *errorPlace) {
    AddMonths(me, data, months, errorPlace);
}

void Libraries_System_DateTime_AddWeeks_integer(void *me, ObjectData *data, int weeks, ErrorPlace *errorPlace) {
    AddDays(me, data, (long long) weeks * DAYS_IN_WEEK, errorPlace);
}

void Libraries_System_DateTime_AddDays_integer(void *me, ObjectData *data, int days, ErrorPlace *errorPlace) {
    AddDays(me, data, days, errorPlace);
}

void Libraries_System_DateTime_AddHours_integer(void *me, ObjectData *data, int hours, ErrorPlace *errorPlace) {
    AddSeconds(me, data, (long long) hours * SECONDS_IN_HOUR);
}

void Libraries_System_DateTime_AddMinutes_integer(void *me, ObjectData *data, int minutes, ErrorPlace *errorPlace) {
    AddSeconds(me, data, (long long) minutes * SECONDS_IN_MINUTE);
}

void Libraries_System_DateTime_AddSeconds_integer(void *me, ObjectData *data, int seconds, ErrorPlace *errorPlace) {
    AddSeconds(me, data, seconds);
}

void Libraries_System_DateTime_SubtractYears_integer(void *me, ObjectData *data, int years, ErrorPlace *errorPlace) {
    AddMonths(me, data, -(long long) years * MONTHS_IN_YEAR, errorPlace);
}

void Libraries_System_DateTime_SubtractMonths_integer(void *me, ObjectData *data, int months, ErrorPlace *errorPlace) {
    AddMonths(me, data, -(long long) months, errorPlace);
}

void Libraries_System_DateTime_SubtractWeeks_integer(void *me, ObjectData *data, int weeks, ErrorPlace *errorPlace) {
    AddDays(me, data, -(long long) weeks * DAYS_IN_WEEK, errorPlace);
}

void Libraries_System_DateTime_SubtractDays_integer(void *me, ObjectData *data, int days, ErrorPlace *errorPlace) {
    AddDays(me, data, -(long long) days, errorPlace);
}

void Libraries_System_DateTime_SubtractHours_integer(void *me, ObjectData *data, int hours, ErrorPlace *errorPlace) {
    AddSeconds(me, data, -(long long) hours * SECONDS_IN_HOUR);
}

void Libraries_System_DateTime_SubtractMinutes_integer(void *me, ObjectData *data, int minutes, ErrorPlace *errorPlace) {
    AddSeconds(me, data, -(long long) minutes * SECONDS_IN_MINUTE);
}

void Libraries_System_DateTime_SubtractSeconds_integer(void *me, ObjectData *data, int seconds, ErrorPlace *errorPlace) {
    AddSeconds(me, data, -(long long) seconds);
}
