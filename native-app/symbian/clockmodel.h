// clockmodel: the app's state on the phone. Keeps gl::ClockState (core/clock), saves it to
// C:\private\E7A3D50C\clock.txt and rings alarms and timers itself, with each alarm's own
// sound and volume. The phone's alarm service only keeps time: each alarm has an entry
// there that rings nothing and shows nothing (the phone's Clock app doesn't list it); when
// it falls due the service tells RetroClock, or its small helper (retroclockalarm.exe)
// opens RetroClock if it was closed, and RetroClock rings. A second entry a minute later
// (when Settings > Backup is on) is the phone's own reminder note, for when RetroClock
// could not run: after a phone restart the helper isn't running until RetroClock is opened.
#ifndef RC_CLOCKMODEL_H
#define RC_CLOCKMODEL_H
#include <e32base.h>
#include <f32file.h>
#include <asclisession.h>
#include "../core/clock.h"

class CRinger;

class MClockObserver
    {
public:
    virtual void ClockChanged() = 0;                // something changed outside the UI
    virtual void TimerDone(TInt aTimerId) = 0;      // a timer reached zero and rings
    virtual void ClockNote(const TDesC& aText) = 0; // a short message for the user
    virtual void AlarmRinging(TInt aAlarmId) = 0;   // an alarm started ringing: show it
    virtual void AlarmDone() = 0;                   // it stopped (snoozed, stopped, silenced)
    };

class CClock : public CActive
    {
public:
    static CClock* NewL(RFs& aFs, MClockObserver& aObs);
    ~CClock();
    gl::ClockState& S() { return iS; }
    // wall-clock seconds since 1970 in the phone's time zone / UTC milliseconds
    TInt64 NowLocal() const;
    TInt64 NowUtcMs() const;
    TBool H24() const { return iS.h24; }
    // ---- call after changing the state (each saves)
    void AlarmEdited(gl::Alarm& aAlarm);       // sets its next ring again
    void DeleteAlarm(TInt aId);
    void CancelSnooze(gl::Alarm& aAlarm);
    void TimerEdited(gl::Timer& aTimer);       // start / pause / reset / +1:00 done by the caller
    void DeleteTimer(TInt aId);
    void BedtimeEdited();
    void Save();
    // looks at every alarm's entries again (after Settings > Backup changed, and on events)
    void CheckAlarms();
    // ---- an alarm ringing
    TInt RingingAlarm() const { return iRingAlarm; }   // its id, 0 when none
    void Snooze();
    void Dismiss();
    // ---- timers ringing
    TBool Ringing() const;
    TBool TimerRinging(TInt aId) const;        // over and still sounding
    void StopRinging();
    // the volume keys while something rings: one step louder (+1) or quieter (-1), for this
    // ring only; returns the new volume 1..10, or 0 when nothing rings
    TInt RingVolumeStep(TInt aDir);
    TBool AlarmServiceOk() const { return iAsOk; }
    void LocaleChanged();
private:
    enum TSrvKind { EMain, EBackup, EQuiet };
    enum TSrvState { ESrvGone, ESrvWaiting, ESrvDue };
    CClock(RFs& aFs, MClockObserver& aObs);
    void ConstructL();
    void Load();
    void RunL();
    void DoCancel();
    TInt RunError(TInt aError);
    void Listen();
    static TInt StartCb(TAny* aSelf);
    void CheckBedtime();
    void Upgrade();
    void StartHelper();
    void PlanAlarm(gl::Alarm& aAlarm);
    void ClearAlarm(gl::Alarm& aAlarm);
    void SetSnooze(gl::Alarm& aAlarm);
    void RingAlarm(gl::Alarm& aAlarm, TInt64 aDueLocal);
    void EndAlarm();
    void AlarmText(const gl::Alarm& aAlarm, TDes& aOut) const;
    TInt AddSrv(const gl::SrvEntry& aEntry, const TDesC& aMsg, TSrvKind aKind, gl::i32& aId,
        TInt aClientData = 0);
    void DeleteSrv(gl::i32& aId);
    void ClearSrv(gl::i32* aIds, TInt& aCount);
    TSrvState SrvState(gl::i32 aId, TInt64* aDueLocal = NULL);
    TBool SrvActive(gl::i32 aId);
    void TimerBackup(gl::Timer& aTimer);
    void UpdateTick();
    static TInt TickCb(TAny* aSelf);
    void Tick();
    TTime LocalTime(TInt64 aSecs) const;
    TInt64 LocalSecs(const TTime& aTime) const;
    RFs& iFs;
    MClockObserver& iObs;
    gl::ClockState iS;
    RASCliSession iAs;
    TBool iAsOk;
    TAlarmId iChangedId;
    CPeriodic* iTick;
    CAsyncCallBack* iStart;     // first check of the alarms, once the view is up
    CRinger* iRinger;
    RArray<TInt> iRung;         // timers that have rung (kept until reset / restarted)
    TInt64 iRingStart;          // UTC ms when the sound started
    TInt iRingAlarm;            // the alarm ringing now, 0 = none (else a timer may ring)
    TFileName iPath;
    };
#endif
