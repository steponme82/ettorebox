/* SPDX-License-Identifier: GPL-3.0-only
 * ettorebox beta 59: 80S RACK (MOD), compressor, Tri-Stereo Chorus and detune in one block (engine/px_dsp.c rk_run, rc_mod;
 * -DPX_OWN_FX=1):
 *  1. CHORUS, DETUNE and COMP at 0: the guitar as it came in, at the block's level trim (px_trim.h MOD_DB, as every MOD's);
 *  2. STEREO: the two channels summed are the MONO sound, and they are wide (on noise, their correlation under 0.5);
 *  3. DETUNE 100 on a held A4: two voices 25 cents up and down from it, within 2 cents, and the note itself;
 *  4. the chorus moves: CHORUS 100, DEPTH 100 on a held A4, the level of the output's 440 Hz swings (the lines beat);
 *  5. COMP: at 100 a note 24 dB louder comes out at least 12 dB less louder; at 0 (OFF) the same 24 dB;
 *  6. its texts and the output finite on the bundled loops.
 *   cc -O2 -DPX_OWN_FX=1 -Iengine tests/engine/rack.c engine/px_dsp.c firmware/px_math.c -lm -o build/rack && build/rack */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"

#define SR 44100
#define NS (SR * 6)
static px_engine e;
static float in[NS], out[NS], rr[NS], m2[NS];
static int failed;
static void ok(int c, const char *what) { printf("%-112s %s\n", what, c ? "ok" : "FAIL"); if (!c) failed++; }
static uint32_t rs = 3;
static float rnd(void) { rs = rs * 1664525u + 1013904223u; return (float)(rs >> 8) * (2.0f / 16777216.0f) - 1.0f; }
static void base(px_preset_t *p, int rate, int depth, int chorus, int detune, int comp)
{
    px_preset_factory(p, 0);
    for (int b = 0; b < PX_NBLK; b++) p->on[b] = 0;
    p->p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
    px_order_default(p->order);
    p->on[PX_B_MOD] = 1; p->type[PX_B_MOD] = PX_MOD_RACK;
    p->p[PX_B_MOD][0] = (uint8_t)rate; p->p[PX_B_MOD][1] = (uint8_t)depth; p->p[PX_B_MOD][2] = (uint8_t)chorus;
    p->p[PX_B_MOD][3] = (uint8_t)detune; p->p[PX_B_MOD][4] = (uint8_t)comp;
}
static void run(const px_preset_t *p, const float *x, float *y, float *r, int n)   /* r: the right channel (STEREO), or 0 (MONO) */
{
    px_engine_init(&e, (float)SR); px_engine_set(&e, p);
    int k = 0;
    for (; k + 64 <= n; k += 64) { px_engine_out(&e, r ? PX_OUT_STEREO : PX_OUT_MONO, r ? r + k : 0); px_engine_process(&e, x + k, y + k, 64); }
    for (; k < n; k++) { y[k] = 0.0f; if (r) r[k] = 0.0f; }
}
static double amp_at(const float *y, double f, int a, int b)
{
    double c = 0, s = 0;
    for (int k = a; k < b; k++) { const double w = 2 * M_PI * f * k / SR, h = 0.5 - 0.5 * cos(2 * M_PI * (k - a) / (b - a)); c += y[k] * h * cos(w); s += y[k] * h * sin(w); }
    return 4 * sqrt(c * c + s * s) / (b - a);
}
/* the strongest frequency in [f0, f1] over [a, b): a Hann-windowed scan, 0.05 Hz apart */
static double peak_f(const float *y, int a, int b, double f0, double f1)
{
    double best = -1, bf = f0;
    for (double f = f0; f <= f1; f += 0.05) { const double v = amp_at(y, f, a, b); if (v > best) { best = v; bf = f; } }
    return bf;
}
static double rms(const float *y, int a, int b) { double s = 0; for (int k = a; k < b; k++) s += (double)y[k] * y[k]; return sqrt(s / (b - a)); }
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
    /* 1. nothing at 0 */
    {
        base(&p, 50, 50, 0, 0, 0); run(&p, in, out, 0, NS);
        const double bt = e.btr[PX_B_MOD];             /* (its level trim, +1.2 dB: on at noon as loud as off) */
        p.on[PX_B_MOD] = 0; run(&p, in, rr, 0, NS);
        double d = 0, e0 = 0;
        for (int k = 0; k < NS; k++) { const double v = out[k] - bt * rr[k]; d += v * v; e0 += (double)rr[k] * rr[k]; }
        snprintf(what, sizeof what, "80S RACK: CHORUS, DETUNE and COMP at 0 leave the guitar as it came in, at its trim %+.2f dB (the rest %.0f dB under)",
                 20 * log10(bt), 10 * log10(d / e0 + 1e-30));
        ok(d / e0 < 1e-9 && bt > 1.1 && bt < 1.2, what);
    }
    /* 2. STEREO: the sum is the MONO sound; wide */
    {
        base(&p, 50, 60, 60, 50, 50);
        run(&p, in, m2, 0, NS);                        /* MONO */
        run(&p, in, out, rr, NS);                      /* STEREO: out the left, rr the right */
        double d = 0, e0 = 0, lr = 0, ll = 0, r2 = 0;
        for (int k = SR / 2; k < NS; k++) {
            const double s = 0.5 * ((double)out[k] + rr[k]) - m2[k]; d += s * s; e0 += (double)m2[k] * m2[k];
            lr += (double)out[k] * rr[k]; ll += (double)out[k] * out[k]; r2 += (double)rr[k] * rr[k];
        }
        const double c = lr / sqrt(ll * r2 + 1e-30);
        snprintf(what, sizeof what, "STEREO: the two channels summed are the MONO sound (the rest %.0f dB under); their correlation %.2f", 10 * log10(d / e0 + 1e-30), c);
        ok(d / e0 < 1e-9 && c < 0.5, what);
    }
    /* 3. DETUNE 100: 25 cents up and down */
    {
        for (int k = 0; k < NS; k++) in[k] = (float)(0.1 * sin(2 * M_PI * 440.0 * k / SR));
        base(&p, 50, 0, 0, 100, 0); run(&p, in, out, rr, 4 * SR);
        static float sd[NS];
        for (int k = 0; k < 4 * SR; k++) sd[k] = 0.5f * (out[k] - rr[k]);   /* (the side: the voices' difference) */
        const double fu = 440.0 * pow(2.0, 25.0 / 1200.0), fd = 440.0 * pow(2.0, -25.0 / 1200.0);
        const double pu = peak_f(sd, SR, 4 * SR, fu - 4.0, fu + 4.0), pd = peak_f(sd, SR, 4 * SR, fd - 4.0, fd + 4.0);
        const double cu = 1200.0 * log2(pu / 440.0), cd = 1200.0 * log2(pd / 440.0);
        snprintf(what, sizeof what, "DETUNE 100 on a held A4: voices at %+.1f and %+.1f cents (25 and -25 wanted)", cu, cd);
        ok(fabs(cu - 25.0) < 2.0 && fabs(cd + 25.0) < 2.0, what);
    }
    /* 4. the chorus moves the note */
    {
        base(&p, 50, 100, 100, 0, 0); run(&p, in, out, 0, NS);
        double lo = 1e9, hi = 0;
        for (int a = SR; a + SR / 10 <= 5 * SR; a += SR / 10) { const double v = amp_at(out, 440.0, a, a + SR / 10); if (v < lo) lo = v; if (v > hi) hi = v; }
        snprintf(what, sizeof what, "CHORUS 100, DEPTH 100 on a held A4: its level swings %.1f dB (the three lines beat with it)", 20 * log10(hi / (lo + 1e-12)));
        ok(20 * log10(hi / (lo + 1e-12)) > 1.0, what);
    }
    /* 5. COMP */
    {
        double gain[2];
        for (int c = 0; c < 2; c++) {
            for (int k = 0; k < NS; k++) in[k] = (float)((k < 3 * SR ? 0.02 : 0.32) * sin(2 * M_PI * 220.0 * k / SR));   /* (-24 dB, then 0 dB of the two) */
            base(&p, 50, 0, 0, 0, c ? 100 : 0); run(&p, in, out, 0, NS);
            gain[c] = 20 * log10(rms(out, (int)(5.0 * SR), (int)(5.8 * SR)) / rms(out, (int)(2.0 * SR), (int)(2.8 * SR)));
        }
        char t[12]; px_param_text(PX_B_MOD, PX_MOD_RACK, 4, 0, t);
        snprintf(what, sizeof what, "COMP: a note 24 dB louder comes out %.1f dB louder at COMP 100, %.1f at 0 ('%s')", gain[1], gain[0], t);
        ok(gain[1] < 12.0 && fabs(gain[0] - 24.08) < 0.3 && !strcmp(t, "OFF"), what);
    }
    /* 6. the bundled loops: finite */
    {
        static const char *const L[3] = {"assets/loops/chords.wav", "assets/loops/arpeggio.wav", "assets/loops/lead.wav"};
        int fin = 1, nl = 0;
        for (int l = 0; l < 3; l++) {
            const int n = load_wav(L[l], in, NS);
            if (n < SR) continue;
            nl++;
            base(&p, 70, 70, 70, 70, 70); run(&p, in, out, rr, n);
            for (int k = 0; k < n; k++) if (!isfinite(out[k]) || !isfinite(rr[k]) || fabsf(out[k]) > 1.0f || fabsf(rr[k]) > 1.0f) fin = 0;
        }
        snprintf(what, sizeof what, "the bundled loops (%d) through it in STEREO, every knob at 70: finite, under full scale", nl);
        ok(nl == 3 && fin, what);
    }
    printf(failed ? "rack test FAILED\n" : "rack test passed\n");
    return failed ? 1 : 0;
}
