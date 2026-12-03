/* amp's tone stack, power stage and cabinet in assembly (amps 8), over a block of 64 frames; amps_dsp.h's amp_block in
 * C is what they compute, bit for bit (the Mac build runs the C; sim_amps.cpp holds the two to
 * each other, post_bounds_test.cpp checks the shortcuts below over every input they can meet).
 *
 *   void amps_tone(int* b, int* k)          k: tone_lp, mid_lo, mid_bp (read and written), then ten words on a circular
 *       buffer: tone_c.m, its shift, g_lo, g_hi, -RAIL, 22938, mid_f.m, its shift, mid_g, -RAIL (RAIL = 2^28 - 1)
 *       tone_lp += ((x - tone_lp) >> 14) * m >> s; x = held(x + (tone_lp >> 12) g_lo + ((x - tone_lp) >> 12) g_hi);
 *       x + the middle band (band_added: hi = (x >> 1) - lo - (((bp >> 14) * 22938) >> 1); bp += ((hi >> 14) m) >> s;
 *       lo += ((bp >> 14) m) >> s; x + (bp >> 11) g), held again.
 *   void amps_power(int* b, int* k)         k: env, dc (read and written), pg_m, sag_q12, pg_sh, the curve's middle entry
 *       (t + 512), then two words on a circular buffer: 4096, 2048
 *       env follows |x| (up by >> 5, down by >> 12); sag = max(4096 - ((env >> 15) sag_q12 >> 12), 2048);
 *       r = ((x >> 13) pg_m) >> pg_sh; v = (r sag) >> 12 held to -16384 .. 16383; y = the curve at v + 16384 (Q15);
 *       x = y << 12; dc += (x - dc) >> 10; x - dc out.
 *   void amps_cab_a(const int* b, int* c, int* k)   k: ch1, ch2, res_lo, res_bp (read and written), then eight words on
 *       a circular buffer: c_low.m, its shift, 22938, c_res.m, its shift, res_g, RAIL, -RAIL
 *       the two low cuts, the low resonance (band_added), held: c = that.
 *   void amps_cab_b(int* c, int* k)         k: mid_lo, mid_bp (read and written), then four words on a circular buffer:
 *       22938, c_mid.m, its shift, cmid_g
 *       c = held(c + the cabinet's middle band).
 *   void amps_top(const int* c, int* io, int* k)    k: c1, c2, c3 (read and written), c_hi.m, its shift, b (the dry
 *       block), then three words on a circular buffer: cab x 41, RAIL, -RAIL
 *       three one-poles over c; x = b + ((c3 - b) >> 12) (cab x 41); io = held((x >> 1) + (x >> 3)) << 3.
 *
 * The shortcuts, each the C's result for every input it can meet (post_bounds_test.cpp):
 *   - the power stage's products are 16 x 16 ones: env >> 15 is 0 .. 8191 (env follows |x|, |x| < 2^28) and sag_q12 at
 *     most 1843; x >> 13 is -32768 .. 32767 and pg_m 4096 .. 8191; r is then -32768 .. 32767 (pg_sh 13 or 14), sag
 *     2048 .. 4096; a curve's step 0 .. 307 and the fraction 0 .. 31;
 *   - the C's hold of r to -32767 .. 32767 never changes v (sag >= 2048: r = -32768 and r = -32767 both give v = -16384);
 *   - the curve's two comparisons: (r sag) << 5 (S) then >>> 17 is (r sag) >> 12 held to -16384 .. 16383, and the curves' last
 *     two entries are equal (HARD, SOFT, TUBE), so u = v + 16384 held to 0 .. 32767 reads what the C's comparisons read; the
 *     table is read from its middle entry, so that v >> 5 is the index and v & 31 the fraction.
 * The one-poles' and bands' products stay 32 x 32 ones (R *= R): their operands are not bounded to 16 bits.
 * The block's constants come round on a circular buffer through I1 (I2 in amps_top), read in the parallel slots;
 * L1 / L2 are cleared before each return. Each loop reads one word past its input on its last pass (the next frame's x,
 * never used): the inputs are amp's own blocks inside its state, so that word is amp's too.
 */
