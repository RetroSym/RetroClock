// sounds: see sounds.h. Sound 0 is the chime (chime.cpp); the others are made here, each
// from a function of time that is then scaled so its loudest point sits at 80% of full scale.
#include "sounds.h"
#include "chime.h"

namespace gl {

namespace {

enum { kHeader = 44 };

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

double decay(double t, double tau)      // e^(-t/tau), 0 before t = 0 is never asked
{
    if (t < 0) return 0;
    double x = t / tau / 16;
    double e = 1 - x * (1 - x / 2 * (1 - x / 3 * (1 - x / 4)));
    if (e < 0) return 0;
    for (int i = 0; i < 4; i++) e *= e;
    return e;
}

double ramp(double t, double len)       // 0 to 1 over len seconds
{
    if (t <= 0) return 0;
    return t < len ? t / len : 1;
}

// a classic alarm clock bell: a hammer striking about 18 times a second, in two bursts
double bell(double t)
{
    const double f = 1760;
    double tone = 0.6 * vsin(f * t) + 0.28 * vsin(2.41 * f * t) + 0.12 * vsin(3.93 * f * t);
    double env = 0;
    for (int b = 0; b < 2; b++)
    {
        double start = b * 0.9, len = 0.7;
        double u = t - start;
        if (u < 0) continue;
        if (u < len)
        {
            double k = (double)(i64)(u * 18) / 18;      // the last strike
            env += ramp(u, 0.004) * (0.45 + 0.55 * decay(u - k, 0.03));
        }
        else
            env += 0.45 * decay(u - len, 0.07);
    }
    return env * tone;
}

// a digital watch: four quick beeps, then a rest
double digital(double t)
{
    const double f = 2048, on = 0.09, step = 0.15;
    int n = (int)(t / step);
    if (n > 3) return 0;
    double u = t - n * step;
    if (u >= on) return 0;
    double env = ramp(u, 0.003) * ramp(on - u, 0.003);
    return env * (vsin(f * t) + vsin(3 * f * t) / 3 + vsin(5 * f * t) / 5);
}

// a rising four-note call: C6 E6 G6 C7
double beacon(double t)
{
    static const double kF[4] = { 1046.50, 1318.51, 1567.98, 2093.00 };
    double v = 0;
    for (int i = 0; i < 4; i++)
    {
        double u = t - i * 0.14;
        if (u < 0) break;
        double env = ramp(u, 0.004) * decay(u, i == 3 ? 0.35 : 0.2);
        v += env * (0.75 * vsin(kF[i] * u) + 0.25 * vsin(2 * kF[i] * u));
    }
    double left = 1.6 - t;              // fade the tail so the loop joins quietly
    if (left < 0.1) v *= left / 0.1;
    return v;
}

// a short marimba tune
double marimba(double t)
{
    static const double kAt[7] = { 0, 0.2, 0.4, 0.6, 0.8, 1.0, 1.4 };
    static const double kF[7] = { 783.99, 1046.50, 1318.51, 1567.98, 1318.51, 1046.50, 1567.98 };
    double v = 0;
    for (int i = 0; i < 7; i++)
    {
        double u = t - kAt[i];
        if (u < 0) break;
        double env = ramp(u, 0.002);
        v += env * (vsin(kF[i] * u) * decay(u, 0.16) + 0.3 * vsin(3.99 * kF[i] * u) * decay(u, 0.025));
    }
    double left = 2.2 - t;
    if (left < 0.1) v *= left / 0.1;
    return v;
}

// birdsong: rising chirps in two groups
double chirp(double t)
{
    static const double kAt[5] = { 0, 0.18, 0.36, 0.9, 1.08 };
    const double d = 0.11, f0 = 2600, f1 = 3900;
    double v = 0;
    for (int i = 0; i < 5; i++)
    {
        double u = t - kAt[i];
        if (u < 0 || u >= d) continue;
        double phase = f0 * u + (f1 - f0) / (2 * d) * u * u;   // the frequency sweeps up
        v += vsin(0.5 * u / d) * vsin(phase);                  // a smooth hump
    }
    return v;
}

typedef double (*Synth)(double);

struct Sound { const char* tone; const char* name; const char* file; Synth fn; double secs; };

const Sound kSounds[kSoundCount] = {
    { "", "Chime", "chime.wav", 0, 0 },
    { "#bell", "Bell", "bell.wav", bell, 2.0 },
    { "#digital", "Digital", "digital.wav", digital, 1.2 },
    { "#beacon", "Beacon", "beacon.wav", beacon, 1.6 },
    { "#marimba", "Marimba", "marimba.wav", marimba, 2.2 },
    { "#chirp", "Birds", "birds.wav", chirp, 1.8 },
};

int samples(int i) { return (int)(kSounds[i].secs * kSoundRate + 0.5); }

bool same(const char* a, const char* b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

} // namespace

const char* soundTone(int i) { return i >= 0 && i < kSoundCount ? kSounds[i].tone : ""; }
const char* soundName(int i) { return i >= 0 && i < kSoundCount ? kSounds[i].name : ""; }
const char* soundFile(int i) { return i >= 0 && i < kSoundCount ? kSounds[i].file : ""; }

int soundIndex(const char* tone)
{
    if (!tone) return -1;
    for (int i = 0; i < kSoundCount; i++) if (same(tone, kSounds[i].tone)) return i;
    return -1;
}

int soundSize(int i)
{
    if (i < 0 || i >= kSoundCount) return 0;
    if (i == 0) return chimeSize();
    return kHeader + samples(i) * 2;
}

int soundWav(int i, u8* out, int cap)
{
    if (i < 0 || i >= kSoundCount || !out || cap < soundSize(i)) return -1;
    if (i == 0) return chimeWav(out, cap);
    int n = samples(i), size = soundSize(i);
    Synth fn = kSounds[i].fn;
    double peak = 0;
    for (int k = 0; k < n; k++)
    {
        double v = fn((double)k / kSoundRate);
        if (v < 0) v = -v;
        if (v > peak) peak = v;
    }
    double scale = peak > 0 ? 0.8 * 32767 / peak : 0;
    u8* p = out;
    memcpy(p, "RIFF", 4); wr32le(p + 4, size - 8);
    memcpy(p + 8, "WAVEfmt ", 8); wr32le(p + 16, 16);
    wr16le(p + 20, 1); wr16le(p + 22, 1);                    // PCM, mono
    wr32le(p + 24, kSoundRate); wr32le(p + 28, kSoundRate * 2);
    wr16le(p + 32, 2); wr16le(p + 34, 16);
    memcpy(p + 36, "data", 4); wr32le(p + 40, n * 2);
    p += kHeader;
    for (int k = 0; k < n; k++)
    {
        int s = (int)(fn((double)k / kSoundRate) * scale);
        if (s > 32767) s = 32767;
        if (s < -32768) s = -32768;
        wr16le(p + 2 * k, (u32)(u16)(i16)s);
    }
    return size;
}

} // namespace gl
