/* SPDX-License-Identifier: GPL-3.0-only
 * ettorebox beta 59: FEEDBACKER (SYN), a tone that grows on a held note (engine/px_dsp.c fb_run; -DPX_OWN_FX=1). The tone alone
 * is the output less the same with the SYN off (the guitar goes through as it comes):
 *  1. a held A3, DELAY 1.0 s, RISE 0.5 s: nothing before DELAY, the tone at its full level by DELAY + RISE (+ the tracker's ms);
 *  2. HARMONIC 12TH: the tone at three times the note (660 Hz) within 5 cents;
 *  3. a bend of a whole step once the tone sounds: the tone goes along (B3's 12th, within 10 cents);
 *  4. the string damped: the tone falls, no cut (100 ms on within 12 dB of full), 60 dB down within 1 s;
 *  5. notes picked every 0.5 s with DELAY 1.0 s: no tone at all;
 *  6. the texts (FIFTH 0 OFF, five settings);
 *  7. the bundled loops through it: finite, under full scale;
 *  8. the tracker losing the note in a noise while the string still sounds: the tone goes on, its pitch and level held;
 *  9. the tracker slipping an octave (the note an octave up, no pick): the tone keeps its pitch;
 * 10. FIFTH 100: a fifth over the tone once it is full, within 6 dB of it.
 *   cc -O2 -DPX_OWN_FX=1 -Iengine tests/engine/fdbk.c engine/px_dsp.c firmware/px_math.c -lm -o build/fdbk && build/fdbk */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"

#define SR 44100
#define NS (SR * 12)
static px_engine e;
static float in[NS], out[NS], tone[NS], dry[NS];
static int failed;
static void ok(int c, const char *what) { printf("%-112s %s\n", what, c ? "ok" : "FAIL"); if (!c) failed++; }
static int fifth;                                       /* (FIFTH's setting for the next base) */
static void base(px_preset_t *p, int delay, int rise, int harm, int level)
{
    px_preset_factory(p, 0);
    for (int b = 0; b < PX_NBLK; b++) p->on[b] = 0;
    p->p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
    px_order_default(p->order);
    p->on[PX_B_SYN] = 1; p->type[PX_B_SYN] = PX_SYN_FDBK;
    p->p[PX_B_SYN][0] = (uint8_t)delay; p->p[PX_B_SYN][1] = (uint8_t)rise; p->p[PX_B_SYN][2] = (uint8_t)harm; p->p[PX_B_SYN][3] = (uint8_t)level;
    p->p[PX_B_SYN][4] = (uint8_t)fifth;
}
static void run1(const px_preset_t *p, float *y, int n)
{
    px_engine_init(&e, (float)SR); px_engine_set(&e, p);
    int k = 0;
    for (; k + 64 <= n; k += 64) px_engine_process(&e, in + k, y + k, 64);
    for (; k < n; k++) y[k] = 0.0f;
}
static void run(const px_preset_t *p, int n)           /* the output, and the tone: the output less the same with the SYN off */
{
    px_preset_t q = *p;
    run1(p, out, n);
    q.on[PX_B_SYN] = 0; run1(&q, dry, n);
    for (int i = 0; i < n; i++) tone[i] = out[i] - dry[i];
}
static double rms(const float *y, int a, int b) { double s = 0; for (int k = a; k < b; k++) s += (double)y[k] * y[k]; return sqrt(s / (b - a)); }
static double amp_at(const float *y, double f, int a, int b)
{
    double c = 0, s = 0;
    for (int k = a; k < b; k++) { const double w = 2 * M_PI * f * k / SR, h = 0.5 - 0.5 * cos(2 * M_PI * (k - a) / (b - a)); c += y[k] * h * cos(w); s += y[k] * h * sin(w); }
    return 4 * sqrt(c * c + s * s) / (b - a);
}
static double peak_f(const float *y, int a, int b, double f0, double f1)
{
    double best = -1, bf = f0;
    for (double f = f0; f <= f1; f += 0.1) { const double v = amp_at(y, f, a, b); if (v > best) { best = v; bf = f; } }
    return bf;
}
/* a plucked note from at (len samples): six partials, its frequency f0 gliding to f1 between g0 and g1 (samples from at) */
static void pluck(int at, int len, double f0, double f1, int g0, int g1, double decay)
{
    double ph = 0.0;
    for (int k = 0; k < len && at + k < NS; k++) {
        const double f = k < g0 ? f0 : k >= g1 ? f1 : f0 + (f1 - f0) * (double)(k - g0) / (double)(g1 - g0);
        ph += f / SR;
        const double env = (k < 220 ? k / 220.0 : 1.0) * exp(-(double)k / SR / decay);
        double s = 0.0;
        for (int h = 1; h <= 6; h++) s += sin(2 * M_PI * ph * h + 0.4 * h) / h;
        in[at + k] += (float)(0.15 * env * s);
    }
}
static int dv(double s) { return (int)(100.0 * log(s / 0.2) / log(15.0) + 0.5); }   /* DELAY's setting for s seconds */
static int rv(double s) { return (int)(100.0 * log(s / 0.1) / log(30.0) + 0.5); }   /* RISE's */

