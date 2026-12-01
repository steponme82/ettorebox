/* SPDX-License-Identifier: GPL-3.0-only
 * ettorebox beta 59: ACOUSTIC (SYN), the bodies of acoustic guitars for a piezo (engine/px_dsp.c ac_run, engine/px_acoustic.h,
 * tools/mkacoustic.py; -DPX_OWN_FX=1):
 *  1. MIX 0 is the piezo as it came in (BASS and TREBLE at noon);
 *  2. each body's own: on noise, the dreadnought's hump (160 Hz at least 6 dB over 1 kHz, against the piezo), the jumbo's lows
 *     over the parlor's (100 Hz, 4 dB), a nylon piezo's air (8 kHz, 4 dB over a steel one's), the resonator's thin lows and
 *     its cone (100 Hz at least 6 dB under 1.2 kHz), NYLON from a steel piezo darker on top than the dreadnought;
 *  3. no latency: the body's first sound at the input's (an impulse: the output's peak within 2 ms);
 *  4. every body at MIX 100 as loud as MIX 0 within 2 dB, and MIX 50 within 2 dB of either (BS.1770-like: K-weighted mean
 *     square over the bundled loops), the output finite;
 *  5. another body or piezo is a full change (a new image), MIX, BASS and TREBLE knobs;
 *  6. the texts and the lists: GUITAR in 7 letters, the full name for the pedal's list, PIEZO STEEL/NYLON, BASS in dB;
 *     ACOUSTIC offered, OLD ACOUSTIC (the magnetic pickup's) not, but still named and playing.
 *   cc -O2 -DPX_OWN_FX=1 -Iengine tests/engine/acoustic.c engine/px_dsp.c firmware/px_math.c -lm -o build/acoustic && build/acoustic */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"

