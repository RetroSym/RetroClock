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

// RetroClock's own entries in the phone's alarm service: they show nothing and ring nothing
// (EAlarmCharacteristicsDoNotNotifyAlarmAlertServer), so the phone's Clock app doesn't list
// them; the service only tells RetroClock and its helper when one falls due.
const TUid KRetroClockCategory = { 0xE7A3D50C };
// ClientData1 of an entry that wakes RetroClock early for a timer: open it in the background
const TInt KWakeEarly = 1;
// The backups and the bedtime reminder use the SDK's clock category: the phone shows them as
// a reminder note with the calendar tone at the profile's volume (not the phone Clock app's
// category 0x101F793A, which would make them the phone's own alarms).
// a timer rings this long in the app, then stays "Time's up" quietly
const TInt64 KRingMs = 2 * 60 * 1000;
_LIT(KHelperExe, "retroclockalarm.exe");
_LIT(KHelperProcess, "retroclockalarm[e7a3d50d]*");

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
    // C:\private\E7A3D50C\clock.txt
    TFileName priv;
    User::LeaveIfError(iFs.PrivatePath(priv));
    iFs.CreatePrivatePath(EDriveC);
    iPath.Copy(_L("C:"));
    iPath.Append(priv);
    iPath.Append(_L("clock.txt"));
    Load();
    iRinger = CRinger::NewL(iFs);
    iTick = CPeriodic::NewL(CActive::EPriorityHigh);
    TInt err = iAs.Connect();
    iAsOk = err == KErrNone;
    UiLog(_L("alarm service: %d"), err);
    if (iAsOk)
        {
        Upgrade();
        Listen();
        StartHelper();
        }
    // timers that ended long ago while the app was closed are over; one that ended a moment
    // ago (the helper opened RetroClock for it) still rings, from Tick
    TInt64 now = NowUtcMs();
    for (TInt i = 0; i < iS.timerCount; i++)
        {
        Timer& t = iS.timers[i];
        if (timerRinging(t, now) && now - t.endUtc >= KRingMs)
            {
            iRung.Append(t.id);
            DeleteSrv(t.srv);
            DeleteSrv(t.srvBackup);
            }
        }
    UpdateTick();
    Save();
    // alarms that fell due while the app was closed ring once the view is there
    iStart = new (ELeave) CAsyncCallBack(TCallBack(StartCb, this), CActive::EPriorityStandard);
    iStart->CallBack();
    }

