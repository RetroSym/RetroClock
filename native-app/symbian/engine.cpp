// engine: see engine.h
#include <e32math.h>
#include "engine.h"
#include "ui_log.h"

static const TReal KLnFriction = -3.2188758;   // ln(0.04): 4% of the speed left after 1 s
static const TReal KMinFling = 300.0;
static const TReal KStopFling = 40.0;
static const TReal KMaxFling = 9000.0;

static TReal Exp(TReal aX)
    {
    TReal r = 0;
    Math::Exp(r, aX);
    return r;
    }

TScroller::TScroller()
    : iN(0), iPos(0), iVel(0), iMax(0), iLastC(0), iStepT(0), iFling(EFalse), iToTarget(EFalse), iTarget(0)
    {
    }

void TScroller::Clamp()
    {
    if (iPos > iMax) iPos = iMax;
    if (iPos < 0) iPos = 0;
    }

void TScroller::SetMax(TInt aMax)
    {
    iMax = aMax < 0 ? 0 : aMax;
    Clamp();
    }

void TScroller::SetPos(TInt aPos)
    {
    iPos = aPos;
    Clamp();
    }

TBool TScroller::Down(TInt64 aT, TInt aC)
    {
    TBool fast = iFling && (iVel > 150 || iVel < -150);
    iFling = EFalse;
    iToTarget = EFalse;
    iLastC = aC;
    iT[0] = aT;
    iC[0] = aC;
    iN = 1;
    return fast;
    }

void TScroller::Drag(TInt64 aT, TInt aC)
    {
    iPos -= (aC - iLastC);
    iLastC = aC;
    Clamp();
    if (iN == KTrail)
        {
        for (TInt i = 1; i < KTrail; i++) { iT[i - 1] = iT[i]; iC[i - 1] = iC[i]; }
        iN--;
        }
    iT[iN] = aT;
    iC[iN] = aC;
    iN++;
    }

void TScroller::Up(TInt64 aT, TInt aC)
    {
    TInt first = -1;
    for (TInt i = 0; i < iN; i++)
        if (aT - iT[i] <= 100000) { first = i; break; }
    if (first < 0) return;
    TInt64 dtUs = aT - iT[first];
    if (dtUs < 10000) return;
    TReal v = (TReal)(aC - iC[first]) * 1000000.0 / (TReal)dtUs;
    if (v > KMaxFling) v = KMaxFling;
    if (v < -KMaxFling) v = -KMaxFling;
    if (v > KMinFling || v < -KMinFling)
        {
        iVel = -v;
        iFling = ETrue;
        iStepT = aT;
        }
    }

void TScroller::AnimateTo(TInt aPos, TInt64 aT)
    {
    if (aPos < 0) aPos = 0;
    if (aPos > iMax) aPos = iMax;
    if (aPos == (TInt)iPos && !iFling) return;
    iTarget = aPos;
    iToTarget = ETrue;
    iFling = EFalse;
    iStepT = aT;
    }

TBool TScroller::Step(TInt64 aT)
    {
    if (!iFling && !iToTarget) return EFalse;
    TReal dt = (TReal)(aT - iStepT) / 1000000.0;
    iStepT = aT;
    if (dt < 0) dt = 0;
    if (dt > 0.1) dt = 0.1;
    if (iToTarget)
        {
        if (iTarget > iMax) iTarget = iMax;
        if (iTarget < 0) iTarget = 0;
        TReal d = iTarget - iPos;
        iPos += d * (1.0 - Exp(-dt * 12.0));
        if (d < 0.75 && d > -0.75) { iPos = iTarget; iToTarget = EFalse; }
        Clamp();
        return ETrue;
        }
    TReal old = iPos;
    iPos += iVel * dt;
    Clamp();
    iVel *= Exp(KLnFriction * dt);
    if (iPos == old || (iVel < KStopFling && iVel > -KStopFling))
        iFling = EFalse;
    return ETrue;
    }

// ------------------------------------------------------------------ animation
TInt EaseOut(TInt t)
    {
    if (t <= 0) return 0;
    if (t >= 1000) return 1000;
    TInt64 u = 1000 - t;
    return 1000 - (TInt)(u * u * u / 1000000);
    }

TInt Lerp(TInt a, TInt b, TInt p)
    {
    return a + (TInt)((TInt64)(b - a) * p / 1000);
    }

TInt TAnim::Linear(TInt64 aNow) const
    {
    if (!iOn) return 1000;
    if (iDur <= 0) return 1000;
    TInt64 d = aNow - iStart;
    if (d <= 0) return 0;
    if (d >= iDur) return 1000;
    return (TInt)(d * 1000 / iDur);
    }

TInt TAnim::Value(TInt64 aNow)
    {
    TInt l = Linear(aNow);
    if (l >= 1000) iOn = EFalse;
    return EaseOut(l);
    }

// ------------------------------------------------------------------ frame timer
CFrameTimer* CFrameTimer::NewL(MFrameClient& aClient, TInt aPeriodUs)
    {
    CFrameTimer* self = new (ELeave) CFrameTimer(aClient, aPeriodUs);
    CleanupStack::PushL(self);
    User::LeaveIfError(self->iTimer.CreateLocal());
    CleanupStack::Pop(self);
    return self;
    }

CFrameTimer::CFrameTimer(MFrameClient& aClient, TInt aPeriodUs)
    : CActive(EPriorityStandard), iClient(aClient), iPeriod(aPeriodUs)   // not High: a slow frame would starve the audio callbacks
    {
    CActiveScheduler::Add(this);
    }

CFrameTimer::~CFrameTimer()
    {
    Cancel();
    iTimer.Close();
    }

void CFrameTimer::Start()
    {
    if (iRunning) return;
    iRunning = ETrue;
    iNext = UiNowUs() + iPeriod;
    Schedule();
    }

void CFrameTimer::Stop()
    {
    iRunning = EFalse;
    Cancel();
    }

void CFrameTimer::Schedule()
    {
    if (IsActive()) return;
    TInt64 now = UiNowUs();
    if (iNext < now - iPeriod) iNext = now;
    TInt64 wait = iNext - now;
    // always leave a gap between frames: with a frame slower than its period the wait was 1 ms, the
    // timer was ready again at once and the sound player's callbacks (open, play end) never ran
    if (wait < 8000) wait = 8000;
    // the client may want fewer frames for a moment (a sound opening: see RingerBusy)
    TInt gap = iClient.MinGapUs();
    if (wait < gap) wait = gap;
    iTimer.HighRes(iStatus, TTimeIntervalMicroSeconds32((TInt)wait));
    SetActive();
    }

void CFrameTimer::RunL()
    {
    if (!iRunning) return;
    iNext += iPeriod;
    iClient.Frame();
    if (iRunning) Schedule();
    }

void CFrameTimer::DoCancel()
    {
    iTimer.Cancel();
    }