.text
.align 4
.global _amps_tone
.type _amps_tone, STT_FUNC
_amps_tone:
    [--SP] = (R7:4);
    I0 = R0;                            /* b, read */
    P0 = R0;                            /* b, written */
    P2 = R1;                            /* k */
    R7 = [P2];                          /* tone_lp */
    R6 = [P2 + 4];                      /* mid_lo */
    R5 = [P2 + 8];                      /* mid_bp */
    P1 = P2;
    P1 += 12;
    I1 = P1;
    B1 = P1;
    L1 = 40;
    R4.H = 0x0fff;
    R4.L = 0xffff;                      /* RAIL */
    P1 = 64 (X);
    R0 = [I0++];                        /* the first x */
    LSETUP (.Lt_s, .Lt_e) LC0 = P1;
.Lt_s:
    R1 = R0 - R7 (NS) || R2 = [I1++];   /* x - tone_lp; tone_c.m */
    R1 = R1 >>> 14 || R3 = [I1++];      /* its shift */
    R1 *= R2;
    R1 >>>= R3;
    R7 = R7 + R1;                       /* tone_lp */
    R1 = R7 >>> 12 || R2 = [I1++];      /* g_lo */
    R1 *= R2;
    R2 = R0 - R7 (NS) || R3 = [I1++];   /* g_hi */
    R2 >>>= 12;
    R2 *= R3;
    R0 = R0 + R1;
    R0 = R0 + R2;
    R0 = MIN(R0, R4) || R1 = [I1++];    /* -RAIL */
    R0 = MAX(R0, R1) || R3 = [I1++];    /* x held; 22938 */
    R2 = R5 >>> 14;
    R2 *= R3;
    R2 >>>= 1;
    R1 = R0 >>> 1;
    R1 = R1 - R6;
    R1 = R1 - R2 (NS) || R2 = [I1++];   /* hi; mid_f.m */
    R1 = R1 >>> 14 || R3 = [I1++];      /* its shift */
    R1 *= R2;
    R1 >>>= R3;
    R5 = R5 + R1;                       /* mid_bp */
    R1 = R5 >>> 14;
    R1 *= R2;
    R1 >>>= R3;
    R6 = R6 + R1 (NS) || R2 = [I1++];   /* mid_lo; mid_g */
    R1 = R5 >>> 11;
    R1 *= R2;
    R0 = R0 + R1;
    R0 = MIN(R0, R4) || R1 = [I1++];    /* -RAIL */
    R0 = MAX(R0, R1);
.Lt_e:
    MNOP || [P0++] = R0 || R0 = [I0++];
    [P2] = R7;
    [P2 + 4] = R6;
    [P2 + 8] = R5;
    L1 = 0;
    (R7:4) = [SP++];
    RTS;
.size _amps_tone, .-_amps_tone

.align 4
.global _amps_power
.type _amps_power, STT_FUNC
_amps_power:
    [--SP] = (R7:4, P5:3);
    I0 = R0;                            /* b, read */
    P0 = R0;                            /* b, written */
    P5 = R1;                            /* k */
    R7 = [P5];                          /* env */
    R6 = [P5 + 4];                      /* dc */
    R5 = [P5 + 8];                      /* pg_m */
    R0 = [P5 + 12];                     /* sag_q12 */
    R5 = PACK(R0.L, R5.L);              /* R5.H sag_q12, R5.L pg_m */
    R4 = [P5 + 16];                     /* pg_sh */
    P1 = [P5 + 20];                     /* the curve's middle entry */
    P3 = P5;
    P3 += 24;
    I1 = P3;
    B1 = P3;
    L1 = 8;
    P3 = 64 (X);
    R0 = [I0++];
    LSETUP (.Lp_s, .Lp_e) LC0 = P3;