CClock::~CClock()
    {
    Cancel();
    delete iStart;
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

TInt64 CClock::LocalSecs(const TTime& aTime) const
    {
    return (aTime.Int64() - Epoch().Int64()) / 1000000;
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
TInt CClock::AddSrv(const SrvEntry& aEntry, const TDesC& aMsg, TSrvKind aKind, i32& aId,
        TInt aClientData)
    {
    aId = 0;
    if (!iAsOk) return KErrNotReady;
    TASShdAlarm a;
    a.Message() = aMsg.Left(a.Message().MaxLength());
    a.NextDueTime() = LocalTime(aEntry.dueLocal);
    a.OriginalExpiryTime() = a.NextDueTime();
    if (aKind == EMain)
        {
        a.Category() = KRetroClockCategory;
        a.Characteristics().Set(EAlarmCharacteristicsDoNotNotifyAlarmAlertServer);
        a.ClientData1() = aClientData;      // KWakeEarly: the helper opens RetroClock behind
        }
    else
        a.Category() = KASCliCategoryClock;
    switch (aEntry.repeat)
        {
    case kRepeatDaily: a.RepeatDefinition() = EAlarmRepeatDefintionRepeatDaily; break;
    case kRepeatWeekly: a.RepeatDefinition() = EAlarmRepeatDefintionRepeatWeekly; break;
    default: a.RepeatDefinition() = EAlarmRepeatDefintionRepeatOnce; break;
        }
    TInt err = iAs.AlarmAdd(a);
    if (err == KErrNone) aId = a.Id();
    UiLog(_L("alarm add %d -> id %d (kind %d)"), err, (TInt)aId, (TInt)aKind);
    return err;
    }

void CClock::DeleteSrv(i32& aId)
    {
    if (!aId) return;
    if (iAsOk)
        {
        TInt err = iAs.AlarmDelete(aId);
        UiLog(_L("alarm delete %d: %d"), (TInt)aId, err);
        }
    aId = 0;
    }

void CClock::ClearSrv(i32* aIds, TInt& aCount)
    {
    for (TInt i = 0; i < aCount; i++) DeleteSrv(aIds[i]);
    aCount = 0;
    }

// whether an entry still waits, has fallen due, or is gone (deleted, switched off)
CClock::TSrvState CClock::SrvState(i32 aId, TInt64* aDueLocal)
    {
    if (!aId || !iAsOk) return ESrvGone;
    TASShdAlarm a;
    if (iAs.GetAlarmDetails(aId, a) != KErrNone) return ESrvGone;
    if (a.Status() != EAlarmStatusEnabled) return ESrvGone;
    if (aDueLocal) *aDueLocal = LocalSecs(a.NextDueTime());
    switch (a.State())
        {
    case EAlarmStateWaitingToNotify:
    case EAlarmStateNotifying:
    case EAlarmStateNotified:
        return ESrvDue;
    default:
        return ESrvWaiting;
        }
    }

TBool CClock::SrvActive(i32 aId)
    {
    return SrvState(aId) == ESrvWaiting;
    }

// the helper that opens RetroClock when an alarm falls due while it is closed
void CClock::StartHelper()
    {
    TFindProcess f(KHelperProcess);
    TFullName n;
    if (f.Next(n) == KErrNone) return;
    RProcess p;
    TInt err = p.Create(KHelperExe, KNullDesC);
    if (err == KErrNone) { p.Resume(); p.Close(); }
    UiLog(_L("helper start: %d"), err);
    }

void CClock::AlarmText(const Alarm& aAlarm, TDes& aOut) const
    {
    TBuf<kLabelCap> label;
    UiUtf8(aAlarm.label, label);
    if (!label.Length()) label.Copy(aAlarm.wake ? _L("Wake up") : _L("Alarm"));
    aOut.Copy(label.Left(aOut.MaxLength()));
    }

// the next ring: one entry at that time (it wakes RetroClock) and the backup a minute later
void CClock::PlanAlarm(Alarm& aAlarm)
    {
    DeleteSrv(aAlarm.srvMain);
    DeleteSrv(aAlarm.srvBackup);
    if (!aAlarm.on || !iAsOk) return;
    SrvEntry e;
    e.repeat = kRepeatOnce;
    e.dueLocal = alarmNextDue(aAlarm, NowLocal());
    TBuf<kLabelCap + 24> msg;
    AlarmText(aAlarm, msg);
    TInt err = AddSrv(e, msg, EMain, aAlarm.srvMain);
    if (err == KErrNone && iS.backup)
        {
        e.dueLocal += 60;
        msg.Append(_L(" (open RetroClock)"));
        AddSrv(e, msg, EBackup, aAlarm.srvBackup);
        }
    if (err != KErrNone)
        {
        aAlarm.on = EFalse;
        TBuf<80> t;
        t.Format(_L("Couldn't set the alarm (error %d)"), err);
        iObs.ClockNote(t);
        }
    }

void CClock::ClearAlarm(Alarm& aAlarm)
    {
    DeleteSrv(aAlarm.srvMain);
    DeleteSrv(aAlarm.srvBackup);
    DeleteSrv(aAlarm.srvSnooze);
    DeleteSrv(aAlarm.srvSnoozeBackup);
    aAlarm.snoozeUntil = 0;
    }

void CClock::SetSnooze(Alarm& aAlarm)
    {
    DeleteSrv(aAlarm.srvSnooze);
    DeleteSrv(aAlarm.srvSnoozeBackup);
    if (!aAlarm.snoozeUntil) return;
    SrvEntry e;
    e.repeat = kRepeatOnce;
    e.dueLocal = aAlarm.snoozeUntil;
    TBuf<kLabelCap + 24> msg;
    AlarmText(aAlarm, msg);
    if (AddSrv(e, msg, EMain, aAlarm.srvSnooze) != KErrNone)
        {
        aAlarm.snoozeUntil = 0;
        iObs.ClockNote(_L("Couldn't snooze the alarm"));
        return;
        }
    if (iS.backup)
        {
        e.dueLocal += 60;
        msg.Append(_L(" (open RetroClock)"));
        AddSrv(e, msg, EBackup, aAlarm.srvSnoozeBackup);
        }
    }

void CClock::AlarmEdited(Alarm& aAlarm)
    {
    if (!aAlarm.on)
        {
        ClearAlarm(aAlarm);
        if (iRingAlarm == aAlarm.id) EndAlarm();
        }
    else
        PlanAlarm(aAlarm);
    Save();
    }

void CClock::CancelSnooze(Alarm& aAlarm)
    {
    aAlarm.snoozeUntil = 0;
    SetSnooze(aAlarm);
    if (!aAlarm.days && !aAlarm.srvMain) aAlarm.on = EFalse;   // a one-time alarm is over
    Save();
    }

void CClock::DeleteAlarm(TInt aId)
    {
    Alarm* a = findAlarm(iS, aId);
    if (!a) return;
    ClearAlarm(*a);
    if (iRingAlarm == aId) EndAlarm();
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
        err = AddSrv(e[i], _L("Time for bed"), EQuiet, id);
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

// 0.1.x handed alarms to the phone's own Clock alarms, and timers' backups were the phone's
// alarms too: delete those; CheckAlarms sets RetroClock's own entries.
void CClock::Upgrade()
    {
    if (iS.version >= 2) return;
    for (TInt i = 0; i < iS.alarmCount; i++)
        ClearSrv(iS.alarms[i].srv, iS.alarms[i].srvCount);
    for (TInt i = 0; i < iS.timerCount; i++)
        {
        Timer& t = iS.timers[i];
        if (t.srv) TimerBackup(t);
        }
    iS.version = 2;
    UiLog(_L("upgraded the save file to version 2"));
    }

TInt CClock::StartCb(TAny* aSelf)
    {
    static_cast<CClock*>(aSelf)->CheckAlarms();
    return 0;
    }

// Looks at every alarm's entries: one that fell due rings (if it isn't too late) and the
// alarm's next ring is set; one that went missing is set again.
void CClock::CheckAlarms()
    {
    if (!iAsOk) return;
    TBool changed = EFalse;
    TInt64 now = NowLocal();
    TInt64 late = (TInt64)iS.silenceMin * 60;
    for (TInt i = 0; i < iS.alarmCount; i++)
        {
        Alarm& a = iS.alarms[i];
        TInt64 due = 0;
        TBool ring = EFalse;
        TInt64 ringDue = 0;
        // the snooze
        if (a.srvSnooze || a.snoozeUntil)
            {
            TSrvState st = SrvState(a.srvSnooze, &due);
            if (st == ESrvDue)
                {
                DeleteSrv(a.srvSnooze);
                DeleteSrv(a.srvSnoozeBackup);
                a.snoozeUntil = 0;
                ring = ETrue;
                ringDue = due;
                changed = ETrue;
                }
            else if (st == ESrvGone)
                {
                if (a.snoozeUntil > now) SetSnooze(a);
                else
                    {
                    if (a.snoozeUntil && now - a.snoozeUntil < late) { ring = ETrue; ringDue = a.snoozeUntil; }
                    a.snoozeUntil = 0;
                    DeleteSrv(a.srvSnoozeBackup);
                    }
                changed = ETrue;
                }
            }
        // the alarm's own ring
        if (a.on)
            {
            TSrvState st = SrvState(a.srvMain, &due);
            if (st == ESrvDue)
                {
                DeleteSrv(a.srvMain);
                DeleteSrv(a.srvBackup);
                if (!a.days) a.on = EFalse;     // a one-time alarm is done
                else PlanAlarm(a);
                ring = ETrue;
                ringDue = due;
                changed = ETrue;
                }
            else if (st == ESrvGone)
                {
                UiLog(_L("alarm %d: entry missing, setting it again"), a.id);
                PlanAlarm(a);
                changed = ETrue;
                }
            else if (iS.backup != (a.srvBackup != 0))
                {
                PlanAlarm(a);                   // Settings > Backup changed
                changed = ETrue;
                }
            }
        else if (a.srvMain || a.srvBackup)
            {
            DeleteSrv(a.srvMain);
            DeleteSrv(a.srvBackup);
            changed = ETrue;
            }
        if (ring)
            {
            if (now - ringDue < late && !iRingAlarm) RingAlarm(a, ringDue);
            else
                {
                UiLog(_L("alarm %d missed (due %d s ago)"), a.id, (TInt)(now - ringDue));
                if (now - ringDue >= late)
                    {
                    TBuf<80> t;
                    TBuf<kLabelCap> label;
                    AlarmText(a, label);
                    t.Format(_L("Missed: %S"), &label);
                    iObs.ClockNote(t);
                    }
                }
            }
        }
    CheckBedtime();
    if (changed)
        {
        Save();
        iObs.ClockChanged();
        }
    }

void CClock::CheckBedtime()
    {
    Bedtime& b = iS.bed;
    for (TInt i = 0; i < b.srvCount && b.reminder; i++)
        if (SrvState(b.srv[i]) == ESrvGone)
            {
            UiLog(_L("bedtime entry missing, setting it again"));
            BedtimeEdited();
            iObs.ClockChanged();
            return;
            }
    }

void CClock::RingAlarm(Alarm& aAlarm, TInt64 aDueLocal)
    {
    UiLog(_L("alarm %d rings (due %d s ago)"), aAlarm.id, (TInt)(NowLocal() - aDueLocal));
    iRingAlarm = aAlarm.id;
    iRingStart = NowUtcMs();
    TFileName tone;
    UiUtf8(aAlarm.tone, tone);
    TInt id = aAlarm.id;
    TInt volume = aAlarm.volume;
    TBool rising = aAlarm.rising, vibrate = aAlarm.vibrate;
    User::ResetInactivityTime();
    UpdateTick();
    // RetroClock to the front and the keylock off first, then the sound: the phone may hold a
    // sound back while it is locked (the ringer tries again until it plays)
    iObs.AlarmRinging(id);
    if (iRingAlarm == id) iRinger->StartAlarm(tone, volume, rising, vibrate);
    }

void CClock::EndAlarm()
    {
    if (!iRingAlarm) return;
    iRingAlarm = 0;
    iRinger->Stop();
    UpdateTick();
    iObs.AlarmDone();
    }

void CClock::Snooze()
    {
    Alarm* a = findAlarm(iS, iRingAlarm);
    if (a)
        {
        // whole minutes: the alarm service keeps minutes
        TInt64 t = NowLocal() + (TInt64)iS.snoozeMin * 60;
        a->snoozeUntil = t - t % 60;
        SetSnooze(*a);
        if (a->snoozeUntil)
            {
            Civil c;
            civilFromSecs(a->snoozeUntil, c);
            char b[24];
            Text tx(b, sizeof(b));
            fmtClockLine(c.h, c.mi, iS.h24, tx);
            TBuf<48> note;
            note.Copy(_L("Snoozed until "));
            TBuf<24> when;
            UiUtf8(b, when);
            note.Append(when);
            iObs.ClockNote(note);
            }
        }
    EndAlarm();
    Save();
    iObs.ClockChanged();
    }

void CClock::Dismiss()
    {
    Alarm* a = findAlarm(iS, iRingAlarm);
    if (a)
        {
        a->snoozeUntil = 0;
        SetSnooze(*a);
        }
    EndAlarm();
    Save();
    iObs.ClockChanged();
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
    if (ev == EAlarmChangeEventSystemDateTimeChanged) LocaleChanged();
    // an entry fell due, was changed or deleted, or the phone's clock changed
    if (ev == EAlarmChangeEventTimerExpired || ev == EAlarmChangeEventAlarmDeletion
        || ev == EAlarmChangeEventState || ev == EAlarmChangeEventStatus
        || ev == EAlarmChangeEventSystemDateTimeChanged)
        CheckAlarms();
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
// an entry a little before the end that opens RetroClock behind whatever is on screen, so it
// rings on the second; and the phone's reminder a minute after the end, in case it could not
void CClock::TimerBackup(Timer& aTimer)
    {
    DeleteSrv(aTimer.srv);
    DeleteSrv(aTimer.srvBackup);
    TInt64 now = NowUtcMs();
    if (aTimer.state != kTimerRunning || timerRinging(aTimer, now)) return;
    // the service rings on whole minutes (local wall time)
    TInt64 offset = NowLocal() - now / 1000;
    offset = ((offset + (offset >= 0 ? 30 : -30)) / 60) * 60;     // whole minutes
    TInt64 wakeUtc = timerWakeDue(aTimer, now);
    TInt64 dueUtc = timerBackupDue(aTimer);
    SrvEntry e;
    e.repeat = kRepeatOnce;
    e.dueLocal = (wakeUtc ? wakeUtc : dueUtc) + offset;
    TBuf<kLabelCap + 24> msg;
    char name[32];
    Text tn(name, sizeof(name));
    if (aTimer.label[0]) tn.add(aTimer.label); else fmtTimerName(aTimer.totalMs, tn);
    UiUtf8(name, msg);
    if (AddSrv(e, msg, EMain, aTimer.srv, wakeUtc ? KWakeEarly : 0) == KErrNone && iS.backup)
        {
        e.dueLocal = dueUtc + offset + 60;
        msg.Append(_L(" (open RetroClock)"));
        AddSrv(e, msg, EBackup, aTimer.srvBackup);
        }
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
    if (!Ringing() && !iRingAlarm) iRinger->Stop();
    UpdateTick();
    Save();
    }

void CClock::DeleteTimer(TInt aId)
    {
    Timer* t = findTimer(iS, aId);
    if (!t) return;
    DeleteSrv(t->srv);
    DeleteSrv(t->srvBackup);
    TInt k = iRung.Find(aId);
    if (k >= 0) iRung.Remove(k);
    removeTimer(iS, aId);
    if (!Ringing() && !iRingAlarm) iRinger->Stop();
    UpdateTick();
    Save();
    }

TBool CClock::TimerRinging(TInt aId) const
    {
    return !iRingAlarm && iRinger->On() && iRung.Find(aId) >= 0;
    }

TBool CClock::Ringing() const
    {
    if (iRingAlarm || !iRinger->On()) return EFalse;
    TInt64 now = NowUtcMs();
    for (TInt i = 0; i < iS.timerCount; i++)
        if (timerRinging(iS.timers[i], now) && iRung.Find(iS.timers[i].id) >= 0) return ETrue;
    return EFalse;
    }

void CClock::StopRinging()
    {
    if (!iRingAlarm) iRinger->Stop();
    }

TInt CClock::RingVolumeStep(TInt aDir)
    {
    if (!iRinger->On()) return 0;
    iRinger->SetVolume(iRinger->Level() + aDir);
    UiLog(_L("ring volume %d"), iRinger->Volume());
    return iRinger->Volume();
    }

void CClock::UpdateTick()
    {
    TBool need = iRingAlarm != 0;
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
    // an alarm stops by itself after Settings > Silence after
    if (iRingAlarm)
        {
        if (now - iRingStart > (TInt64)iS.silenceMin * 60000)
            {
            UiLog(_L("alarm %d silenced after %d min"), iRingAlarm, iS.silenceMin);
            Alarm* a = findAlarm(iS, iRingAlarm);
            EndAlarm();
            if (a)
                {
                TBuf<80> t;
                TBuf<kLabelCap> label;
                AlarmText(*a, label);
                t.Format(_L("%S stopped after %d min"), &label, iS.silenceMin);
                iObs.ClockNote(t);
                }
            iObs.ClockChanged();
            }
        else
            User::ResetInactivityTime();        // keep the screen on while it rings
        return;
        }
    for (TInt i = 0; i < iS.timerCount; i++)
        {
        Timer& t = iS.timers[i];
        if (!timerRinging(t, now) || iRung.Find(t.id) >= 0) continue;
        // just reached zero
        iRung.Append(t.id);
        if (t.srv || t.srvBackup) { DeleteSrv(t.srv); DeleteSrv(t.srvBackup); Save(); }
        if (now - t.endUtc < KRingMs)
            {
            if (!iRinger->On()) iRingStart = now;
            User::ResetInactivityTime();
            // RetroClock to the front and the keylock off first, then the sound (as an alarm)
            iObs.TimerDone(t.id);
            if (!iRingAlarm) iRinger->Start(iS.vibrate);
            }
        }
    if (iRinger->On() && now - iRingStart > KRingMs)
        {
        iRinger->Stop();
        iObs.ClockChanged();
        }
    if (iRinger->On()) User::ResetInactivityTime();     // keep the screen on while it rings
    }
