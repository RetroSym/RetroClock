// clockmodel: see clockmodel.h
#include <asshdalarm.h>
#include <asshddefs.h>
#include <bautils.h>
#include "clockmodel.h"
#include "ringer.h"
#include "ui_gfx.h"
#include "ui_log.h"
#include "../core/ctime.h"

using namespace gl;

// TASShdAlarm::ClientFlags() bit that lets an alarm switch the phone on (the Clock app's
// "wake-up" alarms); not named in the 3.2 SDK headers
const TInt KWakeupAlarmFlagIndex = 0;
// The category the phone's Clock app gives its alarms (KAlarmClockOne in S60's AlmConst.h).
// The phone's alarm screen only treats an alarm as a clock alarm with this category: then
// it plays the Clock alarm tone at rising volume, also in the Silent profile. Any other
// category (the SDK's KASCliCategoryClock is 0x101F5030) counts as a calendar-type alarm:
// it takes the calendar tone and the profile's volume, so it can show without a sound.
const TUid KPhoneClockCategory = { 0x101F793A };
// the Clock app also fills in a sound name; the alarm screen doesn't read it
_LIT(KPhoneClockSound, "a");
// a timer rings this long in the app, then stays "Time's up" quietly
const TInt64 KRingMs = 2 * 60 * 1000;

static TTime Epoch()
    {
    return TTime(TDateTime(1970, EJanuary, 0, 0, 0, 0, 0));
    }

CClock* CClock::NewL(RFs& aFs, MClockObserver& aObs)
    {
    CClock* self = new (ELeave) CClock(aFs, aObs);
    CleanupStack::PushL(self);
    self->ConstructL();
    CleanupStack::Pop(self);
    return self;
    }

CClock::CClock(RFs& aFs, MClockObserver& aObs)
    : CActive(EPriorityStandard), iFs(aFs), iObs(aObs)
    {
    CActiveScheduler::Add(this);
    }

void CClock::ConstructL()
    {
    clockInit(iS);
    LocaleChanged();
    // C:\private\E7A3D5E1\clock.txt
    TFileName priv;
    User::LeaveIfError(iFs.PrivatePath(priv));
    iFs.CreatePrivatePath(EDriveC);
    iPath.Copy(_L("C:"));
    iPath.Append(priv);
    iPath.Append(_L("clock.txt"));
    Load();
    iRinger = CRinger::NewL();
    iTick = CPeriodic::NewL(CActive::EPriorityHigh);
    TInt err = iAs.Connect();
    iAsOk = err == KErrNone;
    UiLog(_L("alarm service: %d"), err);
    if (iAsOk)
        {
        Reconcile();
        Upgrade();
        Listen();
        }
    // timers that ended while the app was closed: the alarm service rang for them
    TInt64 now = NowUtcMs();
    for (TInt i = 0; i < iS.timerCount; i++)
        {
        Timer& t = iS.timers[i];
        if (timerRinging(t, now))
            {
            iRung.Append(t.id);
            if (t.srv) { DeleteSrv(t.srv); t.srv = 0; }
            }
        }
    UpdateTick();
    Save();
    }

CClock::~CClock()
    {
    Cancel();
    delete iTick;
    delete iRinger;
    iRung.Close();
    if (iAsOk) iAs.Close();
    }

void CClock::LocaleChanged()
    {
    TLocale loc;
    iS.h24 = loc.TimeFormat() == ETime24;
    }

TInt64 CClock::NowLocal() const
    {
    TTime t;
    t.HomeTime();
    return (t.Int64() - Epoch().Int64()) / 1000000;
    }

TInt64 CClock::NowUtcMs() const
    {
    TTime t;
    t.UniversalTime();
    return (t.Int64() - Epoch().Int64()) / 1000;
    }

TTime CClock::LocalTime(TInt64 aSecs) const
    {
    return TTime(Epoch().Int64() + aSecs * 1000000);
    }

