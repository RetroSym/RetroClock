// ringer: plays a ring. RetroClock rings its alarms and timers itself:
// - an alarm: the alarm's sound (a sound file, the built-in chime, or silent) on a loop at
//   the alarm's volume, rising over the first 30 seconds if chosen, with vibration
// - a timer: the chime on a loop at full volume
// - a preview: one sound, once, for up to 10 seconds, at a given volume (sound page)
// Alarms and previews ask the phone for the alarm clock's audio type, so the phone plays
// them also in the Silent profile; if the phone refuses, the sound plays as ordinary audio.
// A sound file that won't open falls back to the chime, so an alarm is never silent.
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
    // aTone: a sound file path, empty for the chime, "-" for no sound
    void StartAlarm(const TDesC& aTone, TInt aVolume, TBool aRising, TBool aVibrate);
    void Start(TBool aVibrate);                 // a timer: chime, full volume
    void Preview(const TDesC& aTone, TInt aVolume);
    void Stop();
    TBool On() const { return iOn; }
    TBool Previewing() const { return iOn && iMode == EPreview; }
private:
    enum TMode { EAlarm, ETimer, EPreview };
    void ConstructL();
    void Begin(TMode aMode, const TDesC& aTone, TInt aVolume, TBool aRising, TBool aVibrate);
    void Open();
    void ClosePlayer();
    void ApplyVolume();
    void MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds& aDuration);
    void MapcPlayComplete(TInt aError);
    static TInt PulseCb(TAny* aSelf);
    static TInt StepCb(TAny* aSelf);
    void Step();
    HBufC8* iWav;                   // the chime
    CMdaAudioPlayerUtility* iPlayer;
    CHWRMVibra* iVibra;
    CPeriodic* iPulse;              // vibration
    CPeriodic* iStep;               // rising volume, preview time limit
    TBool iOn;
    TBool iReady;                   // the player opened the sound
    TMode iMode;
    TFileName iTone;
    TBool iChime;                   // playing the chime (chosen, or the file failed)
    TBool iSilent;
    TInt iVolume;                   // 1..10
    TBool iRising;
    TBool iVibrate;
    TBool iAlarmType;               // asked for the alarm clock audio type (else ordinary)
    TInt64 iStartUs;
    enum { ENothing, EReopen, EEnd } iPending;   // done from Step, not inside the player's callbacks
    };
#endif
