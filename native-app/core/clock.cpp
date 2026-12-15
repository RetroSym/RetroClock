// clock: see clock.h
#include "clock.h"
#include "ctime.h"
#include "zones.h"

namespace gl {

// ------------------------------------------------------------------ alarms
int planAlarm(const Alarm& a, i64 nowLocal, SrvEntry* out)
{
    if (!a.on) return 0;
    int days = a.days & kEveryDay;
    if (days == 0 || days == kEveryDay)
    {
        out[0].repeat = days ? kRepeatDaily : kRepeatOnce;
        out[0].dueLocal = nextOccurrence(nowLocal, a.hh, a.mm, days);
        return 1;
    }
    int n = 0;
    for (int wd = 0; wd < 7; wd++)
        if (days & (1 << wd))
        {
            out[n].repeat = kRepeatWeekly;
            out[n].dueLocal = nextOccurrence(nowLocal, a.hh, a.mm, 1 << wd);
            n++;
        }
    return n;
}

bool reconcileAlarm(Alarm& a, SrvExists exists, void* ctx)
{
    if (!a.on) return false;
    bool lost = a.srvCount == 0;
    for (int i = 0; i < a.srvCount && !lost; i++)
        if (!exists(ctx, a.srv[i])) lost = true;
    if (!lost) return false;
    a.on = false;
    return true;
}

// ------------------------------------------------------------------ timers
i64 timerLeft(const Timer& t, i64 nowUtc)
{
    return t.state == kTimerRunning ? t.endUtc - nowUtc : t.leftMs;
}

bool timerRinging(const Timer& t, i64 nowUtc)
{
    return t.state == kTimerRunning && nowUtc >= t.endUtc;
}

void timerStart(Timer& t, i64 nowUtc)
{
    if (t.state == kTimerRunning) return;
    if (t.leftMs <= 0) t.leftMs = t.totalMs;
    t.endUtc = nowUtc + t.leftMs;
    t.state = kTimerRunning;
}

void timerPause(Timer& t, i64 nowUtc)
{
    if (t.state != kTimerRunning) return;
    t.leftMs = t.endUtc - nowUtc;
    t.state = kTimerPaused;
    if (t.leftMs <= 0) { t.leftMs = t.totalMs; t.state = kTimerReady; }   // stopping a ringing timer
}

void timerReset(Timer& t)
{
    t.state = kTimerReady;
    t.leftMs = t.totalMs;
    t.endUtc = 0;
}

void timerAddMinute(Timer& t, i64 nowUtc)
{
    if (timerRinging(t, nowUtc))
    {
        t.totalMs = 60000;
        t.endUtc = nowUtc + 60000;
        return;
    }
    t.totalMs += 60000;
    if (t.state == kTimerRunning) t.endUtc += 60000;
    else t.leftMs += 60000;
}

i64 timerBackupDue(const Timer& t)
{
    i64 s = floorDiv(t.endUtc + 1000 + 999, 1000);   // at least one second after the end
    return floorDiv(s + 59, 60) * 60;
}

i64 timerWakeDue(const Timer& t, i64 nowUtc)
{
    i64 s = floorDiv(floorDiv(t.endUtc, 1000) - 2, 60) * 60;
    if (s * 1000 < nowUtc + 1000) return 0;
    return s;
}

float timerProgress(const Timer& t, i64 nowUtc)
{
    if (t.totalMs <= 0) return 0;
    i64 left = timerLeft(t, nowUtc);
    if (left <= 0) return 0;
    if (left >= t.totalMs) return 1;
    return (float)left / (float)t.totalMs;
}

// ------------------------------------------------------------------ stopwatch
i64 swElapsed(const Stopwatch& s, i64 nowUtc)
{
    i64 run = s.running ? nowUtc - s.startUtc : 0;
    if (run < 0) run = 0;
    return s.accMs + run;
}

void swStart(Stopwatch& s, i64 nowUtc)
{
    if (s.running) return;
    s.startUtc = nowUtc;
    s.running = true;
}

void swStop(Stopwatch& s, i64 nowUtc)
{
    if (!s.running) return;
    s.accMs = swElapsed(s, nowUtc);
    s.running = false;
}

void swReset(Stopwatch& s)
{
    s.running = false;
    s.accMs = 0;
    s.startUtc = 0;
    s.laps = 0;
}

bool swLap(Stopwatch& s, i64 nowUtc)
{
    if (s.laps >= kMaxLaps) return false;
    s.lapTotal[s.laps++] = swElapsed(s, nowUtc);
    return true;
}

i64 swLapTime(const Stopwatch& s, int i)
{
    if (i < 0 || i >= s.laps) return 0;
    return s.lapTotal[i] - (i ? s.lapTotal[i - 1] : 0);
}

// ------------------------------------------------------------------ bedtime
int sleepMinutes(int bedH, int bedM, int wakeH, int wakeM)
{
    int d = (wakeH * 60 + wakeM) - (bedH * 60 + bedM);
    d %= 1440;
    if (d <= 0) d += 1440;
    return d;
}

static void minusMinutes(int& hh, int& mm, int& days, int before)
{
    int t = hh * 60 + mm - before;
    if (t < 0)
    {
        t += 1440;
        // each chosen day moves to the day before
        int nd = 0;
        for (int wd = 0; wd < 7; wd++)
            if (days & (1 << wd)) nd |= 1 << ((wd + 6) % 7);
        days = nd;
    }
    hh = t / 60;
    mm = t % 60;
}

int planBedtime(const Bedtime& b, i64 nowLocal, SrvEntry* out)
{
    if (!b.reminder || !(b.days & kEveryDay)) return 0;
    Alarm a;
    memset(&a, 0, sizeof(a));
    a.on = true;
    a.hh = b.hh;
    a.mm = b.mm;
    a.days = b.days & kEveryDay;
    minusMinutes(a.hh, a.mm, a.days, b.beforeMin);
    return planAlarm(a, nowLocal, out);
}

i64 nextBedtime(const Bedtime& b, i64 nowLocal)
{
    if (!(b.days & kEveryDay)) return 0;
    return nextOccurrence(nowLocal, b.hh, b.mm, b.days & kEveryDay);
}

// ------------------------------------------------------------------ state
static void copyLabel(char* dst, const char* src, int cap = kLabelCap)
{
    int n = 0;
    while (src && src[n] && n < cap - 1) { dst[n] = src[n]; n++; }
    // do not cut a UTF-8 sequence in half
    while (n > 0 && (dst[n - 1] & 0xC0) == 0x80) n--;
    if (n > 0 && (dst[n - 1] & 0xC0) == 0xC0) n--;
    dst[n] = 0;
}

void alarmDefaults(Alarm& a)
{
    a.tone[0] = 0;
    a.volume = 7;
    a.rising = true;
    a.vibrate = true;
}

i64 alarmNextDue(const Alarm& a, i64 nowLocal)
{
    if (!a.on) return 0;
    return nextOccurrence(nowLocal, a.hh, a.mm, a.days & kEveryDay);
}

int ringVolume(int aVolume, bool aRising, i64 aMsRinging, int aMax)
{
    if (aVolume < 1) aVolume = 1;
    if (aVolume > 10) aVolume = 10;
    int full = (int)((i64)aMax * aVolume / 10);
    if (full < 1) full = aMax > 0 ? 1 : 0;
    if (!aRising) return full;
    const i64 kRise = 30000;
    if (aMsRinging < 0) aMsRinging = 0;
    if (aMsRinging >= kRise) return full;
    int low = full / 10;
    if (low < 1) low = full > 0 ? 1 : 0;
    return low + (int)((i64)(full - low) * aMsRinging / kRise);
}

void clockInit(ClockState& s)
{
    memset(&s, 0, sizeof(s));
    s.nextId = 1;
    s.vibrate = true;
    s.snoozeMin = 10;
    s.silenceMin = 10;
    s.backup = true;
    s.version = 2;
    Alarm* w = addAlarm(s, 6, 0);
    w->days = kEveryDay;
    w->wake = true;
    s.bed.hh = 23;
    s.bed.mm = 0;
    s.bed.days = kEveryDay;
    s.bed.beforeMin = 0;
}

Alarm* addAlarm(ClockState& s, int hh, int mm)
{
    if (s.alarmCount >= kMaxAlarms) return 0;
    Alarm& a = s.alarms[s.alarmCount++];
    memset(&a, 0, sizeof(a));
    a.id = s.nextId++;
    a.hh = hh;
    a.mm = mm;
    alarmDefaults(a);
    return &a;
}

void removeAlarm(ClockState& s, int id)
{
    for (int i = 0; i < s.alarmCount; i++)
        if (s.alarms[i].id == id)
        {
            memmove(&s.alarms[i], &s.alarms[i + 1], sizeof(Alarm) * (s.alarmCount - i - 1));
            s.alarmCount--;
            return;
        }
}

Alarm* findAlarm(ClockState& s, int id)
{
    for (int i = 0; i < s.alarmCount; i++) if (s.alarms[i].id == id) return &s.alarms[i];
    return 0;
}

Alarm* wakeAlarm(ClockState& s)
{
    for (int i = 0; i < s.alarmCount; i++) if (s.alarms[i].wake) return &s.alarms[i];
    return 0;
}

int otherAlarms(const ClockState& s, int* idx)
{
    int n = 0;
    for (int i = 0; i < s.alarmCount; i++)
    {
        if (s.alarms[i].wake) continue;
        // insertion sort by time of day, then id
        const Alarm& a = s.alarms[i];
        int key = a.hh * 60 + a.mm;
        int j = n;
        while (j > 0)
        {
            const Alarm& b = s.alarms[idx[j - 1]];
            int kb = b.hh * 60 + b.mm;
            if (kb < key || (kb == key && b.id < a.id)) break;
            idx[j] = idx[j - 1];
            j--;
        }
        idx[j] = i;
        n++;
    }
    return n;
}

i64 nextAlarm(const ClockState& s, i64 nowLocal, int* idx)
{
    i64 best = 0;
    if (idx) *idx = -1;
    for (int i = 0; i < s.alarmCount; i++)
    {
        const Alarm& a = s.alarms[i];
        if (!a.on) continue;
        i64 t = nextOccurrence(nowLocal, a.hh, a.mm, a.days & kEveryDay);
        if (!best || t < best) { best = t; if (idx) *idx = i; }
    }
    return best;
}

Timer* addTimer(ClockState& s, i64 ms)
{
    if (s.timerCount >= kMaxTimers || ms <= 0) return 0;
    Timer& t = s.timers[s.timerCount++];
    memset(&t, 0, sizeof(t));
    t.id = s.nextId++;
    t.totalMs = ms;
    t.leftMs = ms;
    t.state = kTimerReady;
    return &t;
}

void removeTimer(ClockState& s, int id)
{
    for (int i = 0; i < s.timerCount; i++)
        if (s.timers[i].id == id)
        {
            memmove(&s.timers[i], &s.timers[i + 1], sizeof(Timer) * (s.timerCount - i - 1));
            s.timerCount--;
            return;
        }
}

Timer* findTimer(ClockState& s, int id)
{
    for (int i = 0; i < s.timerCount; i++) if (s.timers[i].id == id) return &s.timers[i];
    return 0;
}

bool addCity(ClockState& s, int city)
{
    for (int i = 0; i < s.cityCount; i++) if (s.cities[i] == city) return true;
    if (s.cityCount >= kMaxCities) return false;
    s.cities[s.cityCount++] = city;
    return true;
}

void removeCity(ClockState& s, int city)
{
    for (int i = 0; i < s.cityCount; i++)
        if (s.cities[i] == city)
        {
            memmove(&s.cities[i], &s.cities[i + 1], sizeof(int) * (s.cityCount - i - 1));
            s.cityCount--;
            return;
        }
}

// ------------------------------------------------------------------ save file
// v=1
// h24=0|1  vib=0|1   tab=N
// alarm=id,hh,mm,days,on,wake,srv;srv;...,label        (label is the rest of the line)
// timer=id,totalMs,state,leftMs,endUtc,srv,label
// sw=running,startUtc,accMs        lap=totalMs (in order)
// city=Name, Region
// bed=hh,mm,days,reminder,beforeMin,srv;srv;...
// v=2: ring=snoozeMin,silenceMin,backup
//      asnd=id,volume,rising,vibrate,snoozeUntil,srvMain,srvBackup,srvSnooze,srvSnoozeBackup,tone
//      (after its alarm= line; alarm= srv ids are 0.1.x entries still to delete)
//      tbk=timerId,srvBackup
// Labels have line breaks turned into spaces.

namespace {

class Out
{
public:
    Out(char* b, int cap) : m_b(b), m_cap(cap), m_n(0), m_full(false) {}
    Out& s(const char* p) { while (p && *p) c(*p++); return *this; }
    Out& c(char ch) { if (m_n < m_cap - 1) m_b[m_n++] = ch; else m_full = true; return *this; }
    Out& n(i64 v)
    {
        char t[24];
        int k = 0;
        u64 u = v < 0 ? (u64)(-(v + 1)) + 1 : (u64)v;
        do { t[k++] = (char)('0' + (int)(u % 10)); u /= 10; } while (u);
        if (v < 0) c('-');
        while (k) c(t[--k]);
        return *this;
    }
    Out& label(const char* p)
    {
        for (; p && *p; p++) c(*p == '\n' || *p == '\r' ? ' ' : *p);
        return *this;
    }
    int end() { if (m_cap > 0) m_b[m_n] = 0; return m_full ? -1 : m_n; }
private:
    char* m_b;
    int m_cap, m_n;
    bool m_full;
};

// reads comma separated fields of one line
class Fields
{
public:
    Fields(const char* p, const char* e) : m_p(p), m_e(e) {}
    i64 num()
    {
        bool neg = false;
        i64 v = 0;
        if (m_p < m_e && *m_p == '-') { neg = true; m_p++; }
        while (m_p < m_e && *m_p >= '0' && *m_p <= '9') { v = v * 10 + (*m_p - '0'); m_p++; }
        skip();
        return neg ? -v : v;
    }
    // ids separated by ';', up to max
    int ids(i32* out, int max)
    {
        int n = 0;
        while (m_p < m_e && *m_p != ',')
        {
            i64 v = 0;
            while (m_p < m_e && *m_p >= '0' && *m_p <= '9') { v = v * 10 + (*m_p - '0'); m_p++; }
            if (v && n < max) out[n++] = (i32)v;
            if (m_p < m_e && *m_p == ';') m_p++;
            else if (m_p < m_e && *m_p != ',') m_p++;   // junk
        }
        skip();
        return n;
    }
    void rest(char* out, int cap)
    {
        int n = 0;
        while (m_p < m_e && n < cap - 1) out[n++] = *m_p++;
        out[n] = 0;
        copyLabel(out, out, cap);
    }
private:
    void skip() { while (m_p < m_e && *m_p != ',') m_p++; if (m_p < m_e) m_p++; }
    const char* m_p;
    const char* m_e;
};

void ids(Out& o, const i32* v, int n)
{
    for (int i = 0; i < n; i++) { if (i) o.c(';'); o.n(v[i]); }
}

bool key(const char* p, const char* e, const char* k, const char*& val)
{
    int n = (int)strlen(k);
    if (e - p < n + 1 || memcmp(p, k, n) != 0 || p[n] != '=') return false;
    val = p + n + 1;
    return true;
}

} // namespace

int saveState(const ClockState& s, char* buf, int cap)
{
    Out o(buf, cap);
    o.s("v=2\n");
    o.s("ring=").n(s.snoozeMin).c(',').n(s.silenceMin).c(',').n(s.backup ? 1 : 0).c('\n');
    o.s("h24=").n(s.h24 ? 1 : 0).c('\n');
    o.s("vib=").n(s.vibrate ? 1 : 0).c('\n');
    o.s("tab=").n(s.tab).c('\n');
    for (int i = 0; i < s.alarmCount; i++)
    {
        const Alarm& a = s.alarms[i];
        o.s("alarm=").n(a.id).c(',').n(a.hh).c(',').n(a.mm).c(',').n(a.days).c(',')
            .n(a.on ? 1 : 0).c(',').n(a.wake ? 1 : 0).c(',');
        ids(o, a.srv, a.srvCount);
        o.c(',').label(a.label).c('\n');
        o.s("asnd=").n(a.id).c(',').n(a.volume).c(',').n(a.rising ? 1 : 0).c(',')
            .n(a.vibrate ? 1 : 0).c(',').n(a.snoozeUntil).c(',').n(a.srvMain).c(',')
            .n(a.srvBackup).c(',').n(a.srvSnooze).c(',').n(a.srvSnoozeBackup).c(',')
            .label(a.tone).c('\n');
    }
    for (int i = 0; i < s.timerCount; i++)
    {
        const Timer& t = s.timers[i];
        o.s("timer=").n(t.id).c(',').n(t.totalMs).c(',').n(t.state).c(',').n(t.leftMs).c(',')
            .n(t.endUtc).c(',').n(t.srv).c(',').label(t.label).c('\n');
        if (t.srvBackup) o.s("tbk=").n(t.id).c(',').n(t.srvBackup).c('\n');
    }
    o.s("sw=").n(s.sw.running ? 1 : 0).c(',').n(s.sw.startUtc).c(',').n(s.sw.accMs).c('\n');
    for (int i = 0; i < s.sw.laps; i++) o.s("lap=").n(s.sw.lapTotal[i]).c('\n');
    for (int i = 0; i < s.cityCount; i++)
    {
        char b[96];
        cityLabel(s.cities[i], b, sizeof(b));
        o.s("city=").s(b).c('\n');
    }
    o.s("bed=").n(s.bed.hh).c(',').n(s.bed.mm).c(',').n(s.bed.days).c(',')
        .n(s.bed.reminder ? 1 : 0).c(',').n(s.bed.beforeMin).c(',');
    ids(o, s.bed.srv, s.bed.srvCount);
    o.c('\n');
    return o.end();
}

static int clampi(i64 v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : (int)v); }