// ------------------------------------------------------------------ save file
void CClock::Load()
    {
    RFile f;
    if (f.Open(iFs, iPath, EFileRead | EFileShareReadersOnly) != KErrNone) return;
    TInt size = 0;
    f.Size(size);
    if (size > 0 && size < 256 * 1024)
        {
        HBufC8* b = HBufC8::New(size);
        if (b)
            {
            TPtr8 p = b->Des();
            if (f.Read(p) == KErrNone) loadState(iS, (const char*)p.Ptr(), p.Length());
            delete b;
            }
        }
    f.Close();
    LocaleChanged();
    UiLog(_L("loaded: %d alarms, %d timers, %d cities"), iS.alarmCount, iS.timerCount, iS.cityCount);
    }

void CClock::Save()
    {
    const TInt cap = 64 * 1024;
    HBufC8* b = HBufC8::New(cap);
    if (!b) return;
    TPtr8 p = b->Des();
    TInt n = saveState(iS, (char*)p.Ptr(), cap);
    if (n > 0)
        {
        p.SetLength(n);
        // write a new file, then swap it in, so a crash never leaves half a file
        TFileName tmp(iPath);
        tmp.Append(_L(".new"));
        RFile f;
        if (f.Replace(iFs, tmp, EFileWrite) == KErrNone)
            {
            TInt err = f.Write(p);
            if (err == KErrNone) err = f.Flush();
            f.Close();
            if (err == KErrNone)
                {
                iFs.Delete(iPath);
                iFs.Rename(tmp, iPath);
                }
            }
        }
    delete b;
    }

// ------------------------------------------------------------------ alarm service
// aLoud: a clock alarm (alarms, timers) that rings with the phone's alarm tone whatever the
// profile; otherwise a quiet reminder (bedtime) that follows the profile
TInt CClock::AddSrv(const SrvEntry& aEntry, const TDesC& aMsg, TBool aLoud, i32& aId)
    {
    aId = 0;
    if (!iAsOk) return KErrNotReady;
    TASShdAlarm a;
    a.Category() = aLoud ? KPhoneClockCategory : KASCliCategoryClock;
    a.Message() = aMsg.Left(a.Message().MaxLength());
    if (aLoud) a.SoundName() = KPhoneClockSound;
    a.NextDueTime() = LocalTime(aEntry.dueLocal);
    a.OriginalExpiryTime() = a.NextDueTime();
    switch (aEntry.repeat)
        {
    case kRepeatDaily: a.RepeatDefinition() = EAlarmRepeatDefintionRepeatDaily; break;
    case kRepeatWeekly: a.RepeatDefinition() = EAlarmRepeatDefintionRepeatWeekly; break;
    default: a.RepeatDefinition() = EAlarmRepeatDefintionRepeatOnce; break;
        }
    if (aLoud) a.ClientFlags().Set(KWakeupAlarmFlagIndex);
    TInt err = iAs.AlarmAdd(a);
    if (err == KErrNone) aId = a.Id();
    UiLog(_L("alarm add %d -> id %d (loud %d)"), err, (TInt)aId, aLoud);
    return err;
    }

void CClock::DeleteSrv(i32 aId)
    {
    if (!iAsOk || !aId) return;
    TInt err = iAs.AlarmDelete(aId);
    UiLog(_L("alarm delete %d: %d"), (TInt)aId, err);
    }

void CClock::ClearSrv(i32* aIds, TInt& aCount)
    {
    for (TInt i = 0; i < aCount; i++) DeleteSrv(aIds[i]);
    aCount = 0;
    }

TBool CClock::SrvActive(i32 aId)
    {
    TASShdAlarm a;
    if (iAs.GetAlarmDetails(aId, a) != KErrNone) return EFalse;
    if (a.Status() != EAlarmStatusEnabled) return EFalse;
    if (a.State() == EAlarmStateNotified) return EFalse;   // a one-time alarm that has rung
    return ETrue;
    }

bool CClock::SrvExists(void* aSelf, i32 aId)
    {
    return static_cast<CClock*>(aSelf)->SrvActive(aId);
    }

