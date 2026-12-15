// tones: the sound files an alarm can ring with, and a preview player for the sound page.
// - your sounds: the phone's sound folders (C:\Data\Sounds\Digital, E: and F:\Sounds\Digital)
// - songs: the music files anywhere on the mass memory, the memory card and C:\Data, found
//   by a search that runs in the background the first time the sound page opens
// - phone sounds: the ringing tones in the phone's ROM (Z:)
// RetroClock's own built-in sounds are not files and are listed by the sound page itself.
#ifndef RC_TONES_H
#define RC_TONES_H
#include <e32base.h>
#include <f32file.h>

class CRinger;

class CTones : public CBase
    {
public:
    enum TKind { EYours, ESong, EPhone };
    static CTones* NewL(RFs& aFs);
    ~CTones();
    void Refresh();                     // lists the sound folders again; starts the song search once
    TInt Count() const { return iPath.Count(); }
    const TDesC& Path(TInt aIdx) const { return *iPath[aIdx]; }
    TKind Kind(TInt aIdx) const { return (TKind)iKind[aIdx]; }
    void Name(TInt aIdx, TDes& aOut) const;
    TBool Searching() const { return iDirs.Count() > 0; }  // still looking for songs
    // plays a sound once, up to 10 seconds, at volume 1..10 (a file, "" or "#..." for a
    // built-in sound, "-": nothing)
    void Preview(const TDesC& aTone, TInt aVolume);
    void StopPreview();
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
    static TInt SearchCb(TAny* aSelf);
    TBool SearchStep();
    RFs& iFs;
    RPointerArray<HBufC> iPath;         // your sounds, then songs (by name), then phone sounds
    RArray<TInt> iKind;
    RPointerArray<HBufC> iDirs;         // folders still to look in for songs
    RArray<TInt> iDepth;
    CIdle* iSearch;
    TBool iSearched;
    TInt iVisited;
    CRinger* iPlayer;
    TFileName iPreview;
    };

// what to call an alarm's sound: "Nokia tune", "Chime", "Bell", "Silent"
void ToneName(const TDesC& aTone, TDes& aOut);
#endif
