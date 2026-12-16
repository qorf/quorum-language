package plugins.quorum.Libraries.System;

import java.text.SimpleDateFormat;
import java.util.Calendar;
import java.util.Date;
import java.util.Locale;
import java.util.SimpleTimeZone;
import java.util.TimeZone;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/*
    DateTime on iPhones and iPads. MobiVM's Java library has no java.time, which
    DateTime uses everywhere else, so this does the same with java.util.Calendar.
    DateTime makes one of these on iOS and passes each action to it.

    It keeps DateTime's behavior, quirks included: a DateTime follows the clock
    until something sets it (now), and only the actions that read the clock in
    DateTime read it here. Times are kept to the millisecond (java.time keeps
    nanoseconds), so a timestamp of the current time has at most three digits
    after the second.
 */
public class DateTimeIOS {
    public boolean now = true;
    private TimeZone zone = TimeZone.getDefault();
    private long millis = System.currentTimeMillis();

    private static final Pattern TIMESTAMP = Pattern.compile(
            "(\\d{4})-(\\d{2})-(\\d{2})T(\\d{2}):(\\d{2})(?::(\\d{2})(?:\\.(\\d{1,9}))?)?");
    private static final Pattern DATE = Pattern.compile("(\\d{4})-(\\d{2})-(\\d{2})");
    private static final Pattern AMERICAN_DATE = Pattern.compile("(\\d{1,2})/(\\d{1,2})/(\\d{4}|\\d{2})");
    private static final Pattern TIME = Pattern.compile(
            "(\\d{2}):(\\d{2})(?::(\\d{2})(?:\\.(\\d{1,9}))?)?");

    // Reads the clock, if this DateTime follows it.
    private void Refresh() {
        if (now)
            millis = System.currentTimeMillis();
    }

    // A calendar at this DateTime's moment, in its time zone.
    private Calendar Here() {
        Calendar calendar = Calendar.getInstance(zone);
        calendar.setTimeInMillis(millis);
        return calendar;
    }

    private String Format(String pattern, Locale locale) {
        SimpleDateFormat format = new SimpleDateFormat(pattern, locale);
        format.setTimeZone(zone);
        return format.format(new Date(millis));
    }

    public int GetYear() {
        Refresh();
        return Here().get(Calendar.YEAR);
    }

    public int GetMonth() {
        Refresh();
        return Here().get(Calendar.MONTH) + 1;
    }

    public int GetDayOfMonth() {
        Refresh();
        return Here().get(Calendar.DAY_OF_MONTH);
    }

    // 1 is Monday and 7 is Sunday, as java.time numbers them. Calendar
    // numbers Sunday 1 and Saturday 7.
    public int GetDayOfWeek() {
        Refresh();
        int day = Here().get(Calendar.DAY_OF_WEEK);
        return day == Calendar.SUNDAY ? 7 : day - 1;
    }

    public int GetHour() {
        Refresh();
        return Here().get(Calendar.HOUR_OF_DAY);
    }

    public int GetMinute() {
        Refresh();
        return Here().get(Calendar.MINUTE);
    }

    public int GetSecond() {
        Refresh();
        return Here().get(Calendar.SECOND);
    }

    // The time zone's offset from UTC now, in whole hours.
    public int GetTimeZone() {
        return zone.getOffset(System.currentTimeMillis()) / 3600000;
    }

    public boolean IsDaylightSavings() {
        return zone.inDaylightTime(new Date(millis));
    }

    public double GetEpochTime() {
        Refresh();
        return millis;
    }

    public void SetEpochTime(double epochTime) {
        now = false;
        millis = (long) epochTime;
    }

    // A fixed offset in hours. The moment stays the same, shown in the new zone.
    public void SetTimeZone(int timeZoneOffset) {
        zone = new SimpleTimeZone(timeZoneOffset * 3600000, "custom time zone");
    }

    public double Now() {
        return System.currentTimeMillis();
    }

    // As java.time's ISO_LOCAL_TIME: seconds always, and a fraction only when
    // it isn't zero, without trailing zeros.
    private String LocalTime() {
        String text = Format("HH:mm:ss", Locale.ROOT);
        int fraction = Here().get(Calendar.MILLISECOND);
        if (fraction != 0) {
            String digits = String.format(Locale.ROOT, "%03d", fraction);
            while (digits.endsWith("0"))
                digits = digits.substring(0, digits.length() - 1);
            text = text + "." + digits;
        }
        return text;
    }

    public String GetTimestamp() {
        Refresh();
        return Format("yyyy-MM-dd", Locale.ROOT) + "T" + LocalTime();
    }

    // As java.time's RFC_1123_DATE_TIME, such as "Tue, 3 Jun 2008 11:05:30 GMT",
    // or "+0200" instead of GMT for another offset.
    public String ToText() {
        Refresh();
        int offset = zone.getOffset(millis) / 60000;
        String zoneText = "GMT";
        if (offset != 0) {
            int size = Math.abs(offset);
            zoneText = (offset < 0 ? "-" : "+") + String.format(Locale.ROOT, "%02d%02d", size / 60, size % 60);
        }
        return Format("EEE, d MMM yyyy HH:mm:ss", Locale.ENGLISH) + " " + zoneText;
    }

