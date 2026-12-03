/* amp's gain stage in assembly (amps 7), three parts over a block of 64 frames; amps_dsp.h's stage_pass in C is what
 * they compute, bit for bit (the Mac build runs the C; sim_amps.cpp holds the two to each other).
 *
 *   void amps_s1(const int* b, int* xb, int* k)    k: hp (read and written), hp_m, hp_s, last
 *       xb[0] = last; x = b[n]; hp += ((x - hp) >> 14) * hp_m >> hp_s; xb[n + 1] = x - hp
 *   void amps_s2(const int* xb, int* v, int* k)    k: g_m, g_sh, bias16
 *       v[2n] = f((xb[n] >> 1) + (xb[n + 1] >> 1)), v[2n + 1] = f(xb[n + 1]): f(x) = rails(x) + bias16 held to 0 .. 32767,
 *       rails(x) = ((x >> 13) * g_m) >> g_sh held to -32767 .. 32767. amps 10: the hold of rails(x) is left out: with
 *       bias16 in 0 .. 32767 (16,589 .. 17,408) both the held and the unheld sum come to 0 below -32767 and to 32767
 *       above it, and the unheld sum stays in 32 bits (|x| < 2^30, g_m < 2^13); post_bounds_test.cpp checks it.
 *   void amps_s3(const int* v, int* b, int* k)     k: lpr (read and written), R, lp_m, lp_s, the curve
 *       for each v: t = the curve at v (as amps_p1c's); lpr += (((t << 12) - lpr) >> 14) * lp_m >> lp_s;
 *       b[n] = (lpr >> 1) after v[2n] + (lpr >> 1) after v[2n + 1] - R. lpr is the C's lp + R, R = rest << 12 (even, so
 *       ((lpr - R) >> 1) = (lpr >> 1) - R / 2): the C's ((c << 12) - lp) is ((t << 12) - lpr) exactly.
 * The curves' last two entries are equal (HARD, SOFT, TUBE), so holding the input to 0 .. 32767 gives the C's two comparisons.
 */
.text
.align 4
.global _amps_s1
.type _amps_s1, STT_FUNC
_amps_s1:
    [--SP] = (R7:4);
    P0 = R0;
    P1 = R1;
    P2 = R2;
    R7 = [P2];                          /* hp */
    R6 = [P2 + 4];                      /* hp_m */
    R5 = [P2 + 8];                      /* hp_s */
    R0 = [P2 + 12];                     /* last */
    [P1++] = R0;
    [--SP] = P2;
    P2 = 64 (X);
    R0 = [P0++];                        /* the first frame */
    LSETUP (.Ls1_s, .Ls1_e) LC0 = P2;
.Ls1_s:
    R1 = R0 - R7 (NS);
    R1 >>>= 14;
    R1 *= R6;
    R1 >>>= R5;
    R7 = R7 + R1;                       /* hp */
    R2 = R0 - R7 (NS) || R0 = [P0++];   /* the coupled frame; the next frame (one past the block on the last pass) */
.Ls1_e:
    [P1++] = R2;
    P2 = [SP++];
    [P2] = R7;
    (R7:4) = [SP++];
    RTS;
.size _amps_s1, .-_amps_s1

.align 4
.global _amps_s2
.type _amps_s2, STT_FUNC
_amps_s2:
    [--SP] = (R7:4);
    P0 = R0;                            /* xb */
    P1 = R1;                            /* v */
    P2 = R2;
    R7 = [P2];                          /* g_m */
    R6 = [P2 + 4];                      /* g_sh */
    R5 = [P2 + 8];                      /* bias16 */
    R4 = -32767 (X);
    R3 = 0;
    P2 = 64 (X);
    R0 = [P0++];                        /* xb[0]: the frame before */
    LSETUP (.Ls2_s, .Ls2_e) LC0 = P2;
.Ls2_s:
    R0 = R0 >>> 1 || R1 = [P0++];       /* the frame before, halved; x */
    R2 = R1 >>> 1;
    R0 = R0 + R2;                       /* the midpoint */
    R0 >>>= 13;
    R0 *= R7;
    R0 >>>= R6;                         /* rails, not held: see the note above */
    R0 = R0 + R5;
    R0 = MAX(R0, R3);
    R0 = R0 << 16 (S);
    R0 >>>= 16;                         /* the curve's input */
    R2 = R1 >>> 13 || [P1++] = R0;
    R2 *= R7;
    R2 >>>= R6;
    R2 = R2 + R5;
    R2 = MAX(R2, R3);
    R2 = R2 << 16 (S);
    R2 >>>= 16;
.Ls2_e:
    R0 = R1 + R3 (NS) || [P1++] = R2;   /* this frame is the next one's frame before (R3 is 0) */
    (R7:4) = [SP++];
    RTS;
.size _amps_s2, .-_amps_s2

.align 4
.global _amps_s3
.type _amps_s3, STT_FUNC
_amps_s3:
    [--SP] = (R7:4, P5:3);
    I0 = R0;                            /* v */
    P1 = R1;                            /* b */
    P5 = R2;
    R7 = [P5];                          /* lpr */
    R6 = [P5 + 4];                      /* R */
    R5 = [P5 + 8];                      /* lp_m */
    R4 = [P5 + 12];                     /* lp_s */
    P2 = [P5 + 16];                     /* the curve */
    P4 = 64 (X);
    LSETUP (.Ls3_s, .Ls3_e) LC0 = P4;
.Ls3_s:
    R0 = [I0++];                        /* v[2n] */
    R1 = R0 >>> 5;
    P3 = R1;
    R1 <<= 5;
    R0 = R0 - R1;                       /* its fraction */
    P3 = P2 + (P3 << 1);
    R1 = W[P3++] (X);
    R2 = W[P3] (X);
    R2 = R2 - R1;
    R2 = R2.L * R0.L (IS);
    R2 >>>= 5;
    R1 = R1 + R2;                       /* t */
    R1 <<= 12;
    R1 = R1 - R7;
    R1 >>>= 14;
    R1 *= R5;
    R1 >>>= R4;
    R7 = R7 + R1;                       /* lpr */
    R3 = R7 >>> 1 || R0 = [I0++];       /* y; v[2n + 1] */
    R1 = R0 >>> 5;
    P3 = R1;
    R1 <<= 5;
    R0 = R0 - R1;
    P3 = P2 + (P3 << 1);
    R1 = W[P3++] (X);
    R2 = W[P3] (X);
    R2 = R2 - R1;
    R2 = R2.L * R0.L (IS);
    R2 >>>= 5;
    R1 = R1 + R2;
    R1 <<= 12;
    R1 = R1 - R7;
    R1 >>>= 14;
    R1 *= R5;
    R1 >>>= R4;
    R7 = R7 + R1;
    R1 = R7 >>> 1;
    R3 = R3 + R1;
    R3 = R3 - R6;
.Ls3_e:
    [P1++] = R3;
    [P5] = R7;
    (R7:4, P5:3) = [SP++];
    RTS;
.size _amps_s3, .-_amps_s3
