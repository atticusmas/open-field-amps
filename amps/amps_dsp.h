// The amps' sound: two effects for the OP-1 Field, in whole numbers only. Compiled into the pack for the unit and, as it
// stands, into host/amps_render on the Mac, so what the Mac renders is what the unit plays, sample for sample. The unit's
// rules for an effect's process hold: no floating point, no division, no 64-bit multiply, no library; every sum held at
// full scale. A block is 64 frames at 44,100.
//
//   PORTA  a four-track cassette portastudio's channel, played as a guitar preamp. The trim drives the op-amp mic preamp
//          into its rails (a hard-ish knee, more uneven the harder it is pushed, its slew rounding the top), up to +60 dB;
//          the channel's two shelving EQs, low at 100 Hz and high at 10 kHz, +-10 dB; in the trim's top half the
//          channel's line amp after them breaks up too; then the cassette: the record head saturates and squeezes what
//          the pre-emphasis lifted, the playback head's bump fills the low end, the top the tape cannot hold rolls off,
//          and wow and flutter move the pitch. No hiss: gain brings up the noise of what comes in. Knobs: trim, low,
//          high, tape. Mono, as a portastudio's channel and track are.
//   AMP    a guitar amp and its cabinet, six voicings: tweed (a small American combo pushed), black (a clean American combo),
//          plexi (a British stack), top boost (a British combo's chime), lead (a high-gain head) and bass. Each is a chain
//          of gain stages with the coupling and the plate filtering between them, a tone stack with the voicing's own
//          middle, a power stage that sags under the load, and a speaker cabinet. Knobs: model, gain, tone, cab (0 the
//          amp straight, 100 through its cabinet). Mono, as an amp is.
//
// Every clipping stage runs at twice the rate, a straight line up and two frames averaged down, which keeps the
// aliasing of a hard clip under the rest's noise at a guitar's levels. Levels inside are Q28 (2^28 full scale, the input
// shifted down three bits for headroom), and a clipping stage's rail is 2^27, six decibels under full scale.
#ifndef AMPS_DSP_H
#define AMPS_DSP_H
#include "amps_tables.h"

