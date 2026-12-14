// chime: the timer's ring, made in code (no sound file to ship or license): a soft
// two-note bell, repeated by the player. 16-bit mono PCM in a WAV container.
#ifndef GL_CHIME_H
#define GL_CHIME_H
#include "gtypes.h"

namespace gl {

enum { kChimeRate = 16000 };
int chimeSize();                        // bytes of the whole WAV file
// writes the WAV into out (cap >= chimeSize()); returns the bytes written or -1
int chimeWav(u8* out, int cap);

} // namespace gl
#endif
