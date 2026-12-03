/* porta's preamp in assembly (amps 6), three parts over a block of 64 frames; amps_dsp.h's porta_pass1 in C is what
 * they compute, bit for bit (the Mac build runs the C; sim_amps.cpp holds the two to each other).
 *
 *   void amps_p1a(const int* io, int* u, int* k)   k: hp, last (read and written), m, sh
 *       x = (io >> 3) less its slow mean (hp += (x - hp) >> 11); u[2n] = rails((last >> 1) + (x >> 1)), u[2n + 1] =
 *       rails(x), rails(v) = ((v >> 13) * m) >> sh held to -32767 .. 32767; last = x.
 *   void amps_p1b(const int* u, int* v, int* k)    k: slew (read and written), the most |u| of the odd ones (written), bias16
 *       for each u: slew += (u - slew) held to -1843 .. 1843; v = slew + bias16 held to 0 .. 32767 (the curve's
 *       input: its two comparisons in C come out the same, the table's last two entries being equal).
 *   void amps_p1c(const int* v, int* w, int* k)    k: dc (read and written), rest2, back, the curve's table
 *       y = t(v[2n]) + t(v[2n + 1]) - rest2, t(v) = t[v >> 5] + (((t[(v >> 5) + 1] - t[v >> 5]) * (v & 31)) >> 5) (the steps
 *       are 0 .. 307, so the product is a 16 x 16 one); c = y << 11; dc += (c - dc) >> 10; w = ((c - dc) >> 15) * back.
 *
 * Held to -32767 .. 32767 by a saturating shift: v << 16 (S) then >>> 16 is v held to -32768 .. 32767, and a max with
 * -32767 finishes it. R4-R7 and P3 are pushed and popped; nothing is called.
 */
.text
.align 4
.global _amps_p1a
.type _amps_p1a, STT_FUNC
_amps_p1a:
    [--SP] = (R7:4);
    I0 = R0;                            /* io */
    P1 = R1;                            /* u */
    P2 = R2;                            /* k */
    R7 = [P2];                          /* hp */
    R6 = [P2 + 4];                      /* last */
    R5 = [P2 + 8];                      /* m */
    R4 = [P2 + 12];                     /* sh */
    R3 = -32767 (X);
    P0 = 64 (X);
    LSETUP (.La_s, .La_e) LC0 = P0;
.La_s:
    R0 = [I0++];
    R0 >>>= 3;
    R1 = R0 - R7;
    R1 >>>= 11;
    R7 = R7 + R1;                       /* hp */
    R0 = R0 - R7;                       /* x */
    R1 = R6 >>> 1;
    R2 = R0 >>> 1;
    R1 = R1 + R2;                       /* (last >> 1) + (x >> 1) */
    R6 = R0;                            /* last = x */
    R1 >>>= 13;
    R1 *= R5;
    R1 >>>= R4;
    R1 = R1 << 16 (S);
    R1 >>>= 16;
    R1 = MAX(R1, R3);
    [P1++] = R1;
    R2 = R0 >>> 13;
    R2 *= R5;
    R2 >>>= R4;
    R2 = R2 << 16 (S);
    R2 >>>= 16;
    R2 = MAX(R2, R3);
.La_e:
    [P1++] = R2;
    [P2] = R7;
    [P2 + 4] = R6;
    (R7:4) = [SP++];
    RTS;
.size _amps_p1a, .-_amps_p1a

.align 4
.global _amps_p1b
.type _amps_p1b, STT_FUNC
_amps_p1b:
    [--SP] = (R7:4);
    P0 = R0;                            /* u */
    P1 = R1;                            /* v */
    P2 = R2;                            /* k */
    R7 = [P2];                          /* slew */
    R6 = 0;                             /* the most |u| */
    R5 = [P2 + 8];                      /* bias16 */
    R4 = 1843 (X);
    R3 = -1843 (X);
    R2 = 0;
    [--SP] = P2;
    P2 = 64 (X);
    LSETUP (.Lb_s, .Lb_e) LC0 = P2;
.Lb_s:
    R0 = [P0++];                        /* the midpoint's u */
    R0 = R0 - R7;
    R0 = MIN(R0, R4);
    R0 = MAX(R0, R3);
    R7 = R7 + R0;                       /* slew */
    R1 = R7 + R5;
    R1 = MAX(R1, R2);
    R1 = R1 << 16 (S);
    R1 = R1 >>> 16 || R0 = [P0++];      /* the frame's u (never a store beside a write of its register: sim-bfin's
                                           slot 0 writes before the store reads, the unit's after) */
    [P1++] = R1;
    R1 = ABS R0;
    R6 = MAX(R6, R1);
    R0 = R0 - R7;
    R0 = MIN(R0, R4);
    R0 = MAX(R0, R3);
    R7 = R7 + R0;                       /* slew */
    R1 = R7 + R5;
    R1 = MAX(R1, R2);
    R1 = R1 << 16 (S);
    R1 >>>= 16;
