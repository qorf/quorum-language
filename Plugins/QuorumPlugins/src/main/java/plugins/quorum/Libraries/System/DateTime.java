package plugins.quorum.Libraries.System;

import java.time.*;
import java.time.format.DateTimeFormatter;
import java.util.Calendar;
import java.util.Date;
import java.util.SimpleTimeZone;
import java.util.TimeZone;

/**
 * The default implementation of the date time plugin for the compiler.
 * 
 * @author Andreas Stefik
 */
public class DateTime {
    public java.lang.Object me_ = null;

    public boolean now = true; // if false, user has called SetEpochTime()
    private TimeZone timezone = new SimpleTimeZone(Calendar.getInstance().getTimeZone().getOffset(System.currentTimeMillis()), "local timezone");
    private long epochTime = 0; // only used if user has called SetEpochTime()*/
    private Calendar cal;

    // On iOS, MobiVM's Java library has no java.time, so DateTimeIOS does the
    // work with java.util.Calendar, and the java.time fields stay empty: making
    // them there would fail. Everywhere else, ios is null.
    DateTimeIOS ios = null;
    ZoneId zoneId;
    public ZonedDateTime zDateTime;

    public DateTime() {
        if (File.IsIOS()) {
            ios = new DateTimeIOS();
        } else {
            zoneId = ZoneId.systemDefault();
            zDateTime = ZonedDateTime.now(ZoneId.systemDefault());
        }
    }

    public int GetYear() {
        if (ios != null)
            return ios.GetYear();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.getYear();
    }

    public int GetMonth() {
        if (ios != null)
            return ios.GetMonth();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.getMonthValue();
    }

    public int GetDayOfMonth() {
        if (ios != null)
            return ios.GetDayOfMonth();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.getDayOfMonth();
    }

    public int GetDayOfWeek() {
        if (ios != null)
            return ios.GetDayOfWeek();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.getDayOfWeek().getValue();
    }

    public int GetHour() {
        if (ios != null)
            return ios.GetHour();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.getHour();
    }

    public int GetMinute() {
        if (ios != null)
            return ios.GetMinute();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.getMinute();
    }

    public int GetSecond() {
        if (ios != null)
            return ios.GetSecond();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.getSecond();
    }

    public int GetTimeZone() {
        if (ios != null)
            return ios.GetTimeZone();
        ZonedDateTime temp = ZonedDateTime.now(zoneId);
        ZoneOffset offset = temp.getOffset();
        return (offset.getTotalSeconds()) / 3600;
    }

    public boolean IsDaylightSavings() {
        if (ios != null)
            return ios.IsDaylightSavings();
        return zoneId.getRules().isDaylightSavings(zDateTime.toInstant());
    }

    public double GetEpochTime() {
        if (ios != null)
            return ios.GetEpochTime();
        if (now)
            zDateTime = zDateTime.now(zoneId);
        return zDateTime.toInstant().toEpochMilli();
    }

    public void SetEpochTime(double epochTime) {
        if (ios != null) {
            ios.SetEpochTime(epochTime);
            return;
        }
        // Set the internal representation of time to the given epoch time.
        now = false;
        Instant instant = Instant.ofEpochMilli((long)epochTime);
        zDateTime = ZonedDateTime.ofInstant(instant, zoneId);
    }

    public void SetTimeZone(int timeZoneOffset) {
        if (ios != null) {
            ios.SetTimeZone(timeZoneOffset);
            return;
        }
        timezone = new SimpleTimeZone(timeZoneOffset * 1000 * 60 *60, "custom time zone");
        // A fixed offset in hours. SimpleTimeZone's toZoneId() treated
        // "custom time zone" as a region name and always threw.
        zoneId = ZoneOffset.ofHours(timeZoneOffset);
        // A time already set stays the same moment, shown in the new zone.
        zDateTime = zDateTime.withZoneSameInstant(zoneId);
    }

    public double Now() {
        if (ios != null)
            return ios.Now();
        return System.currentTimeMillis();
    }

    //output functions
    public String GetTimestamp() {
        if (ios != null)
            return ios.GetTimestamp();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.format(DateTimeFormatter.ISO_LOCAL_DATE_TIME);
    }

    public String ToText() {
        if (ios != null)
            return ios.ToText();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.format(DateTimeFormatter.RFC_1123_DATE_TIME);
    }

    public String TimeToText() {
        if (ios != null)
            return ios.TimeToText();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.format(DateTimeFormatter.ISO_LOCAL_TIME);
    }

    public String DateToText() {
        if (ios != null)
            return ios.DateToText();
        if (now)
            zDateTime = zDateTime.now(zoneId);

        return zDateTime.format(DateTimeFormatter.ISO_LOCAL_DATE);
    }

    public String GetMonthName() {
        if (ios != null)
            return ios.GetMonthName();
        DateTimeFormatter formatter = DateTimeFormatter.ofPattern("MMMM");
        return zDateTime.format(formatter);
    }

    public String GetShortMonthName() {
        if (ios != null)
            return ios.GetShortMonthName();
        DateTimeFormatter formatter = DateTimeFormatter.ofPattern("MMM");
        return zDateTime.format(formatter);
    }

    public String GetDayOfWeekName() {
        if (ios != null)
            return ios.GetDayOfWeekName();
        DateTimeFormatter formatter = DateTimeFormatter.ofPattern("EEEE");
        return zDateTime.format(formatter);
    }