namespace amps {

typedef unsigned int u32;

enum { FRAMES = 64, RAIL = 1 << 27 };
enum { TRIM = 0, LOW = 1, HIGH = 2, TAPE = 3 };                // porta's values, 0 .. 100
enum { MODEL = 0, GAIN = 1, TONE = 2, CAB = 3 };              // amp's: model 0 .. 5, the others 0 .. 100
enum { TWEED, BLACK, PLEXI, TOPBOOST, LEAD, BASS, MODELS };
enum { CURVE_SOFT, CURVE_HARD, CURVE_TUBE };

static inline int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline int held28(int v) { return clamp(v, -(1 << 28) + 1, (1 << 28) - 1); }

static inline int top_bit(u32 x) {
    int p = 0;
    if (x >= 1u << 16) { x >>= 16; p += 16; }
    if (x >= 1u << 8) { x >>= 8; p += 8; }
    if (x >= 1u << 4) { x >>= 4; p += 4; }
    if (x >= 1u << 2) { x >>= 2; p += 2; }
    if (x >= 1u << 1) { p += 1; }
    return p;
}

// A coefficient c, 0 < c < 2, as a 15-bit mantissa and a shift: c = m / 2^sh, sh >= 14.
struct Small { int m, sh; };
static inline Small small_of(u32 c31) {
    Small s;
    if (c31 == 0u) { s.m = 0; s.sh = 14; return s; }
    int z = 31 - top_bit(c31);
    s.m = (int)((c31 << z) >> 17);
    s.sh = 14 + z;
    return s;
}
static inline int mul_small(int v, Small c) { return ((v >> 14) * c.m) >> (c.sh - 14); }   // |v| below 2^29

// Filters by frequency: the index of f in the tables is 16 x log2(f / 8 Hz); at twice the rate, 16 less.
static inline Small one_pole(int i) { return small_of(ONE_POLE_Q31[clamp(i, 0, 255)]); }
static inline Small svf_f(int i) { return small_of(SVF_F_Q31[clamp(i, 0, 255)]); }
static const Small SVF_Q07 = {22938, 15};              // the state-variable filter's damping 1/Q at Q 1.43: 0.7

static inline const short* curve_of(int c) { return c == CURVE_HARD ? HARD_Q15 : c == CURVE_TUBE ? TUBE_Q15 : SOFT_Q15; }
static inline int shaped(const short* t, int x_q12) {  // a curve of the tables at x (Q12, 4096 a rail), Q15 out
    int u = x_q12 + 16384;
    if (u <= 0) return t[0];
    if (u >= 32768) return t[1024];
    int i = u >> 5, f = u & 31;
    return t[i] + (((t[i + 1] - t[i]) * f) >> 5);
}

// A gain as 2^(oct / 256): its mantissa (Q12) and its whole octaves.
struct Gain { int m, e; };
static inline Gain gain_of(int oct_q8) {
    if (oct_q8 < 0) oct_q8 = 0;
    if (oct_q8 > 14 * 256) oct_q8 = 14 * 256;
    Gain g;
    g.m = EXP2_Q12[oct_q8 & 255];
    g.e = oct_q8 >> 8;
    return g;
}
// x (Q28) times the gain, in rails as the curves read it (Q12, 4096 a rail): x x m x 2^e / 2^27 x 4096 / 4096.
static inline int to_rails(int x, Gain g) {
    int u = ((x >> 13) * g.m) >> (14 - g.e);           // (x >> 13) below 2^16 x m below 2^13
    return clamp(u, -32767, 32767);
}

// A sum held at full scale, for the output.
static inline int out31(int q28) { return held28(q28) << 3; }

// --------------------------------------------------------------------------------------------- the portastudio

// amps 6: the block's constants and work buffer, as the parts take them (amps_porta.s reads these offsets).
struct PortaWork {
    int g_m, g_sh, bias16, rest2, back;                 // 0 .. 16
    int low_m, low_s, high_m, high_s, g_low, g_high;    // 20 .. 40
    int line_q12, line_back, line_rest;                 // 44 .. 52
    int drive_q12, tape_back, tape;                     // 56 .. 64
    int bq_m, bq_s, bf_m, bf_s, top_m, top_s;           // 68 .. 88
    int behind, dbehind;                                // 92, 96
    int w[FRAMES];                                      // 100: the block between the parts
    int u[2 * FRAMES], v[2 * FRAMES];                   // the preamp's two half-frames (the unit's parts)
};

struct Porta {
    int hp;                     // the input's coupling (a slow mean taken off)
    int last;                   // the frame before, for the straight line up to twice the rate
    int slew;                   // the op-amp's output: it moves at most so far a half-frame
    int dc;                     // the mean the uneven clip leaves, taken off
    int low_lp, high_lp;        // the shelves' one-poles
    int pre_lp;                 // the record head's pre-emphasis
    int bump_lo, bump_bp;       // the playback head's bump (a state-variable resonance)
    int top1, top2;             // the tape's top: two one-poles
    u32 noise;                  // (unused since version 2: no hiss)
    u32 at;                     // the wow line's write place
    u32 wow, flutter;           // their phases
    u32 drift;                  // a slow wander of the wow's speed
    int line[1024];             // the wow and flutter's delay line
    int peak;                   // the block's most drive into the preamp, in rails (Q12, 4096 a rail), for the page
    PortaWork work;             // amps 6: the parts' constants and work block (not state: made anew every block)
};

static void porta_reset(Porta* p) {
    unsigned char* b = (unsigned char*)p;
    for (u32 i = 0; i < (u32)sizeof(Porta); ++i) b[i] = 0;
    p->noise = 0x2545f491u;
    p->drift = 12345u;
}

// How far behind the wow line is read at a phase of each (Q16 frames): 16 frames, and wow and flutter around it.
static inline int porta_behind(u32 wow, u32 flutter, int wow_depth, int flutter_depth) {
    int wv = LFO_Q15[(wow >> 24) & 255u], fv = LFO_Q15[(flutter >> 24) & 255u];
    return (16 << 16) + ((wv * wow_depth) >> 7) + ((fv * flutter_depth) >> 7);   // depths in Q8 frames: x 2^8 more
}

// amps 6: the parts of a porta block, in C (the Mac, and the reference the unit's assembly is held to bit for bit).
static inline int to_rails_k(int x, int m, int sh) { return clamp(((x >> 13) * m) >> sh, -32767, 32767); }
static inline int mul_k(int v, int m, int s) { return ((v >> 14) * m) >> s; }
#ifdef __bfin__
extern "C" void amps_p1a(const int* io, int* u, int* k);
extern "C" void amps_p1b(const int* u, int* v, int* k);
extern "C" void amps_p1c(const int* v, int* w, int* k);
static void porta_pass1(Porta* p, const int* io) {     // the unit: amps_porta.s, the C below's steps exactly
    PortaWork& k = p->work;
    int ka[4] = {p->hp, p->last, k.g_m, k.g_sh};
    amps_p1a(io, k.u, ka);
    p->hp = ka[0]; p->last = ka[1];
    int kb[3] = {p->slew, 0, k.bias16};
    amps_p1b(k.u, k.v, kb);
    p->slew = kb[0]; p->peak = kb[1];
    int kc[4] = {p->dc, k.rest2, k.back, (int)HARD_Q15};
    amps_p1c(k.v, k.w, kc);
    p->dc = kc[0];
}
#else
static void porta_pass1(Porta* p, const int* io) {
    PortaWork& k = p->work; int* w = k.w;
    int hp = p->hp, last = p->last, slew = p->slew, dc = p->dc, pk = 0;
    const int bias = k.bias16 - 16384;
    for (u32 n = 0; n < (u32)FRAMES; ++n) {
        int x = io[n] >> 3;
        hp += (x - hp) >> 11;
        x -= hp;
        int u = to_rails_k((last >> 1) + (x >> 1), k.g_m, k.g_sh);
        slew += clamp(u - slew, -1843, 1843);
        int y = shaped(HARD_Q15, slew + bias);
        u = to_rails_k(x, k.g_m, k.g_sh);
        int au = u < 0 ? -u : u;
        if (au > pk) pk = au;
        slew += clamp(u - slew, -1843, 1843);
        y += shaped(HARD_Q15, slew + bias) - k.rest2;
        last = x;
        int c = y << 11;
        dc += (c - dc) >> 10;
        c -= dc;
        w[n] = (c >> 15) * k.back;
    }
    p->hp = hp; p->last = last; p->slew = slew; p->dc = dc; p->peak = pk;
}
#endif
#ifdef __bfin__
extern "C" void amps_p3(int* w, int* k);
static void porta_pass3(Porta* p) {                     // the unit: amps_porta.s
    PortaWork& k = p->work;
    int kc[4] = {k.line_q12, k.line_back, k.line_rest, (int)TUBE_Q15};
    amps_p3(k.w, kc);
}
#endif
static void porta_pass2(Porta* p) {
    PortaWork& k = p->work; int* w = k.w;
    int llp = p->low_lp, hlp = p->high_lp;
    for (u32 n = 0; n < (u32)FRAMES; ++n) {
        const int c = w[n];
        llp += mul_k(c - llp, k.low_m, k.low_s);
        hlp += mul_k(c - hlp, k.high_m, k.high_s);
        w[n] = held28(c + ((llp >> 12) * k.g_low) + (((c - hlp) >> 12) * k.g_high));
    }
    p->low_lp = llp; p->high_lp = hlp;
}
#ifndef __bfin__
static void porta_pass3(Porta* p) {
    PortaWork& k = p->work; int* w = k.w;
    for (u32 n = 0; n < (u32)FRAMES; ++n) {
        const int e = w[n];
        const int r = shaped(TUBE_Q15, (((e >> 13) * k.line_q12) >> 14)) - k.line_rest;
        w[n] = (r * k.line_back) >> 3;
    }
}
#endif
#ifdef __bfin__
extern "C" void amps_p4(int* w, int* k);
static void porta_pass4(Porta* p) {                     // the unit: amps_porta.s
    PortaWork& k = p->work;
    int kd[5] = {p->pre_lp, k.tape, k.drive_q12, k.tape_back, (int)SOFT_Q15};
    amps_p4(k.w, kd);
    p->pre_lp = kd[0];
}
#else
static void porta_pass4(Porta* p) {
    PortaWork& k = p->work; int* w = k.w;
    int pre_lp = p->pre_lp;
    for (u32 n = 0; n < (u32)FRAMES; ++n) {
        int e = w[n];
        pre_lp += (e - pre_lp) >> 2;
        if (k.tape > 0) {
            const int pre = e + ((e - pre_lp) >> 1);
            const int r = shaped(SOFT_Q15, (((pre >> 13) * k.drive_q12) >> 14));
            e = (r * k.tape_back) >> 3;
        }
        w[n] = e;
    }
    p->pre_lp = pre_lp;
}
#endif
#ifdef __bfin__
extern "C" void amps_p5a(const int* w, int* b, int* k);
extern "C" void amps_p5b(int* w, const int* b, int* k);
extern "C" void amps_p6(const int* w, int* io, int* k);
static void porta_pass5(Porta* p) {                     // the unit: amps_porta.s
    PortaWork& k = p->work;
    int ka[6] = {p->bump_lo, p->bump_bp, k.bq_m, k.bq_s, k.bf_m, k.bf_s};
    amps_p5a(k.w, k.u, ka);
    p->bump_lo = ka[0]; p->bump_bp = ka[1];
    int kb[5] = {p->top1, p->top2, k.tape, k.top_m, k.top_s};
    amps_p5b(k.w, k.u, kb);
    p->top1 = kb[0]; p->top2 = kb[1];
}
static void porta_pass6(Porta* p, int* io) {
    PortaWork& k = p->work;
    int kc[4] = {(int)p->at, k.behind, k.dbehind, (int)p->line};
    amps_p6(k.w, io, kc);
    p->at = (u32)kc[0];
}
#else
static void porta_pass5(Porta* p) {
    PortaWork& k = p->work; int* w = k.w;
    int blo = p->bump_lo, bbp = p->bump_bp, t1 = p->top1, t2 = p->top2;
    for (u32 n = 0; n < (u32)FRAMES; ++n) {
        int e = w[n];
        const int hi = (e >> 1) - blo - mul_k(bbp, k.bq_m, k.bq_s);
        bbp += mul_k(hi, k.bf_m, k.bf_s);
        blo += mul_k(bbp, k.bf_m, k.bf_s);
        e += (bbp >> 8) * k.tape;
        t1 += mul_k(e - t1, k.top_m, k.top_s);
        t2 += mul_k(t1 - t2, k.top_m, k.top_s);
        w[n] = t2;
    }
    p->bump_lo = blo; p->bump_bp = bbp; p->top1 = t1; p->top2 = t2;
}
static void porta_pass6(Porta* p, int* io) {
    PortaWork& k = p->work; const int* w = k.w;
    u32 at = p->at; int behind = k.behind; int* line = p->line;
    for (u32 n = 0; n < (u32)FRAMES; ++n) {
        line[at & 1023u] = w[n];
        const u32 whole = (u32)(behind >> 16), frac = (u32)((behind >> 8) & 255);
        const int a = line[(at - whole) & 1023u], b = line[(at - whole - 1u) & 1023u];
        const int e = a + (((b - a) >> 8) * (int)frac);
        behind += k.dbehind;
        at += 1u;
        io[n] = out31(e);
    }
    p->at = at;
}
#endif

// One block in place, mono (a portastudio's channel is): the base hands the mean of the two sides in `io` and copies it
// back to both. values: trim, low, high, tape (0 .. 100 each). fresh: started anew (the filters forgotten and the line,
// read 16 frames behind, cleared).
static void porta_process(Porta* p, int* io, const int* values, u32 fresh) {
    if (fresh) {
        u32 n = p->noise, d = p->drift;
        porta_reset(p);
        p->noise = n; p->drift = d;
    }
    int trim = clamp(values[TRIM], 0, 100), low = clamp(values[LOW], 0, 100), high = clamp(values[HIGH], 0, 100);
    int tape = clamp(values[TAPE], 0, 100);
    // The trim: 0 .. +60 dB into the preamp (9.97 octaves: trim x 25.5 in Q8), its rail six decibels under full scale;
    // the level back, G^-0.1, so the trim brings grit with a little less loudness. The clip's bias grows with the trim,
    // from 0.07 to 0.27 of a rail: more even harmonics the harder it is pushed.
    Gain g = gain_of((trim * 1632) >> 6);
    int back = TRIM_BACK_Q15[trim];
    int bias = 287 + trim * 8;                          // Q12 of a rail
    int rest = shaped(HARD_Q15, bias);                  // the curve's value at its bias, taken off
    // The line amp after the EQ: clean below half the trim, then driven up to 4 x into a soft, uneven curve.
    int line_q12 = 4096 + (trim > 50 ? (trim - 50) * 246 : 0);
    int line_back = trim > 50 ? (int)LINE_BACK_Q15[trim - 50] : 32767;
    int line_rest = shaped(TUBE_Q15, 0);
    // The shelves: x + g_low lp100(x) + g_high (x - lp10k(x)), the gains 10^(dB/20) - 1 in Q12.
    int g_low = SHELF_G_Q12[low], g_high = SHELF_G_Q12[high];
    Small low_c = one_pole(58), high_c = one_pole(165);
    // The tape: the record drive 1 .. 3 x into tanh with the level back; the bump at 70 Hz, its Q 1.25 .. 2 and its
    // depth up to about +3 dB with the tape knob; the top from 18 kHz down to 6.5 kHz; wow (0.6 Hz, up to 12 frames) and
    // flutter (9 Hz, up to 3 frames) around 16 frames behind, worked out at the block's two ends and ramped between.
    // At 0 the tape is clean and open.
    int drive_q12 = 4096 + tape * 82;
    int tape_back = TAPE_BACK_Q15[tape];
    Small bump_f = svf_f(50), bump_q = small_of((u32)(1717986918 - tape * 6442450));
    Small top_c = one_pole(178 - ((tape * 33) >> 7) - ((tape * 33) >> 8));   // 18 kHz (wide open) to about 6.5 kHz
    int wow_depth = tape * 31, flutter_depth = tape * 8;                    // Q8 frames: up to 12 and 3 frames
    u32 wow_inc = 58312u + (u32)(((int)(p->drift >> 24) - 128) * 40);      // 0.6 Hz, wandering by +-9 %
    int behind = porta_behind(p->wow, p->flutter, wow_depth, flutter_depth);
    int behind_end = porta_behind(p->wow + wow_inc * (u32)FRAMES, p->flutter + 875000u * (u32)FRAMES, wow_depth, flutter_depth);
    int dbehind = (behind_end - behind) >> 6;
    // amps 6: the block a part at a time (porta_pass1 .. porta_pass6 below), each over the block before the next, so
    // that each part's few words stay in registers; on the unit each part is assembly (amps_porta.s), on the Mac the C.
    PortaWork& k = p->work;
    k.g_m = g.m; k.g_sh = 14 - g.e; k.bias16 = bias + 16384; k.rest2 = rest << 1; k.back = back;
    k.low_m = low_c.m; k.low_s = low_c.sh - 14; k.high_m = high_c.m; k.high_s = high_c.sh - 14; k.g_low = g_low; k.g_high = g_high;
    k.line_q12 = line_q12; k.line_back = line_back; k.line_rest = line_rest;
    k.drive_q12 = drive_q12; k.tape_back = tape_back; k.tape = tape;
    k.bq_m = bump_q.m; k.bq_s = bump_q.sh - 14; k.bf_m = bump_f.m; k.bf_s = bump_f.sh - 14; k.top_m = top_c.m; k.top_s = top_c.sh - 14;
    k.behind = behind; k.dbehind = dbehind;
    porta_pass1(p, io);                                 // the coupling, the preamp at twice the rate, its mean, the level back
    porta_pass2(p);                                     // the shelves
    if (line_q12 > 4096) porta_pass3(p);                // the line amp breaking up
    porta_pass4(p);                                     // the record head's pre-emphasis follower; the tape's curve if tape > 0
    porta_pass5(p);                                     // the playback head's bump, the tape's top
    porta_pass6(p, io);                                 // wow and flutter, out
    p->wow += wow_inc * (u32)FRAMES;
    p->flutter += 875000u * (u32)FRAMES;                // 9 Hz
    p->drift = p->drift * 1103515245u + 12345u;
}

// --------------------------------------------------------------------------------------------- the amp

struct Voicing {
    int stages;
    short gain_q8[3], knob_q8[3];   // each stage's gain in octaves (Q8), and what the gain knob adds at 100
    unsigned char hp[3];            // the coupling before each stage (a one-pole high-pass, its index at 44,100)
    unsigned char lp[3];            // the plate's low-pass after each (its index at twice the rate)
    short bias[3];                  // where on its curve each stage rests, Q12 of a rail
    unsigned char curve[3];
    unsigned char mid;              // the tone stack's middle: its frequency's index, and its gain (Q12, a band added)
    short mid_g;
    short power_q8, sag_q12;        // the power stage's drive and how much it sags under the load
    unsigned char power_curve;
    unsigned char cab_low, cab_res, cab_mid, cab_hi;   // the cabinet: its low cut, its low resonance, its middle, its top
    short cab_res_g, cab_mid_g;     // the two peaks' gains (Q12, a band added)
};
// Gains: 1 dB is 42.5 in Q8 octaves. Band gains: (10^(dB/20) - 1) / Q, Q 1.43.
static const Voicing VOICINGS[MODELS] = {
    // tweed: two stages pushed early, a fat middle, a power stage that sags; an open-back 1x12
    {2, {510, 425, 0}, {1020, 255, 0}, {37, 63, 0}, {133, 127, 0}, {819, 410, 0}, {CURVE_TUBE, CURVE_TUBE, 0},
     106, 860, 255, 1843, CURVE_TUBE, 56, 60, 127, 149, 1189, 744},
    // black: one stage, much headroom, a scooped middle; a 2x12 open back, bright
    {1, {255, 0, 0}, {1020, 0, 0}, {31, 0, 0}, {140, 0, 0}, {205, 0, 0}, {CURVE_TUBE, 0, 0},
     95, -1290, 128, 819, CURVE_SOFT, 53, 58, 133, 151, 744, 744},
    // plexi: two stages, a pushed middle; a closed 4x12
    {2, {638, 595, 0}, {850, 255, 0}, {46, 68, 0}, {137, 133, 0}, {614, 410, 0}, {CURVE_TUBE, CURVE_TUBE, 0},
     106, 1146, 383, 1229, CURVE_SOFT, 53, 58, 133, 146, 1677, 1677},
    // top boost: two stages, the chime up high, a class-A power stage that leans; a 2x12 with alnico speakers
    {2, {510, 340, 0}, {765, 170, 0}, {53, 74, 0}, {143, 140, 0}, {410, 1024, 0}, {CURVE_TUBE, CURVE_TUBE, 0},
     135, 1433, 340, 1434, CURVE_TUBE, 56, 63, 135, 153, 744, 1189},
    // lead: three stages, the second's low end cut tight (below 200 Hz), a scooped middle; a closed 4x12, strong upper middle
    {3, {850, 850, 510}, {850, 255, 0}, {58, 74, 68}, {140, 133, 127}, {410, 614, 205}, {CURVE_TUBE, CURVE_TUBE, CURVE_HARD},
     100, -1434, 255, 819, CURVE_SOFT, 56, 58, 133, 146, 1677, 2160},
    // bass: one stage, deep coupling, a little scoop; a big closed cabinet
    {1, {255, 0, 0}, {1020, 0, 0}, {26, 0, 0}, {133, 0, 0}, {205, 0, 0}, {CURVE_SOFT, 0, 0},
     95, -717, 128, 1024, CURVE_SOFT, 42, 53, 121, 143, 1189, 340},
};

struct AmpStage { int hp, lp, last; };
struct Amp {
    AmpStage stage[3];
    int in_hp;
    int tone_lp, mid_lo, mid_bp;
    int env;                        // the power stage's load, followed
    int dc;                         // the power stage's mean, taken off
    int cab_hp1, cab_hp2, res_lo, res_bp, mid2_lo, mid2_bp, cab1, cab2, cab3;
    int b[FRAMES], c[FRAMES];      // amps 7: the block between the parts (not state: made anew every block)
    int xb[FRAMES + 1], v[2 * FRAMES];   // a stage's coupled input (the frame before first) and its curves' inputs
};

static void amp_reset(Amp* a) {
    unsigned char* b = (unsigned char*)a;
    for (u32 i = 0; i < (u32)sizeof(Amp); ++i) b[i] = 0;
}

// A state-variable band at f, added to x with gain g (Q12): returns x + g x band. lo and bp are its state; it runs on
// half the level for headroom.
static inline int band_added(int x, int* lo, int* bp, Small f, int g) {
    int hi = (x >> 1) - *lo - mul_small(*bp, SVF_Q07);
    *bp += mul_small(hi, f);
    *lo += mul_small(*bp, f);
    return x + (((*bp >> 11) * g) >> 0);               // bp at half level: (bp >> 11) x g (Q12) = bp x 2 x g / 4096
}

// The per-block constants of one stage.
struct StageK { Gain g; Small hp, lp; const short* curve; int bias, rest; };

// amps 7: the block a part at a time: each part over the whole block before the next, with only its own words live
// (the same steps in the same order as amps 6's frame-by-frame chain: no part reads another's state, so the output is the
// same bit for bit). On the unit a gain stage is assembly (amps_amp.s), the rest C.
#ifdef __bfin__
extern "C" void amps_s1(const int* b, int* xb, int* k);
extern "C" void amps_s2(const int* xb, int* v, int* k);
extern "C" void amps_s3(const int* v, int* b, int* k);
static void stage_pass(Amp* a, AmpStage* st, const StageK& s) {
    int k1[4] = {st->hp, s.hp.m, s.hp.sh - 14, st->last};
    amps_s1(a->b, a->xb, k1);                           // xb[0] = last, xb[1 + n] = the coupled frame
    st->hp = k1[0]; st->last = a->xb[FRAMES];
    int k2[3] = {s.g.m, 14 - s.g.e, s.bias + 16384};
    amps_s2(a->xb, a->v, k2);                           // the curves' inputs, two a frame, 0 .. 32767
    int k3[5] = {st->lp + (s.rest << 12), s.rest << 12, s.lp.m, s.lp.sh - 14, (int)s.curve};   // lp kept as lp + (rest << 12)
    amps_s3(a->v, a->b, k3);                            // the curves, the plate's low-pass, the two averaged down
    st->lp = k3[0] - (s.rest << 12);
}
#else
static void stage_pass(Amp* a, AmpStage* st, const StageK& s) {
    int* b = a->b;
    int hp = st->hp, lp = st->lp, last = st->last;
    for (u32 n = 0; n < (u32)FRAMES; ++n) {
        int x = b[n];
        hp += mul_small(x - hp, s.hp);
        x -= hp;
        int c = shaped(s.curve, to_rails((last >> 1) + (x >> 1), s.g) + s.bias) - s.rest;
        lp += mul_small((c << 12) - lp, s.lp);
        int y = lp >> 1;
        c = shaped(s.curve, to_rails(x, s.g) + s.bias) - s.rest;
        lp += mul_small((c << 12) - lp, s.lp);
        y += lp >> 1;
        last = x;
        b[n] = y;                                       // Q28 at a rail of 2^27
    }
    st->hp = hp; st->lp = lp; st->last = last;
}
#endif

#ifdef __bfin__
// amps 8: the tone stack, the power stage and the cabinet in assembly (amps_post.s), the C below's steps exactly.
extern "C" void amps_tone(int* b, int* k);
extern "C" void amps_power(int* b, int* k);
extern "C" void amps_cab_a(const int* b, int* c, int* k);
extern "C" void amps_cab_b(int* c, int* k);
extern "C" void amps_top(const int* c, int* io, int* k);
#endif
enum { RAIL28 = (1 << 28) - 1 };                       // held28's rail

static void amp_block(Amp* a, int* io, const Voicing& v, const StageK* sk, int g_lo, int g_hi, int cab) {
    int* b = a->b;
    {   // the input's coupling
        int in_hp = a->in_hp;
        for (u32 n = 0; n < (u32)FRAMES; ++n) {
            int x = io[n] >> 3;                         // Q28
            in_hp += (x - in_hp) >> 11;
            b[n] = x - in_hp;
        }
        a->in_hp = in_hp;
    }
    for (int k = 0; k < v.stages; ++k) stage_pass(a, &a->stage[k], sk[k]);
    {   // the tone stack: a tilt and the voicing's middle
        const Small tone_c = one_pole(106), mid_f = svf_f(v.mid);
        const int mid_g = v.mid_g;
#ifdef __bfin__
        int k[13] = {a->tone_lp, a->mid_lo, a->mid_bp, tone_c.m, tone_c.sh - 14, g_lo, g_hi, -RAIL28, SVF_Q07.m,
                     mid_f.m, mid_f.sh - 14, mid_g, -RAIL28};
        amps_tone(b, k);                                // amps_post.s (SVF_Q07's shift, 1, is written there)
        a->tone_lp = k[0]; a->mid_lo = k[1]; a->mid_bp = k[2];
#else
        int tone_lp = a->tone_lp, mid_lo = a->mid_lo, mid_bp = a->mid_bp;
        for (u32 n = 0; n < (u32)FRAMES; ++n) {
            int x = b[n];
            tone_lp += mul_small(x - tone_lp, tone_c);
            x = held28(x + ((tone_lp >> 12) * g_lo) + (((x - tone_lp) >> 12) * g_hi));
            b[n] = held28(band_added(x, &mid_lo, &mid_bp, mid_f, mid_g));
        }
        a->tone_lp = tone_lp; a->mid_lo = mid_lo; a->mid_bp = mid_bp;
#endif
    }
    {   // the power stage: its drive falls as the load rises (the sag), then its curve; its mean taken off
        const Gain pg = gain_of(v.power_q8);
        const short* pcurve = curve_of(v.power_curve);
        const int sag_q12 = v.sag_q12;
#ifdef __bfin__
        int k[8] = {a->env, a->dc, pg.m, sag_q12, 14 - pg.e, (int)(pcurve + 512), 4096, 2048};
        amps_power(b, k);                               // amps_post.s
        a->env = k[0]; a->dc = k[1];
#else
        int env = a->env, dc = a->dc;
        for (u32 n = 0; n < (u32)FRAMES; ++n) {
            int x = b[n];
            int load = x < 0 ? -x : x;
            env += load > env ? (load - env) >> 5 : (load - env) >> 12;
            int sag = 4096 - (((env >> 15) * sag_q12) >> 12);
            if (sag < 2048) sag = 2048;
            x = shaped(pcurve, (to_rails(x, pg) * sag) >> 12) << 12;
            dc += (x - dc) >> 10;
            b[n] = x - dc;
        }
        a->env = env; a->dc = dc;
#endif
    }
    {   // the cabinet's low cut and its two peaks
        const Small c_low = one_pole(v.cab_low), c_res = svf_f(v.cab_res), c_mid = svf_f(v.cab_mid);
        const int res_g = v.cab_res_g, cmid_g = v.cab_mid_g;
        int* c = a->c;
#ifdef __bfin__
        int ka[12] = {a->cab_hp1, a->cab_hp2, a->res_lo, a->res_bp, c_low.m, c_low.sh - 14, SVF_Q07.m, c_res.m,
                      c_res.sh - 14, res_g, RAIL28, -RAIL28};
        amps_cab_a(b, c, ka);                           // amps_post.s: the low cuts and the resonance, held
        a->cab_hp1 = ka[0]; a->cab_hp2 = ka[1]; a->res_lo = ka[2]; a->res_bp = ka[3];
        int kb[6] = {a->mid2_lo, a->mid2_bp, SVF_Q07.m, c_mid.m, c_mid.sh - 14, cmid_g};
        amps_cab_b(c, kb);                              // the middle, held
        a->mid2_lo = kb[0]; a->mid2_bp = kb[1];
#else
        int ch1 = a->cab_hp1, ch2 = a->cab_hp2, rlo = a->res_lo, rbp = a->res_bp, mlo = a->mid2_lo, mbp = a->mid2_bp;
        for (u32 n = 0; n < (u32)FRAMES; ++n) {
            int x = b[n];
            ch1 += mul_small(x - ch1, c_low);
            int y = x - ch1;
            ch2 += mul_small(y - ch2, c_low);
            y -= ch2;
            y = band_added(y, &rlo, &rbp, c_res, res_g);
            c[n] = held28(band_added(held28(y), &mlo, &mbp, c_mid, cmid_g));
        }
        a->cab_hp1 = ch1; a->cab_hp2 = ch2; a->res_lo = rlo; a->res_bp = rbp; a->mid2_lo = mlo; a->mid2_bp = mbp;
#endif
        // its top (three poles), mixed in by the cab knob, and out
        const Small c_hi = one_pole(v.cab_hi);
#ifdef __bfin__
        int kt[9] = {a->cab1, a->cab2, a->cab3, c_hi.m, c_hi.sh - 14, (int)b, cab * 41, RAIL28, -RAIL28};
        amps_top(c, io, kt);                            // amps_post.s
        a->cab1 = kt[0]; a->cab2 = kt[1]; a->cab3 = kt[2];
#else
        int c1 = a->cab1, c2 = a->cab2, c3 = a->cab3;
        for (u32 n = 0; n < (u32)FRAMES; ++n) {
            const int di = b[n];
            c1 += mul_small(c[n] - c1, c_hi);
            c2 += mul_small(c1 - c2, c_hi);
            c3 += mul_small(c2 - c3, c_hi);
            const int x = di + (((c3 - di) >> 12) * (cab * 41));
            io[n] = out31((x >> 1) + (x >> 3));
        }
        a->cab1 = c1; a->cab2 = c2; a->cab3 = c3;
#endif
    }
}

// One block in place, mono (the base hands the mean of the sides in `io`). values: model 0 .. 5, gain, tone, cab.
static void amp_process(Amp* a, int* io, const int* values, u32 fresh) {
    if (fresh) amp_reset(a);
    const Voicing& v = VOICINGS[clamp(values[MODEL], 0, MODELS - 1)];
    int gain = clamp(values[GAIN], 0, 100), tone = clamp(values[TONE], 0, 100), cab = clamp(values[CAB], 0, 100);
    StageK sk[3];
    for (int k = 0; k < v.stages; ++k) {
        sk[k].g = gain_of(v.gain_q8[k] + ((v.knob_q8[k] * gain * 41) >> 12));   // x gain / 100
        sk[k].hp = one_pole(v.hp[k]);
        sk[k].lp = one_pole(v.lp[k]);
        sk[k].curve = curve_of(v.curve[k]);
        sk[k].bias = v.bias[k];
        sk[k].rest = shaped(sk[k].curve, v.bias[k]);
    }
    // The tone stack: a tilt about 800 Hz (lows +-5 dB, highs +-10 dB, against each other) and the voicing's middle.
    int g_hi = SHELF_G_Q12[tone], g_lo = SHELF_G_Q12[75 - (tone >> 1)];
    amp_block(a, io, v, sk, g_lo, g_hi, cab);
}

}  // namespace amps
#endif