void CClock::AlarmEdited(Alarm& aAlarm)
    {
    ClearSrv(aAlarm.srv, aAlarm.srvCount);
    if (aAlarm.on)
        {
        SrvEntry e[kMaxSrv];
        TInt n = planAlarm(aAlarm, NowLocal(), e);
        TBuf<kLabelCap> msg;
        UiUtf8(aAlarm.label, msg);
        if (!msg.Length()) msg.Copy(aAlarm.wake ? _L("Wake up") : _L("Alarm"));
        TInt err = KErrNone;
        for (TInt i = 0; i < n && err == KErrNone; i++)
            {
            i32 id = 0;
            err = AddSrv(e[i], msg, ETrue, id);
            if (err == KErrNone) aAlarm.srv[aAlarm.srvCount++] = id;
            }
        if (err != KErrNone)
            {
            ClearSrv(aAlarm.srv, aAlarm.srvCount);
            aAlarm.on = EFalse;
            TBuf<80> t;
            t.Format(_L("Couldn't set the alarm (error %d)"), err);
            iObs.ClockNote(t);
            }
        }
    Save();
    }

void CClock::DeleteAlarm(TInt aId)
    {
    Alarm* a = findAlarm(iS, aId);
    if (!a) return;
    ClearSrv(a->srv, a->srvCount);
    removeAlarm(iS, aId);
    Save();
    }

void CClock::BedtimeEdited()
    {
    Bedtime& b = iS.bed;
    ClearSrv(b.srv, b.srvCount);
    SrvEntry e[kMaxSrv];
    TInt n = planBedtime(b, NowLocal(), e);
    TInt err = KErrNone;
    for (TInt i = 0; i < n && err == KErrNone; i++)
        {
        i32 id = 0;
        err = AddSrv(e[i], _L("Time for bed"), EFalse, id);
        if (err == KErrNone) b.srv[b.srvCount++] = id;
        }
    if (err != KErrNone)
        {
        ClearSrv(b.srv, b.srvCount);
        b.reminder = EFalse;
        iObs.ClockNote(_L("Couldn't set the bedtime reminder"));
        }
    Save();
    }

// Entries made by 0.1.x carry the SDK's clock category, which the phone's alarm screen
// shows without the alarm tone: send those again as the phone's own clock alarms.
TBool CClock::NeedsResend(gl::i32 aId)
    {
    TASShdAlarm a;
    if (iAs.GetAlarmDetails(aId, a) != KErrNone) return EFalse;
    return a.Category() != KPhoneClockCategory;
    }

void CClock::Upgrade()
    {
    for (TInt i = 0; i < iS.alarmCount; i++)
        {
        Alarm& a = iS.alarms[i];
        if (a.on && a.srvCount && NeedsResend(a.srv[0]))
            {
            UiLog(_L("resending alarm %d as a clock alarm"), a.id);
            AlarmEdited(a);
            }
        }
    for (TInt i = 0; i < iS.timerCount; i++)
        {
        Timer& t = iS.timers[i];
        if (t.srv && NeedsResend(t.srv)) TimerBackup(t);
        }
    }

// The alarm service lost entries of ours: the user switched an alarm off or deleted it in
// the phone's Clock app, or a one-time alarm rang. Show the alarm as off, as the phone does.
void CClock::Reconcile()
    {
    TBool changed = EFalse;
    for (TInt i = 0; i < iS.alarmCount; i++)
        {
        Alarm& a = iS.alarms[i];
        if (reconcileAlarm(a, SrvExists, this))
            {
            ClearSrv(a.srv, a.srvCount);
            changed = ETrue;
            }
        else if (!a.on && a.srvCount)
            ClearSrv(a.srv, a.srvCount);
        }
    Bedtime& b = iS.bed;
    for (TInt i = 0; i < b.srvCount && b.reminder; i++)
        if (!SrvActive(b.srv[i]))
            {
            ClearSrv(b.srv, b.srvCount);
            b.reminder = EFalse;
            changed = ETrue;
            }
    if (changed)
        {
        Save();
        iObs.ClockChanged();
        }
    }

void CClock::Listen()
    {
    if (!iAsOk || IsActive()) return;
    iAs.NotifyChange(iStatus, iChangedId);
    SetActive();
    }

void CClock::RunL()
    {
    TInt ev = iStatus.Int();
    if (ev < 0) { UiLog(_L("alarm notify error %d"), ev); return; }   // stop listening on errors
    Listen();
    // the phone's clock or time zone changed, or an alarm was added, changed, removed or rang
    if (ev == EAlarmChangeEventSystemDateTimeChanged)
        {
        LocaleChanged();
        // one-time and weekly entries keep their wall time in the service; nothing to resend
        }
    Reconcile();
    iObs.ClockChanged();
    }

