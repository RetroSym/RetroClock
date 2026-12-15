// tests for core/clock: alarm plans for the phone's alarm service, following the phone
// when an alarm goes, timers, stopwatch, bedtime and the save file.
#include "check.h"
#include "../core/clock.h"
#include "../core/ctime.h"
#include "../core/zones.h"
using namespace gl;

static i64 at(int y, int mo, int d, int h, int mi) { return secsFromCivil(y, mo, d, h, mi, 0); }

struct Srv { i32 ids[16]; int n; };
static bool has(void* ctx, i32 id)
{
    Srv* s = (Srv*)ctx;
    for (int i = 0; i < s->n; i++) if (s->ids[i] == id) return true;
    return false;
}

static ClockState g_s, g_t;     // big, keep off the stack

int main()
{
    i64 now = at(2026, 12, 15, 0, 27);      // Tuesday
    ClockState& s = g_s;
    clockInit(s);
    CHECK_INT(s.alarmCount, 1);
    Alarm* w = wakeAlarm(s);
    CHECK(w != 0);
    CHECK_INT(w->hh, 6); CHECK_INT(w->days, kEveryDay); CHECK(!w->on);

    // ---- plans
    SrvEntry e[kMaxSrv];
    CHECK_INT(planAlarm(*w, now, e), 0);         // off
    w->on = true;
    CHECK_INT(planAlarm(*w, now, e), 1);
    CHECK_INT(e[0].repeat, kRepeatDaily);
    CHECK_INT(e[0].dueLocal, at(2026, 12, 15, 6, 0));
    Alarm* a = addAlarm(s, 8, 30);
    a->days = kWeekdays; a->on = true;
    CHECK_INT(planAlarm(*a, now, e), 5);
    CHECK_INT(e[0].repeat, kRepeatWeekly);
    CHECK_INT(e[0].dueLocal, at(2026, 12, 21, 8, 30));   // Monday
    CHECK_INT(e[1].dueLocal, at(2026, 12, 15, 8, 30));   // Tuesday, today
    CHECK_INT(e[4].dueLocal, at(2026, 12, 18, 8, 30));   // Friday
    Alarm* o = addAlarm(s, 16, 0);
    o->on = true;
    CHECK_INT(planAlarm(*o, now, e), 1);
    CHECK_INT(e[0].repeat, kRepeatOnce);
    CHECK_INT(e[0].dueLocal, at(2026, 12, 15, 16, 0));
    Alarm* we = addAlarm(s, 9, 0);
    we->days = kWeekend;
    int ids3 = o->id;

    // ---- order and next alarm
    int idx[kMaxAlarms];
    int n = otherAlarms(s, idx);
    CHECK_INT(n, 3);
    CHECK_INT(s.alarms[idx[0]].hh, 8);
    CHECK_INT(s.alarms[idx[1]].hh, 9);
    CHECK_INT(s.alarms[idx[2]].hh, 16);
    int ni;
    CHECK_INT(nextAlarm(s, now, &ni), at(2026, 12, 15, 6, 0));
    CHECK(s.alarms[ni].wake);
    w->on = false;
    CHECK_INT(nextAlarm(s, now, &ni), at(2026, 12, 15, 8, 30));
    a->on = false; o->on = false;
    CHECK_INT(nextAlarm(s, now, &ni), 0);
    CHECK_INT(ni, -1);
    o->on = true;

    // ---- the phone's Clock app deleted or switched off one of our entries
    Srv srv; srv.n = 0;
    a->on = true; a->srvCount = 5;
    for (int i = 0; i < 5; i++) { a->srv[i] = 100 + i; srv.ids[srv.n++] = 100 + i; }
    CHECK(!reconcileAlarm(*a, has, &srv));
    CHECK(a->on);
    srv.ids[2] = 999;
    CHECK(reconcileAlarm(*a, has, &srv));
    CHECK(!a->on);
    CHECK_INT(a->srvCount, 5);                  // kept so the rest can be deleted
    CHECK(!reconcileAlarm(*a, has, &srv));      // already off
    o->srvCount = 0;
    CHECK(reconcileAlarm(*o, has, &srv));       // on but never handed to the phone: off
    o->on = true;

    // ---- remove keeps the others
    removeAlarm(s, ids3);
    CHECK(findAlarm(s, ids3) == 0);
    CHECK_INT(s.alarmCount, 3);
    CHECK(wakeAlarm(s) == w || wakeAlarm(s)->wake);
    removeAlarm(s, 12345);
    CHECK_INT(s.alarmCount, 3);

    // ---- timers
    i64 t0 = 1765000000000LL;
    Timer* t = addTimer(s, 45000);
    CHECK(t != 0);
    CHECK(addTimer(s, 0) == 0);
    CHECK_INT(timerLeft(*t, t0), 45000);
    CHECK(timerProgress(*t, t0) == 1.0f);
    timerStart(*t, t0);
    CHECK_INT(t->state, kTimerRunning);
    CHECK_INT(timerLeft(*t, t0 + 10000), 35000);
    CHECK(!timerRinging(*t, t0 + 44999));
    CHECK(timerRinging(*t, t0 + 45000));
    CHECK_INT(timerLeft(*t, t0 + 50000), -5000);
    CHECK(timerProgress(*t, t0 + 50000) == 0.0f);
    timerPause(*t, t0 + 15000);
    CHECK_INT(t->state, kTimerPaused);
    CHECK_INT(timerLeft(*t, t0 + 99999), 30000);
    timerStart(*t, t0 + 20000);
    CHECK_INT(t->endUtc, t0 + 50000);
    timerAddMinute(*t, t0 + 20000);
    CHECK_INT(t->endUtc, t0 + 110000);
    CHECK_INT(t->totalMs, 105000);
    // ringing: +1:00 restarts it with a minute
    timerAddMinute(*t, t0 + 120000);
    CHECK_INT(t->endUtc, t0 + 180000);
    CHECK_INT(t->totalMs, 60000);
    CHECK(!timerRinging(*t, t0 + 120000));
    // stopping a ringing timer resets it
    timerPause(*t, t0 + 200000);
    CHECK_INT(t->state, kTimerReady);
    CHECK_INT(t->leftMs, 60000);
    timerStart(*t, t0);
    timerReset(*t);
    CHECK_INT(t->state, kTimerReady);
    CHECK_INT(timerLeft(*t, t0), 60000);
    timerAddMinute(*t, t0);
    CHECK_INT(timerLeft(*t, t0), 120000);

    // the phone's backup ring: first whole minute at least a second after the end
    Timer bt; memset(&bt, 0, sizeof(bt));
    bt.endUtc = 1765000020000LL;        // :20 s into a minute? 1765000020 = ...
    i64 due = timerBackupDue(bt);
    CHECK_INT(due % 60, 0);
    CHECK(due * 1000 >= bt.endUtc + 1000);
    CHECK(due * 1000 < bt.endUtc + 1000 + 60000);
    bt.endUtc = 1765000019000LL;        // exactly 1 s before a whole minute (1765000020 % 60 == 0)
    CHECK_INT(1765000020LL % 60, 0);
    CHECK_INT(timerBackupDue(bt), 1765000020LL);
    bt.endUtc = 1765000019001LL;
    CHECK_INT(timerBackupDue(bt), 1765000080LL);

    // the early wake: the last whole minute at least 2 s before the end
    bt.endUtc = 1765000050000LL;        // 30 s past 1765000020
    CHECK_INT(timerWakeDue(bt, 1764990000000LL), 1765000020LL);
    bt.endUtc = 1765000022000LL;        // exactly 2 s after a whole minute
    CHECK_INT(timerWakeDue(bt, 1764990000000LL), 1765000020LL);
    bt.endUtc = 1765000021999LL;        // under 2 s after it: the minute before
    CHECK_INT(timerWakeDue(bt, 1764990000000LL), 1764999960LL);
    bt.endUtc = 1765000050000LL;
    CHECK_INT(timerWakeDue(bt, 1765000019000LL), 1765000020LL);   // a second ahead: fine
    CHECK_INT(timerWakeDue(bt, 1765000019001LL), 0);              // too close: none
    CHECK_INT(timerWakeDue(bt, 1765000040000LL), 0);              // already past
    i64 wd = timerWakeDue(bt, 1764990000000LL);
    CHECK(wd * 1000 <= bt.endUtc - 2000);
    CHECK(wd < timerBackupDue(bt));

    for (int i = s.timerCount; i < kMaxTimers; i++) CHECK(addTimer(s, 1000) != 0);
    CHECK(addTimer(s, 1000) == 0);
    int tid = s.timers[3].id;
    removeTimer(s, tid);
    CHECK(findTimer(s, tid) == 0);
    CHECK_INT(s.timerCount, kMaxTimers - 1);

    // ---- stopwatch
    Stopwatch& sw = s.sw;
    CHECK_INT(swElapsed(sw, t0), 0);
    swStart(sw, t0);
    CHECK_INT(swElapsed(sw, t0 + 4090), 4090);
    CHECK(swLap(sw, t0 + 4090));
    CHECK(swLap(sw, t0 + 10000));
    swStop(sw, t0 + 12000);
    CHECK_INT(swElapsed(sw, t0 + 99999), 12000);
    swStart(sw, t0 + 20000);
    CHECK_INT(swElapsed(sw, t0 + 21000), 13000);
    CHECK_INT(swElapsed(sw, t0 + 19000), 12000);     // clock went back: never less
    CHECK_INT(swLapTime(sw, 0), 4090);
    CHECK_INT(swLapTime(sw, 1), 5910);
    CHECK_INT(swLapTime(sw, 5), 0);

    // ---- bedtime
    CHECK_INT(sleepMinutes(23, 0, 6, 0), 420);
    CHECK_INT(sleepMinutes(22, 30, 6, 0), 450);
    CHECK_INT(sleepMinutes(1, 0, 9, 0), 480);
    CHECK_INT(sleepMinutes(6, 0, 6, 0), 1440);
    Bedtime& bd = s.bed;
    CHECK_INT(bd.hh, 23);
    CHECK_INT(planBedtime(bd, now, e), 0);           // reminder off
    bd.reminder = true;
    CHECK_INT(planBedtime(bd, now, e), 1);
    CHECK_INT(e[0].repeat, kRepeatDaily);
    CHECK_INT(e[0].dueLocal, at(2026, 12, 15, 23, 0));
    bd.beforeMin = 30;
    planBedtime(bd, now, e);
    CHECK_INT(e[0].dueLocal, at(2026, 12, 15, 22, 30));
    // 00:15 bedtime on Mondays, reminded 30 min before: Sundays 23:45
    bd.hh = 0; bd.mm = 15; bd.days = kMon;
    CHECK_INT(planBedtime(bd, now, e), 1);
    CHECK_INT(e[0].repeat, kRepeatWeekly);
    CHECK_INT(e[0].dueLocal, at(2026, 12, 20, 23, 45));
    CHECK_INT(nextBedtime(bd, now), at(2026, 12, 21, 0, 15));
    bd.days = 0;
    CHECK_INT(nextBedtime(bd, now), 0);
    CHECK_INT(planBedtime(bd, now, e), 0);
    bd.hh = 23; bd.mm = 0; bd.days = kEveryDay; bd.srvCount = 1; bd.srv[0] = 77;

    // ---- cities
    int syd = findCity("Sydney, NSW, Australia"), kol = findCity("Kolkata, India");
    CHECK(addCity(s, syd));
    CHECK(addCity(s, kol));
    CHECK(addCity(s, syd));
    CHECK_INT(s.cityCount, 2);
    removeCity(s, syd);
    CHECK_INT(s.cityCount, 1);
    addCity(s, syd);

    // ---- save and load
    s.h24 = true;
    s.tab = 3;
    w->on = true;
    strcpy(w->label, "Gym\nday, early");
    w->srvCount = 1; w->srv[0] = 55;
    strcpy(w->tone, "E:\\Sounds\\Digital\\Morning birds, loud.mp3");
    w->volume = 4; w->rising = false; w->vibrate = false; w->snoozeUntil = 1234567;
    w->srvMain = 11; w->srvBackup = 12; w->srvSnooze = 13; w->srvSnoozeBackup = 14;
    s.snoozeMin = 15; s.silenceMin = 5; s.backup = false;
    strcpy(s.timers[0].label, "Tea");
    s.timers[0].srvBackup = 99;
    static char buf[16384];
    int len = saveState(s, buf, sizeof(buf));
    CHECK(len > 0);
    CHECK(strstr(buf, "Gym day, early") != 0);      // line break gone
    ClockState& r = g_t;
    clockInit(r);
    loadState(r, buf, len);
    CHECK(r.h24);
    CHECK_INT(r.tab, 3);
    CHECK_INT(r.alarmCount, s.alarmCount);
    for (int i = 0; i < s.alarmCount; i++)
    {
        const Alarm& x = s.alarms[i];
        const Alarm* y = findAlarm(r, x.id);
        CHECK(y != 0);
        if (!y) continue;
        CHECK_INT(y->hh, x.hh); CHECK_INT(y->mm, x.mm); CHECK_INT(y->days, x.days);
        CHECK_INT(y->on, x.on); CHECK_INT(y->wake, x.wake); CHECK_INT(y->srvCount, x.srvCount);
        for (int j = 0; j < x.srvCount; j++) CHECK_INT(y->srv[j], x.srv[j]);
        CHECK_STR(y->tone, x.tone); CHECK_INT(y->volume, x.volume);
        CHECK_INT(y->rising, x.rising); CHECK_INT(y->vibrate, x.vibrate);
        CHECK_INT(y->snoozeUntil, x.snoozeUntil);
        CHECK_INT(y->srvMain, x.srvMain); CHECK_INT(y->srvBackup, x.srvBackup);
        CHECK_INT(y->srvSnooze, x.srvSnooze); CHECK_INT(y->srvSnoozeBackup, x.srvSnoozeBackup);
    }
    CHECK_STR(wakeAlarm(r)->tone, "E:\\Sounds\\Digital\\Morning birds, loud.mp3");
    CHECK_INT(r.snoozeMin, 15); CHECK_INT(r.silenceMin, 5); CHECK_INT(r.backup, 0);
    CHECK_INT(r.version, 2);
    CHECK_INT(r.timers[0].srvBackup, 99);
    CHECK_STR(wakeAlarm(r)->label, "Gym day, early");
    CHECK_INT(r.timerCount, s.timerCount);
    CHECK_INT(r.timers[0].totalMs, s.timers[0].totalMs);
    CHECK_STR(r.timers[0].label, "Tea");
    CHECK_INT(r.sw.running, s.sw.running);
    CHECK_INT(r.sw.startUtc, s.sw.startUtc);
    CHECK_INT(r.sw.accMs, s.sw.accMs);
    CHECK_INT(r.sw.laps, 2);
    CHECK_INT(r.sw.lapTotal[1], 10000);
    CHECK_INT(r.cityCount, 2);
    CHECK_INT(r.cities[0], kol);
    CHECK_INT(r.cities[1], syd);
    CHECK_INT(r.bed.reminder, 1);
    CHECK_INT(r.bed.beforeMin, 30);
    CHECK_INT(r.bed.srvCount, 1);
    CHECK_INT(r.bed.srv[0], 77);
    // new ids do not clash with loaded ones
    Alarm* na = addAlarm(r, 1, 1);
    for (int i = 0; i < r.alarmCount - 1; i++) CHECK(r.alarms[i].id != na->id);
    Timer* nt = addTimer(r, 1000);
    CHECK(nt == 0 || findTimer(r, nt->id) == nt);
    // saving again gives the same text (with the new alarm and timer removed)
    removeAlarm(r, na->id);
    if (nt) removeTimer(r, nt->id);
    static char buf2[16384];
    int len2 = saveState(r, buf2, sizeof(buf2));
    CHECK_INT(len2, len);
    CHECK(memcmp(buf, buf2, len) == 0);

    // a 0.1.x file: old entries kept to delete, sound defaults, version 1
    {
        static const char old[] = "v=1\nalarm=3,7,30,31,1,0,41;42;43,Gym\n";
        ClockState& o = g_t;
        clockInit(o);
        loadState(o, old, (int)strlen(old));
        CHECK_INT(o.version, 1);
        CHECK_INT(o.alarmCount, 1);
        CHECK_INT(o.alarms[0].srvCount, 3);
        CHECK_INT(o.alarms[0].srv[2], 43);
        CHECK_STR(o.alarms[0].tone, "");
        CHECK_INT(o.alarms[0].volume, 7);
        CHECK(o.alarms[0].rising && o.alarms[0].vibrate);
        CHECK_INT(o.alarms[0].srvMain, 0);
        CHECK_INT(o.snoozeMin, 10); CHECK_INT(o.silenceMin, 10); CHECK(o.backup);
        CHECK_STR(o.alarms[0].label, "Gym");
    }
    // ---- ringing volume
    CHECK_INT(ringVolume(10, false, 0, 100), 100);
    CHECK_INT(ringVolume(7, false, 0, 100), 70);
    CHECK_INT(ringVolume(7, true, 0, 100), 7);
    CHECK_INT(ringVolume(7, true, 15000, 100), 38);
    CHECK_INT(ringVolume(7, true, 30000, 100), 70);
    CHECK_INT(ringVolume(7, true, 99000, 100), 70);
    CHECK_INT(ringVolume(1, true, 0, 9), 1);
    CHECK_INT(ringVolume(0, false, 0, 9), 1);
    CHECK_INT(ringVolume(12, false, 0, 9), 9);
    // ---- next ring
    {
        Alarm x; memset(&x, 0, sizeof(x)); alarmDefaults(x);
        x.hh = 7; x.mm = 0; x.on = false;
        i64 now2 = at(2026, 12, 15, 8, 0);
        CHECK_INT(alarmNextDue(x, now2), 0);
        x.on = true;
        CHECK_INT(alarmNextDue(x, now2), at(2026, 12, 16, 7, 0));
        x.days = kSat;
        CHECK_INT(alarmNextDue(x, now2), at(2026, 12, 19, 7, 0));
    }

    // too small a buffer says so
    char small[32];
    CHECK_INT(saveState(s, small, sizeof(small)), -1);
    CHECK(strlen(small) < sizeof(small));

    // junk and an empty file keep the defaults; CRLF is fine
    clockInit(r);
    const char* junk = "garbage\nalarm=\nalarm=x,y\ntimer=1,-5\ncity=Atlantis, Sea\r\nh24=1\r\nbed=99,99,255,1,500,\n";
    loadState(r, junk, (int)strlen(junk));
    CHECK(r.h24);
    CHECK_INT(r.alarmCount, 0);                 // the file had an alarm list: it replaces the default
    CHECK_INT(r.timerCount, 0);
    CHECK_INT(r.cityCount, 0);
    CHECK_INT(r.bed.hh, 23); CHECK_INT(r.bed.mm, 59); CHECK_INT(r.bed.days, kEveryDay); CHECK_INT(r.bed.beforeMin, 120);
    clockInit(r);
    loadState(r, "", 0);
    CHECK_INT(r.alarmCount, 1);
    // two wake alarms in a file: only the first stays the wake-up alarm
    clockInit(r);
    const char* two = "alarm=1,6,0,127,1,1,,\nalarm=2,7,0,127,1,1,,\n";
    loadState(r, two, (int)strlen(two));
    CHECK_INT(r.alarmCount, 2);
    CHECK(r.alarms[0].wake);
    CHECK(!r.alarms[1].wake);
    // a long UTF-8 label is cut on a character boundary
    clockInit(r);
    char lab[200];
    strcpy(lab, "alarm=1,6,0,0,0,0,,");
    for (int i = 0; i < 40; i++) strcat(lab, "\xC3\xA9");     // é
    strcat(lab, "\n");
    loadState(r, lab, (int)strlen(lab));
    CHECK_INT((int)strlen(r.alarms[0].label) % 2, 0);
    CHECK((int)strlen(r.alarms[0].label) <= kLabelCap - 1);

    // ---- alarm tones
    CHECK(isToneFile("Nokia tune.aac"));
    CHECK(isToneFile("x.MP3"));
    CHECK(isToneFile("a.b.wav"));
    CHECK(!isToneFile("readme.txt"));
    CHECK(!isToneFile("noext"));
    CHECK(!isToneFile(".aac"));
    CHECK(!isToneFile("tone.aac.bak"));
    CHECK(isSongFile("Track 01.MP3"));
    CHECK(isSongFile("a.m4a"));
    CHECK(!isSongFile("ring.mid"));
    CHECK(!isSongFile("cover.jpg"));
    CHECK(!isSongFile(".mp3"));
    CHECK(skipSongDir("Private"));
    CHECK(skipSongDir("IMAGES"));
    CHECK(skipSongDir("_PAlbTN"));
    CHECK(skipSongDir(".thumbs"));
    CHECK(skipSongDir(""));
    CHECK(!skipSongDir("Music"));
    CHECK(!skipSongDir("Sounds"));
    CHECK(!skipSongDir("Systematic"));
    {
        char tb[64];
        Text tt(tb, sizeof(tb));
        toneTitle("Z:\\data\\sounds\\digital\\Nokia_tune.aac", tt);
        CHECK_STR(tt.str(), "Nokia tune");
        tt.clear(); toneTitle("E:/Sounds/Digital/ Wake__up_ .mp3", tt);
        CHECK_STR(tt.str(), "Wake up");
        tt.clear(); toneTitle("C:\\no_ext", tt);
        CHECK_STR(tt.str(), "no ext");
        tt.clear(); toneTitle("beep.v2.wav", tt);
        CHECK_STR(tt.str(), "beep.v2");
    }

    // ---- typing a time
    {
        TimeEntry e;
        // 12 h: "8" goes straight to minutes (no 8x hour), "3" "0" -> 8:30, am kept
        entryStart(e, 9, 0, false);
        entryDigit(e, 8);
        CHECK(e.minutes); CHECK_INT(e.hh, 8);
        entryDigit(e, 3); CHECK_STR(e.buf, "3"); CHECK_INT(e.mm, 0);
        entryDigit(e, 0); CHECK_INT(e.mm, 30); CHECK_STR(e.buf, "");
        // pm kept when typing the hour
        entryStart(e, 21, 15, false);
        entryDigit(e, 1); CHECK(!e.minutes); CHECK_STR(e.buf, "1");
        entryDigit(e, 1); CHECK(e.minutes); CHECK_INT(e.hh, 23);
        // 12 pm is 12, 12 am is 0
        entryStart(e, 13, 0, false);
        entryDigit(e, 1); entryDigit(e, 2); CHECK_INT(e.hh, 12);
        entryStart(e, 1, 0, false);
        entryDigit(e, 1); entryDigit(e, 2); CHECK_INT(e.hh, 0);
        // "13" in 12 h starts again from 3, which is a whole hour
        entryStart(e, 7, 0, false);
        entryDigit(e, 1); entryDigit(e, 3);
        CHECK(e.minutes); CHECK_INT(e.hh, 3);
        // "00" is no 12 h hour: dropped
        entryStart(e, 7, 0, false);
        entryDigit(e, 0); entryDigit(e, 0);
        CHECK(!e.minutes); CHECK_INT(e.hh, 7); CHECK_STR(e.buf, "");
        // 24 h: "0" "7" -> 07, "2" "3" -> 23, "2" "5" -> 2 then 5 goes to minutes? no: 25 > 23 starts again from 5
        entryStart(e, 12, 0, true);
        entryDigit(e, 0); entryDigit(e, 7); CHECK_INT(e.hh, 7); CHECK(e.minutes);
        entryStart(e, 12, 0, true);
        entryDigit(e, 2); entryDigit(e, 3); CHECK_INT(e.hh, 23);
        entryStart(e, 12, 0, true);
        entryDigit(e, 2); entryDigit(e, 5); CHECK_INT(e.hh, 5); CHECK(e.minutes);
        // minutes: "7" waits (70 > 59, so 7 alone is a whole minute) -> 07
        entryStart(e, 6, 0, true);
        entryBox(e, true);
        entryDigit(e, 7); CHECK_INT(e.mm, 7); CHECK_STR(e.buf, "");
        entryDigit(e, 4); entryDigit(e, 5); CHECK_INT(e.mm, 45);
        // "6" "1": 61 > 59 -> 1 (waits for a second digit)
        entryDigit(e, 6); CHECK_INT(e.mm, 6);
        entryDigit(e, 1); CHECK_STR(e.buf, "1");
        entryCommit(e); CHECK_INT(e.mm, 1);
        // backspace: drops a typed digit, then back to the hour box
        entryStart(e, 6, 0, true);
        entryBox(e, true);
        entryDigit(e, 3); entryBack(e); CHECK_STR(e.buf, ""); CHECK(e.minutes);
        entryBack(e); CHECK(!e.minutes);
        // a tap on the other box takes a pending digit
        entryStart(e, 6, 0, true);
        entryDigit(e, 1); entryBox(e, true); CHECK_INT(e.hh, 1); CHECK(e.minutes);
        // am / pm
        entryStart(e, 6, 0, false);
        entryAmPm(e, true); CHECK_INT(e.hh, 18);
        entryAmPm(e, true); CHECK_INT(e.hh, 18);
        entryAmPm(e, false); CHECK_INT(e.hh, 6);
    }

    TEST_DONE("clock");
}
