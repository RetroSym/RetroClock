// ringer: see ringer.h
#include <hwrmvibra.h>
#include <mda/common/resource.h>   // KMdaRepeatForever
#include "ringer.h"
#include "ui_log.h"
#include "../core/chime.h"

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
    TRAPD(err, iVibra = CHWRMVibra::NewL());
    if (err != KErrNone) { iVibra = NULL; UiLog(_L("ringer: no vibra %d"), err); }
    }

CRinger::~CRinger()
    {
    Stop();
    delete iPlayer;
    delete iVibra;
    delete iPulse;
    delete iWav;
    }

void CRinger::Start(TBool aVibrate)
    {
    if (iOn) return;
    iOn = ETrue;
    iVibrate = aVibrate;
    if (!iPlayer)
        {
        // opening is asynchronous: playing starts in MapcInitComplete
        TRAPD(err, iPlayer = CMdaAudioPlayerUtility::NewDesPlayerReadOnlyL(*iWav, *this,
            EMdaPriorityMax, EMdaPriorityPreferenceTimeAndQuality));
        if (err != KErrNone) { iPlayer = NULL; UiLog(_L("ringer: player %d"), err); }
        }
    else if (iReady)
        {
        iPlayer->SetPosition(TTimeIntervalMicroSeconds(0));
        iPlayer->Play();
        }
    if (iVibrate && iVibra)
        {
        iPulse->Cancel();
        iPulse->Start(0, 1600000, TCallBack(PulseCb, this));
        }
    }

void CRinger::Stop()
    {
    if (!iOn) return;
    iOn = EFalse;
    if (iPlayer && iReady) iPlayer->Stop();
    iPulse->Cancel();
    if (iVibra) { TRAP_IGNORE(iVibra->StopVibraL()); }
    }

TInt CRinger::PulseCb(TAny* aSelf)
    {
    CRinger* r = static_cast<CRinger*>(aSelf);
    if (r->iOn && r->iVibra) { TRAP_IGNORE(r->iVibra->StartVibraL(700)); }
    return 0;
    }

void CRinger::MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds& /*aDuration*/)
    {
    UiLog(_L("ringer: open %d"), aError);
    if (aError != KErrNone) return;
    iReady = ETrue;
    iPlayer->SetVolume(iPlayer->MaxVolume());
    iPlayer->SetRepeats(KMdaRepeatForever, TTimeIntervalMicroSeconds(0));
    if (iOn) iPlayer->Play();
    }

void CRinger::MapcPlayComplete(TInt aError)
    {
    // the loop ended (another sound took the speaker, or an error): try once more
    UiLog(_L("ringer: play end %d"), aError);
    if (iOn && iReady && aError == KErrNone) iPlayer->Play();
    }