.Lp_s:
    R1 = ABS R0;                        /* the load */
    R2 = R1 - R7 (NS);
    CC = R7 < R1;
    R3 = R2 >>> 12;
    R2 >>>= 5;
    IF !CC R2 = R3;
    R7 = R7 + R2;                       /* env */
    R1 = R7 >>> 15;
    R1 = R1.L * R5.H (IS);              /* (env >> 15) sag_q12 */
    R1 = R1 >>> 12 || R3 = [I1++];      /* 4096 */
    R2 = R3 - R1 (NS) || R3 = [I1++];   /* 2048 */
    R2 = MAX(R2, R3);                   /* sag */
    R0 = R0 >>> 13;
    R0 = R0.L * R5.L (IS);              /* (x >> 13) pg_m */
    R0 >>>= R4;                         /* r */
    R0 = R0.L * R2.L (IS);              /* r sag */
    R0 = R0 << 5 (S);
    R0 >>>= 17;                         /* v */
    R1 = R0 >>> 5;
    P2 = R1;
    R1 <<= 5;
    R0 = R0 - R1;                       /* the fraction, v & 31 */
    P2 = P1 + (P2 << 1);
    R1 = W[P2++] (X);
    R2 = W[P2] (X);
    R2 = R2 - R1;
    R2 = R2.L * R0.L (IS);
    R2 >>>= 5;
    R1 = R1 + R2;                       /* the curve, Q15 */
    R1 <<= 12;
    R2 = R1 - R6 (NS);
    R2 >>>= 10;
    R6 = R6 + R2;                       /* dc */
    R1 = R1 - R6;
.Lp_e:
    MNOP || [P0++] = R1 || R0 = [I0++];
    [P5] = R7;
    [P5 + 4] = R6;
    L1 = 0;
    (R7:4, P5:3) = [SP++];
    RTS;
.size _amps_power, .-_amps_power

.align 4
.global _amps_cab_a
.type _amps_cab_a, STT_FUNC
_amps_cab_a:
    [--SP] = (R7:4);
    I0 = R0;                            /* b */
    P0 = R1;                            /* c */
    P2 = R2;                            /* k */
    R7 = [P2];                          /* ch1 */
    R6 = [P2 + 4];                      /* ch2 */
    R5 = [P2 + 8];                      /* res_lo */
    R4 = [P2 + 12];                     /* res_bp */
    P1 = P2;
    P1 += 16;
    I1 = P1;
    B1 = P1;
    L1 = 32;
    P1 = 64 (X);
    R0 = [I0++];
    LSETUP (.Lca_s, .Lca_e) LC0 = P1;
.Lca_s:
    R1 = R0 - R7 (NS) || R2 = [I1++];   /* x - ch1; c_low.m */
    R1 = R1 >>> 14 || R3 = [I1++];      /* its shift */
    R1 *= R2;
    R1 >>>= R3;
    R7 = R7 + R1;                       /* ch1 */
    R0 = R0 - R7;                       /* y */
    R1 = R0 - R6;
    R1 >>>= 14;
    R1 *= R2;
    R1 >>>= R3;
    R6 = R6 + R1;                       /* ch2 */
    R0 = R0 - R6 (NS) || R3 = [I1++];   /* y; 22938 */
    R2 = R4 >>> 14;
    R2 *= R3;
    R2 >>>= 1;
    R1 = R0 >>> 1;
    R1 = R1 - R5;
    R1 = R1 - R2 (NS) || R2 = [I1++];   /* hi; c_res.m */
    R1 = R1 >>> 14 || R3 = [I1++];      /* its shift */
    R1 *= R2;
    R1 >>>= R3;
    R4 = R4 + R1;                       /* res_bp */
    R1 = R4 >>> 14;
    R1 *= R2;
    R1 >>>= R3;
    R5 = R5 + R1 (NS) || R2 = [I1++];   /* res_lo; res_g */
    R1 = R4 >>> 11;
    R1 *= R2;
    R0 = R0 + R1 (NS) || R2 = [I1++];   /* RAIL */
    R0 = MIN(R0, R2) || R2 = [I1++];    /* -RAIL */
    R0 = MAX(R0, R2);
.Lca_e:
    MNOP || [P0++] = R0 || R0 = [I0++];
    [P2] = R7;
    [P2 + 4] = R6;
    [P2 + 8] = R5;
    [P2 + 12] = R4;
    L1 = 0;
    (R7:4) = [SP++];
    RTS;
.size _amps_cab_a, .-_amps_cab_a

