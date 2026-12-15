// tones: see tones.h
#include <string.h>
#include "tones.h"
#include "ringer.h"
#include "ui_gfx.h"
#include "ui_log.h"
#include "../core/clock.h"
#include "../core/ctime.h"
#include "../core/sounds.h"
#include "../core/songtags.h"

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
    iPlayer = CRinger::NewL(iFs);
    iSearch = CIdle::NewL(CActive::EPriorityIdle);
    iResume = CPeriodic::NewL(CActive::EPriorityIdle);
    }

CTones::~CTones()
    {
    delete iResume;
    delete iSearch;
    delete iPlayer;
    iPath.ResetAndDestroy();
    iKind.Close();
    iTitle.ResetAndDestroy();
    iArtist.ResetAndDestroy();
    iAlbum.ResetAndDestroy();
    iTagged.Close();
    iDirs.ResetAndDestroy();
    iDepth.Close();
    }

void CTones::Clear(TKind aKind)
    {
    for (TInt i = iPath.Count() - 1; i >= 0; i--)
        if (iKind[i] == aKind) RemoveAt(i);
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
    InsertAt(at, p, aKind);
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
    CTones* t = static_cast<CTones*>(aSelf);
    // the search keeps the CPU busy: it waits while a sound opens (see RingerBusy)
    if (RingerBusy())
        {
        if (!t->iResume->IsActive()) t->iResume->Start(200000, 200000, TCallBack(ResumeCb, t));
        return EFalse;
        }
    if (t->SearchStep()) return ETrue;
    // all the songs are found: now their tags
    t->iTagging = t->TagStep();
    return t->iTagging;
    }

TInt CTones::ResumeCb(TAny* aSelf)
    {
    CTones* t = static_cast<CTones*>(aSelf);
    if (RingerBusy()) return 0;
    t->iResume->Cancel();
    if (!t->iSearch->IsActive()) t->iSearch->Start(TCallBack(SearchCb, t));
    return 0;
    }

namespace {
// a song file read a few bytes at a time
class TFileSource : public gl::ByteSource
    {
public:
    TFileSource(RFile& aFile) : iFile(aFile) {}
    int read(gl::i64 pos, gl::u8* buf, int len)
        {
        if (pos < 0 || pos > 0x7FFFFFFF || len <= 0) return 0;
        TPtr8 p(buf, len);
        if (iFile.Read((TInt)pos, p, len) != KErrNone) return 0;
        return p.Length();
        }
private:
    RFile& iFile;
    };
}

// the tags of a few songs at a time, so the app stays responsive
TBool CTones::TagStep()
    {
    TInt done = 0;
    for (TInt i = 0; i < iPath.Count(); i++)
        {
        if (iTagged[i]) continue;
        if (done >= 4) return ETrue;
        done++;
        gl::SongTags tags;
        TBool got = EFalse;
        RFile f;
        if (f.Open(iFs, *iPath[i], EFileRead | EFileShareReadersOrWriters) == KErrNone)
            {
            TInt size = 0;
            if (f.Size(size) == KErrNone)
                {
                TFileSource src(f);
                got = gl::readSongTags(src, size, tags);
                }
            f.Close();
            }
        if (got)
            {
            TBuf<gl::kTagTitleCap> title;
            TBuf<gl::kTagNameCap> artist, album;
            UiUtf8(tags.title, title);
            UiUtf8(tags.artist, artist);
            UiUtf8(tags.album, album);
            SetTags(i, title, artist, album);
            }
        else
            iTagged[i] = 1;
        }
    UiLog(_L("tones: song tags read"));
    iGen++;
    return EFalse;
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

void CTones::Preview(const TDesC& aTone, TInt aVolume)
    {
    iPreview.Copy(aTone.Left(iPreview.MaxLength()));
    iPlayer->Preview(aTone, aVolume);
    }

void CTones::StopPreview()
    {
    iPlayer->Stop();
    }

void CTones::SetPreviewVolume(TInt aVolume)
    {
    if (iPlayer->Previewing()) iPlayer->SetVolume(aVolume);
    }

TBool CTones::Previewing() const
    {
    return iPlayer->Previewing();
    }

TBool CTones::Previewing(const TDesC& aTone) const
    {
    return iPlayer->Previewing() && iPreview.Compare(aTone) == 0;
    }
