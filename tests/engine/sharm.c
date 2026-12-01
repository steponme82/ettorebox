/* SPDX-License-Identifier: GPL-3.0-only
 * ettorebox beta 59: SMART HARM (PITCH), its voices a step of the scale from the note heard (engine/px_dsp.c hm_est, hm_aim;
 * -DPX_OWN_FX=1), on plucked notes (six partials, a decay):
 *  1. A minor, VOICE 1 +3RD: over A, B, C, D, E and G# the voice plays C, D, E, F, G and B (the scale's third; G# as A);
 *  2. C major, +3RD and VOICE 2 +5TH: over C, D, E, F, G, A the scale's thirds and fifths;
 *  3. -OCT: an octave under, whatever the note;
 *  4. a chord (three strings strummed): the voices fade, what is left of them 20 dB under the chord;
 *  5. after a silence the voice is at half its level within 40 ms of the pick;
 *  6. AUTO: a melody in E minor for 8 s, the key heard E minor (or G major: the same notes), the third over F# A;
 *  7. the texts: KEY AUTO and C..B, SCALE MAJOR and MINOR, VOICE -OCT..+OCT, VOICE 2 OFF; the key heard as "E MIN";
 *  8. the bundled loops through it, two voices: finite, under full scale.
 *   cc -O2 -DPX_OWN_FX=1 -Iengine tests/engine/sharm.c engine/px_dsp.c firmware/px_math.c -lm -o build/sharm && build/sharm */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"

#define SR 44100
#define NS (SR * 12)
static px_engine e;
static float in[NS], out[NS], dry[NS];
static int failed;
static void ok(int c, const char *what) { printf("%-112s %s\n", what, c ? "ok" : "FAIL"); if (!c) failed++; }
static double hz(double st) { return 440.0 * pow(2.0, st / 12.0); }   /* st: semitones from A 440 */
static void pluck(float *x, int at, int len, double f, double lvl)
{
    for (int k = 0; k < len && at + k < NS; k++) {
        const double t = (double)k / SR, env = (k < 220 ? k / 220.0 : 1.0) * exp(-t / 1.2) * (k > len - 441 ? (len - k) / 441.0 : 1.0);
        double s = 0.0;
        for (int h = 1; h <= 6; h++) s += sin(2 * M_PI * f * h * t + 0.3 * h) / h;
        x[at + k] += (float)(lvl * env * s);
    }
}
static double amp_at(const float *y, double f, int a, int b)   /* a Hann-windowed DFT bin */
{
    double c = 0, s = 0;
    for (int k = a; k < b; k++) { const double w = 2 * M_PI * f * k / SR, h = 0.5 - 0.5 * cos(2 * M_PI * (k - a) / (b - a)); c += y[k] * h * cos(w); s += y[k] * h * sin(w); }
    return 4 * sqrt(c * c + s * s) / (b - a);
}
static void base(px_preset_t *p, int key, int scale, int v1, int v2, int mix)
{
    px_preset_factory(p, 0);
    for (int b = 0; b < PX_NBLK; b++) p->on[b] = 0;
    p->p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
    px_order_default(p->order);
    p->on[PX_B_PITCH] = 1; p->type[PX_B_PITCH] = PX_PIT_SHARM;
    p->p[PX_B_PITCH][0] = (uint8_t)key; p->p[PX_B_PITCH][1] = (uint8_t)scale; p->p[PX_B_PITCH][2] = (uint8_t)v1;
    p->p[PX_B_PITCH][3] = (uint8_t)v2; p->p[PX_B_PITCH][4] = (uint8_t)mix;
}
static void run(const px_preset_t *p, const float *x, float *y, int n)
{
    px_engine_init(&e, (float)SR); px_engine_set(&e, p);
    int k = 0;
    for (; k + 64 <= n; k += 64) px_engine_process(&e, x + k, y + k, 64);
    for (; k < n; k++) y[k] = 0.0f;
}
static int kv(int i) { return i * 101 / 13 + 3; }     /* KEY's setting for 0 AUTO, 1..12 C..B */
static int vv(int i, int off) { const int n = off ? 11 : 10; return (off ? i : i - 1) * 101 / n + 3; }   /* (VOICE i, as hm_vidx) */
enum { V_OFF, V_MOCT, V_M6, V_M5, V_M4, V_M3, V_P3, V_P4, V_P5, V_P6, V_POCT };
/* notes 0.45 s apart (0.4 s each), from 0.3 s; the voice at want, not at the other third (alt): 12 dB apart, and at least 10 %
 * of the note's own */
