// ringer: see ringer.h
#include <hwrmvibra.h>
#include <mda/common/resource.h>   // KMdaRepeatForever
#include "ringer.h"
#include "ui_gfx.h"
#include "ui_log.h"
#include "../core/sounds.h"
#include "../core/clock.h"

// S60 audio policy values (AudioPreference.h) for the alarm clock's audio type, tried when
// ordinary audio is refused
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
    iWavSound = -1;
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
    char u[gl::kToneCap];
    UiToUtf8(aTone, u, sizeof(u));
    iSound = gl::soundIndex(u);
    iVolume = aVolume;
    iRising = aRising;
    iVibrate = aVibrate;
    iAlarmType = EFalse;
    iPending = ENothing;
    iStartUs = NowUs();
    UiLog(_L("ring %d: %S (sound %d) vol %d rising %d vib %d"), (TInt)aMode, &iTone, iSound, aVolume, aRising, aVibrate);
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
    TInt err = KErrNone;
    if (iSound >= 0)
        {
        if (iWavSound != iSound)
            {
            delete iWav;
            iWav = NULL;
            iWavSound = -1;
            TInt n = gl::soundSize(iSound);
            iWav = HBufC8::New(n);
            if (!iWav) err = KErrNoMemory;
            else
                {
                TPtr8 p = iWav->Des();
                p.SetLength(n);
                gl::soundWav(iSound, (gl::u8*)p.Ptr(), n);
                iWavSound = iSound;
                }
            }
        if (err == KErrNone)
            TRAP(err, iPlayer = CMdaAudioPlayerUtility::NewDesPlayerReadOnlyL(*iWav, *this, prio, pref));
        }
    else
        {
        TRAP(err, iPlayer = CMdaAudioPlayerUtility::NewFilePlayerL(iTone, *this, prio, pref));
        }
    if (err != KErrNone)
        {
        iPlayer = NULL;
        UiLog(_L("ringer: open %d (sound %d, alarm type %d)"), err, iSound, iAlarmType);
        Failed(err);
        }
    }

// the ways to play, in order: ordinary audio, the alarm clock's audio type, then (not for a
// preview) the chime the same two ways, then beeps
void CRinger::Failed(TInt aError)
    {
    UiLog(_L("ringer: failed %d (sound %d, alarm type %d, mode %d)"), aError, iSound, iAlarmType, (TInt)iMode);
    if (!iAlarmType) { iAlarmType = ETrue; iPending = EReopen; return; }
    if (iMode == EPreview) { iPending = EEnd; return; }
    if (iSound != 0) { iSound = 0; iAlarmType = EFalse; iPending = EReopen; return; }
    iPending = EBeep;
    }

void CRinger::Beep()
    {
    ClosePlayer();
    if (iBeeper) return;
    TRAPD(err, iBeeper = CMdaAudioToneUtility::NewL(*this, NULL, EMdaPriorityNormal, EMdaPriorityPreferenceTimeAndQuality));
    UiLog(_L("ringer: beeper %d"), err);
    if (err != KErrNone) { iBeeper = NULL; return; }
    iBeeper->PrepareToPlayTone(1760, TTimeIntervalMicroSeconds(250000));
    }

void CRinger::MatoPrepareComplete(TInt aError)
    {
    UiLog(_L("ringer: beeper ready %d"), aError);
    if (!iOn || !iBeeper || aError != KErrNone) return;
    iBeeper->SetVolume(Max(1, iBeeper->MaxVolume() * iVolume / 10));
    iBeeper->SetRepeats(KMdaRepeatForever, TTimeIntervalMicroSeconds(350000));
    iBeeper->Play();
    }

void CRinger::MatoPlayComplete(TInt aError)
    {
    UiLog(_L("ringer: beeper end %d"), aError);
    }

void CRinger::ClosePlayer()
    {
    if (iPlayer)
        {
        if (iReady) iPlayer->Stop();
        iPlayer->Close();
        delete iPlayer;
        iPlayer = NULL;
        }
    iReady = EFalse;
    }

void CRinger::Stop()
    {
    iStep->Cancel();
    iPulse->Cancel();
    ClosePlayer();
    if (iBeeper)
        {
        iBeeper->CancelPlay();
        delete iBeeper;
        iBeeper = NULL;
        }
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
    if (iPending == EBeep) { iPending = ENothing; Beep(); return; }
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
    UiLog(_L("ringer: opened %d (sound %d, alarm type %d)"), aError, iSound, iAlarmType);
    if (!iOn) return;
    if (aError != KErrNone) { Failed(aError); return; }
    iReady = ETrue;
    ApplyVolume();
    UiLog(_L("ringer: playing, volume %d of %d"), iPlayer->MaxVolume() > 0 ? gl::ringVolume(iVolume, iRising, 0, iPlayer->MaxVolume()) : 0, iPlayer->MaxVolume());
    if (iMode != EPreview) iPlayer->SetRepeats(KMdaRepeatForever, TTimeIntervalMicroSeconds(0));
    iPlayer->Play();
    }

void CRinger::MapcPlayComplete(TInt aError)
    {
    UiLog(_L("ringer: play end %d (sound %d, alarm type %d)"), aError, iSound, iAlarmType);
    if (!iOn) return;
    if (aError != KErrNone) { Failed(aError); return; }
    if (iMode == EPreview) { iPending = EEnd; return; }
    // the loop ended (another sound took the speaker): carry on
    if (iReady) iPlayer->Play();
    }
