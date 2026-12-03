// amps: two guitar effects for the OP-1 Field, an open-field pack of level 10 (effects of level 8, their pages through
// level 10). It names no address of the unit's and changes no place of the firmware.
//
//   porta  a four-track cassette portastudio's channel as a guitar preamp: trim (the mic preamp driven into its rails),
//          low and high (the channel's shelves at 100 Hz and 10 kHz, +-10 dB, flat at 50), tape (the cassette's
//          saturation, low bump, worn top, wow, flutter and hiss; 0 is clean).
//   amp    a guitar amp and cabinet: model (0 tweed, 1 black, 2 plexi, 3 top boost, 4 lead, 5 bass), gain, tone (dark to
//          bright about the voicing's own middle), cab (0 the amp's output straight, 100 through its speaker cabinet).
//
// What the owner meets: `porta` and `amp` in the unit's lists of effects, for every sound and the master (shift and T3
// on a sound; the master's list on the mixer). Put one on the synth sound that plays the amp engine with the guitar in,
// or on any sound. T3 shows its page: the four values as the sound plays them, a cassette's reels turning, or the amp's
// name with its valves glowing with the gain. Both are mono, as a channel and an amp are: a stereo sound comes out in
// the middle. Both ride `punch`: a sound saved with one plays punch, dry, on a unit without this pack.
//
// The sound is amps/amps_dsp.h's, the same file the Mac renders with (host/amps_render.cpp). This file is the glue.
#include "build_r6e_card.h"
#include "amps_dsp.h"

typedef unsigned int u32;

extern "C" const Op1fCard op1f_card_amps OP1F_NAMED("op1f_card_amps");

enum { ASK_PORTA = 0, ASK_AMP = 1, FRAME_LEVEL_4 = 40, BLOCK_LEVEL_8 = 44 };
static_assert(sizeof(amps::Porta) <= 5632 && sizeof(amps::Amp) <= 1536, "the recipe's state_bytes hold them");   // amps 6, 7: the work blocks
static volatile int porta_peak;                            // written by the audio thread (one word), taken by the frame
static volatile u32 shown_where[2], shown_how[2];          // the place whose page is up, and how (each effect's shown)

extern "C" void porta_process(const Op1fEffectBlock* now) OP1F_NAMED("porta_process");
static volatile u32 used[2];                               // amps 9: an effect has run a block (its page is made then)
extern "C" void porta_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || now->frames != (u32)amps::FRAMES || now->state == 0) return;   // dry
    used[0] = 1u;
    amps::porta_process((amps::Porta*)now->state, now->left, now->values, now->fresh);
    int pk = ((amps::Porta*)now->state)->peak;         // for the page's meter: the most since the frame last took it,
    if (now->place == shown_where[0] && pk > porta_peak) porta_peak = pk;   // of the place whose page is up (amps 4)
}
extern "C" void porta_reset(unsigned place, void* state) OP1F_NAMED("porta_reset");
extern "C" void porta_reset(unsigned place, void* state) { (void)place; if (state) amps::porta_reset((amps::Porta*)state); }

extern "C" void amp_process(const Op1fEffectBlock* now) OP1F_NAMED("amp_process");
extern "C" void amp_process(const Op1fEffectBlock* now) {
    if (now->bytes < (u32)BLOCK_LEVEL_8 || now->frames != (u32)amps::FRAMES || now->state == 0) return;
    used[1] = 1u;
    amps::amp_process((amps::Amp*)now->state, now->left, now->values, now->fresh);
}
extern "C" void amp_reset(unsigned place, void* state) OP1F_NAMED("amp_reset");
extern "C" void amp_reset(unsigned place, void* state) { (void)place; if (state) amps::amp_reset((amps::Amp*)state); }

// ---------------------------------------------------------------- the pages: pictures of their own

// Each effect's T3 page is a picture of this pack's (tools/amps_face.py), standing in for the base's blank page, put
// together on the unit from its own pictures as TE lays out its own effect pages: TE's combo amp or TE's cassette in
// the middle, the four knobs in the corners (the name in TE's 10 px letters, the value in its 35 px figures). Its parts
// are shown, hidden and turned here, its words set in the unit's own letters, at each frame its page is up.
#include "amps_face.h"
static const char NAMES[] = "trim\0low\0high\0tape\0model\0gain\0tone\0cab";
static const char MODEL_WORDS[AM_MODELS][6] = {"tweed", "black", "plexi", "boost", "lead", "bass"};
static const unsigned ALIGN[4] = { OP1F_LEFT, OP1F_LEFT, OP1F_RIGHT, OP1F_RIGHT };   // blue and ochre on the left

