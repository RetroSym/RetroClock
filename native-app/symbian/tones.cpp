// tones: see tones.h
#include <string.h>
#include "tones.h"
#include "ringer.h"
#include "ui_gfx.h"
#include "ui_log.h"
#include "../core/clock.h"
#include "../core/ctime.h"

void ToneName(const TDesC& aTone, TDes& aOut)
    {
    aOut.Zero();
    if (aTone.Length() == 0) { aOut.Copy(_L("Chime")); return; }
    if (aTone.Compare(_L("-")) == 0) { aOut.Copy(_L("Silent")); return; }
    char p[KMaxFileName * 3 + 1];
    UiToUtf8(aTone, p, sizeof(p));
    char b[KMaxFileName * 3 + 1];
    gl::Text t(b, sizeof(b));
    gl::toneTitle(p, t);
    UiUtf8(t.str(), aOut);
    }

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
    iPlayer = CRinger::NewL();
    Refresh();
    }

CTones::~CTones()
    {
    delete iPlayer;
    }

void CTones::Refresh()
    {
    iCount = 0;
    // your sounds first (phone memory, mass memory, memory card), then the phone's own
    AddDir(_L("C:\\Data\\Sounds\\Digital\\"), EFalse);
    AddDir(_L("E:\\Sounds\\Digital\\"), EFalse);
    AddDir(_L("F:\\Sounds\\Digital\\"), EFalse);
    AddDir(_L("Z:\\Data\\Sounds\\Digital\\"), ETrue);
    UiLog(_L("tones: %d sound files"), iCount);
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
        char u[KMaxFileName * 3 + 1];
        UiToUtf8(iPath[iCount], u, sizeof(u));
        if ((TInt)strlen(u) >= gl::kToneCap) continue;      // too long to keep with an alarm
        iBuiltin[iCount] = aBuiltin;
        iCount++;
        }
    delete dir;
    }

void CTones::Name(TInt aIdx, TDes& aOut) const
    {
    ToneName(iPath[aIdx], aOut);
    }

void CTones::Preview(const TDesC& aTone, TInt aVolume)
    {
    iPreview.Copy(aTone.Left(iPreview.MaxLength()));
    iPlayer->Preview(aTone, aVolume);
    }

void CTones::StopPreview()
    {
    iPlayer->Stop();
    }

TBool CTones::Previewing() const
    {
    return iPlayer->Previewing();
    }

TBool CTones::Previewing(const TDesC& aTone) const
    {
    return iPlayer->Previewing() && iPreview.Compare(aTone) == 0;
    }
