// ringer: see ringer.h
#include <hwrmvibra.h>
#include <mda/common/resource.h>   // KMdaRepeatForever
#include "ringer.h"
#include "ui_gfx.h"
#include "ui_log.h"
#include "../core/sounds.h"
#include "../core/clock.h"

// S60 audio policy values (AudioPreference.h) for the alarm clock's audio type: lets a ring play
// with the screen locked (0.2.3 lost this and the sound waited for the lock to be slid open)
const TInt KAlarmPriority = 95;             // KAudioPriorityAlarm
const TUint KAlarmClockPref = 0x01220001;   // KAudioPrefAlarmClock
const TInt KStepUs = 250000;
const TInt64 KPreviewMaxUs = 10000000;
const TInt64 KOpenMaxUs = 5000000;          // an open that takes longer counts as failed
const TInt64 KBeepReadyMaxUs = 3000000;
const TInt KBeepAfter = 2;                  // failed tries before the beeper joins in
const TInt KChimeAfter = 2;                 // failed tries of a song before the chime
const TInt64 KSettleUs = 400000;            // after a player is closed, before the next one opens
const TInt64 KQuietUs = 600000;             // the screen draws slowly this long after a close

static TInt64 NowUs()
    {
    TTime t;
    t.UniversalTime();
    return t.Int64();
    }

// The phone's sound system opens and closes players in threads of a lower priority than the
// app in front: while RetroClock drew 60 frames a second (the ring page, a preview's sound
// page, the song search) they got no CPU and the open hung until RetroClock went to the
// background (the keylock slid open). So while a player opens or has just closed, the screen
// draws slowly and the song search waits (RingerBusy), shared by both ringers.
static TInt gOpening = 0;                   // players waiting for MapcInitComplete
static TInt64 gClosedUs = 0;                // when the last player was closed
TBool RingerBusy()
    {
    return gOpening > 0 || NowUs() < gClosedUs + KQuietUs;
    }

CRinger* CRinger::NewL(RFs& aFs)
    {
    CRinger* self = new (ELeave) CRinger(aFs);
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
    iVolume = Max(1, Min(10, aVolume));
    iRising = aRising;
    iVibrate = aVibrate;
    iFails = 0;
    iRetryUs = 0;
    iBeepRetryUs = 0;
    iEnd = EFalse;
    iStartUs = NowUs();
    UiLog(_L("ring %d: %S (sound %d) vol %d rising %d vib %d"), (TInt)aMode, &iTone, iSound, iVolume, aRising, aVibrate);
    if (!iSilent) Open();
    iStep->Start(KStepUs, KStepUs, TCallBack(StepCb, this));
    if (iVibrate && iVibra) iPulse->Start(0, 1600000, TCallBack(PulseCb, this));
    }

// "E:\private\E7A3D50C\sounds\bell.wav", on the drive RetroClock is installed on
TBool CRinger::SoundFile(TInt aSound, TDes& aPath)
    {
    TFileName priv;
    if (iFs.PrivatePath(priv) != KErrNone) return EFalse;
    TFileName me = RProcess().FileName();
    TParsePtrC exe(me);
    TBuf<32> name;
    UiUtf8(gl::soundFile(aSound), name);
    if (!name.Length()) return EFalse;
    aPath.Copy(exe.Drive());
    aPath.Append(priv);
    aPath.Append(_L("sounds\\"));
    aPath.Append(name);
    TEntry e;
    return iFs.Entry(aPath, e) == KErrNone && e.iSize > 44;
    }

// the installed wav of a sound, read into memory: the audio server cannot open a file in
// RetroClock's private folder (the open hangs), a player on a descriptor works
TBool CRinger::LoadSoundFile(TInt aSound)
    {
    TFileName f;
    if (!SoundFile(aSound, f)) return EFalse;
    RFile file;
    if (file.Open(iFs, f, EFileRead | EFileShareReadersOnly) != KErrNone) return EFalse;
    TInt size = 0;
    TBool ok = EFalse;
    if (file.Size(size) == KErrNone && size > 44 && size < 4 * 1024 * 1024)
        {
        HBufC8* b = HBufC8::New(size);
        if (b)
            {
            TPtr8 p = b->Des();
            if (file.Read(p) == KErrNone && p.Length() == size)
                {
                delete iWav;
                iWav = b;
                iWavSound = aSound;
                ok = ETrue;
                }
            else delete b;
            }
        }
    file.Close();
    return ok;
    }

