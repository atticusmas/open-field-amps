// amps 8's shortcuts in amps_post.s, checked against amps_dsp.h's C over every input they can meet (the Mac):
//   1. the power stage's curve: for every r the stage can make (-32768 .. 32767) and every sag (2048 .. 4096), on each
//      curve a voicing's power stage uses, the C's shaped(curve, (held(r) * sag) >> 12) equals the assembly's: v =
//      ((r sag) << 5, saturated) >>> 17, the table read from its middle entry at v >> 5 with the fraction v & 31;
//   2. the 16 x 16 products' operands fit 16 bits: x >> 13 for |x| < 2^28, pg_m, sag_q12, env >> 15 for env < 2^28,
//      r for every x and voicing, a curve's steps and the fraction;
//   3. env stays in 0 .. 2^28 - 1 (the bound 2. needs): every update from the edges and from a sweep stays inside.
// Build and run:  amps/tests/check.sh (or clang++ -std=c++11 -O2 -DON_MAC -I amps amps/tests/post_bounds_test.cpp)
// -DMUTATE uses << 4 for << 5 in 1. (the clamp a bit too wide): the test must then fail.
#include "amps_dsp.h"
#include <stdio.h>
using namespace amps;

static int sat_shl(long long v, int n) {               // Blackfin's R << n (S): the 32-bit result saturated
    long long r = v * (1LL << n);
    if (r > 0x7fffffffLL) return 0x7fffffff;
    if (r < -0x80000000LL) return (int)0x80000000u;
    return (int)r;
}
static int asm_curve(const short* t, int r, int sag) {
    int p = r * sag;                                    // R0.L * R2.L (IS): both fit 16 bits (checked below)
#ifdef MUTATE
    int v = sat_shl(p, 4) >> 16;
#else
    int v = sat_shl(p, 5) >> 17;
#endif
    const short* mid = t + 512;
    int i = v >> 5, f = v - (i << 5);
    return mid[i] + (((mid[i + 1] - mid[i]) * f) >> 5);
}
int main() {
    long long checks = 0, bad = 0;
    const short* curves[3] = {SOFT_Q15, HARD_Q15, TUBE_Q15};
    // 1.
    for (int c = 0; c < 3; ++c) {
        if (curves[c][1023] != curves[c][1024]) { printf("curve %d: last two entries differ\n", c); ++bad; }
        for (int r = -32768; r <= 32767; ++r)
            for (int sag = 2048; sag <= 4096; ++sag) {
                int want = shaped(curves[c], (clamp(r, -32767, 32767) * sag) >> 12);
                int got = asm_curve(curves[c], r, sag);
                ++checks;
                if (want != got) { if (bad < 10) printf("curve %d r %d sag %d: C %d, asm %d\n", c, r, sag, want, got); ++bad; }
            }
    }
    // 2.
    for (int c = 0; c < 3; ++c)
        for (int i = 0; i < 1024; ++i) {
            int step = curves[c][i + 1] - curves[c][i];
            ++checks; if (step < -32768 || step > 32767) { printf("curve %d step %d out of 16 bits\n", c, i); ++bad; }
        }
    if (((-RAIL28) >> 13) < -32768 || (RAIL28 >> 13) > 32767) { printf("x >> 13 out of 16 bits\n"); ++bad; }
    if (((RAIL28) >> 15) > 32767) { printf("env >> 15 out of 16 bits\n"); ++bad; }
    for (int m = 0; m < MODELS; ++m) {
        const Voicing& v = VOICINGS[m];
        Gain pg = gain_of(v.power_q8);
        int sh = 14 - pg.e;
        ++checks;
        if (pg.m < 0 || pg.m > 32767 || v.sag_q12 < 0 || v.sag_q12 > 32767 || sh < 0) { printf("voicing %d: a constant out of 16 bits\n", m); ++bad; }
        for (int xs = -32768; xs <= 32767; ++xs) {     // every x >> 13
            int r = (xs * pg.m) >> sh;
            ++checks;
            if (r < -32768 || r > 32767) { printf("voicing %d: r %d out of 16 bits\n", m, r); ++bad; break; }
        }
        int smax = ((RAIL28 >> 15) * v.sag_q12) >> 12;  // the sag's product at the largest env
        if (smax < 0) { printf("voicing %d: sag product overflows\n", m); ++bad; }
    }
    // 3. env' = env + (load > env ? (load - env) >> 5 : (load - env) >> 12) for env, load in 0 .. RAIL28
    const int edge[] = {0, 1, 2, 31, 32, 4095, 4096, 4097, 1 << 20, RAIL28 - 4097, RAIL28 - 32, RAIL28 - 1, RAIL28};
    const int E = (int)(sizeof(edge) / sizeof(edge[0]));
    unsigned rnd = 12345u;
    for (int k = 0; k < 4000000; ++k) {
        int env, load;
        if (k < E * E) { env = edge[k / E]; load = edge[k % E]; }
        else { rnd = rnd * 1664525u + 1013904223u; env = (int)(rnd >> 4); rnd = rnd * 1664525u + 1013904223u; load = (int)(rnd >> 4); }
        int e2 = env + (load > env ? (load - env) >> 5 : (load - env) >> 12);
        ++checks;
        if (e2 < 0 || e2 > RAIL28) { printf("env %d load %d: env becomes %d\n", env, load, e2); ++bad; }
    }
    // 4. (amps 10) porta's preamp: w = ((c - dc) >> 15) * back as a 16 x 16 product. y = t(v0) + t(v1) - rest2 with t on
    // HARD's table and rest2 = 2 shaped(HARD, bias) for every trim's bias; c = y << 11; dc follows c (dc += (c - dc) >> 10,
    // so dc stays within c's range less 1024); then (c - dc) >> 15 is within 16 bits, and back (TRIM_BACK_Q15) within 15.
    {
        int tmin = 0, tmax = 0, rmin = 1 << 30, rmax = -(1 << 30);
        for (int i = 0; i < 1025; ++i) { if (HARD_Q15[i] < tmin) tmin = HARD_Q15[i]; if (HARD_Q15[i] > tmax) tmax = HARD_Q15[i]; }
        for (int trim = 0; trim <= 100; ++trim) { int r2 = shaped(HARD_Q15, 287 + trim * 8) << 1; if (r2 < rmin) rmin = r2; if (r2 > rmax) rmax = r2; }
        const long long cmin = (long long)(2 * tmin - rmax) << 11, cmax = (long long)(2 * tmax - rmin) << 11;
        const long long dmin = cmin - 1024, dmax = cmax;            // where dc can be
        const long long lo = (cmin - dmax) >> 15, hi = (cmax - dmin) >> 15;
        ++checks;
        if (lo < -32768 || hi > 32767) { printf("porta: (c - dc) >> 15 in %lld .. %lld, out of 16 bits\n", lo, hi); ++bad; }
        int bmax = 0; for (int t = 0; t <= 100; ++t) if (TRIM_BACK_Q15[t] > bmax) bmax = TRIM_BACK_Q15[t];
        ++checks;
        if (bmax > 32767) { printf("porta: back %d out of 16 bits\n", bmax); ++bad; }
        printf("porta's preamp: (c - dc) >> 15 in %lld .. %lld, back at most %d\n", lo, hi, bmax);
    }
    // 5. (amps 10) amp's stage: the curve's input as rails(x) + bias16 held to 0 .. 32767, rails not held to +-32767
    // first: the same for every rails value when bias16 is in 0 .. 32767; and the unheld sum stays in 32 bits.
    for (int m = 0; m < MODELS; ++m) {
        const Voicing& v = VOICINGS[m];
        for (int k = 0; k < v.stages; ++k) {
            const int b16 = v.bias[k] + 16384;
            ++checks;
            if (b16 < 0 || b16 > 32767) { printf("voicing %d stage %d: bias16 %d out of 0 .. 32767\n", m, k, b16); ++bad; }
            for (int r = -40000; r <= 40000; ++r) {
                const int held = clamp(clamp(r, -32767, 32767) + b16, 0, 32767), unheld = clamp(r + b16, 0, 32767);
                ++checks;
                if (held != unheld) { if (bad < 10) printf("voicing %d stage %d rails %d: %d against %d\n", m, k, r, held, unheld); ++bad; }
            }
            // |x| < 2^30 (the coupled input), g_m < 2^14, g_sh >= 0: |rails| < 2^30, plus bias16 in 32 bits
            Gain g = gain_of(v.gain_q8[k] + ((v.knob_q8[k] * 100 * 41) >> 12));
            ++checks;
            if (g.m >= (1 << 14) || 14 - g.e < 0) { printf("voicing %d stage %d: gain %d, shift %d\n", m, k, g.m, 14 - g.e); ++bad; }
        }
    }
    printf("post_bounds_test: %lld checks, %lld failed\n", checks, bad);
    return bad ? 1 : 0;
}
