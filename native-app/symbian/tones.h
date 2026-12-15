// tones: the sound files an alarm can ring with, and a preview player for the sound page.
// - your sounds: the phone's sound folders (C:\Data\Sounds\Digital, E: and F:\Sounds\Digital)
// - songs: the music files anywhere on the mass memory, the memory card and C:\Data, found
//   by a search that runs in the background the first time the sound page opens
// - phone sounds: the ringing tones in the phone's ROM (Z:)
// RetroClock's own built-in sounds are not files and are listed by the sound page itself.
// Once the songs are found, their tags (title, artist, album) are read in the background too,
// so the sound page can list them as RetroYTM does: all songs, artists, albums, folders.
#ifndef RC_TONES_H
#define RC_TONES_H
#include <e32base.h>
#include <f32file.h>

class CRinger;

class CTones : public CBase
    {
public:
    enum TKind { EYours, ESong, EPhone };
    enum TGroup { EByArtist, EByAlbum, EByFolder };
    static CTones* NewL(RFs& aFs);
    ~CTones();
    void Refresh();                     // lists the sound folders again; starts the song search once
    TInt Count() const { return iPath.Count(); }
    const TDesC& Path(TInt aIdx) const { return *iPath[aIdx]; }
    TKind Kind(TInt aIdx) const { return (TKind)iKind[aIdx]; }
    void Name(TInt aIdx, TDes& aOut) const;        // a song: its title tag, else from its file name
    TBool Searching() const { return iDirs.Count() > 0; }  // still looking for songs
    TBool Tagging() const { return iTagging; }              // still reading the songs' tags
    TInt Gen() const { return iGen; }                       // changes whenever the lists change
    TInt Songs() const;                                     // how many songs
    // ---- the songs in groups (tonegroups.cpp)
    // a song's artist ("Unknown artist"), album ("Unknown album") or folder (its path)
    void GroupName(TInt aIdx, TGroup aBy, TDes& aOut) const;
    // the groups, sorted by name (the unknown one last), with how many songs each has
    void Groups(TGroup aBy, RPointerArray<HBufC>& aNames, RArray<TInt>& aCounts) const;
    // the songs (indexes) sorted by name: all of them (aBy < 0), or one group's
    void SongList(RArray<TInt>& aOut, TInt aBy = -1, const TDesC& aName = KNullDesC) const;
    TPtrC Artist(TInt aIdx) const;                          // "" when the song has no artist tag
    TPtrC Album(TInt aIdx) const;
    void SetTags(TInt aIdx, const TDesC& aTitle, const TDesC& aArtist, const TDesC& aAlbum);
    // plays a sound once, up to 10 seconds, at volume 1..10 (a file, "" or "#..." for a
    // built-in sound, "-": nothing)
    void Preview(const TDesC& aTone, TInt aVolume);
    void StopPreview();
    void SetPreviewVolume(TInt aVolume);            // 1..10, the sound playing now
    TBool Previewing(const TDesC& aTone) const;     // that sound is playing now
    TBool Previewing() const;
private:
    enum { KMaxSounds = 200, KMaxSongs = 600, KMaxDirs = 4000, KMaxDepth = 8 };
    CTones(RFs& aFs) : iFs(aFs) {}
    void ConstructL();
    void Clear(TKind aKind);
    TBool Fits(const TDesC& aDir, const TDesC& aName) const;
    void Add(const TDesC& aDir, const TDesC& aName, TKind aKind);
    void AddDir(const TDesC& aDir, TKind aKind);
    void PushDir(const TDesC& aDir, TInt aDepth);
    TInt InsertAt(TInt aAt, HBufC* aPath, TKind aKind);    // takes aPath (deleted on an error)
    void RemoveAt(TInt aIdx);
    TPtrC SortName(TInt aIdx) const;
    static TInt SearchCb(TAny* aSelf);
    static TInt ResumeCb(TAny* aSelf);  // the search goes on once no sound is opening
    TBool SearchStep();
    TBool TagStep();                    // reads the tags of a few more songs; EFalse when done
    RFs& iFs;
    RPointerArray<HBufC> iPath;         // your sounds, then songs (by name), then phone sounds
    RArray<TInt> iKind;
    RPointerArray<HBufC> iTitle;        // with iPath: the tags (NULL: none)
    RPointerArray<HBufC> iArtist;
    RPointerArray<HBufC> iAlbum;
    RArray<TInt> iTagged;               // with iPath: 1 once its tags were read
    TBool iTagging;
    TInt iGen;
    RPointerArray<HBufC> iDirs;         // folders still to look in for songs
    RArray<TInt> iDepth;
    CIdle* iSearch;
    CPeriodic* iResume;
    TBool iSearched;
    TInt iVisited;
    CRinger* iPlayer;
    TFileName iPreview;
    };

// what to call an alarm's sound: "Nokia tune", "Chime", "Bell", "Silent"
void ToneName(const TDesC& aTone, TDes& aOut);
#endif