void CRinger::SetOpening(TBool aOn)
    {
    if (aOn && !iOpening) gOpening++;
    if (!aOn && iOpening) gOpening--;
    iOpening = aOn;
    }

// opening is asynchronous: playing starts in MapcInitComplete
void CRinger::Open()
    {
    ClosePlayer();
    // the last player (this ringer's or the other's) is still going away: open a moment later
    TInt64 now = NowUs();
    if (now < gClosedUs + KSettleUs)
        {
        iRetryUs = gClosedUs + KSettleUs;
        UiLog(_L("ringer: open in %d ms (a player just closed)"), (TInt)((iRetryUs - now) / 1000));
        return;
        }
    TInt err = KErrNone;
    SetOpening(ETrue);
    iOpenUs = now;
    iOpenFrames = gHbFrames;
    TBool ring = iMode != EPreview;
    TInt prio = ring ? KAlarmPriority : EMdaPriorityNormal;
    TMdaPriorityPreference pref = ring ? (TMdaPriorityPreference)KAlarmClockPref
                                       : EMdaPriorityPreferenceTimeAndQuality;
    if (iSound >= 0)
        {
        if (iWavSound != iSound && !LoadSoundFile(iSound))
            {
            // no installed file: make the sound in code (slow the first time, then kept)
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
            {
            TRAP(err, iPlayer = CMdaAudioPlayerUtility::NewDesPlayerReadOnlyL(*iWav, *this, prio, pref));
            }
        }
    else
        {
        TRAP(err, iPlayer = CMdaAudioPlayerUtility::NewFilePlayerL(iTone, *this, prio, pref));
        }
    if (err != KErrNone)
        {
        iPlayer = NULL;
        Failed(err);
        }
    }

// never deletes the player (this may be inside its callback): Step closes it and tries again
void CRinger::Failed(TInt aError)
    {
    if (iOpening)
        {
        // how long it waited and how much the screen drew meanwhile (should be a few frames)
        UiLog(_L("ringer: open gave up after %d ms, %d frames, busy %d"), (TInt)((NowUs() - iOpenUs) / 1000),
              gHbFrames - iOpenFrames, gOpening);
        }
    SetOpening(EFalse);
    iReady = EFalse;
    iFails++;
    UiLog(_L("ringer: failed %d (sound %d, try %d, mode %d)"), aError, iSound, iFails, (TInt)iMode);
    if (iMode == EPreview)
        {
        if (iFails >= 2) { iEnd = ETrue; return; }
        iRetryUs = NowUs() + 300000;
        return;
        }
    // a song or sound file that won't play: the chime instead
    if (iSound < 0 && (aError == KErrNotFound || aError == KErrPathNotFound || aError == KErrNotSupported
                       || aError == KErrCorrupt || iFails >= KChimeAfter))
        iSound = 0;
    TInt64 wait = iFails == 1 ? 500000 : (iFails == 2 ? 1000000 : 3000000);
    iRetryUs = NowUs() + wait;
    }

void CRinger::StartBeep()
    {
    if (iBeeper) return;
    iBeepReady = EFalse;
    iBeepUs = NowUs();
    TRAPD(err, iBeeper = CMdaAudioToneUtility::NewL(*this));
    UiLog(_L("ringer: beeper %d"), err);
    if (err != KErrNone) { iBeeper = NULL; iBeepRetryUs = NowUs() + 3000000; return; }
    iBeeper->PrepareToPlayTone(1760, TTimeIntervalMicroSeconds(250000));
    }

void CRinger::StopBeep()
    {
    if (!iBeeper) return;
    if (iBeepReady) iBeeper->CancelPlay();
    else iBeeper->CancelPrepare();
    delete iBeeper;
    iBeeper = NULL;
    iBeepReady = EFalse;
    }

void CRinger::MatoPrepareComplete(TInt aError)
    {
    UiLog(_L("ringer: beeper ready %d"), aError);
    if (!iOn || !iBeeper) return;
    if (aError != KErrNone) { iBeepRetryUs = NowUs() + 2000000; return; }   // Step deletes it
    iBeepReady = ETrue;
    iBeeper->SetVolume(Max(1, iBeeper->MaxVolume() * iVolume / 10));
    iBeeper->SetRepeats(KMdaRepeatForever, TTimeIntervalMicroSeconds(350000));
    iBeeper->Play();
    }

void CRinger::MatoPlayComplete(TInt aError)
    {
    UiLog(_L("ringer: beeper end %d"), aError);
    if (!iOn || !iBeeper) return;
    iBeepReady = EFalse;
    iBeepRetryUs = NowUs() + 1000000;           // Step deletes it and starts it again
    }

void CRinger::ClosePlayer()
    {
    SetOpening(EFalse);
    if (iPlayer)
        {
        TInt64 t0 = NowUs();
        if (iReady) iPlayer->Stop();
        iPlayer->Close();
        delete iPlayer;
        iPlayer = NULL;
        gClosedUs = NowUs();
        if (gClosedUs - t0 > 50000) UiLog(_L("ringer: close took %d ms"), (TInt)((gClosedUs - t0) / 1000));
        }
    iReady = EFalse;
    }

void CRinger::Stop()
    {
    iStep->Cancel();
    iPulse->Cancel();
    ClosePlayer();
    StopBeep();
    if (iVibra && iOn && iVibrate) { TRAP_IGNORE(iVibra->StopVibraL()); }
    iOn = EFalse;
    }

void CRinger::SetVolume(TInt aVolume)
    {
    iVolume = Max(1, Min(10, aVolume));
    iRising = EFalse;                           // set by hand: no more rising
    ApplyVolume();
    if (iBeeper && iBeepReady) iBeeper->SetVolume(Max(1, iBeeper->MaxVolume() * iVolume / 10));
    }

TInt CRinger::Level() const
    {
    if (!iRising) return iVolume;
    TInt64 ms = (NowUs() - iStartUs) / 1000;
    TInt v = gl::ringVolume(iVolume, ETrue, ms, 1000);  // out of 1000
    return Max(1, (v + 99) / 100);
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
    TInt64 now = NowUs();
    if (iEnd || (iMode == EPreview && now - iStartUs > KPreviewMaxUs)) { Stop(); return; }
    if (iOpening && now - iOpenUs > KOpenMaxUs) Failed(KErrTimedOut);
    if (iRetryUs && now >= iRetryUs)
        {
        iRetryUs = 0;
        Open();
        }
    // the beeper: joins in after a few failed tries, goes when the sound plays
    if (iMode != EPreview && !iSilent)
        {
        TBool want = !iReady && iFails >= KBeepAfter;
        if (!want) StopBeep();
        else
            {
            TBool stuck = iBeeper && !iBeepReady && (iBeepRetryUs || now - iBeepUs > KBeepReadyMaxUs);
            if (stuck) { StopBeep(); if (!iBeepRetryUs) iBeepRetryUs = now + 2000000; }
            if (!iBeeper && now >= iBeepRetryUs) { iBeepRetryUs = 0; StartBeep(); }
            }
        }
    if (iReady && iFails && now - iPlayUs > 5000000) iFails = 0;   // playing well again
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
    UiLog(_L("ringer: opened %d (sound %d, try %d) in %d ms, %d frames"), aError, iSound, iFails + 1,
          (TInt)((NowUs() - iOpenUs) / 1000), gHbFrames - iOpenFrames);
    if (!iOn || !iOpening) return;
    SetOpening(EFalse);
    if (aError != KErrNone) { Failed(aError); return; }
    iReady = ETrue;
    iPlayUs = NowUs();
    ApplyVolume();
    UiLog(_L("ringer: playing, volume %d of %d"), gl::ringVolume(iVolume, iRising, 0, iPlayer->MaxVolume()), iPlayer->MaxVolume());
    if (iMode != EPreview) iPlayer->SetRepeats(KMdaRepeatForever, TTimeIntervalMicroSeconds(0));
    iPlayer->Play();
    }

void CRinger::MapcPlayComplete(TInt aError)
    {
    UiLog(_L("ringer: play end %d (sound %d)"), aError, iSound);
    if (!iOn) return;
    // the phone stopped it (another sound, the keylock, a call): try again in a moment
    if (aError != KErrNone) { Failed(aError); return; }
    if (iMode == EPreview) { iEnd = ETrue; return; }
    // the loop ended: carry on
    if (iReady) iPlayer->Play();
    }
