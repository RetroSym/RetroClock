// alarmhelper (retroclockalarm.exe): a tiny background program with no screen of its own.
// RetroClock rings its alarms itself, so something has to open RetroClock when one of its
// alarms falls due while it is closed: this waits on the phone's alarm service and, when an
// alarm with RetroClock's category falls due and RetroClock isn't running, starts it.
// RetroClock starts this when it opens; a self-signed app can't start by itself after a
// phone restart, so until RetroClock is opened again the phone's own reminder (a minute
// later, when "Backup" is on in Settings) stands in.
#include <e32base.h>
#include <asclisession.h>
#include <asshdalarm.h>
#include <asshddefs.h>
#include <apgcli.h>
#include <apacmdln.h>

const TUid KRetroClockCategory = { 0xE7A3D50C };
// ClientData1 of an entry that wakes RetroClock early for a timer: open it in the background
const TInt KWakeEarly = 1;
_LIT(KAppExe, "retroclock.exe");
_LIT(KAppProcess, "retroclock[e7a3d50c]*");
_LIT(KSelfProcess, "retroclockalarm[e7a3d50d]*");

class CWatch : public CActive
    {
public:
    CWatch() : CActive(EPriorityStandard) { CActiveScheduler::Add(this); }
    ~CWatch() { Cancel(); iAs.Close(); }
    void StartL()
        {
        User::LeaveIfError(iAs.Connect());
        Listen();
        }
private:
    void Listen()
        {
        iAs.NotifyChange(iStatus, iId);
        SetActive();
        }
    static TBool AppRunning()
        {
        TFindProcess f(KAppProcess);
        TFullName n;
        return f.Next(n) == KErrNone;
        }
    void Launch(TBool aBehind)
        {
        RApaLsSession ls;
        if (ls.Connect() != KErrNone) return;
        CApaCommandLine* cmd = NULL;
        TRAPD(err, cmd = CApaCommandLine::NewL());
        if (err == KErrNone)
            {
            TRAP(err, cmd->SetExecutableNameL(KAppExe));
            cmd->SetCommandL(aBehind ? EApaCommandBackground : EApaCommandRun);
            if (err == KErrNone) err = ls.StartApp(*cmd);
            delete cmd;
            }
        ls.Close();
        if (err != KErrNone)
            {
            // without the app list (rare): start the program directly
            RProcess p;
            if (p.Create(KAppExe, KNullDesC) == KErrNone) { p.Resume(); p.Close(); }
            }
        }
    void RunL()
        {
        TInt ev = iStatus.Int();
        if (ev < 0)
            {
            // the alarm service went away (shutting down): try again in a moment
            User::After(2000000);
            iAs.Close();
            if (iAs.Connect() != KErrNone) { CActiveScheduler::Stop(); return; }
            Listen();
            return;
            }
        TAlarmId id = iId;
        Listen();
        if (ev != EAlarmChangeEventTimerExpired && ev != EAlarmChangeEventSoundPlaying) return;
        TASShdAlarm a;
        if (iAs.GetAlarmDetails(id, a) != KErrNone) return;
        if (a.Category() != KRetroClockCategory) return;
        if (!AppRunning()) Launch(a.ClientData1() == KWakeEarly);
        }
    void DoCancel() { iAs.NotifyChangeCancel(); }
    TInt RunError(TInt /*aError*/) { return KErrNone; }
    RASCliSession iAs;
    TAlarmId iId;
    };

static TBool AlreadyRunning()
    {
    TFindProcess f(KSelfProcess);
    TFullName n;
    TInt count = 0;
    while (f.Next(n) == KErrNone) count++;
    return count > 1;           // this process is one of them
    }

static void RunL()
    {
    if (AlreadyRunning()) return;
    CActiveScheduler* s = new (ELeave) CActiveScheduler;
    CleanupStack::PushL(s);
    CActiveScheduler::Install(s);
    CWatch* w = new (ELeave) CWatch;
    CleanupStack::PushL(w);
    w->StartL();
    CActiveScheduler::Start();
    CleanupStack::PopAndDestroy(2, s);
    }

GLDEF_C TInt E32Main()
    {
    __UHEAP_MARK;
    CTrapCleanup* tc = CTrapCleanup::New();
    if (!tc) return KErrNoMemory;
    RThread().SetPriority(EPriorityMuchLess);
    TRAPD(err, RunL());
    delete tc;
    __UHEAP_MARKEND;
    return err;
    }