void loadState(ClockState& s, const char* text, int len)
{
    bool sawAlarm = false;
    const char* p = text;
    const char* end = text + len;
    while (p < end)
    {
        const char* e = p;
        while (e < end && *e != '\n') e++;
        const char* le = e;
        if (le > p && le[-1] == '\r') le--;
        const char* v;
        if (key(p, le, "v", v)) { Fields f(v, le); s.version = (int)f.num(); }
        else if (key(p, le, "h24", v)) { Fields f(v, le); s.h24 = f.num() != 0; }
        else if (key(p, le, "ring", v))
        {
            Fields f(v, le);
            s.snoozeMin = clampi(f.num(), 1, 60);
            s.silenceMin = clampi(f.num(), 1, 60);
            s.backup = f.num() != 0;
        }
        else if (key(p, le, "asnd", v))
        {
            Fields f(v, le);
            Alarm* a = findAlarm(s, (int)f.num());
            if (a)
            {
                a->volume = clampi(f.num(), 1, 10);
                a->rising = f.num() != 0;
                a->vibrate = f.num() != 0;
                a->snoozeUntil = f.num();
                a->srvMain = (i32)f.num();
                a->srvBackup = (i32)f.num();
                a->srvSnooze = (i32)f.num();
                a->srvSnoozeBackup = (i32)f.num();
                f.rest(a->tone, kToneCap);
            }
        }
        else if (key(p, le, "tbk", v))
        {
            Fields f(v, le);
            Timer* t = findTimer(s, (int)f.num());
            if (t) t->srvBackup = (i32)f.num();
        }
        else if (key(p, le, "vib", v)) { Fields f(v, le); s.vibrate = f.num() != 0; }
        else if (key(p, le, "tab", v)) { Fields f(v, le); s.tab = clampi(f.num(), 0, 4); }
        else if (key(p, le, "alarm", v))
        {
            if (!sawAlarm) { s.alarmCount = 0; sawAlarm = true; }   // the file's list replaces the default
            if (s.alarmCount < kMaxAlarms)
            {
                Alarm& a = s.alarms[s.alarmCount];
                memset(&a, 0, sizeof(a));
                Fields f(v, le);
                a.id = (int)f.num();
                a.hh = clampi(f.num(), 0, 23);
                a.mm = clampi(f.num(), 0, 59);
                a.days = (int)f.num() & kEveryDay;
                a.on = f.num() != 0;
                a.wake = f.num() != 0;
                a.srvCount = f.ids(a.srv, kMaxSrv);
                f.rest(a.label, kLabelCap);
                alarmDefaults(a);
                if (a.id > 0)
                {
                    if (a.wake && wakeAlarm(s)) a.wake = false;
                    if (!findAlarm(s, a.id)) s.alarmCount++;
                    if (a.id >= s.nextId) s.nextId = a.id + 1;
                }
            }
        }
        else if (key(p, le, "timer", v))
        {
            if (s.timerCount < kMaxTimers)
            {
                Timer& t = s.timers[s.timerCount];
                memset(&t, 0, sizeof(t));
                Fields f(v, le);
                t.id = (int)f.num();
                t.totalMs = f.num();
                t.state = clampi(f.num(), 0, 2);
                t.leftMs = f.num();
                t.endUtc = f.num();
                t.srv = (i32)f.num();
                f.rest(t.label, kLabelCap);
                if (t.id > 0 && t.totalMs > 0 && !findTimer(s, t.id))
                {
                    s.timerCount++;
                    if (t.id >= s.nextId) s.nextId = t.id + 1;
                }
            }
        }
        else if (key(p, le, "sw", v))
        {
            Fields f(v, le);
            s.sw.running = f.num() != 0;
            s.sw.startUtc = f.num();
            s.sw.accMs = f.num();
            if (s.sw.accMs < 0) s.sw.accMs = 0;
            s.sw.laps = 0;
        }
        else if (key(p, le, "lap", v))
        {
            Fields f(v, le);
            if (s.sw.laps < kMaxLaps) s.sw.lapTotal[s.sw.laps++] = f.num();
        }
        else if (key(p, le, "city", v))
        {
            char b[96];
            int n = (int)(le - v);
            if (n > (int)sizeof(b) - 1) n = sizeof(b) - 1;
            memcpy(b, v, n);
            b[n] = 0;
            int c = findCity(b);
            if (c >= 0) addCity(s, c);
        }
        else if (key(p, le, "bed", v))
        {
            Fields f(v, le);
            s.bed.hh = clampi(f.num(), 0, 23);
            s.bed.mm = clampi(f.num(), 0, 59);
            s.bed.days = (int)f.num() & kEveryDay;
            s.bed.reminder = f.num() != 0;
            s.bed.beforeMin = clampi(f.num(), 0, 120);
            s.bed.srvCount = f.ids(s.bed.srv, kMaxSrv);
        }
        p = e + 1;
    }
}

