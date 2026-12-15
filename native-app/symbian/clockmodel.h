// clockmodel: the app's state on the phone. Keeps gl::ClockState (core/clock), saves it to
// C:\private\E7A3D5E1\clock.txt, hands alarms to the phone's own alarm service (so they ring
// with the app closed and the phone's alarm screen, snooze and tone), follows changes made
// in the phone's Clock app, and rings timers (in the app, with a backup alarm in the
// alarm service in case the app is closed).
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
    void AlarmEdited(gl::Alarm& aAlarm);       // resends it to the alarm service
    void DeleteAlarm(TInt aId);
    void TimerEdited(gl::Timer& aTimer);       // start / pause / reset / +1:00 done by the caller
    void DeleteTimer(TInt aId);
    void BedtimeEdited();
    void Save();
    // ---- timers ringing
    TBool Ringing() const;
    TBool TimerRinging(TInt aId) const;        // over and still sounding
    void StopRinging();
    TBool AlarmServiceOk() const { return iAsOk; }
    void LocaleChanged();
private:
    CClock(RFs& aFs, MClockObserver& aObs);
    void ConstructL();
    void Load();
    void RunL();
    void DoCancel();
    TInt RunError(TInt aError);
    void Listen();
    void Reconcile();
    void ClearSrv(gl::i32* aIds, TInt& aCount);
    TInt AddSrv(const gl::SrvEntry& aEntry, const TDesC& aMsg, TBool aLoud, gl::i32& aId);
    TBool NeedsResend(gl::i32 aId);
    void Upgrade();
    void DeleteSrv(gl::i32 aId);
    TBool SrvActive(gl::i32 aId);
    static bool SrvExists(void* aSelf, gl::i32 aId);
    void TimerBackup(gl::Timer& aTimer);
    void UpdateTick();
    static TInt TickCb(TAny* aSelf);
    void Tick();
    TTime LocalTime(TInt64 aSecs) const;
    RFs& iFs;
    MClockObserver& iObs;
    gl::ClockState iS;
    RASCliSession iAs;
    TBool iAsOk;
    TAlarmId iChangedId;
    CPeriodic* iTick;
    CRinger* iRinger;
    RArray<TInt> iRung;         // timers that have rung (kept until reset / restarted)
    TInt64 iRingStart;          // UTC ms when the sound started
    TFileName iPath;
    };
#endif
