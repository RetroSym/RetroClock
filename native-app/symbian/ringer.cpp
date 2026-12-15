// ringer: see ringer.h
#include <hwrmvibra.h>
#include <mda/common/resource.h>   // KMdaRepeatForever
#include "ringer.h"
#include "ui_log.h"
#include "../core/chime.h"
#include "../core/clock.h"

// S60 audio policy values (AudioPreference.h): the alarm clock's audio type plays in every
// profile, Silent included
const TInt KAlarmPriority = 95;             // KAudioPriorityAlarm
const TInt KPreviewPriority = 60;           // KAudioPriorityPreview
const TUint KAlarmClockPref = 0x01220001;   // KAudioPrefAlarmClock
const TInt KStepUs = 250000;
const TInt64 KPreviewMaxUs = 10000000;

static TInt64 NowUs()
    {
    TTime t;
    t.UniversalTime();
    return t.Int64();
    }

CRinger* CRinger::NewL()
    {
    CRinger* self = new (ELeave) CRinger;
    CleanupStack::PushL(self);
    self->ConstructL();
    CleanupStack::Pop(self);
    return self;
    }

void CRinger::ConstructL()
    {
    iWav = HBufC8::NewL(gl::chimeSize());
    TPtr8 p = iWav->Des();
    p.SetLength(gl::chimeSize());
    gl::chimeWav((gl::u8*)p.Ptr(), p.Length());
    iPulse = CPeriodic::NewL(CActive::EPriorityStandard);
    iStep = CPeriodic::NewL(CActive::EPriorityStandard);
    TRAPD(err, iVibra = CHWRMVibra::NewL());
    if (err != KErrNone) { iVibra = NULL; UiLog(_L("ringer: no vibra %d"), err); }
    }

CRinger::~CRinger()
    {
    Stop();
    delete iVibra;
    delete iPulse;
    delete iStep;
    delete iWav;
    }

void CRinger::StartAlarm(const TDesC& aTone, TInt aVolume, TBool aRising, TBool aVibrate)
    {
    Begin(EAlarm, aTone, aVolume, aRising, aVibrate);
    }

void CRinger::Start(TBool aVibrate)
    {
    if (iOn && iMode == ETimer) return;
    Begin(ETimer, KNullDesC, 10, EFalse, aVibrate);
    }

void CRinger::Preview(const TDesC& aTone, TInt aVolume)
    {
    Begin(EPreview, aTone, aVolume, EFalse, EFalse);
    }

void CRinger::Begin(TMode aMode, const TDesC& aTone, TInt aVolume, TBool aRising, TBool aVibrate)
    {
    Stop();
    iOn = ETrue;
    iMode = aMode;
    iTone.Copy(aTone.Left(iTone.MaxLength()));
    iSilent = aTone.Compare(_L("-")) == 0;
    iChime = !iSilent && aTone.Length() == 0;
    iVolume = aVolume;
    iRising = aRising;
    iVibrate = aVibrate;
    iAlarmType = ETrue;
    iPending = ENothing;
    iStartUs = NowUs();
    UiLog(_L("ring %d: %S vol %d rising %d vib %d"), (TInt)aMode, &iTone, aVolume, aRising, aVibrate);
    if (!iSilent) Open();
    iStep->Start(KStepUs, KStepUs, TCallBack(StepCb, this));
    if (iVibrate && iVibra) iPulse->Start(0, 1600000, TCallBack(PulseCb, this));
    }

// opening is asynchronous: playing starts in MapcInitComplete
void CRinger::Open()
    {
    ClosePlayer();
    TInt prio = iAlarmType ? (iMode == EPreview ? KPreviewPriority : KAlarmPriority) : EMdaPriorityNormal;
    TMdaPriorityPreference pref = iAlarmType ? (TMdaPriorityPreference)KAlarmClockPref
                                             : EMdaPriorityPreferenceTimeAndQuality;
    TInt err;
    if (iChime)
        {
        TRAP(err, iPlayer = CMdaAudioPlayerUtility::NewDesPlayerReadOnlyL(*iWav, *this, prio, pref));
        }
    else
        {
        TRAP(err, iPlayer = CMdaAudioPlayerUtility::NewFilePlayerL(iTone, *this, prio, pref));
        }
    if (err != KErrNone)
        {
        iPlayer = NULL;
        UiLog(_L("ringer: open %d (chime %d, alarm type %d)"), err, iChime, iAlarmType);
        if (!iChime && iMode != EPreview) { iChime = ETrue; Open(); }
        }
    }

void CRinger::ClosePlayer()
    {
    if (!iPlayer) return;
    if (iReady) iPlayer->Stop();
    iPlayer->Close();
    delete iPlayer;
    iPlayer = NULL;
    iReady = EFalse;
    }

void CRinger::Stop()
    {
    iStep->Cancel();
    iPulse->Cancel();
    ClosePlayer();
    if (iVibra && iOn && iVibrate) { TRAP_IGNORE(iVibra->StopVibraL()); }
    iOn = EFalse;
    }

void CRinger::ApplyVolume()
    {
    if (!iPlayer || !iReady) return;
    TInt64 ms = (NowUs() - iStartUs) / 1000;
    iPlayer->SetVolume(gl::ringVolume(iVolume, iRising, ms, iPlayer->MaxVolume()));
    }

TInt CRinger::StepCb(TAny* aSelf)
    {
    static_cast<CRinger*>(aSelf)->Step();
    return 0;
    }

void CRinger::Step()
    {
    if (!iOn) return;
    if (iPending == EEnd || (iMode == EPreview && NowUs() - iStartUs > KPreviewMaxUs)) { Stop(); return; }
    if (iPending == EReopen) { iPending = ENothing; Open(); return; }
    if (iRising) ApplyVolume();
    }

TInt CRinger::PulseCb(TAny* aSelf)
    {
    CRinger* r = static_cast<CRinger*>(aSelf);
    if (r->iOn && r->iVibra) { TRAP_IGNORE(r->iVibra->StartVibraL(700)); }
    return 0;
    }

void CRinger::MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds& /*aDuration*/)
    {
    UiLog(_L("ringer: opened %d (chime %d, alarm type %d)"), aError, iChime, iAlarmType);
    if (!iOn) return;
    if (aError != KErrNone)
        {
        if (iAlarmType) { iAlarmType = EFalse; iPending = EReopen; return; }    // as ordinary audio
        if (!iChime && iMode != EPreview) { iChime = ETrue; iAlarmType = ETrue; iPending = EReopen; return; }
        if (iMode == EPreview) iPending = EEnd;
        return;
        }
    iReady = ETrue;
    ApplyVolume();
    if (iMode != EPreview) iPlayer->SetRepeats(KMdaRepeatForever, TTimeIntervalMicroSeconds(0));
    iPlayer->Play();
    }

void CRinger::MapcPlayComplete(TInt aError)
    {
    UiLog(_L("ringer: play end %d (alarm type %d)"), aError, iAlarmType);
    if (!iOn) return;
    if (aError != KErrNone && iAlarmType)
        {
        // the phone turned the alarm audio type down: play as ordinary audio
        iAlarmType = EFalse;
        iPending = EReopen;
        return;
        }
    if (iMode == EPreview) { iPending = EEnd; return; }
    if (aError != KErrNone && !iChime) { iChime = ETrue; iAlarmType = ETrue; iPending = EReopen; return; }
    // the loop ended (another sound took the speaker): carry on
    if (iReady && aError == KErrNone) iPlayer->Play();
    }
