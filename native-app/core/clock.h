// clock: the app's state (alarms, timers, stopwatch, world clock cities, bedtime,
// settings), the rules that move it, and its save file. Portable C++98, no Symbian types:
// the phone side asks this code what to hand to the phone's alarm service and when a
// timer is due, so the logic can be tested on the build PC.
//
// Times: "local" values are wall-clock seconds since 1970 in the phone's time zone,
// "utc" values are milliseconds since 1970 UTC (timers and the stopwatch use UTC so a
// time zone change or the clock being set does not stretch them... the phone still
// moves UTC when the clock is set by hand, which nobody can avoid).
#ifndef GL_CLOCK_H
#define GL_CLOCK_H
#include "gtypes.h"

namespace gl {

enum { kMaxAlarms = 40, kMaxTimers = 12, kMaxCities = 30, kMaxLaps = 99,
       kMaxSrv = 7, kLabelCap = 48, kToneCap = 256 };

// an alarm's sound: a sound file's path, or one of these
#define GL_TONE_CHIME ""            // RetroClock's own chime (made in code, always there);
                                    // its other built-in sounds are "#bell" and so on (sounds.h)
#define GL_TONE_SILENT "-"          // no sound, vibration only

// ------------------------------------------------------------------ alarms
struct Alarm
{
    int id;                 // ours, stable while the app runs and in the save file
    int hh, mm;
    int days;               // kMon..kSun bits, 0 = once
    bool on;
    bool wake;              // the "Wake up" alarm (at most one), shown on top and on Bedtime
    char label[kLabelCap];
    // how it rings (RetroClock rings its alarms itself)
    char tone[kToneCap];    // UTF-8 path of a sound file, GL_TONE_CHIME or GL_TONE_SILENT
    int volume;             // 1..10
    bool rising;            // starts quiet and gets louder over the first 30 seconds
    bool vibrate;
    i64 snoozeUntil;        // local seconds while snoozed, else 0
    // entries in the phone's alarm service (0 = none): the one that wakes RetroClock at
    // the next ring, the phone's own reminder a minute later in case RetroClock could not
    // run (after a phone restart), and the same two for a snooze
    i32 srvMain, srvBackup, srvSnooze, srvSnoozeBackup;
    // 0.1.x save files: the alarm's old entries (the phone's Clock alarms), to delete
    int srvCount;
    i32 srv[kMaxSrv];
};
void alarmDefaults(Alarm& a);   // chime, volume 7, rising, vibrate
// when the alarm rings next (local seconds, after now), 0 when it is off
i64 alarmNextDue(const Alarm& a, i64 nowLocal);
// the player volume while ringing: aVolume 1..10 of aMax; rising starts at a tenth and
// reaches it after 30 seconds
int ringVolume(int aVolume, bool aRising, i64 aMsRinging, int aMax);

// what to hand the phone's alarm service for one alarm
enum SrvRepeat { kRepeatOnce = 0, kRepeatDaily, kRepeatWeekly };
struct SrvEntry
{
    int repeat;             // SrvRepeat
    i64 dueLocal;           // first due time, local wall seconds
};
// one entry for a one-time or every-day alarm, else one weekly entry per chosen day
// (ordered Monday..Sunday). Returns the count (0 when the alarm is off).
int planAlarm(const Alarm& a, i64 nowLocal, SrvEntry* out);

// the alarm service lost one of our entries (the user deleted or switched it off in the
// phone's own Clock app, or a one-time alarm went off): the app follows the phone and shows
// the alarm as off. exists(ctx, id) tells whether the service still has that id active.
// Returns true when the alarm was changed. srv ids are kept for the caller to delete.
typedef bool (*SrvExists)(void* ctx, i32 id);
bool reconcileAlarm(Alarm& a, SrvExists exists, void* ctx);

// ------------------------------------------------------------------ timers
enum TimerState { kTimerReady = 0, kTimerRunning, kTimerPaused };
struct Timer
{
    int id;
    i64 totalMs;            // the length it was set to (+1:00 adds to it)
    int state;              // TimerState
    i64 leftMs;             // ready/paused: time left
    i64 endUtc;             // running: when it reaches 0 (UTC ms)
    i32 srv;                // alarm service entry that wakes RetroClock at the end, 0 = none
    i32 srvBackup;          // the phone's own reminder a minute later (phone restarted), 0 = none
    char label[kLabelCap];
};
i64 timerLeft(const Timer& t, i64 nowUtc);      // negative once it is over
bool timerRinging(const Timer& t, i64 nowUtc);
void timerStart(Timer& t, i64 nowUtc);
void timerPause(Timer& t, i64 nowUtc);
void timerReset(Timer& t);
void timerAddMinute(Timer& t, i64 nowUtc);     // a ringing timer restarts with one minute
// when the phone should ring for a running timer if the app is not running:
// the first whole minute at least one second after the end (the service rings on minutes),
// UTC seconds
i64 timerBackupDue(const Timer& t);
// when to wake a closed RetroClock so it rings a running timer on the second: the last whole
// minute at least two seconds before the end, UTC seconds; 0 when that minute is not at least
// a second after nowUtc (then only the entry above can wake it)
i64 timerWakeDue(const Timer& t, i64 nowUtc);
// 0..1 of the ring drawn around a timer
float timerProgress(const Timer& t, i64 nowUtc);

// ------------------------------------------------------------------ stopwatch
struct Stopwatch
{
    bool running;
    i64 startUtc;           // when the current run started
    i64 accMs;              // time from earlier runs
    int laps;
    i64 lapTotal[kMaxLaps]; // total time at each lap press
};
i64 swElapsed(const Stopwatch& s, i64 nowUtc);
void swStart(Stopwatch& s, i64 nowUtc);
void swStop(Stopwatch& s, i64 nowUtc);
void swReset(Stopwatch& s);
bool swLap(Stopwatch& s, i64 nowUtc);         // false when full
i64 swLapTime(const Stopwatch& s, int i);     // length of lap i (0 first)

// ------------------------------------------------------------------ bedtime
struct Bedtime
{
    int hh, mm;             // bedtime
    int days;
    bool reminder;          // remind before bedtime
    int beforeMin;          // 0, 15, 30, 60
    int srvCount;
    i32 srv[kMaxSrv];
};
int sleepMinutes(int bedH, int bedM, int wakeH, int wakeM);
// the reminder's service entries (none when off or no days)
int planBedtime(const Bedtime& b, i64 nowLocal, SrvEntry* out);
// next bedtime after now (0 when no days chosen)
i64 nextBedtime(const Bedtime& b, i64 nowLocal);

// ------------------------------------------------------------------ the whole state
struct ClockState
{
    int alarmCount;
    Alarm alarms[kMaxAlarms];
    int nextId;
    int timerCount;
    Timer timers[kMaxTimers];
    Stopwatch sw;
    int cityCount;
    int cities[kMaxCities]; // indexes into the zones table
    Bedtime bed;
    bool h24;               // mirrors the phone's clock format (not saved)
    bool vibrate;           // timers vibrate while they ring
    int tab;                // last tab shown
    int snoozeMin;          // 5..30
    int silenceMin;         // an alarm stops ringing by itself after this
    bool backup;            // the phone's own reminder a minute after each ring, for when
                            // RetroClock could not run (after a phone restart)
    int version;            // of the loaded save file (not saved: always written as 2)
};

void clockInit(ClockState& s);              // first run: a wake-up alarm at 6:00 every day, off
Alarm* addAlarm(ClockState& s, int hh, int mm);
void removeAlarm(ClockState& s, int id);
Alarm* findAlarm(ClockState& s, int id);
Alarm* wakeAlarm(ClockState& s);
// display order of the other alarms: by time of day, then id; returns the count
int otherAlarms(const ClockState& s, int* idxOut);
// the soonest enabled alarm after now, 0 when none; idx of it in alarms (or -1)
i64 nextAlarm(const ClockState& s, i64 nowLocal, int* idx);
Timer* addTimer(ClockState& s, i64 ms);
void removeTimer(ClockState& s, int id);
Timer* findTimer(ClockState& s, int id);
bool addCity(ClockState& s, int city);
void removeCity(ClockState& s, int city);

// save file: UTF-8 text, one item per line. load ignores lines it does not know,
// and keeps clockInit values for what is missing.
int saveState(const ClockState& s, char* out, int cap);    // bytes written, -1 when too small
void loadState(ClockState& s, const char* text, int len);

// ---- alarm tones (the phone's sound files)
// a sound file the phone plays as an alarm tone: .aac .mp3 .m4a .wav .amr .mid .ogg .wma
bool isToneFile(const char* name);
// a music file to offer as an alarm sound: .mp3 .m4a .aac .wma .wav .amr .awb .ogg
bool isSongFile(const char* name);
// a folder the song search leaves out: hidden ones (".x"), thumbnails ("_x"), the system's
// folders, pictures, videos and installers
bool skipSongDir(const char* name);
// what to call a tone: "Z:\\data\\sounds\\digital\\Nokia_tune.aac" -> "Nokia tune"
class Text;
void toneTitle(const char* path, Text& out);

// ---- typing a time on the picker's keypad (hour box, then minute box)
struct TimeEntry
{
    bool h24;
    bool minutes;           // typing into the minute box
    char buf[3];            // digits typed into the box, not yet taken
    int hh, mm;             // hh 0..23 (12 h: am/pm kept from hh)
};
void entryStart(TimeEntry& e, int hh, int mm, bool h24);
void entryDigit(TimeEntry& e, int digit);   // 0..9
void entryBack(TimeEntry& e);               // backspace
void entryBox(TimeEntry& e, bool minutes);  // tap on a box: takes what was typed, then moves
void entryAmPm(TimeEntry& e, bool pm);
// takes what was typed (when it makes a time) and ends typing in the box
void entryCommit(TimeEntry& e);

} // namespace gl
#endif
