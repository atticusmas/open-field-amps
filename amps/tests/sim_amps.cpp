// porta and amp (amps_dsp.h) in the Blackfin simulator: the cycles of a block for porta at its corners and for every
// amp voicing at a low and a high gain, with and without the cabinet, and a hash of the output. The Mac build
// (-DON_MAC) prints the same hashes; check.sh holds the Mac build to them.
// The input is guitar-like: six decaying harmonics, a new strum every 0.2 s with a burst of noise, at a level set
// per run (as the base hands an effect the mean of the sides, Q31 in `io`).
#include "amps_dsp.h"
#ifdef ON_MAC
#include <stdio.h>
static void put(const char* s) { fputs(s, stdout); }
static void putu(unsigned v) { printf("%u", v); }
static unsigned cycles() { return 0; }
#else
#include "simio.h"
static void put(const char* s) { sim_puts(s); }
static void putu(unsigned v) { sim_putu(v); }
static unsigned cycles() { return sim_cycles(); }
#endif
typedef unsigned u32;
typedef int i32;
static const short SINE_Q15[65] = {0, 804, 1608, 2410, 3212, 4011, 4808, 5602, 6393, 7179, 7962, 8739, 9512, 10278, 11039,
    11793, 12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
    23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790, 27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956, 30273,
    30571, 30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757, 32767};
static i32 sine_q15(u32 ph) {                          // a quarter-wave table, no interpolation: enough for a test
    u32 q = ph >> 30, i = (ph >> 24) & 63u;
    i32 v = (q & 1u) ? SINE_Q15[64 - i] : SINE_Q15[i];
    return (q & 2u) ? -v : v;
}
struct Src { u32 ph[6], step[6]; i32 amp[6]; u32 rnd, t; int shift; };
static void src_block(Src* s, i32* io) {
    for (int i = 0; i < amps::FRAMES; ++i) {
        if (s->t % 8820u == 0u) {
            for (int k = 0; k < 6; ++k) s->amp[k] = 0x6000 >> k;
            s->step[0] = 16048000u + (s->rnd >> 19);
            for (int k = 1; k < 6; ++k) s->step[k] = s->step[0] * (u32)(k + 1);
        }
        i32 v = 0;
        for (int k = 0; k < 6; ++k) {
            s->ph[k] += s->step[k];
            v += sine_q15(s->ph[k]) * s->amp[k];        // Q15 x below 2^15: Q30, six of them under 2^31
            s->amp[k] -= (s->amp[k] >> 11) + 1; if (s->amp[k] < 0) s->amp[k] = 0;
        }
        s->rnd = s->rnd * 1664525u + 1013904223u;
        if (s->t % 8820u < 64u) v += (i32)(s->rnd >> 4) - (1 << 27);
        v >>= 1;                                        // Q31, under full scale
        io[i] = s->shift >= 0 ? v >> s->shift : v;      // shift 0: hot; 2: -12 dB; 4: -24 dB
        ++s->t;
    }
}
static u32 hash(u32 h, const i32* v, int n) { for (int i = 0; i < n; ++i) { h ^= (u32)v[i]; h *= 16777619u; } return h; }
static amps::Porta porta;
static amps::Amp amp;
static u32 total_mean;
// kind 0 porta, 1 amp; v the four values; shift the input's level; the knobs turned now and then when turn is set
static void run(const char* label, int kind, int v0, int v1, int v2, int v3, int shift, int blocks, int turn) {
    int values[4] = {v0, v1, v2, v3};
    if (kind == 0) amps::porta_reset(&porta); else amps::amp_reset(&amp);
    Src s; for (int k = 0; k < 6; ++k) { s.ph[k] = 0; s.step[k] = 0; s.amp[k] = 0; } s.t = 0; s.rnd = 12345; s.shift = shift;
    u32 h = 2166136261u, most = 0, sum = 0;
    i32 io[amps::FRAMES];
    for (int b = 0; b < blocks; ++b) {
        src_block(&s, io);
        if (turn && (b & 31) == 31) {                     // the gain and tone (low and high) moved: no division here either
            values[1] += 37; if (values[1] > 100) values[1] -= 101;
            values[2] += 53; if (values[2] > 100) values[2] -= 101;
        }
        u32 c0 = cycles();
        if (kind == 0) amps::porta_process(&porta, io, values, b == 0); else amps::amp_process(&amp, io, values, b == 0);
        u32 c = cycles() - c0;
        if (b >= 8) { sum += c; if (c > most) most = c; }
        h = hash(h, io, amps::FRAMES);
    }
    u32 n = (u32)(blocks - 8), mean = 0; for (u32 acc = sum; acc >= n; acc -= n) ++mean;   // no division
    total_mean += mean;
    put(label); put(": mean "); putu(mean); put(", most "); putu(most); put(", hash "); putu(h); put("\n");
}
int main() {
    const int B = 200;
    run("porta clean", 0, 0, 50, 50, 0, 2, B, 0);
    run("porta trim 30 tape 50", 0, 30, 50, 50, 50, 2, B, 0);
    run("porta trim 70 tape 100", 0, 70, 60, 40, 100, 2, B, 0);
    run("porta trim 100 tape 100 hot", 0, 100, 50, 50, 100, 0, B, 0);
    run("porta trim 45 tape 30 turned", 0, 45, 20, 80, 30, 4, B, 1);
    for (int m = 0; m < amps::MODELS; ++m) {
        static const char* const NAME[amps::MODELS][2] = {{"amp tweed low", "amp tweed high"}, {"amp black low", "amp black high"},
            {"amp plexi low", "amp plexi high"}, {"amp topboost low", "amp topboost high"}, {"amp lead low", "amp lead high"},
            {"amp bass low", "amp bass high"}};
        run(NAME[m][0], 1, m, 20, 50, 100, 2, B, 0);
        run(NAME[m][1], 1, m, 90, 70, 100, 0, B, 0);
    }
    run("amp plexi no cab", 1, 2, 60, 50, 0, 2, B, 0);
    run("amp lead turned", 1, 4, 50, 50, 60, 4, B, 1);
    put("sum of means "); putu(total_mean); put("\n");
    return 0;
}
