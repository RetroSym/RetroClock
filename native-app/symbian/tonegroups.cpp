// tonegroups: CTones' list of sounds kept in step with the songs' tags, and the songs in
// groups by artist, album and folder for the sound page (see tones.h). No file access here,
// so the PC preview builds it too.
#include "tones.h"

_LIT(KUnknownArtist, "Unknown artist");
_LIT(KUnknownAlbum, "Unknown album");

static HBufC* Copy(const TDesC& aText)
    {
    if (!aText.Length()) return NULL;
    HBufC* b = NULL;
    TRAP_IGNORE(b = aText.AllocL());
    return b;
    }

TInt CTones::InsertAt(TInt aAt, HBufC* aPath, TKind aKind)
    {
    TInt err = iPath.Insert(aPath, aAt);
    if (err != KErrNone) { delete aPath; return err; }
    TInt e2 = iKind.Insert(aKind, aAt);
    TInt e3 = e2 == KErrNone ? iTitle.Insert(NULL, aAt) : e2;
    TInt e4 = e3 == KErrNone ? iArtist.Insert(NULL, aAt) : e3;
    TInt e5 = e4 == KErrNone ? iAlbum.Insert(NULL, aAt) : e4;
    TInt e6 = e5 == KErrNone ? iTagged.Insert(aKind == ESong ? 0 : 1, aAt) : e5;
    if (e6 != KErrNone)
        {
        // undo what went in
        if (e5 == KErrNone) iAlbum.Remove(aAt);
        if (e4 == KErrNone) iArtist.Remove(aAt);
        if (e3 == KErrNone) iTitle.Remove(aAt);
        if (e2 == KErrNone) iKind.Remove(aAt);
        iPath.Remove(aAt);
        delete aPath;
        return e6;
        }
    iGen++;
    return KErrNone;
    }

void CTones::RemoveAt(TInt aIdx)
    {
    delete iPath[aIdx];
    delete iTitle[aIdx];
    delete iArtist[aIdx];
    delete iAlbum[aIdx];
    iPath.Remove(aIdx);
    iKind.Remove(aIdx);
    iTitle.Remove(aIdx);
    iArtist.Remove(aIdx);
    iAlbum.Remove(aIdx);
    iTagged.Remove(aIdx);
    iGen++;
    }

void CTones::SetTags(TInt aIdx, const TDesC& aTitle, const TDesC& aArtist, const TDesC& aAlbum)
    {
    delete iTitle[aIdx]; iTitle[aIdx] = Copy(aTitle);
    delete iArtist[aIdx]; iArtist[aIdx] = Copy(aArtist);
    delete iAlbum[aIdx]; iAlbum[aIdx] = Copy(aAlbum);
    iTagged[aIdx] = 1;
    iGen++;
    }

TInt CTones::Songs() const
    {
    TInt n = 0;
    for (TInt i = 0; i < iKind.Count(); i++) if (iKind[i] == ESong) n++;
    return n;
    }

void CTones::Name(TInt aIdx, TDes& aOut) const
    {
    if (iTitle[aIdx]) { aOut.Copy(iTitle[aIdx]->Left(aOut.MaxLength())); return; }
    ToneName(*iPath[aIdx], aOut);
    }

TPtrC CTones::Artist(TInt aIdx) const { return iArtist[aIdx] ? TPtrC(*iArtist[aIdx]) : TPtrC(KNullDesC); }
TPtrC CTones::Album(TInt aIdx) const { return iAlbum[aIdx] ? TPtrC(*iAlbum[aIdx]) : TPtrC(KNullDesC); }

// what a song sorts by: its title, else its file name
TPtrC CTones::SortName(TInt aIdx) const
    {
    if (iTitle[aIdx]) return TPtrC(*iTitle[aIdx]);
    const TDesC& p = *iPath[aIdx];
    return p.Mid(p.LocateReverse('\\') + 1);
    }

void CTones::GroupName(TInt aIdx, TGroup aBy, TDes& aOut) const
    {
    aOut.Zero();
    if (aBy == EByFolder)
        {
        const TDesC& p = *iPath[aIdx];
        aOut.Copy(p.Left(Min(p.LocateReverse('\\') + 1, aOut.MaxLength())));
        return;
        }
    HBufC* t = aBy == EByArtist ? iArtist[aIdx] : iAlbum[aIdx];
    if (t) aOut.Copy(t->Left(aOut.MaxLength()));
    else aOut.Copy(aBy == EByArtist ? KUnknownArtist() : KUnknownAlbum());
    }

// group order: by name, the unknown one last
static TInt CompareGroup(const TDesC& a, const TDesC& b)
    {
    TBool ua = a == KUnknownArtist() || a == KUnknownAlbum();
    TBool ub = b == KUnknownArtist() || b == KUnknownAlbum();
    if (ua != ub) return ua ? 1 : -1;
    return a.CompareF(b);
    }

void CTones::Groups(TGroup aBy, RPointerArray<HBufC>& aNames, RArray<TInt>& aCounts) const
    {
    TFileName g;
    for (TInt i = 0; i < iPath.Count(); i++)
        {
        if (iKind[i] != ESong) continue;
        GroupName(i, aBy, g);
        // binary search for it
        TInt lo = 0, hi = aNames.Count();
        while (lo < hi)
            {
            TInt mid = (lo + hi) / 2;
            if (CompareGroup(*aNames[mid], g) < 0) lo = mid + 1; else hi = mid;
            }
        if (lo < aNames.Count() && aNames[lo]->CompareF(g) == 0) { aCounts[lo]++; continue; }
        HBufC* name = Copy(g);
        if (!name) continue;
        if (aNames.Insert(name, lo) != KErrNone) { delete name; continue; }
        if (aCounts.Insert(1, lo) != KErrNone) { aNames.Remove(lo); delete name; }
        }
    }

void CTones::SongList(RArray<TInt>& aOut, TInt aBy, const TDesC& aName) const
    {
    TFileName g;
    for (TInt i = 0; i < iPath.Count(); i++)
        {
        if (iKind[i] != ESong) continue;
        if (aBy >= 0)
            {
            GroupName(i, (TGroup)aBy, g);
            if (g.CompareF(aName) != 0) continue;
            }
        TPtrC name = SortName(i);
        TInt lo = 0, hi = aOut.Count();
        while (lo < hi)
            {
            TInt mid = (lo + hi) / 2;
            if (SortName(aOut[mid]).CompareF(name) <= 0) lo = mid + 1; else hi = mid;
            }
        aOut.Insert(i, lo);
        }
    }
