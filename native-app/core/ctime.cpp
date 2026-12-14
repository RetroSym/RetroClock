// ctime: see ctime.h
#include "ctime.h"

namespace gl {

// ------------------------------------------------------------------ calendar
// Howard Hinnant's days_from_civil / civil_from_days
i64 daysFromCivil(int y, int m, int d)
{
    y -= m <= 2;
    i64 era = floorDiv(y, 400);
    int yoe = (int)(y - era * 400);
    int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void civilFromDays(i64 z, int& y, int& m, int& d)
{
    z += 719468;
    i64 era = floorDiv(z, 146097);
    int doe = (int)(z - era * 146097);
    int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    int mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    y = (int)(yoe + era * 400) + (m <= 2);
}

int weekdayOfDays(i64 z)
{
    // 1970-01-01 was a Thursday (3)
    i64 w = (z + 3) % 7;
    if (w < 0) w += 7;
    return (int)w;
}

int daysInMonth(int y, int m)
{
    static const int k[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m < 1 || m > 12) return 30;
    if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
    return k[m - 1];
}

void civilFromSecs(i64 secs, Civil& c)
{
    i64 days = floorDiv(secs, 86400);
    int rem = (int)(secs - days * 86400);
    civilFromDays(days, c.y, c.mo, c.d);
    c.h = rem / 3600;
    c.mi = rem / 60 % 60;
    c.s = rem % 60;
    c.wd = weekdayOfDays(days);
}

i64 secsFromCivil(int y, int mo, int d, int h, int mi, int s)
{
    return daysFromCivil(y, mo, d) * 86400 + h * 3600 + mi * 60 + s;
}

i64 nextOccurrence(i64 now, int hh, int mm, int days)
{
    i64 day = floorDiv(now, 86400);
    i64 at = (i64)hh * 3600 + mm * 60;
    for (int k = 0; k <= 7; k++)
    {
        i64 t = (day + k) * 86400 + at;
        if (t <= now) continue;
        if (days == 0 || (days & (1 << weekdayOfDays(day + k)))) return t;
    }
    return (day + 1) * 86400 + at;     // not reached for a valid mask
}

// ------------------------------------------------------------------ text
Text& Text::add(const char* s)
{
    while (s && *s && m_n < m_cap - 1) m_b[m_n++] = *s++;
    if (m_cap > 0) m_b[m_n] = 0;
    return *this;
}

Text& Text::add(char c)
{
    if (m_n < m_cap - 1) { m_b[m_n++] = c; m_b[m_n] = 0; }
    return *this;
}

Text& Text::num(i64 v, int width)
{
    char tmp[24];
    int n = 0;
    bool neg = v < 0;
    u64 u = neg ? (u64)(-v) : (u64)v;
    do { tmp[n++] = (char)('0' + u % 10); u /= 10; } while (u && n < 20);
    while (n < width && n < 20) tmp[n++] = '0';
    if (neg) add('-');
    while (n) add(tmp[--n]);
    return *this;
}

static const char* const kWdS[7] = { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" };
static const char* const kWdL[7] = { "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday", "Sunday" };
static const char* const kWdC[7] = { "M", "T", "W", "T", "F", "S", "S" };
static const char* const kMo[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };

const char* weekdayShort(int wd) { return kWdS[((wd % 7) + 7) % 7]; }
const char* weekdayLong(int wd) { return kWdL[((wd % 7) + 7) % 7]; }
const char* weekdayLetter(int wd) { return kWdC[((wd % 7) + 7) % 7]; }
const char* monthShort(int mo) { return (mo >= 1 && mo <= 12) ? kMo[mo - 1] : "?"; }

void fmtClock(int hh, int mm, bool h24, Text& digits, Text& ampm)
{
    digits.clear();
    ampm.clear();
    if (h24) { digits.num(hh, 2).add(':').num(mm, 2); return; }
    int h = hh % 12;
    if (h == 0) h = 12;
    digits.num(h).add(':').num(mm, 2);
    ampm.add(hh < 12 ? "am" : "pm");
}

void fmtClockLine(int hh, int mm, bool h24, Text& out)
{
    char a[16], b[8];
    Text d(a, sizeof(a)), p(b, sizeof(b));
    fmtClock(hh, mm, h24, d, p);
    out.add(d.str());
    if (p.len()) out.add(' ').add(p.str());
}

static const char* const kEnDash = "\xE2\x80\x93";

void fmtDays(int days, Text& out)
{
    days &= kEveryDay;
    if (days == kEveryDay) { out.add("Every day"); return; }
    if (days == kWeekdays) { out.add("Mon").add(kEnDash).add("Fri"); return; }
    if (days == 0) { out.add("Once"); return; }
    // a run of 3+ days in a row: "Mon–Thu"
    int first = -1, last = -1, n = 0;
    for (int i = 0; i < 7; i++) if (days & (1 << i)) { if (first < 0) first = i; last = i; n++; }
    if (n >= 3 && last - first + 1 == n) { out.add(kWdS[first]).add(kEnDash).add(kWdS[last]); return; }
    bool firstOut = true;
    for (int i = 0; i < 7; i++)
        if (days & (1 << i))
        {
            if (!firstOut) out.add(", ");
            out.add(kWdS[i]);
            firstOut = false;
        }
}

void fmtAlarmDays(int days, bool on, i64 now, int hh, int mm, Text& out)
{
    if (days & kEveryDay) { fmtDays(days, out); return; }
    if (!on) { out.add("Not scheduled"); return; }
    i64 t = nextOccurrence(now, hh, mm, 0);
    out.add(floorDiv(t, 86400) == floorDiv(now, 86400) ? "Today" : "Tomorrow");
}

static void unit(Text& out, i64 n, const char* one, const char* many)
{
    out.num(n).add(' ').add(n == 1 ? one : many);
}

void fmtUntil(i64 secs, Text& out)
{
    out.add("Alarm set for ");
    if (secs < 60) { out.add("less than 1 minute from now"); return; }
    i64 mins = (secs + 59) / 60;
    i64 d = mins / 1440, h = mins / 60 % 24, m = mins % 60;
    int parts = (d > 0) + (h > 0) + (m > 0), done = 0;
    if (d > 0) { unit(out, d, "day", "days"); done++; }
    if (h > 0) { out.add(done ? (done == parts - 1 ? " and " : ", ") : ""); unit(out, h, "hour", "hours"); done++; }
    if (m > 0) { out.add(done ? " and " : ""); unit(out, m, "minute", "minutes"); }
    out.add(" from now");
}

void fmtTimerName(i64 ms, Text& out)
{
    i64 s = ms / 1000;
    i64 h = s / 3600, m = s / 60 % 60, sec = s % 60;
    bool any = false;
    if (h) { out.num(h).add('h'); any = true; }
    if (m) { if (any) out.add(' '); out.num(m).add('m'); any = true; }
    if (sec || !any) { if (any) out.add(' '); out.num(sec).add('s'); }
    out.add(" timer");
}

void fmtTimer(i64 ms, Text& out)
{
    bool neg = ms < 0;
    // counting down shows whole seconds rounded up (0.2 s left reads 00:01); over time counts up
    i64 s = neg ? (-ms) / 1000 : (ms + 999) / 1000;
    if (neg && s == 0) neg = false;
    if (neg) out.add('-');
    i64 h = s / 3600, m = s / 60 % 60, sec = s % 60;
    if (h) out.num(h).add(':').num(m, 2).add(':').num(sec, 2);
    else out.num(m, 2).add(':').num(sec, 2);
}

void fmtStopwatch(i64 ms, Text& out)
{
    if (ms < 0) ms = 0;
    i64 cs = ms / 10;
    i64 h = cs / 360000, m = cs / 6000 % 60, s = cs / 100 % 60, c = cs % 100;
    if (h) out.num(h).add(':');
    out.num(m, 2).add(':').num(s, 2).add('.').num(c, 2);
}

void fmtDate(const Civil& c, Text& out)
{
    out.add(kWdS[c.wd]).add(", ").num(c.d).add(' ').add(monthShort(c.mo));
}

void fmtNextAlarm(i64 when, bool h24, Text& out)
{
    Civil c;
    civilFromSecs(when, c);
    out.add(kWdS[c.wd]).add(", ");
    fmtClockLine(c.h, c.mi, h24, out);
}

void fmtSleep(int minutes, Text& out)
{
    if (minutes < 0) minutes = 0;
    int h = minutes / 60, m = minutes % 60;
    if (h && !m) { unit(out, h, "hour", "hours"); return; }
    if (h) out.num(h).add(" hr ");
    out.num(m).add(" min");
}

static void hrMin(int mins, Text& out)
{
    int h = mins / 60, m = mins % 60;
    if (h) out.num(h).add(" hr");
    if (h && m) out.add(' ');
    if (m) out.num(m).add(" min");
}

void fmtOffset(int diffMin, int dayDiff, Text& out)
{
    out.add(dayDiff > 0 ? "Tomorrow" : (dayDiff < 0 ? "Yesterday" : "Today"));
    if (diffMin == 0) { out.add(", same time"); return; }
    out.add(", ");
    hrMin(diffMin < 0 ? -diffMin : diffMin, out);
    out.add(diffMin > 0 ? " ahead" : " behind");
}

void fmtIn(i64 secs, Text& out)
{
    if (secs < 60) { out.add("now"); return; }
    out.add("in ");
    hrMin((int)((secs + 59) / 60), out);
}

// ------------------------------------------------------------------ keypad
void TimerEntry::push(int digit)
{
    if (digit < 0 || digit > 9 || m_n >= 6) return;
    if (m_n == 0 && digit == 0) return;
    m_d[m_n++] = (char)digit;
}

void TimerEntry::push00()
{
    if (!m_n) return;             // nothing typed: no leading zeros
    push(0);
    push(0);
}

void TimerEntry::pop()
{
    if (m_n) m_n--;
}

int TimerEntry::field(int f) const
{
    // digits fill from the right: ss gets the last two typed
    int v = 0;
    for (int k = 0; k < 2; k++)
    {
        int pos = m_n - 1 - ((2 - f) * 2 + (1 - k));   // index of the digit (tens k=0, ones k=1)
        int d = pos >= 0 ? m_d[pos] : 0;
        v = v * 10 + d;
    }
    return v;
}

void TimerEntry::set(i64 secs)
{
    if (secs < 0) secs = 0;
    if (secs > 99 * 3600 + 59 * 60 + 59) secs = 99 * 3600 + 59 * 60 + 59;
    int h = (int)(secs / 3600), m = (int)(secs / 60 % 60), s = (int)(secs % 60);
    char all[6] = { (char)(h / 10), (char)(h % 10), (char)(m / 10), (char)(m % 10), (char)(s / 10), (char)(s % 10) };
    int i = 0;
    while (i < 6 && all[i] == 0) i++;
    m_n = 0;
    for (; i < 6; i++) m_d[m_n++] = all[i];
}

} // namespace gl