    public String GetShortDayofWeekName() {
        if (ios != null)
            return ios.GetShortDayofWeekName();
        DateTimeFormatter formatter = DateTimeFormatter.ofPattern("EEE");
        return zDateTime.format(formatter);
    }
    // parse functions
    public void ParseTimestamp(String timestamp) {
        if (ios != null) {
            ios.ParseTimestamp(timestamp);
            return;
        }
        now = false;
        timestamp = timestamp.replace(' ', 'T');
        LocalDateTime temp = LocalDateTime.parse(timestamp, DateTimeFormatter.ISO_LOCAL_DATE_TIME);
        zDateTime = temp.atZone(zoneId);
    }

    public void ParseDate(String date) {
        if (ios != null) {
            ios.ParseDate(date);
            return;
        }
        now = false;
        LocalDate temp = LocalDate.parse(date, DateTimeFormatter.ISO_LOCAL_DATE);
        zDateTime = temp.atStartOfDay().atZone(zoneId);
    }

    public void ParseAmericanDate(String date) {
        if (ios != null) {
            ios.ParseAmericanDate(date);
            return;
        }
        now = false;
        LocalDate temp = LocalDate.parse(date, DateTimeFormatter.ofPattern("M/d/[uuuu][uu]"));
        zDateTime = temp.atStartOfDay().atZone(zoneId);
    }

    public void ParseTime(String time, boolean keepDate) {
        if (ios != null) {
            ios.ParseTime(time, keepDate);
            return;
        }
        // A parsed time is a set time, as with the other Parse actions.
        now = false;
        LocalTime temp = LocalTime.parse(time, DateTimeFormatter.ISO_LOCAL_TIME);
        LocalDate date;
        if (keepDate) {
            date = zDateTime.toLocalDate();
        } else {
            date = LocalDate.now();
        }
        zDateTime = ZonedDateTime.of(date, temp, zoneId);
    }

    // compare functions
    public boolean IsBefore(quorum.Libraries.System.DateTime_ dateTime) {
        quorum.Libraries.System.DateTime temp = (quorum.Libraries.System.DateTime) dateTime;
        DateTime dt = temp.plugin_;
        if (ios != null)
            return ios.IsBefore(dt.ios);
        ZonedDateTime compared = dt.zDateTime;
        if (now && dt.now)
            return false;
        if (now)
            zDateTime = ZonedDateTime.now(zoneId);
        if (dt.now)
            compared = ZonedDateTime.now(zoneId);
        // compared, not dt.zDateTime: a clock-following DateTime is now.
        return zDateTime.isBefore(compared);
    }

    public boolean IsAfter(quorum.Libraries.System.DateTime_ dateTime) {
        quorum.Libraries.System.DateTime temp = (quorum.Libraries.System.DateTime) dateTime;
        DateTime dt = temp.plugin_;
        if (ios != null)
            return ios.IsAfter(dt.ios);
        ZonedDateTime compared = dt.zDateTime;
        if (now && dt.now)
            return false;
        if (now)
            zDateTime = ZonedDateTime.now(zoneId);
        if (dt.now)
            compared = ZonedDateTime.now(zoneId);
        return zDateTime.isAfter(compared);
    }

    // math functions
    public void AddYears(int years) {
        if (ios != null) {
            ios.AddYears(years);
            return;
        }
        now = false;
        zDateTime = zDateTime.plusYears(years);
    }

    public void AddMonths(int months) {
        if (ios != null) {
            ios.AddMonths(months);
            return;
        }
        now = false;
        zDateTime = zDateTime.plusMonths(months);
    }

    public void AddWeeks(int weeks) {
        if (ios != null) {
            ios.AddWeeks(weeks);
            return;
        }
        now = false;
        zDateTime = zDateTime.plusWeeks(weeks);
    }

    public void AddDays(int days) {
        if (ios != null) {
            ios.AddDays(days);
            return;
        }
        now = false;
        zDateTime = zDateTime.plusDays(days);
    }

    public void AddHours(int hours) {
        if (ios != null) {
            ios.AddHours(hours);
            return;
        }
        now = false;
        zDateTime = zDateTime.plusHours(hours);
    }

    public void AddMinutes(int minutes) {
        if (ios != null) {
            ios.AddMinutes(minutes);
            return;
        }
        now = false;
        zDateTime = zDateTime.plusMinutes(minutes);
    }

    public void AddSeconds(int seconds) {
        if (ios != null) {
            ios.AddSeconds(seconds);
            return;
        }
        now = false;
        zDateTime = zDateTime.plusSeconds(seconds);
    }

    public void SubtractYears(int years) {
        if (ios != null) {
            ios.SubtractYears(years);
            return;
        }
        now = false;
        zDateTime = zDateTime.minusYears(years);
    }

    public void SubtractMonths(int months) {
        if (ios != null) {
            ios.SubtractMonths(months);
            return;
        }
        now = false;
        zDateTime = zDateTime.minusMonths(months);
    }

    public void SubtractWeeks(int weeks) {
        if (ios != null) {
            ios.SubtractWeeks(weeks);
            return;
        }
        now = false;
        zDateTime = zDateTime.minusWeeks(weeks);
    }

    public void SubtractDays(int days) {
        if (ios != null) {
            ios.SubtractDays(days);
            return;
        }
        now = false;
        zDateTime = zDateTime.minusDays(days);
    }

    public void SubtractHours(int hours) {
        if (ios != null) {
            ios.SubtractHours(hours);
            return;
        }
        now = false;
        zDateTime = zDateTime.minusHours(hours);
    }

    public void SubtractMinutes(int minutes) {
        if (ios != null) {
            ios.SubtractMinutes(minutes);
            return;
        }
        now = false;
        zDateTime = zDateTime.minusMinutes(minutes);
    }

    public void SubtractSeconds(int seconds) {
        if (ios != null) {
            ios.SubtractSeconds(seconds);
            return;
        }
        now = false;
        zDateTime = zDateTime.minusSeconds(seconds);
    }
}
