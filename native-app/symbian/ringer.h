// ringer: a timer's ring while the app runs: the chime (made in code, see core/chime) on a
// loop at full volume, and a vibration pulse. The phone's alarm service rings instead when
// the app is not running (see clockmodel: the backup alarm).
#ifndef RC_RINGER_H
#define RC_RINGER_H
#include <e32base.h>
#include <mdaaudiosampleplayer.h>

class CHWRMVibra;

class CRinger : public CBase, public MMdaAudioPlayerCallback
    {
public:
    static CRinger* NewL();
    ~CRinger();
    void Start(TBool aVibrate);
    void Stop();
    TBool On() const { return iOn; }
private:
    void ConstructL();
    void MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds& aDuration);
    void MapcPlayComplete(TInt aError);
    static TInt PulseCb(TAny* aSelf);
    HBufC8* iWav;
    CMdaAudioPlayerUtility* iPlayer;
    CHWRMVibra* iVibra;
    CPeriodic* iPulse;
    TBool iOn;
    TBool iReady;           // player opened the sound
    TBool iVibrate;
    };
#endif