.Lb_e:
    [P1++] = R1;
    P2 = [SP++];
    [P2] = R7;
    [P2 + 4] = R6;
    (R7:4) = [SP++];
    RTS;
.size _amps_p1b, .-_amps_p1b

.align 4
.global _amps_p1c
.type _amps_p1c, STT_FUNC
_amps_p1c:
    [--SP] = (R7:4, P5:3);
    P0 = R0;                            /* v */
    P1 = R1;                            /* w */
    P5 = R2;                            /* k */
    R7 = [P5];                          /* dc */
    R6 = [P5 + 4];                      /* rest2 */
    R5 = [P5 + 8];                      /* back */
    P2 = [P5 + 12];                     /* the curve */
    R4 = 31;
    P4 = 64 (X);
    LSETUP (.Lc_s, .Lc_e) LC0 = P4;
.Lc_s:
    R0 = [P0++];                        /* v[2n] */
    R1 = R0 >>> 5;
    P3 = R1;
    R0 = R0 & R4;                       /* its fraction */
    P3 = P2 + (P3 << 1);
    R2 = W[P3++] (X);
    R3 = W[P3] (X);
    R3 = R3 - R2;
    R3 = R3.L * R0.L (IS);
    R3 >>>= 5;
    R2 = R2 + R3 (NS) || R0 = [P0++];   /* the first half-frame's curve; v[2n + 1] */
    R1 = R0 >>> 5;
    P3 = R1;
    R0 = R0 & R4;
    P3 = P2 + (P3 << 1);
    R1 = W[P3++] (X);
    R3 = W[P3] (X);
    R3 = R3 - R1;
    R3 = R3.L * R0.L (IS);
    R3 >>>= 5;
    R1 = R1 + R3;                       /* the second's */
    R2 = R2 + R1;
    R2 = R2 - R6;                       /* y */
    R2 <<= 11;                          /* c */
    R0 = R2 - R7;
    R0 >>>= 10;
    R7 = R7 + R0;                       /* dc */
    R2 = R2 - R7;
    R2 >>>= 15;
    R2 = R2.L * R5.L (IS);              /* x back: (c - dc) >> 15 within 14 bits, back within 15 (amps 10) */
.Lc_e:
    [P1++] = R2;
    [P5] = R7;
    (R7:4, P5:3) = [SP++];
    RTS;
.size _amps_p1c, .-_amps_p1c

/* The playback head's bump and the tape's top (porta_pass5), in two parts.
 *   void amps_p5a(const int* w, int* b, int* k)    k: blo, bbp (read and written), bq_m, bq_s, bf_m, bf_s
 *       hi = (e >> 1) - blo - ((bbp >> 14) * bq_m >> bq_s); bbp += (hi >> 14) * bf_m >> bf_s;
 *       blo += (bbp >> 14) * bf_m >> bf_s; b[n] = bbp >> 8
 *   void amps_p5b(int* w, const int* b, int* k)    k: t1, t2 (read and written), tape, top_m, top_s
 *       e = w[n] + b[n] * tape; t1 += ((e - t1) >> 14) * top_m >> top_s; t2 += ((t1 - t2) >> 14) * top_m >> top_s; w[n] = t2
 */
.align 4
.global _amps_p5a
.type _amps_p5a, STT_FUNC
_amps_p5a:
    [--SP] = (R7:4);
    P0 = R0;
    P1 = R1;
    P2 = R2;
    R7 = [P2];                          /* blo */
    R6 = [P2 + 4];                      /* bbp */
    R5 = [P2 + 8];                      /* bq_m */
    R4 = [P2 + 12];                     /* bq_s */
    R3 = [P2 + 16];                     /* bf_m */
    R2 = [P2 + 20];                     /* bf_s */
    [--SP] = P2;
    P2 = 64 (X);
    LSETUP (.L5a_s, .L5a_e) LC0 = P2;
.L5a_s:
    R0 = [P0++];
    R1 = R0 >>> 1;
    R1 = R1 - R7;
    R0 = R6 >>> 14;
    R0 *= R5;
    R0 >>>= R4;
    R1 = R1 - R0;                       /* hi */
    R1 >>>= 14;
    R1 *= R3;
    R1 >>>= R2;
    R6 = R6 + R1;                       /* bbp */
    R0 = R6 >>> 14;
    R0 *= R3;
    R0 >>>= R2;
    R7 = R7 + R0;                       /* blo */
    R1 = R6 >>> 8;
