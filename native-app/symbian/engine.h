// engine: kinetic scrolling and the frame clock (from RetroTube's ui_engine, which
// already scrolls at 60 fps on the 808), plus small animation helpers.
#ifndef RC_ENGINE_H
#define RC_ENGINE_H
#include <e32base.h>

class TScroller
    {
public:
    TScroller();
    void SetMax(TInt aMax);
    TInt Max() const { return iMax; }
    TInt Pos() const { return (TInt)iPos; }
    void SetPos(TInt aPos);
    TBool Down(TInt64 aT, TInt aC);      // ETrue: it stopped a fast fling (no tap)
    void Drag(TInt64 aT, TInt aC);
    void Up(TInt64 aT, TInt aC);
    TBool Step(TInt64 aT);
    void AnimateTo(TInt aPos, TInt64 aT);
    TBool Moving() const { return iFling || iToTarget; }
    TBool Fast() const { return iFling && (iVel > 1500 || iVel < -1500); }
    void Stop() { iFling = EFalse; iToTarget = EFalse; }
private:
    enum { KTrail = 8 };
    void Clamp();
    TInt64 iT[KTrail];
    TInt iC[KTrail];
    TInt iN;
    TReal iPos;
    TReal iVel;
    TInt iMax;
    TInt iLastC;
    TInt64 iStepT;
    TBool iFling;
    TBool iToTarget;
    TInt iTarget;
    };

// a 0..1000 progress over a duration with ease-out (cubic)
class TAnim
    {
public:
    TAnim() : iStart(0), iDur(0), iOn(EFalse) {}
    void Start(TInt64 aNow, TInt aDurUs) { iStart = aNow; iDur = aDurUs; iOn = ETrue; }
    TBool On() const { return iOn; }
    void Stop() { iOn = EFalse; }
    // eased progress 0..1000; turns itself off at 1000
    TInt Value(TInt64 aNow);
    TInt Linear(TInt64 aNow) const;
private:
    TInt64 iStart;
    TInt iDur;
    TBool iOn;
    };

TInt EaseOut(TInt aPermille);        // 1 - (1-t)^3
TInt Lerp(TInt a, TInt b, TInt aPermille);

class MFrameClient
    {
public:
    virtual void Frame() = 0;
    virtual TInt MinGapUs() { return 0; }      // the least wait between frames now
    };

class CFrameTimer : public CActive
    {
public:
    static CFrameTimer* NewL(MFrameClient& aClient, TInt aPeriodUs);
    ~CFrameTimer();
    void Start();
    void Stop();
    TBool Running() const { return iRunning; }
private:
    CFrameTimer(MFrameClient& aClient, TInt aPeriodUs);
    void Schedule();
    void RunL();
    void DoCancel();
    MFrameClient& iClient;
    RTimer iTimer;
    TInt iPeriod;
    TInt64 iNext;
    TBool iRunning;
    };
#endif