int main(void)
{
    char what[256];
    px_preset_t p;
    const int at = SR / 4, d1 = dv(1.0), r1 = rv(0.5);
    /* 1, 2. a held A3, 12TH */
    memset(in, 0, sizeof in);
    pluck(at, 4 * SR, 220.0, 220.0, 0, 1, 6.0);
    base(&p, d1, r1, 75, 100); run(&p, 4 * SR + at);
    {
        const double before = rms(tone, at, at + (int)(0.9 * SR)), full = rms(tone, at + (int)(1.7 * SR), at + (int)(2.0 * SR));
        const double mid = rms(tone, at + (int)(1.2 * SR), at + (int)(1.25 * SR));
        snprintf(what, sizeof what, "a held A3, DELAY 1.0 s, RISE 0.5 s: before 0.9 s the tone %.1e, at 1.2 s %.3f, from 1.7 s %.3f (rising, then full)",
                 before, mid, full);
        ok(before < 1e-4 && full > 0.1 && mid > 0.003 && mid < full * 0.8, what);
        const double f = peak_f(tone, at + (int)(1.8 * SR), at + (int)(2.3 * SR), 640.0, 680.0), c = 1200.0 * log2(f / 660.0);
        snprintf(what, sizeof what, "HARMONIC 12TH: the tone at %.1f Hz, %+.1f cents from three times A3 (660)", f, c);
        ok(fabs(c) < 5.0, what);
    }
    /* 3. a bend */
    memset(in, 0, sizeof in);
    pluck(at, 4 * SR, 220.0, 246.94, (int)(2.0 * SR), (int)(2.3 * SR), 6.0);
    base(&p, d1, r1, 75, 100); run(&p, 4 * SR + at);
    {
        const double f = peak_f(tone, at + (int)(2.5 * SR), at + (int)(3.0 * SR), 715.0, 765.0), c = 1200.0 * log2(f / (3.0 * 246.94));
        snprintf(what, sizeof what, "a bend to B3 once the tone sounds: the tone at %.1f Hz, %+.1f cents from B3's 12th", f, c);
        ok(fabs(c) < 10.0, what);
    }
    /* 4. the string damped */
    memset(in, 0, sizeof in);
    pluck(at, (int)(2.5 * SR), 220.0, 220.0, 0, 1, 6.0);
    base(&p, d1, r1, 0, 100); run(&p, 4 * SR);
    {
        const int end = at + (int)(2.5 * SR);
        const double full = rms(tone, end - (int)(0.3 * SR), end - (int)(0.05 * SR)), soon = rms(tone, end + (int)(0.08 * SR), end + (int)(0.12 * SR));
        const double after = rms(tone, end + (int)(1.0 * SR), end + (int)(1.1 * SR));
        snprintf(what, sizeof what, "the string damped: the tone %.1f dB down 100 ms on (no cut), %.1f dB a second on",
                 20 * log10(soon / (full + 1e-20) + 1e-20), 20 * log10(after / (full + 1e-20) + 1e-20));
        ok(full > 0.05 && soon > full * 0.25 && after < full * 0.001, what);
    }
    /* 5. notes every 0.5 s */
    memset(in, 0, sizeof in);
    for (int i = 0; i < 8; i++) pluck(at + i * SR / 2, SR / 2, i & 1 ? 220.0 : 246.94, i & 1 ? 220.0 : 246.94, 0, 1, 1.5);
    base(&p, d1, r1, 25, 100); run(&p, 5 * SR);
    {
        const double t = rms(tone, at, at + 4 * SR);
        snprintf(what, sizeof what, "notes picked every 0.5 s, DELAY 1.0 s: no tone (%.1e)", t);
        ok(t < 1e-4, what);
    }
    /* 6. texts */
    {
        char a[8], b[8], c[8], dd[8], f[8], g[8], fo[8];
        px_param_text(PX_B_SYN, PX_SYN_FDBK, 0, d1, a); px_param_text(PX_B_SYN, PX_SYN_FDBK, 1, r1, b);
        px_param_text(PX_B_SYN, PX_SYN_FDBK, 0, 100, g);
        px_param_text(PX_B_SYN, PX_SYN_FDBK, 2, 0, c); px_param_text(PX_B_SYN, PX_SYN_FDBK, 2, 75, dd); px_param_text(PX_B_SYN, PX_SYN_FDBK, 2, 100, f);
        px_param_text(PX_B_SYN, PX_SYN_FDBK, 4, 0, fo);
        snprintf(what, sizeof what, "texts: DELAY %s (and %s), RISE %s, HARMONIC %s %s %s, FIFTH 0 %s; %s, %d settings", a, g, b, c, dd, f, fo,
                 px_type_name(PX_B_SYN, PX_SYN_FDBK), px_nparams(PX_B_SYN, PX_SYN_FDBK));
        ok(!strcmp(a, "1.0 S") && !strcmp(g, "3.0 S") && !strcmp(b, "0.5 S") && !strcmp(c, "NOTE") && !strcmp(dd, "12TH") && !strcmp(f, "2 OCT") &&
           !strcmp(fo, "OFF") && !strcmp(px_type_name(PX_B_SYN, PX_SYN_FDBK), "FEEDBACKER") && px_nparams(PX_B_SYN, PX_SYN_FDBK) == 5 &&
           px_type_listed(PX_B_SYN, PX_SYN_FDBK), what);
    }
    /* 7. the loops */
    {
        static const char *const L[3] = {"assets/loops/lead.wav", "assets/loops/arpeggio.wav", "assets/loops/chords.wav"};
        int fin = 1, nl = 0;
        for (int l = 0; l < 3; l++) {
            FILE *f = fopen(L[l], "rb"); if (!f) continue;
            unsigned char hd[12]; int n = 0;
            memset(in, 0, sizeof in);
            if (fread(hd, 1, 12, f) == 12) for (;;) {
                unsigned char c[8]; if (fread(c, 1, 8, f) != 8) break;
                const unsigned sz = c[4] | c[5] << 8 | c[6] << 16 | (unsigned)c[7] << 24;
                if (!memcmp(c, "data", 4)) { short s; while (n < NS && n * 2 < (int)sz && fread(&s, 2, 1, f) == 1) in[n++] = s / 32768.0f * 0.15f; break; }
                fseek(f, sz + (sz & 1), SEEK_CUR);
            }
            fclose(f);
            if (n < SR) continue;
            nl++;
            base(&p, dv(0.3), rv(0.2), 25, 100); run(&p, n);
            for (int k = 0; k < n; k++) if (!isfinite(out[k]) || fabsf(out[k]) > 1.0f) fin = 0;
        }
        snprintf(what, sizeof what, "the bundled loops (%d) through it, DELAY 0.3 s, RISE 0.2 s, OCTAVE, LEVEL 100: finite, under full scale", nl);
        ok(nl == 3 && fin, what);
    }
    /* 8. the tracker loses the note in a noise, the string still sounding: the tone goes on */
    {
        memset(in, 0, sizeof in);
        pluck(at, 4 * SR, 220.0, 220.0, 0, 1, 8.0);
        uint32_t r = 7;
        for (int k = at + 2 * SR; k < at + 4 * SR; k++) {   /* (a noise rising over 0.3 s to the note's level, then held) */
            r = r * 1664525u + 1013904223u;
            const double g = k < at + 2 * SR + (int)(0.3 * SR) ? (double)(k - at - 2 * SR) / (0.3 * SR) : 1.0;
            in[k] += (float)(0.12 * g * ((double)(r >> 8) / 8388608.0 - 1.0));
        }
        base(&p, d1, r1, 40, 100); run(&p, at + 4 * SR);
        const double before = amp_at(tone, 440.0, at + (int)(1.6 * SR), at + (int)(1.95 * SR)), noisy = amp_at(tone, 440.0, at + (int)(2.8 * SR), at + (int)(3.6 * SR));
        snprintf(what, sizeof what, "the tracker losing the note in a noise, the string still sounding: the tone %.1f dB of what it was, at 440 Hz",
                 20 * log10(noisy / (before + 1e-20) + 1e-20));
        ok(before > 0.05 && noisy > 0.7 * before, what);
    }
    /* 9. the tracker slipping an octave: the note an octave up, no pick */
    {
        memset(in, 0, sizeof in);
        pluck(at, 4 * SR, 220.0, 440.0, (int)(2.2 * SR), (int)(2.2 * SR) + 1, 8.0);
        base(&p, d1, r1, 40, 100); run(&p, at + 4 * SR);
        const double f = peak_f(tone, at + (int)(2.6 * SR), at + (int)(3.1 * SR), 400.0, 480.0);
        const double a4 = amp_at(tone, 440.0, at + (int)(2.6 * SR), at + (int)(3.1 * SR)), a8 = amp_at(tone, 880.0, at + (int)(2.6 * SR), at + (int)(3.1 * SR));
        snprintf(what, sizeof what, "the tracker slipping an octave (the note an octave up, no pick): the tone at %.1f Hz, %.0f dB over 880", f, 20 * log10(a4 / (a8 + 1e-12)));
        ok(fabs(1200.0 * log2(f / 440.0)) < 10.0 && a4 > 4.0 * a8, what);
    }
    /* 10. FIFTH */
    {
        memset(in, 0, sizeof in);
        pluck(at, 4 * SR, 220.0, 220.0, 0, 1, 8.0);
        fifth = 100; base(&p, d1, r1, 40, 100); run(&p, at + 4 * SR); fifth = 0;
        const double t4 = amp_at(tone, 440.0, at + (int)(2.0 * SR), at + (int)(2.5 * SR)), t6 = amp_at(tone, 660.0, at + (int)(2.0 * SR), at + (int)(2.5 * SR));
        char t[8] = "";
        if (!px_param_text(PX_B_SYN, PX_SYN_FDBK, 4, 100, t)) snprintf(t, sizeof t, "100");
        snprintf(what, sizeof what, "FIFTH 100 ('%s'): a fifth over the tone (660 Hz over 440), %.1f dB under it once full", t, 20 * log10(t4 / (t6 + 1e-12)));
        ok(t6 > 0.5 * t4 && t6 < 1.2 * t4 && t4 > 0.05, what);
    }
    printf(failed ? "feedbacker test FAILED\n" : "feedbacker test passed\n");
    return failed ? 1 : 0;
}
