// tones: see tones.h
#include <centralrepository.h>
#include <mdaaudiosampleplayer.h>
#include <coemain.h>
#include <vwsdef.h>
#include <coeaui.h>
#include "tones.h"
#include "ui_gfx.h"
#include "ui_log.h"
#include "../core/clock.h"
#include "../core/ctime.h"

// the phone's Clock app settings (S60 clockdomaincrkeys.h) and its settings view
const TUid KClockRepository = { 0x101F874D };
const TUint32 KClockToneKey = 0;            // KClockAppSoundFile
const TUint32 KClockDefaultToneKey = 1;     // KClockAppDefaultSoundFile
const TUid KClockAppUid = { 0x10005903 };
const TUid KClockSettingsView = { 10 };     // KClkDateTimeViewId
const TInt KPreviewUs = 8000000;

void ToneName(const TDesC& aPath, TDes& aOut)
    {
    char p[KMaxFileName * 3 + 1];
    UiToUtf8(aPath, p, sizeof(p));
    char b[KMaxFileName * 3 + 1];
    gl::Text t(b, sizeof(b));
    gl::toneTitle(p, t);
    aOut.Zero();
    UiUtf8(t.str(), aOut);
    }

// ------------------------------------------------------------------ preview player
class CTonePlayer : public CBase, public MMdaAudioPlayerCallback
    {
public:
    CTonePlayer() : iUtil(NULL) {}
    ~CTonePlayer() { Stop(); }
    void PlayL(const TDesC& aPath)
        {
        Stop();
        iUtil = CMdaAudioPlayerUtility::NewFilePlayerL(aPath, *this, EMdaPriorityMax,
            EMdaPriorityPreferenceTimeAndQuality);
        }
    void Stop()
        {
        if (iUtil) { iUtil->Stop(); iUtil->Close(); delete iUtil; iUtil = NULL; }
        }
private:
    void MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds& /*aDuration*/)
        {
        UiLog(_L("tone preview open %d"), aError);
        if (aError != KErrNone || !iUtil) return;
        iUtil->SetVolume(iUtil->MaxVolume() * 2 / 3);
        iUtil->Play();
        }
    void MapcPlayComplete(TInt /*aError*/) {}
    CMdaAudioPlayerUtility* iUtil;
    };

// ------------------------------------------------------------------ tones
CTones* CTones::NewL(RFs& aFs)
    {
    CTones* self = new (ELeave) CTones(aFs);
    CleanupStack::PushL(self);
    self->ConstructL();
    CleanupStack::Pop(self);
    return self;
    }

void CTones::ConstructL()
    {
    iPlayer = new (ELeave) CTonePlayer;
    iStop = CPeriodic::NewL(CActive::EPriorityStandard);
    Refresh();
    }

CTones::~CTones()
    {
    if (iStop) iStop->Cancel();
    delete iStop;
    delete iPlayer;
    }

void CTones::Refresh()
    {
    iCurrent.Zero();
    iDefault.Zero();
    iCanSet = EFalse;
    CRepository* rep = NULL;
    TRAPD(err, rep = CRepository::NewL(KClockRepository));
    if (err == KErrNone)
        {
        rep->Get(KClockToneKey, iCurrent);
        rep->Get(KClockDefaultToneKey, iDefault);
        // writing the same value shows whether the phone lets this app change the tone
        if (iCurrent.Length()) iCanSet = rep->Set(KClockToneKey, iCurrent) == KErrNone;
        delete rep;
        }
    UiLog(_L("alarm tone %S (default %S), can set %d, repository %d"), &iCurrent, &iDefault, iCanSet, err);
    iCount = 0;
    // your sounds first (phone memory, mass memory, memory card), then the phone's own
    AddDir(_L("C:\\Data\\Sounds\\Digital\\"), EFalse);
    AddDir(_L("E:\\Sounds\\Digital\\"), EFalse);
    AddDir(_L("F:\\Sounds\\Digital\\"), EFalse);
    AddDir(_L("Z:\\Data\\Sounds\\Digital\\"), ETrue);
    }

void CTones::AddDir(const TDesC& aDir, TBool aBuiltin)
    {
    CDir* dir = NULL;
    if (iFs.GetDir(aDir, KEntryAttNormal, ESortByName | EAscending, dir) != KErrNone || !dir) return;
    for (TInt i = 0; i < dir->Count() && iCount < KMax; i++)
        {
        const TEntry& e = (*dir)[i];
        if (e.IsDir()) continue;
        char n[KMaxFileName * 3 + 1];
        UiToUtf8(e.iName, n, sizeof(n));
        if (!gl::isToneFile(n)) continue;
        if (aDir.Length() + e.iName.Length() > KMaxFileName) continue;
        iPath[iCount].Copy(aDir);
        iPath[iCount].Append(e.iName);
        iBuiltin[iCount] = aBuiltin;
        iCount++;
        }
    delete dir;
    }

void CTones::Name(TInt aIdx, TDes& aOut) const
    {
    ToneName(iPath[aIdx], aOut);
    }

TInt CTones::CurrentIdx() const
    {
    for (TInt i = 0; i < iCount; i++)
        if (iPath[i].CompareF(iCurrent) == 0) return i;
    return -1;
    }

void CTones::CurrentName(TDes& aOut) const
    {
    if (iCurrent.Length()) ToneName(iCurrent, aOut);
    else aOut.Copy(_L("Default"));
    }

TInt CTones::Set(TInt aIdx)
    {
    if (aIdx < 0 || aIdx >= iCount) return KErrArgument;
    CRepository* rep = NULL;
    TRAPD(err, rep = CRepository::NewL(KClockRepository));
    if (err != KErrNone) return err;
    err = rep->Set(KClockToneKey, iPath[aIdx]);
    delete rep;
    UiLog(_L("set alarm tone %S: %d"), &iPath[aIdx], err);
    if (err == KErrNone) iCurrent.Copy(iPath[aIdx]);
    else iCanSet = EFalse;
    return err;
    }

void CTones::Preview(TInt aIdx)
    {
    StopPreview();
    if (aIdx < 0 || aIdx >= iCount) return;
    TRAPD(err, iPlayer->PlayL(iPath[aIdx]));
    if (err != KErrNone) { UiLog(_L("tone preview %d"), err); return; }
    iPreview = aIdx;
    iStop->Start(KPreviewUs, KPreviewUs, TCallBack(StopCb, this));
    }

void CTones::StopPreview()
    {
    iStop->Cancel();
    iPlayer->Stop();
    iPreview = -1;
    }

TInt CTones::Previewing() const
    {
    return iPreview;
    }

TInt CTones::StopCb(TAny* aSelf)
    {
    static_cast<CTones*>(aSelf)->StopPreview();
    return 0;
    }

TInt CTones::OpenClockSettings()
    {
    StopPreview();
    CCoeAppUi* ui = CCoeEnv::Static() ? CCoeEnv::Static()->AppUi() : NULL;
    if (!ui) return KErrNotReady;
    TRAPD(err, ui->ActivateViewL(TVwsViewId(KClockAppUid, KClockSettingsView)));
    UiLog(_L("open clock settings: %d"), err);
    return err;
    }