extern "C" void porta_shown(unsigned where, unsigned how) OP1F_NAMED("porta_shown");
extern "C" void porta_shown(unsigned where, unsigned how) { shown_where[0] = where; shown_how[0] = how; }
extern "C" void amp_shown(unsigned where, unsigned how) OP1F_NAMED("amp_shown");
extern "C" void amp_shown(unsigned where, unsigned how) { shown_where[1] = where; shown_how[1] = how; }

static struct Face { void* doc; u32 stood; } face[2];
static struct { void* reel[2]; void* light[PT_LIGHTS]; int lights_was, lights; u32 phase, tick; } pt;
static struct { void* knob[4]; void* vu[3]; void* grille; int knob_was[4], vu_was, grille_was; } am;
static u32 said;

static void show(void* g, int on) { if (g) op1f_show(g, on); }
static u32 put_num(char* out, u32 at, u32 n) {             // by subtraction: nothing is divided
    static const u32 TEN[] = { 100u, 10u, 1u };
    int started = 0;
    for (u32 i = 0; i < 3u; ++i) { char c = '0'; while (n >= TEN[i]) { n -= TEN[i]; ++c; } if (c != '0' || started || i == 2u) { out[at++] = c; started = 1; } }
    return at;
}
static const char* nth(const char* s, u32 i) { while (i--) { while (*s) ++s; ++s; } return s; }
static void* part(void* d, char a, char b) { char n[3] = { a, b, 0 }; return op1f_node(d, n); }
static inline int steps(int v, int n) { return (v * n * 655 + 32768) >> 16; }   // a value 0 .. 100 as a step 0 .. n (no division)

// sin and cos of a in 256ths of a turn, in 1024ths (AM_SINE is a quarter wave)
static int sin256(u32 a) { a &= 255u; int q = (int)(a >> 6), i = (int)(a & 63u); int v = (q & 1) ? AM_SINE[64 - i] : AM_SINE[i]; return q & 2 ? -v : v; }
// A part turned by a 256ths of a turn (clockwise on the screen) about c (1024ths of a pixel), as op1f_move takes it.
static void turn(void* g, u32 a, const int* c) {
    if (!g) return;
    int co = sin256(a + 64u), si = sin256(a);
    int m[9] = { co, si, 0, -si, co, 0, c[0] - ((co * c[0] - si * c[1]) >> 10), c[1] - ((si * c[0] + co * c[1]) >> 10), 1024 };
    op1f_move(g, m);
}

static void make_page(u32 k) {
    Face& f = face[k];
    f.doc = op1f_picture(&op1f_card_amps, k == (u32)ASK_PORTA ? "amps-porta.svg" : "amps-amp.svg");
    if (f.doc == 0) return;
    if (k == (u32)ASK_PORTA) {
        pt.reel[0] = part(f.doc, 'r', 'l'); pt.reel[1] = part(f.doc, 'r', 'r');
        for (u32 i = 0; i < (u32)PT_LIGHTS; ++i) { pt.light[i] = part(f.doc, 'm', (char)('0' + i)); show(pt.light[i], 0); }
        pt.lights_was = 0;
    } else {
        for (u32 i = 0; i < 4u; ++i) { am.knob[i] = part(f.doc, 'k', (char)('0' + i)); am.knob_was[i] = -1; }
        for (u32 i = 0; i < 3u; ++i) { am.vu[i] = part(f.doc, 'j', (char)('0' + i)); show(am.vu[i], 0); }
        am.grille = part(f.doc, 'g', 'r');
        am.vu_was = 0; am.grille_was = -1;
    }
}

static void dress_porta(const int* v) {
    // The reels: a turn of so many 256ths of a turn's 256ths every frame, faster with more tape, the wow's sway in it.
    ++pt.tick;
    u32 tri = pt.tick & 63u; tri = tri < 32u ? tri : 63u - tri;                     // 0 .. 31 .. 0, about a second
    int speed = 40 + v[3] + (((int)tri - 16) * v[3] >> 4);                          // 256ths of a 256th of a turn
    pt.phase += (u32)(speed > 8 ? speed : 8) << 4;
    for (u32 r = 0; r < 2u; ++r) turn(pt.reel[r], 256u - (pt.phase >> 8), PT_REEL_C[r]);   // the tape runs left to right
    // The meter: the most drive since the last frame, its lights at once up and one down every fourth frame.
    int pk = porta_peak;
    porta_peak = 0;
    int n = 0;
    while (n < PT_LIGHTS && pk >= PT_LIGHT_Q12[n]) ++n;
    if (n >= pt.lights) pt.lights = n;
    else if ((pt.tick & 3u) == 0u) --pt.lights;
    if (pt.lights != pt.lights_was) {
        for (int i = 0; i < PT_LIGHTS; ++i) show(pt.light[i], i < pt.lights);
        pt.lights_was = pt.lights;
    }
}

