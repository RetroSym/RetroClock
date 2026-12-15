// ringer: plays a ring. RetroClock rings its alarms and timers itself:
// - an alarm: the alarm's sound (one of RetroClock's built-in sounds, a sound file or song,
//   or silent) on a loop at the alarm's volume, rising over the first 30 seconds if chosen,
//   with vibration
// - a timer: the chime on a loop at full volume
// - a preview: one sound, once, for up to 10 seconds, at a given volume (sound page)
// The built-in sounds are made in code (core/sounds) and played from memory, so they need no
// file. Each sound is tried as ordinary audio first (as the music player plays), then with
// the alarm clock's audio type. A file that won't play falls back to the chime, and if the
// phone's player can't play even that, RetroClock beeps with the phone's tone player, so an
// alarm is never silent.
#ifndef RC_RINGER_H
#define RC_RINGER_H
#include <e32base.h>
#include <mdaaudiosampleplayer.h>
#include <mdaaudiotoneplayer.h>

class CHWRMVibra;

class CRinger : public CBase, public MMdaAudioPlayerCallback, public MMdaAudioToneObserver
    {
public:
    static CRinger* NewL();
    ~CRinger();
    // aTone: a sound file path, empty for the chime, "#bell" and so on for RetroClock's other
    // built-in sounds, "-" for no sound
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
    void Failed(TInt aError);       // try the next way to play, or give up
    void Beep();
    void ClosePlayer();
    void ApplyVolume();
    void MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds& aDuration);
    void MapcPlayComplete(TInt aError);
    void MatoPrepareComplete(TInt aError);
    void MatoPlayComplete(TInt aError);
    static TInt PulseCb(TAny* aSelf);
    static TInt StepCb(TAny* aSelf);
    void Step();
    HBufC8* iWav;                   // the built-in sound being played
    TInt iWavSound;                 // which one iWav holds (-1: none yet)
    CMdaAudioPlayerUtility* iPlayer;
    CMdaAudioToneUtility* iBeeper;  // the last resort
    CHWRMVibra* iVibra;
    CPeriodic* iPulse;              // vibration
    CPeriodic* iStep;               // rising volume, preview time limit, retries
    TBool iOn;
    TBool iReady;                   // the player opened the sound
    TMode iMode;
    TFileName iTone;
    TInt iSound;                    // the built-in sound playing (-1: the file iTone)
    TBool iSilent;
    TInt iVolume;                   // 1..10
    TBool iRising;
    TBool iVibrate;
    TBool iAlarmType;               // asked for the alarm clock audio type (else ordinary)
    TInt64 iStartUs;
    enum { ENothing, EReopen, EBeep, EEnd } iPending;   // done from Step, not inside callbacks
    };
#endif
