// chime: see chime.h. Two bell strikes (A5 then E6) with a few inharmonic partials and
// an exponential decay, then a rest; 1.6 seconds in all, so it loops without a click.
#include "chime.h"

namespace gl {

namespace {

enum { kSamples = kChimeRate * 16 / 10, kHeader = 44 };

double vsin(double turns)          // sine of a fraction of a turn, no libm
{
    turns -= (double)(i64)turns;
    if (turns < 0) turns += 1;
    double deg = turns * 360;
    if (deg > 180) deg -= 360;
    if (deg > 90) deg = 180 - deg;
    if (deg < -90) deg = -180 - deg;
    double x = deg * 3.14159265358979323846 / 180, x2 = x * x;
    return x * (1 - x2 / 6 * (1 - x2 / 20 * (1 - x2 / 42 * (1 - x2 / 72 * (1 - x2 / 110)))));
}

double decay(double t, double tau)      // e^(-t/tau) by repeated squaring of a series
{
    double x = t / tau / 16;
    double e = 1 - x * (1 - x / 2 * (1 - x / 3 * (1 - x / 4)));
    for (int i = 0; i < 4; i++) e *= e;
    return e < 0 ? 0 : e;
}

double strike(double t, double f)
{
    if (t < 0) return 0;
    double attack = t < 0.004 ? t / 0.004 : 1;
    return attack * (0.62 * vsin(f * t) * decay(t, 0.42)
                   + 0.22 * vsin(2.0 * f * t) * decay(t, 0.22)
                   + 0.10 * vsin(2.76 * f * t) * decay(t, 0.12)
                   + 0.06 * vsin(5.40 * f * t) * decay(t, 0.06));
}

} // namespace

int chimeSize() { return kHeader + kSamples * 2; }

int chimeWav(u8* out, int cap)
{
    if (!out || cap < chimeSize()) return -1;
    u8* p = out;
    memcpy(p, "RIFF", 4); wr32le(p + 4, chimeSize() - 8);
    memcpy(p + 8, "WAVEfmt ", 8); wr32le(p + 16, 16);
    wr16le(p + 20, 1); wr16le(p + 22, 1);                    // PCM, mono
    wr32le(p + 24, kChimeRate); wr32le(p + 28, kChimeRate * 2);
    wr16le(p + 32, 2); wr16le(p + 34, 16);
    memcpy(p + 36, "data", 4); wr32le(p + 40, kSamples * 2);
    p += kHeader;
    for (int i = 0; i < kSamples; i++)
    {
        double t = (double)i / kChimeRate;
        double v = strike(t, 880.0) + 0.85 * strike(t - 0.28, 1318.51);
        // fade the very end so the loop joins quietly
        double left = (double)(kSamples - i) / kChimeRate;
        if (left < 0.05) v *= left / 0.05;
        int s = (int)(v * 0.8 * 32767);
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        wr16le(p + 2 * i, (u32)(u16)(i16)s);
    }
    return chimeSize();
}

} // namespace gl