static int notes_check(const char *name, const int *st, const int *want, const int *alt, int nn, int key, int scale, int v1, int v2, int want2off)
{
    px_preset_t p;
    char what[256];
    memset(in, 0, sizeof in);
    for (int i = 0; i < nn; i++) pluck(in, (int)(0.3 * SR) + i * (int)(0.45 * SR), (int)(0.4 * SR), hz(st[i]), 0.15);
    base(&p, key, scale, v1, v2, 100); run(&p, in, out, (int)((0.4 + 0.45 * nn) * SR));
    int good = 0;
    char got[160] = "";
    for (int i = 0; i < nn; i++) {
        const int a = (int)(0.3 * SR) + i * (int)(0.45 * SR) + (int)(0.12 * SR), b = a + (int)(0.2 * SR);
        const double aw = amp_at(out, hz(st[i] + want[i * want2off]), a, b), aa = amp_at(out, hz(st[i] + alt[i * want2off]), a, b);
        const double an = amp_at(out, hz(st[i]), a, b);
        if (aw > 4.0 * aa && aw > 0.1 * an) good++;
        snprintf(got + strlen(got), sizeof got - strlen(got), "%s%.0f", i ? " " : "", 20 * log10(aw / (aa + 1e-12)));
    }
    snprintf(what, sizeof what, "%s: %d of %d notes right (dB over the other: %s)", name, good, nn, got);
    ok(good == nn, what);
    return good == nn;
}

