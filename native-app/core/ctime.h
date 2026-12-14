// ctime: calendar maths and the clock app's time texts. Portable C++98 (host tests and
// the S60 3.2 GCCE), no Symbian types, no libc printf. Times are plain seconds since
// 1970-01-01 00:00 on a wall clock (local or UTC, the caller knows which); texts are UTF-8.
#ifndef GL_CTIME_H
#define GL_CTIME_H
#include "gtypes.h"

namespace gl {

// ---- days of the week: bit 0 Monday ... bit 6 Sunday
enum
{
    kMon = 1, kTue = 2, kWed = 4, kThu = 8, kFri = 16, kSat = 32, kSun = 64,
    kWeekdays = 0x1F, kWeekend = 0x60, kEveryDay = 0x7F
};

// ---- civil calendar (proleptic Gregorian)
i64 daysFromCivil(int y, int m, int d);               // days since 1970-01-01
void civilFromDays(i64 z, int& y, int& m, int& d);
int weekdayOfDays(i64 z);                              // 0 Monday .. 6 Sunday
int daysInMonth(int y, int m);
struct Civil { int y, mo, d, h, mi, s, wd; };          // wd 0 Monday
void civilFromSecs(i64 secs, Civil& c);
i64 secsFromCivil(int y, int mo, int d, int h, int mi, int s);
inline i64 floorDiv(i64 a, i64 b) { i64 q = a / b; if ((a % b != 0) && ((a < 0) != (b < 0))) q--; return q; }

// next time strictly after now (wall seconds) when an alarm at hh:mm on days rings;
// days 0 = once: today if still ahead, else tomorrow
i64 nextOccurrence(i64 now, int hh, int mm, int days);

// ---- small text buffer (UTF-8, always 0-terminated, cut when full)
class Text
{
public:
    Text(char* aBuf, int aCap) : m_b(aBuf), m_cap(aCap), m_n(0) { if (m_cap > 0) m_b[0] = 0; }
    Text& add(const char* s);
    Text& add(char c);
    Text& num(i64 v, int width = 0);          // zero padded to width
    const char* str() const { return m_b; }
    int len() const { return m_n; }
    void clear() { m_n = 0; if (m_cap > 0) m_b[0] = 0; }
private:
    char* m_b;
    int m_cap, m_n;
};

const char* weekdayShort(int wd);      // "Mon"
const char* weekdayLong(int wd);       // "Monday"
const char* weekdayLetter(int wd);     // "M"
const char* monthShort(int mo);        // 1 -> "Jan"

// "6:00" + "am" (12 h) or "06:00" + "" (24 h); hh 0..23
void fmtClock(int hh, int mm, bool h24, Text& digits, Text& ampm);
// "6:00 am" / "06:00"
void fmtClockLine(int hh, int mm, bool h24, Text& out);
// days of a repeating alarm: "Every day", "Mon–Fri", "Sat, Sun", "Mon, Wed, Fri"
void fmtDays(int days, Text& out);
// what an alarm card says over the time: the days, or for a one-time alarm
// "Today" / "Tomorrow" when on and "Not scheduled" when off
void fmtAlarmDays(int days, bool on, i64 now, int hh, int mm, Text& out);
// "Alarm set for 7 hours and 32 minutes from now"
void fmtUntil(i64 secs, Text& out);
// "45s timer", "2m timer", "1h 30m timer"
void fmtTimerName(i64 ms, Text& out);
// timer face: whole seconds rounded up, "00:45", "12:00", "1:00:00", "-00:05" when over
void fmtTimer(i64 ms, Text& out);
// stopwatch: "00:05.12", "1:02:05.12" (hundredths cut, not rounded)
void fmtStopwatch(i64 ms, Text& out);
// "Tue, 15 Dec"
void fmtDate(const Civil& c, Text& out);
// next alarm line: "Tue, 6:00 am"
void fmtNextAlarm(i64 when, bool h24, Text& out);
// sleep length: "7 hours", "7 hr 30 min", "45 min"
void fmtSleep(int minutes, Text& out);
// world clock row: "Today, 4 hr 30 min ahead", "Tomorrow, 5 hr ahead", "Yesterday, 30 min behind",
// "Same time"; diff = city wall time - local wall time (minutes), dayDiff -1/0/+1
void fmtOffset(int diffMin, int dayDiff, Text& out);
// "in 2 hr 33 min", "in 45 min", "now"
void fmtIn(i64 secs, Text& out);

// ---- timer keypad: up to 6 digits typed right to left into HH MM SS
class TimerEntry
{
public:
    TimerEntry() : m_n(0) {}
    void push(int digit);           // 0..9; ignored when full or a leading zero
    void push00();
    void pop();
    void clear() { m_n = 0; }
    int count() const { return m_n; }
    int hh() const { return field(0); }
    int mm() const { return field(1); }
    int ss() const { return field(2); }
    // total seconds; 90 seconds typed as 00:00:90 counts 1 min 30 s (as typed fields)
    i64 seconds() const { return (i64)hh() * 3600 + mm() * 60 + ss(); }
    void set(i64 secs);             // e.g. a chip: 5 min -> "500"
private:
    int field(int f) const;
    char m_d[6];
    int m_n;
};

} // namespace gl
#endif