// ------------------------------------------------------------------ alarm tones
static char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static bool sameCase(const char* a, const char* lowerB)
{
    while (*a && *lowerB && lower(*a) == *lowerB) { a++; lowerB++; }
    return !*a && !*lowerB;
}

static bool hasExt(const char* name, const char* const* ext)
{
    const char* dot = 0;
    for (const char* p = name; *p; p++) if (*p == '.') dot = p;
    if (!dot || dot == name) return false;
    for (int i = 0; ext[i]; i++) if (sameCase(dot + 1, ext[i])) return true;
    return false;
}

bool isToneFile(const char* name)
{
    static const char* const kExt[] = { "aac", "mp3", "m4a", "wav", "amr", "mid", "ogg", "wma", 0 };
    return hasExt(name, kExt);
}

bool isSongFile(const char* name)
{
    static const char* const kExt[] = { "mp3", "m4a", "aac", "wma", "wav", "amr", "awb", "ogg", 0 };
    return hasExt(name, kExt);
}

bool skipSongDir(const char* name)
{
    if (!name[0] || name[0] == '.' || name[0] == '_') return true;
    static const char* const kSkip[] = { "private", "sys", "system", "resource", "images",
                                         "videos", "install", "cities", 0 };
    for (int i = 0; kSkip[i]; i++) if (sameCase(name, kSkip[i])) return true;
    return false;
}

