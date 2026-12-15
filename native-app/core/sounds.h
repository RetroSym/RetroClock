// sounds: RetroClock's own alarm sounds, made in code and built into the app, so they are
// always there and need no file on the phone. Each is a short 16-bit mono WAV, 16 kHz, that
// the player loops; each starts and ends in silence so the loop joins without a click.
#ifndef GL_SOUNDS_H
#define GL_SOUNDS_H
#include "gtypes.h"

namespace gl {

enum { kSoundCount = 6, kSoundRate = 16000 };

// the tone text an alarm keeps for sound i: "" (the chime, GL_TONE_CHIME), "#bell", ...
const char* soundTone(int i);
const char* soundName(int i);           // "Chime", "Bell", ...
// the file the installer puts sound i in (the app's private sounds folder): "chime.wav", ...
const char* soundFile(int i);
// which of RetroClock's own sounds a tone text names; -1 for a sound file or silent
int soundIndex(const char* tone);
int soundSize(int i);                   // bytes of the whole WAV file; 0 for a bad index
// writes sound i's WAV into out (cap >= soundSize(i)); returns the bytes written or -1
int soundWav(int i, u8* out, int cap);

} // namespace gl
#endif
