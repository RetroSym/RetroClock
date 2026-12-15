// tones: see tones.h
#include <string.h>
#include "tones.h"
#include "ringer.h"
#include "ui_gfx.h"
#include "ui_log.h"
#include "../core/clock.h"
#include "../core/ctime.h"
#include "../core/sounds.h"

void ToneName(const TDesC& aTone, TDes& aOut)
    {
    aOut.Zero();
    if (aTone.Compare(_L("-")) == 0) { aOut.Copy(_L("Silent")); return; }
    char p[KMaxFileName * 3 + 1];
    UiToUtf8(aTone, p, sizeof(p));
    TInt s = gl::soundIndex(p);
    if (s >= 0) { UiUtf8(gl::soundName(s), aOut); return; }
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
    iSearch = CIdle::NewL(CActive::EPriorityIdle);
    }

CTones::~CTones()
    {
    delete iSearch;
    delete iPlayer;
    iPath.ResetAndDestroy();
    iKind.Close();
    iDirs.ResetAndDestroy();
    iDepth.Close();
    }

void CTones::Clear(TKind aKind)
    {
    for (TInt i = iPath.Count() - 1; i >= 0; i--)
        if (iKind[i] == aKind) { delete iPath[i]; iPath.Remove(i); iKind.Remove(i); }
    }

void CTones::Refresh()
    {
    Clear(EYours);
    Clear(EPhone);
    AddDir(_L("C:\\Data\\Sounds\\Digital\\"), EYours);
    AddDir(_L("E:\\Sounds\\Digital\\"), EYours);
    AddDir(_L("F:\\Sounds\\Digital\\"), EYours);
    AddDir(_L("Z:\\Data\\Sounds\\Digital\\"), EPhone);
    UiLog(_L("tones: %d sound files"), iPath.Count());
    if (!iSearched)
        {
        // songs: the mass memory, the memory card, the phone memory's own files
        iSearched = ETrue;
        iVisited = 0;
        PushDir(_L("E:\\"), 0);
        PushDir(_L("F:\\"), 0);
        PushDir(_L("C:\\Data\\"), 0);
        iSearch->Start(TCallBack(SearchCb, this));
        }
    }

// a path an alarm can keep (its UTF-8 must fit kToneCap)
TBool CTones::Fits(const TDesC& aDir, const TDesC& aName) const
    {
    if (aDir.Length() + aName.Length() > KMaxFileName) return EFalse;
    TFileName f(aDir);
    f.Append(aName);
    char u[KMaxFileName * 3 + 1];
    UiToUtf8(f, u, sizeof(u));
    return (TInt)strlen(u) < gl::kToneCap;
    }

void CTones::Add(const TDesC& aDir, const TDesC& aName, TKind aKind)
    {
    HBufC* p = HBufC::New(aDir.Length() + aName.Length());
    if (!p) return;
    p->Des().Copy(aDir);
    p->Des().Append(aName);
    // where it goes: after the others of its kind; songs by name
    TInt at = 0;
    for (TInt i = 0; i < iPath.Count(); i++)
        {
        if (iKind[i] < aKind) at = i + 1;
        else if (iKind[i] == aKind)
            {
            if (aKind != ESong) { at = i + 1; continue; }
            TParsePtrC a(*iPath[i]);
            if (a.NameAndExt().CompareF(aName) <= 0) at = i + 1;
            else break;
            }
        else break;
        }
    if (iPath.Insert(p, at) != KErrNone) { delete p; return; }
    if (iKind.Insert(aKind, at) != KErrNone) { iPath.Remove(at); delete p; }
    }

void CTones::AddDir(const TDesC& aDir, TKind aKind)
    {
    CDir* dir = NULL;
    if (iFs.GetDir(aDir, KEntryAttNormal, ESortByName | EAscending, dir) != KErrNone || !dir) return;
    TInt n = 0;
    for (TInt i = 0; i < iPath.Count(); i++) if (iKind[i] == aKind) n++;
    for (TInt i = 0; i < dir->Count() && n < KMaxSounds; i++)
        {
        const TEntry& e = (*dir)[i];
        if (e.IsDir()) continue;
        char nm[KMaxFileName * 3 + 1];
        UiToUtf8(e.iName, nm, sizeof(nm));
        if (!gl::isToneFile(nm) || !Fits(aDir, e.iName)) continue;
        Add(aDir, e.iName, aKind);
        n++;
        }
    delete dir;
    }

void CTones::PushDir(const TDesC& aDir, TInt aDepth)
    {
    HBufC* d = aDir.Alloc();
    if (!d) return;
    if (iDirs.Append(d) != KErrNone) { delete d; return; }
    if (iDepth.Append(aDepth) != KErrNone) { iDirs.Remove(iDirs.Count() - 1); delete d; }
    }

TInt CTones::SearchCb(TAny* aSelf)
    {
    return static_cast<CTones*>(aSelf)->SearchStep();
    }

// one folder at a time, so the app stays responsive while it looks
TBool CTones::SearchStep()
    {
    TInt last = iDirs.Count() - 1;
    if (last < 0) return EFalse;
    HBufC* dirBuf = iDirs[last];
    TInt depth = iDepth[last];
    iDirs.Remove(last);
    iDepth.Remove(last);
    TFileName dirName(*dirBuf);
    delete dirBuf;
    iVisited++;
    TInt songs = 0;
    for (TInt i = 0; i < iPath.Count(); i++) if (iKind[i] == ESong) songs++;
    CDir* dir = NULL;
    if (iFs.GetDir(dirName, KEntryAttNormal | KEntryAttDir, ESortByName | EAscending, dir) == KErrNone && dir)
        {
        for (TInt i = 0; i < dir->Count(); i++)
            {
            const TEntry& e = (*dir)[i];
            if (e.IsDir())
                {
                if (depth + 1 >= KMaxDepth || e.iName.Length() == 0) continue;
                char dn[KMaxFileName * 3 + 1];
                UiToUtf8(e.iName, dn, sizeof(dn));
                TBool skip = gl::skipSongDir(dn);
                // the sound folders are listed already as your sounds
                if (e.iName.CompareF(_L("Digital")) == 0 && dirName.Right(7).CompareF(_L("Sounds\\")) == 0)
                    skip = ETrue;
                if (skip || dirName.Length() + e.iName.Length() + 1 > KMaxFileName) continue;
                if (iVisited + iDirs.Count() >= KMaxDirs) continue;
                TFileName sub(dirName);
                sub.Append(e.iName);
                sub.Append('\\');
                PushDir(sub, depth + 1);
                continue;
                }
            if (songs >= KMaxSongs) continue;
            char nm[KMaxFileName * 3 + 1];
            UiToUtf8(e.iName, nm, sizeof(nm));
            if (!gl::isSongFile(nm) || !Fits(dirName, e.iName)) continue;
            Add(dirName, e.iName, ESong);
            songs++;
            }
        delete dir;
        }
    if (iDirs.Count() == 0)
        {
        UiLog(_L("tones: %d songs in %d folders"), songs, iVisited);
        return EFalse;
        }
    return ETrue;
    }

void CTones::Name(TInt aIdx, TDes& aOut) const
    {
    ToneName(*iPath[aIdx], aOut);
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