void toneTitle(const char* path, Text& out)
{
    const char* start = path;
    for (const char* p = path; *p; p++) if (*p == '\\' || *p == '/') start = p + 1;
    const char* end = 0;
    for (const char* p = start; *p; p++) if (*p == '.') end = p;
    if (!end || end == start) { end = start; while (*end) end++; }
    bool space = true;          // drop leading and doubled spaces
    for (const char* p = start; p < end; p++)
    {
        char c = (*p == '_') ? ' ' : *p;
        if (c == ' ') { if (!space) out.add(' '); space = true; continue; }
        out.add(c);
        space = false;
    }
    // no trailing space
    if (out.len() && out.str()[out.len() - 1] == ' ')
    {
        char tmp[256];
        int n = out.len() - 1;
        if (n > (int)sizeof(tmp) - 1) n = sizeof(tmp) - 1;
        memcpy(tmp, out.str(), n);
        tmp[n] = 0;
        out.clear();
        out.add(tmp);
    }
}

// ------------------------------------------------------------------ typed time
static int bufVal(const char* b)
{
    int v = 0;
    for (; *b; b++) v = v * 10 + (*b - '0');
    return v;
}

void entryStart(TimeEntry& e, int hh, int mm, bool h24)
{
    e.h24 = h24;
    e.minutes = false;
    e.buf[0] = 0;
    e.hh = hh;
    e.mm = mm;
}

