// tones: the sound files an alarm can ring with (the phone's ringing tones and the user's
// own sounds), and a preview player for the sound page.
#ifndef RC_TONES_H
#define RC_TONES_H
#include <e32base.h>
#include <f32file.h>

class CRinger;

class CTones : public CBase
    {
public:
    enum { KMax = 64 };
    static CTones* NewL(RFs& aFs);
    ~CTones();
    void Refresh();                     // lists the sound folders again
    TInt Count() const { return iCount; }
    const TDesC& Path(TInt aIdx) const { return iPath[aIdx]; }
    void Name(TInt aIdx, TDes& aOut) const;
    TBool Builtin(TInt aIdx) const { return iBuiltin[aIdx]; }   // in the phone's ROM (Z:)
    // plays a sound once, up to 10 seconds, at volume 1..10 (empty: chime, "-": nothing)
    void Preview(const TDesC& aTone, TInt aVolume);
    void StopPreview();
    TBool Previewing(const TDesC& aTone) const;     // that sound is playing now
    TBool Previewing() const;
private:
    CTones(RFs& aFs) : iFs(aFs) {}
    void ConstructL();
    void AddDir(const TDesC& aDir, TBool aBuiltin);
    RFs& iFs;
    TFileName iPath[KMax];
    TBool iBuiltin[KMax];
    TInt iCount;
    CRinger* iPlayer;
    TFileName iPreview;
    };

// what to call an alarm's sound: "Nokia tune", "Chime", "Silent"
void ToneName(const TDesC& aTone, TDes& aOut);
#endif
