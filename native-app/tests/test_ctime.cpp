// tests for core/ctime: calendar maths, next alarm times and every text the app shows.
#include "check.h"
#include "../core/ctime.h"
using namespace gl;

#define T(expr, want) do { char b_[128]; Text t_(b_, sizeof(b_)); expr; CHECK_STR(t_.str(), want); } while (0)

static i64 at(int y, int mo, int d, int h, int mi) { return secsFromCivil(y, mo, d, h, mi, 0); }

int main()
{
    // ---- calendar
    CHECK_INT(daysFromCivil(1970, 1, 1), 0);
    CHECK_INT(daysFromCivil(2000, 3, 1), 11017);
    CHECK_INT(weekdayOfDays(0), 3);                         // 1970-01-01 was a Thursday
    CHECK_INT(weekdayOfDays(daysFromCivil(2026, 12, 15)), 1); // Tuesday, as in the screenshot
    CHECK_INT(weekdayOfDays(daysFromCivil(1969, 12, 31)), 2);
    CHECK_INT(daysInMonth(2024, 2), 29);
    CHECK_INT(daysInMonth(2026, 2), 28);
    CHECK_INT(daysInMonth(2100, 2), 28);
    CHECK_INT(daysInMonth(2000, 2), 29);
    for (i64 z = -800000; z < 800000; z += 37)
    {
        int y, m, d;
        civilFromDays(z, y, m, d);
        if (daysFromCivil(y, m, d) != z) { CHECK(false); break; }
    }
    Civil c;
    civilFromSecs(at(2026, 12, 15, 0, 27) + 5, c);
    CHECK_INT(c.y, 2026); CHECK_INT(c.mo, 12); CHECK_INT(c.d, 15);
    CHECK_INT(c.h, 0); CHECK_INT(c.mi, 27); CHECK_INT(c.s, 5); CHECK_INT(c.wd, 1);
    civilFromSecs(-1, c);
    CHECK_INT(c.y, 1969); CHECK_INT(c.h, 23); CHECK_INT(c.s, 59);
    CHECK_INT(floorDiv(-1, 60), -1);
    CHECK_INT(floorDiv(59, 60), 0);

    // ---- next occurrence; 2026-12-15 is a Tuesday
    i64 now = at(2026, 12, 15, 0, 27);
    CHECK_INT(nextOccurrence(now, 6, 0, 0), at(2026, 12, 15, 6, 0));
    CHECK_INT(nextOccurrence(now, 0, 27, 0), at(2026, 12, 16, 0, 27));   // strictly after
    CHECK_INT(nextOccurrence(now, 0, 10, 0), at(2026, 12, 16, 0, 10));
    CHECK_INT(nextOccurrence(now, 6, 0, kEveryDay), at(2026, 12, 15, 6, 0));
    CHECK_INT(nextOccurrence(now, 9, 0, kWeekend), at(2026, 12, 19, 9, 0));
    CHECK_INT(nextOccurrence(now, 8, 30, kWeekdays), at(2026, 12, 15, 8, 30));
    CHECK_INT(nextOccurrence(at(2026, 12, 18, 9, 0), 8, 30, kWeekdays), at(2026, 12, 21, 8, 30));
    CHECK_INT(nextOccurrence(at(2026, 12, 15, 7, 0), 6, 0, kTue), at(2026, 12, 22, 6, 0));

    // ---- clock texts
    { char a[16], b[8]; Text d(a, 16), p(b, 8);
      fmtClock(0, 27, false, d, p); CHECK_STR(d.str(), "12:27"); CHECK_STR(p.str(), "am");
      fmtClock(12, 5, false, d, p); CHECK_STR(d.str(), "12:05"); CHECK_STR(p.str(), "pm");
      fmtClock(16, 0, false, d, p); CHECK_STR(d.str(), "4:00"); CHECK_STR(p.str(), "pm");
      fmtClock(6, 0, true, d, p); CHECK_STR(d.str(), "06:00"); CHECK_STR(p.str(), ""); }
    T(fmtClockLine(6, 0, false, t_), "6:00 am");
    T(fmtClockLine(23, 59, true, t_), "23:59");

    T(fmtDays(kEveryDay, t_), "Every day");
    T(fmtDays(kWeekdays, t_), "Mon\xE2\x80\x93" "Fri");
    T(fmtDays(kWeekend, t_), "Sat, Sun");
    T(fmtDays(kMon | kWed | kFri, t_), "Mon, Wed, Fri");
    T(fmtDays(kMon | kTue | kWed | kThu, t_), "Mon\xE2\x80\x93" "Thu");
    T(fmtDays(kSun, t_), "Sun");
    T(fmtDays(0, t_), "Once");
    T(fmtAlarmDays(0, false, now, 16, 0, t_), "Not scheduled");
    T(fmtAlarmDays(0, true, now, 16, 0, t_), "Today");
    T(fmtAlarmDays(0, true, now, 0, 10, t_), "Tomorrow");
    T(fmtAlarmDays(kWeekend, true, now, 9, 0, t_), "Sat, Sun");

    T(fmtUntil(7 * 3600 + 32 * 60, t_), "Alarm set for 7 hours and 32 minutes from now");
    T(fmtUntil(7 * 3600 + 31 * 60 + 1, t_), "Alarm set for 7 hours and 32 minutes from now");
    T(fmtUntil(3600, t_), "Alarm set for 1 hour from now");
    T(fmtUntil(61, t_), "Alarm set for 2 minutes from now");
    T(fmtUntil(60, t_), "Alarm set for 1 minute from now");
    T(fmtUntil(30, t_), "Alarm set for less than 1 minute from now");
    T(fmtUntil(2 * 86400 + 3 * 3600 + 60, t_), "Alarm set for 2 days, 3 hours and 1 minute from now");
    T(fmtUntil(86400 + 5 * 60, t_), "Alarm set for 1 day and 5 minutes from now");

    T(fmtTimerName(45000, t_), "45s timer");
    T(fmtTimerName(120000, t_), "2m timer");
    T(fmtTimerName(5400000, t_), "1h 30m timer");
    T(fmtTimerName(3600000 + 5000, t_), "1h 5s timer");
    T(fmtTimer(45000, t_), "00:45");
    T(fmtTimer(44001, t_), "00:45");
    T(fmtTimer(200, t_), "00:01");
    T(fmtTimer(0, t_), "00:00");
    T(fmtTimer(-400, t_), "00:00");
    T(fmtTimer(-5000, t_), "-00:05");
    T(fmtTimer(3600000, t_), "1:00:00");
    T(fmtTimer(30 * 60000, t_), "30:00");
    T(fmtStopwatch(0, t_), "00:00.00");
    T(fmtStopwatch(4090, t_), "00:04.09");
    T(fmtStopwatch(4099, t_), "00:04.09");
    T(fmtStopwatch(3725120, t_), "1:02:05.12");

    civilFromSecs(now, c);
    T(fmtDate(c, t_), "Tue, 15 Dec");
    T(fmtNextAlarm(at(2026, 12, 15, 6, 0), false, t_), "Tue, 6:00 am");
    T(fmtSleep(420, t_), "7 hours");
    T(fmtSleep(60, t_), "1 hour");
    T(fmtSleep(450, t_), "7 hr 30 min");
    T(fmtSleep(45, t_), "45 min");
    T(fmtOffset(270, 0, t_), "Today, 4 hr 30 min ahead");
    T(fmtOffset(300, 1, t_), "Tomorrow, 5 hr ahead");
    T(fmtOffset(-30, -1, t_), "Yesterday, 30 min behind");
    T(fmtOffset(0, 0, t_), "Today, same time");
    T(fmtIn(2 * 3600 + 33 * 60, t_), "in 2 hr 33 min");
    T(fmtIn(45 * 60, t_), "in 45 min");
    T(fmtIn(10, t_), "now");

    // ---- small buffer never overflows and stays terminated
    { char b[6]; Text t(b, sizeof(b)); t.add("abcdefgh"); CHECK_STR(t.str(), "abcde"); CHECK_INT(t.len(), 5);
      t.add('x'); CHECK_STR(t.str(), "abcde"); }
    T(t_.num(-42), "-42");
    T(t_.num(7, 3), "007");

    // ---- timer keypad
    TimerEntry e;
    e.push(0); CHECK_INT(e.count(), 0);           // no leading zero
    e.push00(); CHECK_INT(e.count(), 0);
    e.push(4); e.push(5);
    CHECK_INT(e.seconds(), 45); CHECK_INT(e.ss(), 45); CHECK_INT(e.mm(), 0);
    e.push(0); e.push(0);
    CHECK_INT(e.hh(), 0); CHECK_INT(e.mm(), 45); CHECK_INT(e.ss(), 0);
    e.push00();
    CHECK_INT(e.hh(), 45); CHECK_INT(e.count(), 6);
    e.push(9); CHECK_INT(e.hh(), 45);             // full
    e.pop(); CHECK_INT(e.hh(), 4); CHECK_INT(e.mm(), 50); CHECK_INT(e.ss(), 0);
    e.clear(); e.push(9); e.push(0);
    CHECK_INT(e.seconds(), 90);                   // 90 typed seconds still count
    e.set(300); CHECK_INT(e.count(), 3); CHECK_INT(e.mm(), 5); CHECK_INT(e.ss(), 0);
    e.set(3600 * 2 + 1); CHECK_INT(e.hh(), 2); CHECK_INT(e.ss(), 1);
    e.set(0); CHECK_INT(e.count(), 0);
    e.set(1000000); CHECK_INT(e.hh(), 99); CHECK_INT(e.mm(), 59); CHECK_INT(e.ss(), 59);

    TEST_DONE("ctime");
}