    public String TimeToText() {
        Refresh();
        return LocalTime();
    }

    public String DateToText() {
        Refresh();
        return Format("yyyy-MM-dd", Locale.ROOT);
    }

    public String GetMonthName() {
        return Format("MMMM", Locale.getDefault());
    }

    public String GetShortMonthName() {
        return Format("MMM", Locale.getDefault());
    }

    public String GetDayOfWeekName() {
        return Format("EEEE", Locale.getDefault());
    }

    public String GetShortDayofWeekName() {
        return Format("EEE", Locale.getDefault());
    }

    // Sets the moment from a date and time in this DateTime's zone. Out-of-range
    // values (such as month 13) throw, as java.time's parsing does.
    private void SetLocal(int year, int month, int day, int hour, int minute, int second, String fraction) {
        Calendar calendar = Calendar.getInstance(zone);
        calendar.setLenient(false);
        calendar.clear();
        calendar.set(year, month - 1, day, hour, minute, second);
        int milliseconds = 0;
        if (fraction != null) {
            String digits = (fraction + "00").substring(0, 3);
            milliseconds = Integer.parseInt(digits);
        }
        calendar.set(Calendar.MILLISECOND, milliseconds);
        millis = calendar.getTimeInMillis();
    }

    private static Matcher Match(Pattern pattern, String value, String kind) {
        Matcher matcher = pattern.matcher(value);
        if (!matcher.matches())
            throw new IllegalArgumentException("Text '" + value + "' could not be parsed as " + kind + ".");
        return matcher;
    }

    private static int Number(String digits) {
        return digits == null ? 0 : Integer.parseInt(digits);
    }

    public void ParseTimestamp(String timestamp) {
        now = false;
        timestamp = timestamp.replace(' ', 'T');
        Matcher m = Match(TIMESTAMP, timestamp, "a timestamp");
        SetLocal(Number(m.group(1)), Number(m.group(2)), Number(m.group(3)),
                Number(m.group(4)), Number(m.group(5)), Number(m.group(6)), m.group(7));
    }

    public void ParseDate(String date) {
        now = false;
        Matcher m = Match(DATE, date, "a date");
        SetLocal(Number(m.group(1)), Number(m.group(2)), Number(m.group(3)), 0, 0, 0, null);
    }

    // M/d/yyyy or M/d/yy. A two-digit year is 2000 to 2099, as java.time's "uu".
    public void ParseAmericanDate(String date) {
        now = false;
        Matcher m = Match(AMERICAN_DATE, date, "an American date");
        int year = Number(m.group(3));
        if (m.group(3).length() == 2)
            year = 2000 + year;
        SetLocal(year, Number(m.group(1)), Number(m.group(2)), 0, 0, 0, null);
    }

    public void ParseTime(String time, boolean keepDate) {
        now = false;
        Matcher m = Match(TIME, time, "a time");
        Calendar day = keepDate ? Here() : Calendar.getInstance(zone);
        SetLocal(day.get(Calendar.YEAR), day.get(Calendar.MONTH) + 1, day.get(Calendar.DAY_OF_MONTH),
                Number(m.group(1)), Number(m.group(2)), Number(m.group(3)), m.group(4));
    }

    public boolean IsBefore(DateTimeIOS other) {
        if (now && other.now)
            return false;
        Refresh();
        long compared = other.now ? System.currentTimeMillis() : other.millis;
        return millis < compared;
    }

    public boolean IsAfter(DateTimeIOS other) {
        if (now && other.now)
            return false;
        Refresh();
        long compared = other.now ? System.currentTimeMillis() : other.millis;
        return millis > compared;
    }

    // Calendar's add keeps the day in range for years and months (January 31
    // plus a month is the end of February), and keeps the time of day across a
    // daylight saving change for days and weeks, as java.time does.
    private void Add(int field, int amount) {
        now = false;
        Calendar calendar = Here();
        calendar.add(field, amount);
        millis = calendar.getTimeInMillis();
    }

    public void AddYears(int years) { Add(Calendar.YEAR, years); }
    public void AddMonths(int months) { Add(Calendar.MONTH, months); }
    public void AddWeeks(int weeks) { Add(Calendar.WEEK_OF_YEAR, weeks); }
    public void AddDays(int days) { Add(Calendar.DAY_OF_MONTH, days); }
    public void AddHours(int hours) { Add(Calendar.HOUR_OF_DAY, hours); }
    public void AddMinutes(int minutes) { Add(Calendar.MINUTE, minutes); }
    public void AddSeconds(int seconds) { Add(Calendar.SECOND, seconds); }
    public void SubtractYears(int years) { Add(Calendar.YEAR, -years); }
    public void SubtractMonths(int months) { Add(Calendar.MONTH, -months); }
    public void SubtractWeeks(int weeks) { Add(Calendar.WEEK_OF_YEAR, -weeks); }
    public void SubtractDays(int days) { Add(Calendar.DAY_OF_MONTH, -days); }
    public void SubtractHours(int hours) { Add(Calendar.HOUR_OF_DAY, -hours); }
    public void SubtractMinutes(int minutes) { Add(Calendar.MINUTE, -minutes); }
    public void SubtractSeconds(int seconds) { Add(Calendar.SECOND, -seconds); }
}