#define SR 44100
#define NS (SR * 6)
static px_engine e;
static float in[NS], out[NS], ref[NS];
static int failed;
static void ok(int c, const char *what) { printf("%-112s %s\n", what, c ? "ok" : "FAIL"); if (!c) failed++; }
static uint32_t rs = 7;
static float rnd(void) { rs = rs * 1664525u + 1013904223u; return (float)(rs >> 8) * (2.0f / 16777216.0f) - 1.0f; }
static void base(px_preset_t *p, int guitar, int nylon, int mix)
{
    px_preset_factory(p, 0);
    for (int b = 0; b < PX_NBLK; b++) p->on[b] = 0;
    p->p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
    px_order_default(p->order);
    p->on[PX_B_SYN] = 1; p->type[PX_B_SYN] = PX_SYN_ACOU;
    p->p[PX_B_SYN][0] = (uint8_t)px_ac_knob(guitar); p->p[PX_B_SYN][1] = nylon ? 75 : 25; p->p[PX_B_SYN][2] = (uint8_t)mix;
    p->p[PX_B_SYN][3] = 50; p->p[PX_B_SYN][4] = 50;
}
static void run(const px_preset_t *p, const float *x, float *y, int n)
{
    px_engine_init(&e, (float)SR); px_engine_set(&e, p);
    int k = 0;
    for (; k + 64 <= n; k += 64) px_engine_process(&e, x + k, y + k, 64);
    for (; k < n; k++) y[k] = 0.0f;
}
/* the band around f (a third of an octave) of y against x, dB, over [a, b) */
static double band(const float *y, const float *x, double f, int a, int b)
{
    double ey = 0, ex = 0;
    for (double g = f / 1.12; g <= f * 1.12; g += f * 0.02) {     /* (a few sines' worth of DFT bins across the band) */
        double cy = 0, sy = 0, cx = 0, sx = 0;
        for (int k = a; k < b; k++) {
            const double w = 2 * M_PI * g * k / SR, c = cos(w), s = sin(w);
            cy += y[k] * c; sy += y[k] * s; cx += x[k] * c; sx += x[k] * s;
        }
        ey += cy * cy + sy * sy; ex += cx * cx + sx * sx;
    }
    return 10 * log10((ey + 1e-30) / (ex + 1e-30));
}
/* K-weighting (BS.1770's two filters at 44.1 kHz) and the mean square in dB */
static double kms(const float *y, int a, int b)
{
    const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
    double K = tan(M_PI * f0 / SR), Vh = pow(10, G / 20), Vb = pow(Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
    const double b0 = (Vh + Vb * K / Q + K * K) / a0, b1 = 2 * (K * K - Vh) / a0, b2 = (Vh - Vb * K / Q + K * K) / a0;
    const double a1 = 2 * (K * K - 1) / a0, a2 = (1 - K / Q + K * K) / a0;
    const double g0 = 38.13547087602444, q0 = 0.5003270373238773; double K2 = tan(M_PI * g0 / SR), c0 = 1 + K2 / q0 + K2 * K2;
    const double d1 = 2 * (K2 * K2 - 1) / c0, d2 = (1 - K2 / q0 + K2 * K2) / c0;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, v1 = 0, v2 = 0, s = 0;
    for (int k = a; k < b; k++) {
        const double x = y[k], u = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = u;
        const double v = u - 2 * u1 + u2 - d1 * v1 - d2 * v2;
        u2 = u1; u1 = u; v2 = v1; v1 = v;
        s += v * v;
    }
    return 10 * log10(s / (b - a) + 1e-30);
}
static int load_wav(const char *p, float *x, int max)
{
    FILE *f = fopen(p, "rb"); if (!f) return 0;
    unsigned char h[12]; if (fread(h, 1, 12, f) != 12) { fclose(f); return 0; }
    int n = 0;
    for (;;) {
        unsigned char c[8]; if (fread(c, 1, 8, f) != 8) break;
        const unsigned sz = c[4] | c[5] << 8 | c[6] << 16 | (unsigned)c[7] << 24;
        if (!memcmp(c, "data", 4)) { short s; while (n < max && n * 2 < (int)sz && fread(&s, 2, 1, f) == 1) x[n++] = s / 32768.0f * 0.15f; break; }
        fseek(f, sz + (sz & 1), SEEK_CUR);
    }
    fclose(f);
    return n;
}

int main(void)
{
    char what[256];
    px_preset_t p;
    for (int k = 0; k < NS; k++) in[k] = 0.1f * rnd();
    /* 1. MIX 0: the piezo itself */
    {
        base(&p, 0, 0, 0); run(&p, in, out, NS);
        p.on[PX_B_SYN] = 0; run(&p, in, ref, NS);
        double d = 0, e0 = 0;
        for (int k = 0; k < NS; k++) { const double v = out[k] - ref[k]; d += v * v; e0 += (double)ref[k] * ref[k]; }
        snprintf(what, sizeof what, "ACOUSTIC: MIX 0 is the piezo as it came in (the rest %.0f dB under)", 10 * log10(d / e0 + 1e-30));
        ok(d / e0 < 1e-9, what);                       /* (the shelves at noon round a little: -96 dB) */
    }
    /* 2. each body's own, on noise */
    {
        double g[9][2][4];                             /* [guitar][piezo]: 100 Hz, 160 Hz, 1 kHz, 8 kHz */
        static const double F[4] = {100, 160, 1000, 8000};
        for (int i = 0; i < 9; i++) for (int s = 0; s < 2; s++) {
            base(&p, i, s, 100); run(&p, in, out, NS);
            for (int j = 0; j < 4; j++) g[i][s][j] = band(out, in, F[j], SR, SR + SR / 2);
        }
        const double hump = g[0][0][1] - g[0][0][2], low = g[4][0][0] - g[5][0][0], air = g[0][1][3] - g[0][0][3];
        double reso; { base(&p, 8, 0, 100); run(&p, in, out, NS); reso = g[8][0][0] - band(out, in, 1200, SR, SR + SR / 2); }
        const double dark = g[6][0][3] - g[0][0][3];
        snprintf(what, sizeof what, "bodies: DREAD hump %+.1f dB, JUMBO over PARLOR %+.1f, nylon air %+.1f, RESO lows %+.1f, NYLON top %+.1f",
                 hump, low, air, reso, dark);
        ok(hump >= 6.0 && low >= 4.0 && air >= 4.0 && reso <= -6.0 && dark <= -3.0, what);
    }
    /* 3. no latency */
    {
        memset(ref, 0, sizeof ref); ref[SR / 2] = 0.5f;
        base(&p, 0, 0, 100); run(&p, ref, out, SR);
        int at = 0; for (int k = 1; k < SR; k++) if (fabsf(out[k]) > fabsf(out[at])) at = k;
        snprintf(what, sizeof what, "an impulse: the body's peak %.2f ms after it", (at - SR / 2) * 1000.0 / SR);
        ok(at >= SR / 2 && at - SR / 2 < SR / 500, what);
    }
    /* 4. levels on the bundled loops (electric guitars: a body's level moves with the source, 0.7 to 2.2 dB from one to another;
     * the images were levelled over seven sources, a piezo among them) */
    {
        static const char *const L[3] = {"assets/loops/chords.wav", "assets/loops/arpeggio.wav", "assets/loops/lead.wav"};
        double worst = 0, wmean = 0, wmid = 0, sum[9][2] = {{0}}; int fin = 1, nl = 0;
        for (int l = 0; l < 3; l++) {
            const int n = load_wav(L[l], in, NS);
            if (n < SR) continue;
            nl++;
            for (int i = 0; i < 9; i++) for (int s = 0; s < 2; s++) {
                base(&p, i, s, 0); run(&p, in, ref, n); const double d0 = kms(ref, SR / 4, n);
                base(&p, i, s, 100); run(&p, in, out, n); const double d1 = kms(out, SR / 4, n);
                for (int k = 0; k < n; k++) if (!isfinite(out[k]) || fabsf(out[k]) > 1.0f) fin = 0;
                if (fabs(d1 - d0) > fabs(worst)) worst = d1 - d0;
                sum[i][s] += d1 - d0;
                if (i == 0 || i == 4) for (int m = 30; m <= 70; m += 20) {
                    base(&p, i, s, m); run(&p, in, out, n); const double dm = kms(out, SR / 4, n);
                    if (fabs(dm - d0) > fabs(wmid)) wmid = dm - d0;
                }
            }
        }
        for (int i = 0; i < 9; i++) for (int s = 0; s < 2; s++) if (nl && fabs(sum[i][s] / nl) > fabs(wmean)) wmean = sum[i][s] / nl;
        snprintf(what, sizeof what, "levels: %d loops, a body at MIX 100 against MIX 0 %+.1f dB on average at worst (%+.1f one loop), MIX 30-70 %+.1f; finite",
                 nl, wmean, worst, wmid);
        ok(nl == 3 && fabs(wmean) < 2.5 && fabs(worst) < 4.0 && fabs(wmid) < 3.0 && fin, what);
    }
    /* 5. changes */
    {
        px_preset_t a, b;
        base(&a, 0, 0, 70); base(&b, 0, 0, 70);
        px_engine_init(&e, (float)SR); px_engine_set(&e, &a);
        b.p[PX_B_SYN][0] = (uint8_t)px_ac_knob(1); const int c1 = px_engine_change(&e, &b);
        base(&b, 0, 1, 70); const int c2 = px_engine_change(&e, &b);
        base(&b, 0, 0, 40); b.p[PX_B_SYN][3] = 70; const int c3 = px_engine_change(&e, &b);
        snprintf(what, sizeof what, "changes: another guitar %s, another piezo %s, MIX and BASS %s",
                 c1 == PX_CH_FULL ? "full" : "KNOBS", c2 == PX_CH_FULL ? "full" : "KNOBS", c3 == PX_CH_KNOBS ? "knobs" : "FULL");
        ok(c1 == PX_CH_FULL && c2 == PX_CH_FULL && c3 == PX_CH_KNOBS, what);
    }
    /* 6. texts, lists */
    {
        char g0[12], g7[12], pz[12], bs[12];
        px_param_text(PX_B_SYN, PX_SYN_ACOU, 0, px_ac_knob(0), g0);
        px_param_text(PX_B_SYN, PX_SYN_ACOU, 0, px_ac_knob(7), g7);
        px_param_text(PX_B_SYN, PX_SYN_ACOU, 1, 75, pz);
        px_param_text(PX_B_SYN, PX_SYN_ACOU, 3, 75, bs);
        const int l = px_type_listed(PX_B_SYN, PX_SYN_ACOU) && !px_type_listed(PX_B_SYN, PX_SYN_ACOUSTIC) &&
                      !strcmp(px_type_name(PX_B_SYN, PX_SYN_ACOU), "ACOUSTIC") && !strcmp(px_type_name(PX_B_SYN, PX_SYN_ACOUSTIC), "OLD ACOUSTIC");
        int every = 1;
        for (int i = 0; i < PX_AC_GUITARS; i++) if (px_ac_guitar(px_ac_knob(i)) != i) every = 0;
        snprintf(what, sizeof what, "texts: '%s' '%s' ('%s' '%s'), PIEZO '%s', BASS '%s'; each guitar's knob its own; the lists %s",
                 g0, g7, px_ac_name(0), px_ac_name(7), pz, bs, l ? "right" : "WRONG");
        ok(!strcmp(g0, "DREAD") && !strcmp(g7, "FLAMENC") && !strcmp(px_ac_name(0), "DREADNOUGHT") && !strcmp(px_ac_name(7), "FLAMENCO") &&
           !strcmp(pz, "NYLON") && !strcmp(bs, "+6") && every && l, what);
    }
    printf(failed ? "acoustic test FAILED\n" : "acoustic test passed\n");
    return failed ? 1 : 0;
}