TInt CClock::RunError(TInt aError)
    {
    UiLog(_L("clock RunL left %d"), aError);
    return KErrNone;
    }

void CClock::DoCancel()
    {
    iAs.NotifyChangeCancel();
    }

// ------------------------------------------------------------------ timers
void CClock::TimerBackup(Timer& aTimer)
    {
    if (aTimer.srv) { DeleteSrv(aTimer.srv); aTimer.srv = 0; }
    if (aTimer.state != kTimerRunning || timerRinging(aTimer, NowUtcMs())) return;
    // the service rings on whole minutes: the first one after the end (local wall time)
    TInt64 dueUtc = timerBackupDue(aTimer);
    TInt64 offset = NowLocal() - NowUtcMs() / 1000;
    offset = ((offset + (offset >= 0 ? 30 : -30)) / 60) * 60;     // whole minutes
    SrvEntry e;
    e.repeat = kRepeatOnce;
    e.dueLocal = dueUtc + offset;
    TBuf<kLabelCap + 8> msg;
    char name[32];
    Text tn(name, sizeof(name));
    if (aTimer.label[0]) tn.add(aTimer.label); else fmtTimerName(aTimer.totalMs, tn);
    UiUtf8(name, msg);
    i32 id = 0;
    if (AddSrv(e, msg, ETrue, id) == KErrNone) aTimer.srv = id;
    }

void CClock::TimerEdited(Timer& aTimer)
    {
    // restarted, paused, reset or +1:00: it may ring again later
    TInt64 now = NowUtcMs();
    if (!timerRinging(aTimer, now))
        {
        TInt k = iRung.Find(aTimer.id);
        if (k >= 0) iRung.Remove(k);
        }
    TimerBackup(aTimer);
    if (!Ringing()) iRinger->Stop();
    UpdateTick();
    Save();
    }

void CClock::DeleteTimer(TInt aId)
    {
    Timer* t = findTimer(iS, aId);
    if (!t) return;
    if (t->srv) DeleteSrv(t->srv);
    TInt k = iRung.Find(aId);
    if (k >= 0) iRung.Remove(k);
    removeTimer(iS, aId);
    if (!Ringing()) iRinger->Stop();
    UpdateTick();
    Save();
    }

TBool CClock::TimerRinging(TInt aId) const
    {
    return iRinger->On() && iRung.Find(aId) >= 0;
    }

TBool CClock::Ringing() const
    {
    if (!iRinger->On()) return EFalse;
    TInt64 now = NowUtcMs();
    for (TInt i = 0; i < iS.timerCount; i++)
        if (timerRinging(iS.timers[i], now) && iRung.Find(iS.timers[i].id) >= 0) return ETrue;
    return EFalse;
    }

void CClock::StopRinging()
    {
    iRinger->Stop();
    }

void CClock::UpdateTick()
    {
    TBool need = EFalse;
    for (TInt i = 0; i < iS.timerCount; i++)
        if (iS.timers[i].state == kTimerRunning) need = ETrue;
    if (need && !iTick->IsActive()) iTick->Start(250000, 250000, TCallBack(TickCb, this));
    if (!need && iTick->IsActive()) iTick->Cancel();
    }

TInt CClock::TickCb(TAny* aSelf)
    {
    static_cast<CClock*>(aSelf)->Tick();
    return 0;
    }

void CClock::Tick()
    {
    TInt64 now = NowUtcMs();
    for (TInt i = 0; i < iS.timerCount; i++)
        {
        Timer& t = iS.timers[i];
        if (!timerRinging(t, now) || iRung.Find(t.id) >= 0) continue;
        // just reached zero
        iRung.Append(t.id);
        if (t.srv) { DeleteSrv(t.srv); t.srv = 0; Save(); }
        if (now - t.endUtc < KRingMs)
            {
            if (!iRinger->On()) iRingStart = now;
            iRinger->Start(iS.vibrate);
            User::ResetInactivityTime();
            iObs.TimerDone(t.id);
            }
        }
    if (iRinger->On() && now - iRingStart > KRingMs)
        {
        iRinger->Stop();
        iObs.ClockChanged();
        }
    if (iRinger->On()) User::ResetInactivityTime();     // keep the screen on while it rings
    }
