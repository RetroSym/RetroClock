// tests for core/sounds: RetroClock's built-in alarm sounds are valid looping WAVs, loud
// enough, never clipped, and their tone texts map back to them.
#include <stdio.h>
#include "check.h"
#include "../core/sounds.h"
using namespace gl;

int main()
{
    CHECK_INT(soundIndex(""), 0);
    CHECK_INT(soundIndex("-"), -1);
    CHECK_INT(soundIndex("E:\\Music\\song.mp3"), -1);
    CHECK_INT(soundIndex("#bel"), -1);
    CHECK_INT(soundIndex(0), -1);
    CHECK_INT(soundSize(-1), 0);
    CHECK_INT(soundSize(kSoundCount), 0);
    for (int i = 0; i < kSoundCount; i++)
    {
        CHECK_INT(soundIndex(soundTone(i)), i);
        CHECK(soundName(i)[0] != 0);
        CHECK(i == 0 || soundTone(i)[0] == '#');
        int n = soundSize(i);
        CHECK(n > 44 + 16000);                  // at least half a second
        u8* b = (u8*)malloc(n);
        CHECK_INT(soundWav(i, b, n - 1), -1);
        CHECK_INT(soundWav(i, b, n), n);
        CHECK(memcmp(b, "RIFF", 4) == 0 && memcmp(b + 8, "WAVEfmt ", 8) == 0 && memcmp(b + 36, "data", 4) == 0);
        CHECK_INT(rd32le(b + 4), n - 8);
        CHECK_INT(rd16le(b + 20), 1);
        CHECK_INT(rd16le(b + 22), 1);
        CHECK_INT(rd32le(b + 24), kSoundRate);
        CHECK_INT(rd16le(b + 34), 16);
        CHECK_INT(rd32le(b + 40), n - 44);
        int count = (n - 44) / 2, peak = 0, clip = 0;
        for (int k = 0; k < count; k++)
        {
            int s = (i16)rd16le(b + 44 + 2 * k);
            if (s < 0) s = -s;
            if (s > peak) peak = s;
            if (s >= 32767) clip++;
        }
        CHECK(peak > 12000);
        CHECK_INT(clip, 0);
        int first = (i16)rd16le(b + 44), last = (i16)rd16le(b + n - 2);
        CHECK(first > -200 && first < 200);     // starts and ends near silence: loops cleanly
        CHECK(last > -200 && last < 200);
        if (getenv("SOUNDS_OUT"))
        {
            char path[512];
            snprintf(path, sizeof(path), "%s/%s.wav", getenv("SOUNDS_OUT"), soundName(i));
            FILE* f = fopen(path, "wb");
            if (f) { fwrite(b, 1, n, f); fclose(f); }
        }
        free(b);
    }
    TEST_DONE("sounds");
}
