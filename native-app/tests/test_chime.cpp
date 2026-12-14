// tests for core/chime: a valid WAV header, sound that starts and ends quietly, no clipping.
#include "check.h"
#include "../core/chime.h"
using namespace gl;

int main()
{
    int n = chimeSize();
    CHECK(n > 44);
    u8* b = (u8*)malloc(n);
    CHECK_INT(chimeWav(b, n - 1), -1);
    CHECK_INT(chimeWav(b, n), n);
    CHECK(memcmp(b, "RIFF", 4) == 0 && memcmp(b + 8, "WAVEfmt ", 8) == 0 && memcmp(b + 36, "data", 4) == 0);
    CHECK_INT(rd32le(b + 4), n - 8);
    CHECK_INT(rd16le(b + 20), 1);
    CHECK_INT(rd16le(b + 22), 1);
    CHECK_INT(rd32le(b + 24), kChimeRate);
    CHECK_INT(rd16le(b + 34), 16);
    CHECK_INT(rd32le(b + 40), n - 44);
    int samples = (n - 44) / 2, peak = 0, clip = 0;
    for (int i = 0; i < samples; i++)
    {
        int s = (i16)rd16le(b + 44 + 2 * i);
        if (s < 0) s = -s;
        if (s > peak) peak = s;
        if (s >= 32767) clip++;
    }
    CHECK(peak > 12000);                    // loud enough
    CHECK_INT(clip, 0);
    CHECK((i16)rd16le(b + 44) == 0);        // starts at silence
    int last = (i16)rd16le(b + n - 2);
    CHECK(last > -200 && last < 200);       // ends near silence: loops without a click
    if (getenv("CHIME_OUT")) { FILE* f = fopen(getenv("CHIME_OUT"), "wb"); fwrite(b, 1, n, f); fclose(f); }
    free(b);
    TEST_DONE("chime");
}
