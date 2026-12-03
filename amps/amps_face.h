// Made by tools/amps_face.py: do not edit.
#pragma once
enum { PT_LIGHTS = 10, AM_MODELS = 6 };
static const int PT_LIGHT_Q12[PT_LIGHTS] = { 512, 1024, 1448, 2048, 2896, 4096, 8192, 16384, 23170, 32767 };
// sin(i / 256 of a turn) in 1024ths, i = 0 .. 64
static const short AM_SINE[65] = { 0, 25, 50, 75, 100, 125, 150, 175, 200, 224, 249, 273, 297, 321, 345, 369, 392, 415, 438, 460, 483, 505, 526, 548, 569, 590, 610, 630, 650, 669, 688, 706, 724, 742, 759, 775, 792, 807, 822, 837, 851, 865, 878, 891, 903, 915, 926, 936, 946, 955, 964, 972, 980, 987, 993, 999, 1004, 1009, 1013, 1016, 1019, 1021, 1023, 1024, 1024 };
// the middles the parts turn about, in 1024ths of a pixel: the amp's four knobs, the cassette's two reels
static const int AM_KNOB_C[4][2] = { { 197120, 57856 }, { 230400, 57856 }, { 263680, 57856 }, { 296960, 57856 } };
static const int PT_REEL_C[2][2] = { { 201830, 106086 }, { 289587, 106086 } };
