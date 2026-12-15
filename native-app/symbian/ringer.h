// ringer: plays a ring. RetroClock rings its alarms and timers itself:
// - an alarm: the alarm's sound (one of RetroClock's built-in sounds, a sound file or song,
//   or silent) on a loop at the alarm's volume, rising over the first 30 seconds if chosen,
//   with vibration
// - a timer: the chime on a loop at full volume
// - a preview: one sound, once, for up to 10 seconds, at a given volume (sound page)
// The built-in sounds come as WAV files in the app's private folder (put there by the
// installer); if one is missing it is made in code (core/sounds) and played from memory.
// The phone can hold a sound back (for example while the keylock is on) or stop it; an alarm
// or timer then keeps trying: a few seconds later again, a song falls back to the chime, and
// after a few tries RetroClock also beeps with the phone's tone player until the sound plays,
// so a ring is never silent while the phone can make a sound.
#ifndef RC_RINGER_H
#define RC_RINGER_H
#include <e32base.h>
#include <f32file.h>
#include <mdaaudiosampleplayer.h>
#include <mdaaudiotoneplayer.h>

class CHWRMVibra;

// a player is opening or has just closed: the phone's sound system needs the CPU, so the
// screen draws slowly and background work waits (see ringer.cpp)
TBool RingerBusy();

class CRinger : public CBase, public MMdaAudioPlayerCallback, public MMdaAudioToneObserver
    {
public:
    static CRinger* NewL(RFs& aFs);
    ~CRinger();
    // aTone: a sound file path, empty for the chime, "#bell" and so on for RetroClock's other
    // built-in sounds, "-" for no sound
    void StartAlarm(const TDesC& aTone, TInt aVolume, TBool aRising, TBool aVibrate);
    void Start(TBool aVibrate);                 // a timer: chime, full volume
    void Preview(const TDesC& aTone, TInt aVolume);
    void Stop();
    void SetVolume(TInt aVolume);               // 1..10, at once (the volume keys)
    TInt Volume() const { return iVolume; }
    TInt Level() const;                         // 1..10 as loud as it is now (while rising too)
    TBool On() const { return iOn; }
    TBool Previewing() const { return iOn && iMode == EPreview; }
private:
    enum TMode { EAlarm, ETimer, EPreview };
    CRinger(RFs& aFs) : iFs(aFs) {}
    void ConstructL();
    void Begin(TMode aMode, const TDesC& aTone, TInt aVolume, TBool aRising, TBool aVibrate);
    void Open();
    void Failed(TInt aError);       // close, then try again later (or end a preview)
    void StartBeep();
    void StopBeep();
    void ClosePlayer();
    void SetOpening(TBool aOn);                 // iOpening, counted in RingerBusy
    void ApplyVolume();
    TBool SoundFile(TInt aSound, TDes& aPath);  // the installed WAV of a built-in sound
    TBool LoadSoundFile(TInt aSound);           // that WAV read into iWav
    void MapcInitComplete(TInt aError, const TTimeIntervalMicroSeconds& aDuration);
    void MapcPlayComplete(TInt aError);
    void MatoPrepareComplete(TInt aError);
    void MatoPlayComplete(TInt aError);
    static TInt PulseCb(TAny* aSelf);
    static TInt StepCb(TAny* aSelf);
    void Step();
    RFs& iFs;
    HBufC8* iWav;                   // a built-in sound made in code (no file)
    TInt iWavSound;                 // which one iWav holds (-1: none yet)
    CMdaAudioPlayerUtility* iPlayer;
    CMdaAudioToneUtility* iBeeper;  // the last resort
    TBool iBeepReady;
    CHWRMVibra* iVibra;
    CPeriodic* iPulse;              // vibration
    CPeriodic* iStep;               // rising volume, preview time limit, retries
    TBool iOn;
    TBool iOpening;                 // waiting for MapcInitComplete
    TBool iReady;                   // the player opened the sound and plays it
    TMode iMode;
    TFileName iTone;
    TInt iSound;                    // the built-in sound playing (-1: the file iTone)
    TBool iSilent;
    TInt iVolume;                   // 1..10
    TBool iRising;
    TBool iVibrate;
    TInt iFails;                    // tries that failed in a row
    TInt64 iStartUs;
    TInt64 iOpenUs;                 // when the player was asked to open
    TInt iOpenFrames;               // gHbFrames then (frames drawn while it opens, for the log)
    TInt64 iPlayUs;                 // when it started playing
    TInt64 iRetryUs;                // when to try again (0: no retry waiting)
    TInt64 iBeepRetryUs;            // when to start the beeper again (0: now)
    TInt64 iBeepUs;                 // when the beeper was asked to get ready
    TBool iEnd;                     // a preview is over: stop from Step
    };
#endif