.L5a_e:
    [P1++] = R1;
    P2 = [SP++];
    [P2] = R7;
    [P2 + 4] = R6;
    (R7:4) = [SP++];
    RTS;
.size _amps_p5a, .-_amps_p5a

.align 4
.global _amps_p5b
.type _amps_p5b, STT_FUNC
_amps_p5b:
    [--SP] = (R7:4);
    P0 = R0;                            /* w, read */
    P1 = R1;                            /* b */
    P2 = R2;
    I0 = R0;                            /* w, written */
    R7 = [P2];                          /* t1 */
    R6 = [P2 + 4];                      /* t2 */
    R5 = [P2 + 8];                      /* tape */
    R4 = [P2 + 12];                     /* top_m */
    R3 = [P2 + 16];                     /* top_s */
    [--SP] = P2;
    P2 = 64 (X);
    LSETUP (.L5b_s, .L5b_e) LC0 = P2;
.L5b_s:
    R0 = [P0++];
    R1 = [P1++];
    R1 *= R5;
    R0 = R0 + R1;                       /* e */
    R0 = R0 - R7;
    R0 >>>= 14;
    R0 *= R4;
    R0 >>>= R3;
    R7 = R7 + R0;                       /* t1 */
    R0 = R7 - R6;
    R0 >>>= 14;
    R0 *= R4;
    R0 >>>= R3;
    R6 = R6 + R0;                       /* t2 */
.L5b_e:
    [I0++] = R6;
    P2 = [SP++];
    [P2] = R7;
    [P2 + 4] = R6;
    (R7:4) = [SP++];
    RTS;
.size _amps_p5b, .-_amps_p5b

/* Wow and flutter, out (porta_pass6).
 *   void amps_p6(const int* w, int* io, int* k)   k: at, behind (read and written), dbehind, the line (1024 words)
 *       line[at & 1023] = w[n]; a = line[(at - (behind >> 16)) & 1023], b = the one before; e = a + (((b - a) >> 8) *
 *       ((behind >> 8) & 255)); behind += dbehind; at += 1; io[n] = e held to -(2^28 - 1) .. 2^28 - 1, << 3: e << 3 (S)
 *       then >>> 3 holds it to -2^28 .. 2^28 - 1, a max finishes it.
 */
.align 4
.global _amps_p6
.type _amps_p6, STT_FUNC
_amps_p6:
    [--SP] = (R7:4, P5:3);
    P0 = R0;
    P1 = R1;
    P5 = R2;
    R7 = [P5];                          /* at */
    R6 = [P5 + 4];                      /* behind */
    R5 = [P5 + 8];                      /* dbehind */
    P2 = [P5 + 12];                     /* line */
    R4 = 1023 (X);
    P4 = 64 (X);
    LSETUP (.L6_s, .L6_e) LC0 = P4;
.L6_s:
    R0 = [P0++];
    R1 = R7 & R4;
    P3 = R1;
    P3 = P2 + (P3 << 2);
    [P3] = R0;                          /* the line, at its place */
    R1 = R6 >>> 16;                     /* whole */
    R2 = R7 - R1;
    R3 = R2 & R4;
    R2 += -1;
    R2 = R2 & R4;
    P3 = R3;
    P4 = R2;
    P3 = P2 + (P3 << 2);
    P4 = P2 + (P4 << 2);
    R0 = [P3];                          /* a */
    R1 = [P4];                          /* b */
    R1 = R1 - R0;
    R1 >>>= 8;
    R2 = R6 >>> 8;
    R2 = R2.B (Z);                      /* the fraction */
    R1 *= R2;
    R0 = R0 + R1;                       /* e */
    R6 = R6 + R5;
    R7 += 1;
    R0 = R0 << 3 (S);
    R0 >>>= 3;                          /* e held to -2^28 .. 2^28 - 1 */
    R1.H = 0xf000;
    R1.L = 1;
    R0 = MAX(R0, R1);                   /* and to -(2^28 - 1) */
    R0 <<= 3;
.L6_e:
    [P1++] = R0;
    [P5] = R7;
    [P5 + 4] = R6;
    (R7:4, P5:3) = [SP++];
    RTS;
.size _amps_p6, .-_amps_p6