.align 4
.global _amps_cab_b
.type _amps_cab_b, STT_FUNC
_amps_cab_b:
    [--SP] = (R7:4);
    I0 = R0;                            /* c, read */
    P0 = R0;                            /* c, written */
    P2 = R1;                            /* k */
    R7 = [P2];                          /* mid_lo */
    R6 = [P2 + 4];                      /* mid_bp */
    R5.H = 0x0fff;
    R5.L = 0xffff;                      /* RAIL */
    R4 = -R5;                           /* -RAIL */
    P1 = P2;
    P1 += 8;
    I1 = P1;
    B1 = P1;
    L1 = 16;
    P1 = 64 (X);
    R0 = [I0++];
    LSETUP (.Lcb_s, .Lcb_e) LC0 = P1;
.Lcb_s:
    R2 = R6 >>> 14 || R3 = [I1++];      /* 22938 */
    R2 *= R3;
    R2 >>>= 1;
    R1 = R0 >>> 1;
    R1 = R1 - R7;
    R1 = R1 - R2 (NS) || R2 = [I1++];   /* hi; c_mid.m */
    R1 = R1 >>> 14 || R3 = [I1++];      /* its shift */
    R1 *= R2;
    R1 >>>= R3;
    R6 = R6 + R1;                       /* mid_bp */
    R1 = R6 >>> 14;
    R1 *= R2;
    R1 >>>= R3;
    R7 = R7 + R1 (NS) || R2 = [I1++];   /* mid_lo; cmid_g */
    R1 = R6 >>> 11;
    R1 *= R2;
    R0 = R0 + R1;
    R0 = MIN(R0, R5);
    R0 = MAX(R0, R4);
.Lcb_e:
    MNOP || [P0++] = R0 || R0 = [I0++];
    [P2] = R7;
    [P2 + 4] = R6;
    L1 = 0;
    (R7:4) = [SP++];
    RTS;
.size _amps_cab_b, .-_amps_cab_b

.align 4
.global _amps_top
.type _amps_top, STT_FUNC
_amps_top:
    [--SP] = (R7:4);
    I0 = R0;                            /* c */
    P0 = R1;                            /* io */
    P2 = R2;                            /* k */
    R7 = [P2];                          /* c1 */
    R6 = [P2 + 4];                      /* c2 */
    R5 = [P2 + 8];                      /* c3 */
    R4 = [P2 + 12];                     /* c_hi.m */
    R3 = [P2 + 16];                     /* its shift */
    R0 = [P2 + 20];
    I1 = R0;                            /* b, the dry block */
    P1 = P2;
    P1 += 24;
    I2 = P1;
    B2 = P1;
    L2 = 12;
    P1 = 64 (X);
    R0 = [I0++];
    LSETUP (.Lto_s, .Lto_e) LC0 = P1;
.Lto_s:
    R1 = R0 - R7 (NS) || R0 = [I1++];   /* c - c1; the dry frame */
    R1 >>>= 14;
    R1 *= R4;
    R1 >>>= R3;
    R7 = R7 + R1;                       /* c1 */
    R1 = R7 - R6;
    R1 >>>= 14;
    R1 *= R4;
    R1 >>>= R3;
    R6 = R6 + R1;                       /* c2 */
    R1 = R6 - R5;
    R1 >>>= 14;
    R1 *= R4;
    R1 >>>= R3;
    R5 = R5 + R1;                       /* c3 */
    R1 = R5 - R0 (NS) || R2 = [I2++];   /* c3 - dry; cab x 41 */
    R1 >>>= 12;
    R1 *= R2;
    R0 = R0 + R1;                       /* x */
    R1 = R0 >>> 1;
    R0 >>>= 3;
    R0 = R1 + R0 (NS) || R2 = [I2++];   /* RAIL */
    R0 = MIN(R0, R2) || R2 = [I2++];    /* -RAIL */
    R0 = MAX(R0, R2);
    R0 <<= 3;
.Lto_e:
    MNOP || [P0++] = R0 || R0 = [I0++];
    [P2] = R7;
    [P2 + 4] = R6;
    [P2 + 8] = R5;
    L2 = 0;
    (R7:4) = [SP++];
    RTS;
.size _amps_top, .-_amps_top