// the hour typed in the box as 0..23, -1 when it is no hour
static int typedHour(const TimeEntry& e, int v)
{
    if (e.h24) return v <= 23 ? v : -1;
    if (v < 1 || v > 12) return -1;
    return (v % 12) + (e.hh >= 12 ? 12 : 0);
}

void entryCommit(TimeEntry& e)
{
    if (!e.buf[0]) return;
    int v = bufVal(e.buf);
    if (e.minutes) { if (v <= 59) e.mm = v; }
    else { int h = typedHour(e, v); if (h >= 0) e.hh = h; }
    e.buf[0] = 0;
}

void entryDigit(TimeEntry& e, int digit)
{
    if (digit < 0 || digit > 9) return;
    int n = (int)strlen(e.buf);
    if (n >= 2) { e.buf[0] = 0; n = 0; }
    e.buf[n] = (char)('0' + digit);
    e.buf[n + 1] = 0;
    int v = bufVal(e.buf);
    int maxv = e.minutes ? 59 : (e.h24 ? 23 : 12);
    if (n == 1 && v > maxv)
    {
        // "13" in 12 h, "61": start again from the new digit
        e.buf[0] = (char)('0' + digit);
        e.buf[1] = 0;
        n = 0;
        v = digit;
    }
    bool full = n == 1 || v * 10 > maxv;
    if (!full) return;
    if (!e.minutes)
    {
        int h = typedHour(e, v);
        if (h < 0) { e.buf[0] = 0; return; }       // "00" in 12 h
        e.hh = h;
        e.buf[0] = 0;
        e.minutes = true;
    }
    else
    {
        e.mm = v;
        e.buf[0] = 0;
    }
}

void entryBack(TimeEntry& e)
{
    int n = (int)strlen(e.buf);
    if (n) { e.buf[n - 1] = 0; return; }
    if (e.minutes) e.minutes = false;
}

void entryBox(TimeEntry& e, bool minutes)
{
    entryCommit(e);
    e.minutes = minutes;
}

void entryAmPm(TimeEntry& e, bool pm)
{
    if (pm && e.hh < 12) e.hh += 12;
    if (!pm && e.hh >= 12) e.hh -= 12;
}

} // namespace gl
