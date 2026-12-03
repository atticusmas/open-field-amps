#!/usr/bin/env python3
"""Writes amps/amps_tables.h: the constant tables the amps' process uses (it may do no floating point).

  EXP2_Q12[257]      2^(i/256), Q12 (4096 .. 8192)
  HARD_Q15[1025]     an op-amp at its rails: x / (1 + x^4)^(1/4) for x from -4 to 4 (rail = 1), Q15
  SOFT_Q15[1025]     tanh(x) for x from -4 to 4, Q15
  TUBE_Q15[1025]     a triode's uneven curve: tanh(x) softer on one side, (tanh(1.2 x) for x < 0, tanh(0.8 x) above), Q15
  LFO_Q15[257]       sin, Q15
  SHELF_G_Q12[101]   10^(dB/20) - 1 for a shelf knob 0..100 = -10 .. +10 dB, Q12
  TRIM_BACK_Q15[101] the level the porta's trim gives back: G^-0.1, G the trim's gain (0 .. 60 dB)
  LINE_BACK_Q15[51]  the level the line amp's drive (1 .. 4 x over the trim's top half) gives back: drive^-0.7, G the trim's gain (0 .. 42 dB)
  TAPE_BACK_Q15[101] the tape drive^-0.6 (drive 1 .. 3 x), Q15
  ONE_POLE_Q31[256]  1 - e^(-2 pi f / 44100), f = 8 Hz x 2^(i/16), Q31 (clamped below 2^31)
  SVF_F_Q31[256]     2 sin(pi f / 44100), f = 8 Hz x 2^(i/16), Q31 (up to fs/6)
"""
import math, os
FS = 44100
def q(x, s): return int(round(x * s))
exp2 = [q(2 ** (i / 256), 4096) for i in range(257)]
def curve(f): return [max(-32767, min(32767, q(f(-4 + 8 * i / 1024), 32767))) for i in range(1025)]
hard = curve(lambda x: x / (1 + x ** 4) ** 0.25)
soft = curve(math.tanh)
tube = curve(lambda x: math.tanh(1.2 * x) if x < 0 else math.tanh(0.8 * x) * 1.1)
lfo = [q(math.sin(2 * math.pi * i / 256), 32767) for i in range(257)]
shelf = [q(10 ** ((k - 50) / 5 / 20) - 1, 4096) for k in range(101)]
trim_back = [min(32767, q((10 ** (0.60 * k / 20)) ** -0.1, 32768)) for k in range(101)]
line_back = [min(32767, q((1 + k * 246 / 4096) ** -0.7, 32768)) for k in range(51)]
tape_back = [min(32767, q((1 + k * 82 / 4096) ** -0.6, 32768)) for k in range(101)]
def f_of(i): return 8 * 2 ** (i / 16)
one_pole = [min(2**31 - 1, q(1 - math.exp(-2 * math.pi * f_of(i) / FS), 2**31)) for i in range(256)]
svf = [min(2**31 - 1, q(2 * math.sin(math.pi * min(f_of(i), FS / 6) / FS), 2**31)) for i in range(256)]
def arr(kind, name, xs): return "static const %s %s[%d] = {%s};" % (kind, name, len(xs), ", ".join(map(str, xs)))
lines = ["// Made by tools/gen_amps_tables.py; do not edit by hand.", "#ifndef AMPS_TABLES_H", "#define AMPS_TABLES_H", "namespace amps {",
         arr("unsigned short", "EXP2_Q12", exp2), arr("short", "HARD_Q15", hard), arr("short", "SOFT_Q15", soft), arr("short", "TUBE_Q15", tube),
         arr("short", "LFO_Q15", lfo), arr("short", "SHELF_G_Q12", shelf), arr("unsigned short", "TRIM_BACK_Q15", trim_back),
         arr("unsigned short", "TAPE_BACK_Q15", tape_back), arr("unsigned short", "LINE_BACK_Q15", line_back), arr("unsigned", "ONE_POLE_Q31", [str(x) + "u" for x in one_pole]),
         arr("unsigned", "SVF_F_Q31", [str(x) + "u" for x in svf]), "}", "#endif", ""]
open(os.path.join(os.path.dirname(__file__), "..", "amps", "amps_tables.h"), "w").write("\n".join(lines))
print("tables written; one-pole index for 100 Hz:", round(16 * math.log2(100 / 8)), "10 kHz:", round(16 * math.log2(10000 / 8)))