int main(void)
{
    char what[256], t[16];
    px_preset_t p;
    /* 1. A minor, +3RD */
    {
        static const int st[6] = {0, 2, 3, 5, 7, -1}, want[6] = {3, 3, 4, 3, 3, 3}, alt[6] = {4, 4, 3, 4, 4, 4};
        notes_check("A minor, +3RD over A B C D E G#: C D E F G B", st, want, alt, 6, kv(10), 75, vv(V_P3, 0), vv(V_OFF, 1), 1);
    }
    /* 2. C major, +3RD and +5TH */
    {
        static const int st[6] = {-9, -7, -5, -4, -2, 0};                  /* C4 D4 E4 F4 G4 A4 */
        static const int w3[6] = {4, 3, 3, 4, 4, 3}, a3[6] = {3, 4, 4, 3, 3, 4};
        static const int w5[6] = {7, 7, 7, 7, 7, 7}, a5[6] = {6, 6, 8, 6, 6, 6};   /* (E's fifth B, 7; F's C, 7; B's would be 6) */
        notes_check("C major, +3RD (VOICE 2 +5TH) over C D E F G A: E F G A B C", st, w3, a3, 6, kv(1), 25, vv(V_P3, 0), vv(V_P5, 1), 1);
        notes_check("C major, +5TH (VOICE 1 +3RD) over C D E F G A: G A B C D E", st, w5, a5, 6, kv(1), 25, vv(V_P3, 0), vv(V_P5, 1), 1);
    }
    /* 3. -OCT */
    {
        static const int st[4] = {-5, 0, 3, 7}, want[4] = {-12, -12, -12, -12}, alt[4] = {-11, -11, -11, -11};
        notes_check("-OCT over E A C E: an octave under each", st, want, alt, 4, kv(1), 25, vv(V_MOCT, 0), vv(V_OFF, 1), 1);
    }
    /* 4. a chord: the voices fade */
    {
        memset(in, 0, sizeof in);
        pluck(in, SR / 10, 2 * SR, hz(-12), 0.08); pluck(in, SR / 10 + 300, 2 * SR, hz(-8), 0.08); pluck(in, SR / 10 + 600, 2 * SR, hz(-5), 0.08);
        base(&p, kv(10), 75, vv(V_P3, 0), vv(V_P5, 1), 100); run(&p, in, out, 2 * SR);
        p.p[PX_B_PITCH][4] = 0; run(&p, in, dry, 2 * SR);
        double d = 0, e0 = 0;
        for (int k = SR / 10 + SR / 10; k < 2 * SR; k++) { const double v = out[k] - dry[k]; d += v * v; e0 += (double)dry[k] * dry[k]; }
        snprintf(what, sizeof what, "a chord (A E A's strings at once): the voices fade, the rest %.1f dB under the chord", 10 * log10(d / e0 + 1e-30));
        ok(d / e0 < 0.01, what);                       /* (under -20 dB: the chord heard as it came in) */
    }
    /* 5. the voice's arrival after a silence: the output less the dry note, its level in 5 ms windows against its own later */
    {
        memset(in, 0, sizeof in);
        const int at = SR / 2;
        pluck(in, at, SR, hz(5), 0.15);                /* (D: F over it in A minor, a note none of the tests before played) */
        base(&p, kv(10), 75, vv(V_P3, 0), vv(V_OFF, 1), 100); run(&p, in, out, 2 * SR);
        p.p[PX_B_PITCH][4] = 0; run(&p, in, dry, 2 * SR);
        double full = 0.0;
        for (int k = at + SR / 10; k < at + SR / 10 + 4410; k++) full += ((double)out[k] - dry[k]) * ((double)out[k] - dry[k]);
        full = sqrt(full / 4410);
        int when = -1;
        for (int c = at; c < at + SR / 10; c += 44) {
            double v = 0.0;
            for (int k = c; k < c + 221; k++) v += ((double)out[k] - dry[k]) * ((double)out[k] - dry[k]);
            if (sqrt(v / 221) > 0.5 * full) { when = c + 221 - at; break; }
        }
        snprintf(what, sizeof what, "after a silence the voice (F over D) is at half its level %.1f ms after the pick (40 wanted at most)", when * 1000.0 / SR);
        ok(when > 0 && when < (int)(0.040 * SR), what);
    }
    /* 6. AUTO in E minor */
    {
        static const int mel[16] = {-5, -3, -2, 0, 2, 0, -2, -3, -5, 2, 3, 2, 0, -2, -3, -5};   /* E F# G A B A G F# E B C B A G F# E */
        memset(in, 0, sizeof in);
        for (int r = 0; r < 2; r++) for (int i = 0; i < 16; i++) pluck(in, r * 16 * (int)(0.3 * SR) + i * (int)(0.3 * SR) + SR / 10, (int)(0.28 * SR), hz(mel[i]), 0.15);
        const int n0 = 2 * 16 * (int)(0.3 * SR) + SR / 10;
        pluck(in, n0, (int)(0.4 * SR), hz(-3), 0.15);  /* (then F#: its third in E minor is A, 3) */
        base(&p, kv(0), 25, vv(V_P3, 0), vv(V_OFF, 1), 100); run(&p, in, out, n0 + SR / 2);
        const int k = px_hm_key();
        px_hm_key_text(t);
        const int a = n0 + (int)(0.12 * SR), b = a + (int)(0.2 * SR);
        const double aw = amp_at(out, hz(-3 + 3), a, b), aa = amp_at(out, hz(-3 + 4), a, b);
        snprintf(what, sizeof what, "AUTO: a melody in E minor, the key heard %s (E MIN or G MAJ wanted); over F# A, %.0f dB over A#", t, 20 * log10(aw / (aa + 1e-12)));
        ok((k == 16 || k == 7) && aw > 4.0 * aa, what);
    }
    /* 7. the texts */
    {
        char a[8], b[8], c[8], d[8], f[8], g[8];
        px_param_text(PX_B_PITCH, PX_PIT_SHARM, 0, kv(0), a); px_param_text(PX_B_PITCH, PX_PIT_SHARM, 0, kv(10), b);
        px_param_text(PX_B_PITCH, PX_PIT_SHARM, 1, 25, c); px_param_text(PX_B_PITCH, PX_PIT_SHARM, 1, 75, d);
        px_param_text(PX_B_PITCH, PX_PIT_SHARM, 2, 0, f); px_param_text(PX_B_PITCH, PX_PIT_SHARM, 3, 0, g);
        char h[8], j[8];
        px_param_text(PX_B_PITCH, PX_PIT_SHARM, 2, 100, h); px_param_text(PX_B_PITCH, PX_PIT_SHARM, 0, 100, j);
        snprintf(what, sizeof what, "texts: KEY %s %s %s, SCALE %s %s, VOICE 1 %s..%s, VOICE 2 %s; the key heard %s; %s, %d settings",
                 a, b, j, c, d, f, h, g, t, px_type_name(PX_B_PITCH, PX_PIT_SHARM), px_nparams(PX_B_PITCH, PX_PIT_SHARM));
        ok(!strcmp(a, "AUTO") && !strcmp(b, "A") && !strcmp(j, "B") && !strcmp(c, "MAJOR") && !strcmp(d, "MINOR") && !strcmp(f, "-OCT") &&
           !strcmp(h, "+OCT") && !strcmp(g, "OFF") && !strcmp(t, "E MIN") == !(px_hm_key() != 16) && px_hm_auto(kv(0)) && !px_hm_auto(kv(1)) &&
           !strcmp(px_type_name(PX_B_PITCH, PX_PIT_SHARM), "SMART HARM") && px_nparams(PX_B_PITCH, PX_PIT_SHARM) == 5 &&
           px_type_listed(PX_B_PITCH, PX_PIT_SHARM), what);
    }
    /* 8. the loops */
    {
        static const char *const L[3] = {"assets/loops/lead.wav", "assets/loops/arpeggio.wav", "assets/loops/chords.wav"};
        int fin = 1, nl = 0;
        for (int l = 0; l < 3; l++) {
            FILE *f = fopen(L[l], "rb"); if (!f) continue;
            unsigned char hd[12]; int n = 0;
            if (fread(hd, 1, 12, f) == 12) for (;;) {
                unsigned char c[8]; if (fread(c, 1, 8, f) != 8) break;
                const unsigned sz = c[4] | c[5] << 8 | c[6] << 16 | (unsigned)c[7] << 24;
                if (!memcmp(c, "data", 4)) { short s; while (n < NS && n * 2 < (int)sz && fread(&s, 2, 1, f) == 1) in[n++] = s / 32768.0f * 0.15f; break; }
                fseek(f, sz + (sz & 1), SEEK_CUR);
            }
            fclose(f);
            if (n < SR) continue;
            nl++;
            base(&p, kv(0), 25, vv(V_P3, 0), vv(V_P5, 1), 70); run(&p, in, out, n);
            for (int k = 0; k < n; k++) if (!isfinite(out[k]) || fabsf(out[k]) > 1.0f) fin = 0;
        }
        snprintf(what, sizeof what, "the bundled loops (%d) through it, AUTO, +3RD and +5TH: finite, under full scale", nl);
        ok(nl == 3 && fin, what);
    }
    printf(failed ? "sharm test FAILED\n" : "sharm test passed\n");
    return failed ? 1 : 0;
}