/* The record head's pre-emphasis follower and the tape's curve (porta_pass4).
 *   void amps_p4(int* w, int* k)   k: pre_lp (read and written), tape, drive_q12, tape_back, the curve's table (SOFT)
 *       pre_lp += (e - pre_lp) >> 2; with tape > 0: pre = e + ((e - pre_lp) >> 1); x = ((pre >> 13) * drive_q12) >> 14;
 *       e = (t(x + 16384 held to 0 .. 32767) * tape_back) >> 3, t as amps_p1c's; with tape 0 e is left as it is.
 */
.align 4
.global _amps_p4
.type _amps_p4, STT_FUNC
_amps_p4:
    [--SP] = (R7:4, P5:3);
    P0 = R0;                            /* w, read */
    P1 = R0;                            /* w, written */
    P5 = R1;
    R7 = [P5];                          /* pre_lp */
    R0 = [P5 + 4];                      /* tape */
    P4 = 64 (X);
    CC = R0 <= 0;
    IF !CC JUMP .L4_tape;
    LSETUP (.L4o_s, .L4o_e) LC0 = P4;
.L4o_s:
    R0 = [P0++];
    R1 = R0 - R7;
    R1 >>>= 2;
.L4o_e:
    R7 = R7 + R1;
    JUMP .L4_out;
.L4_tape:
    R6 = [P5 + 8];                      /* drive_q12 */
    R5 = [P5 + 12];                     /* tape_back */
    P2 = [P5 + 16];                     /* the curve */
    R4 = 16384 (X);
    R3 = 31;
    R2 = 0;
    LSETUP (.L4t_s, .L4t_e) LC0 = P4;
.L4t_s:
    R0 = [P0++];                        /* e */
    R1 = R0 - R7;
    R1 >>>= 2;
    R7 = R7 + R1;                       /* pre_lp */
    R1 = R0 - R7;
    R1 >>>= 1;
    R0 = R0 + R1;                       /* pre */
    R0 >>>= 13;
    R0 *= R6;
    R0 >>>= 14;
    R0 = R0 + R4;
    R0 = MAX(R0, R2);
    R0 = R0 << 16 (S);
    R0 >>>= 16;                         /* the curve's input, 0 .. 32767 */
    R1 = R0 >>> 5;
    P3 = R1;
    R0 = R0 & R3;
    P3 = P2 + (P3 << 1);
    R1 = W[P3++] (X);
    R2 = W[P3] (X);
    R2 = R2 - R1;
    R2 = R2.L * R0.L (IS);
    R2 >>>= 5;
    R1 = R1 + R2;                       /* the curve */
    R2 = 0;
    R1 *= R5;
    R1 >>>= 3;
.L4t_e:
    [P1++] = R1;
.L4_out:
    [P5] = R7;
    (R7:4, P5:3) = [SP++];
    RTS;
.size _amps_p4, .-_amps_p4

/* The line amp breaking up (porta_pass3, only while line_q12 > 4096).
 *   void amps_p3(int* w, int* k)   k: line_q12, line_back, line_rest, the curve's table (TUBE)
 *       e = ((t(((e >> 13) * line_q12) >> 14 + 16384 held to 0 .. 32767) - line_rest) * line_back) >> 3
 */
.align 4
.global _amps_p3
.type _amps_p3, STT_FUNC
_amps_p3:
    [--SP] = (R7:4, P5:3);
    P0 = R0;
    P1 = R0;
    P5 = R1;
    R7 = [P5];                          /* line_q12 */
    R6 = [P5 + 4];                      /* line_back */
    R5 = [P5 + 8];                      /* line_rest */
    P2 = [P5 + 12];                     /* the curve */
    R4 = 16384 (X);
    R3 = 31;
    P4 = 64 (X);
    LSETUP (.L3_s, .L3_e) LC0 = P4;
.L3_s:
    R0 = [P0++];
    R0 >>>= 13;
    R0 *= R7;
    R0 >>>= 14;
    R0 = R0 + R4;
    R1 = 0;
    R0 = MAX(R0, R1);
    R0 = R0 << 16 (S);
    R0 >>>= 16;
    R1 = R0 >>> 5;
    P3 = R1;
    R0 = R0 & R3;
    P3 = P2 + (P3 << 1);
    R1 = W[P3++] (X);
    R2 = W[P3] (X);
    R2 = R2 - R1;
    R2 = R2.L * R0.L (IS);
    R2 >>>= 5;
    R1 = R1 + R2;
    R1 = R1 - R5;
    R1 *= R6;
    R1 >>>= 3;
.L3_e:
    [P1++] = R1;
    (R7:4, P5:3) = [SP++];
    RTS;
.size _amps_p3, .-_amps_p3