static void dress_amp(const int* v) {
    // TE's knobs on the amp's strip: the pointer, drawn at nine o'clock, from half past seven (0) to half past four
    // (100) clockwise: -32 .. +160 256ths of a turn; the model's six steps over the same sweep.
    for (u32 r = 0; r < 4u; ++r) {
        int x = r == 0u ? v[0] * 20 : v[r];
        if (x == am.knob_was[r]) continue;
        am.knob_was[r] = x;
        turn(am.knob[r], (u32)(-32 + ((x * 192 * 655 + 32768) >> 16)), AM_KNOB_C[r]);
    }
    int g = steps(v[1], 3);                                 // TE's VU lights with the gain: none to all three
    if (g != am.vu_was) { for (int i = 0; i < 3; ++i) show(am.vu[i], i < g); am.vu_was = g; }
    int on = v[3] > 0;                                      // the grille while there is a cabinet
    if (on != am.grille_was) { show(am.grille, on); am.grille_was = on; }
}

static void dress(u32 k, u32 where, u32 how) {
    Face& f = face[k];
    int v[4];
    for (u32 i = 0; i < 4u; ++i) {
        int x = 0;
        if (op1f_param_heard(&op1f_card_amps, k, where, i, &x) != 0) op1f_param_get(&op1f_card_amps, k, where, i, &x);
        v[i] = x < 0 ? 0 : x > 100 ? 100 : x;
    }
    if (k == (u32)ASK_AMP && v[0] >= AM_MODELS) v[0] = AM_MODELS - 1;
    op1f_text_set(f.doc, "of", (how & (u32)OP1F_SHOWN_OFF) ? "off" : "", 64, OP1F_CENTRE);
    for (u32 i = 0; i < 4u; ++i) {
        char t[6], n[3] = { 'n', (char)('0' + i), 0 }, w[3] = { 'v', (char)('0' + i), 0 };
        op1f_text_set(f.doc, n, nth(NAMES, k * 4u + i), 120, ALIGN[i]);
        const char* val = t;
        if (k == (u32)ASK_AMP && i == 0u) val = MODEL_WORDS[v[0]];
        else t[put_num(t, 0, (u32)v[i])] = 0;
        op1f_text_set(f.doc, w, val, 120, ALIGN[i]);
    }
    if (k == (u32)ASK_PORTA) dress_porta(v); else dress_amp(v);
}

extern "C" void amps_frame(const Op1fFrame* now) OP1F_NAMED("amps_frame");
extern "C" void amps_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_4) return;
    // amps 9: each page made at its effect's first block or its page's first show, whichever comes first, never at
    // the start (its picture put together and parsed: about 50 ms of the unit's start for the two, and their OS heap in
    // a session that uses neither). Until then the base's blank page with the effect's name stands in.
    static u32 made[2];
    for (u32 k = 0; k < 2u; ++k) {
        if (made[k] || !(used[k] || (shown_how[k] & (u32)OP1F_SHOWN_UP))) continue;
        made[k] = 1;
        make_page(k);
        op1f_log(3, "../src/main/amps.cpp", 1, "amps: %s's page made (%s)", k == (u32)ASK_PORTA ? "porta" : "amp", used[k] ? "its first block" : "its page shown first");
    }
    for (u32 k = 0; k < 2u; ++k) {
        Face& f = face[k];
        if (f.stood || !made[k]) continue;
        if (op1f_page_stand_in(&op1f_card_amps, k, f.doc)) f.stood = 1;
        else if (!said) {
            said = 1;
            op1f_log(2, "../src/main/amps.cpp", 1, "amps: the base did not take a page; T3 shows the base's blank page with the effect's name");
        }
    }
    if (now->page != &op1f_card_amps) return;
    for (u32 k = 0; k < 2u; ++k) {
        u32 how = shown_how[k], where = shown_where[k];
        if ((how & (u32)OP1F_SHOWN_UP) && face[k].doc) { dress(k, where, how); return; }
    }
}
