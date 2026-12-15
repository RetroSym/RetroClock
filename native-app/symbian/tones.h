// tones: the phone's alarm tone. S60 rings every clock alarm with one tone, set in the
// phone's Clock app (central repository 0x101F874D, key 0). This reads it, lists the
// phone's sound files to choose from, plays a short preview, and sets the tone where the
// phone allows it: writing that setting needs a capability a self-signed app can't have,
// so on most phones the change is made in the phone's Clock settings, which this opens.
#ifndef RC_TONES_H
#define RC_TONES_H
#include <e32base.h>
#include <f32file.h>

class CMdaAudioPlayerUtility;
class CTonePlayer;

class CTones : public CBase
    {
public:
    enum { KMax = 48 };
    static CTones* NewL(RFs& aFs);
    ~CTones();
    // reads the current tone again and lists the sound folders
    void Refresh();
    TInt Count() const { return iCount; }
    const TDesC& Path(TInt aIdx) const { return iPath[aIdx]; }
    void Name(TInt aIdx, TDes& aOut) const;
    TBool Builtin(TInt aIdx) const { return iBuiltin[aIdx]; }   // in the phone's ROM (Z:)
    TInt CurrentIdx() const;            // -1 when the tone is not in the list
    void CurrentName(TDes& aOut) const; // "Nokia tune", "Default" when unknown
    TBool CanSet() const { return iCanSet; }
    TInt Set(TInt aIdx);                // KErrNone or why not
    // preview: plays the file once, stops after a few seconds; Previewing() the index
    void Preview(TInt aIdx);
    void StopPreview();
    TInt Previewing() const;
    // opens the phone's Clock settings (alarm tone, snooze time)
    TInt OpenClockSettings();
private:
    CTones(RFs& aFs) : iFs(aFs), iPreview(-1) {}
    void ConstructL();
    void AddDir(const TDesC& aDir, TBool aBuiltin);
    static TInt StopCb(TAny* aSelf);
    RFs& iFs;
    TFileName iCurrent;
    TFileName iDefault;
    TFileName iPath[KMax];
    TBool iBuiltin[KMax];
    TInt iCount;
    TBool iCanSet;
    CTonePlayer* iPlayer;
    CPeriodic* iStop;
    TInt iPreview;
    };

// "Nokia tune" from a path (core/clock toneTitle)
void ToneName(const TDesC& aPath, TDes& aOut);
#endif
