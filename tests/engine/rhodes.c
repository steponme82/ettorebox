/* SPDX-License-Identifier: GPL-3.0-only
 * ettorebox beta 58: RHODES (SYN), an electric piano played by the guitar (engine/px_dsp.c syn_rhodes, -DPX_OWN_FX=1). On
 * plucked strings made here, whose notes are known, and on the bundled loops:
 *  1. one note (A3, then E2 and E5): one strike, on its semitone, 40 to 70 ms after the pick;
 *  2. chords strummed (C major over five strings, A minor 7, E major from the low E): every note struck is one of the chord's
 *     (an octave of one counts), the root and at least three notes among them, never two semitones side by side;
 *  3. a chord after a chord: the first one's notes that are not in the second are let go;
 *  4. silence, then a hum (50 Hz and its 3rd and 5th) and hiss as loud as a quiet note: nothing struck;
 *  5. the bundled chords, arpeggio and lead loops: some strikes, never more than six at a pick, the output finite and under
 *     full scale; DECAY's text;
 *  6. the sound itself: a struck A3 plays 220 Hz within 3 cents, its upper harmonics fall faster than its fundamental (bright
 *     to mellow), TREMOLO at 100 moves its level by about 18 dB at 4.6 Hz, at 0 by none.
 *   cc -O2 -DPX_OWN_FX=1 -Iengine tests/engine/rhodes.c engine/px_dsp.c firmware/px_math.c -lm -o build/rhodes && build/rhodes */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"

#define SR 44100
#define NS (SR * 12)
static px_engine e;
static float in[NS], out[NS];
static int failed;
static void ok(int c, const char *what) { printf("%-112s %s\n", what, c ? "ok" : "FAIL"); if (!c) failed++; }
static const char *const NM[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static uint32_t rs = 1;
static float rnd(void) { rs = rs * 1664525u + 1013904223u; return (float)(rs >> 8) * (2.0f / 16777216.0f) - 1.0f; }
/* a plucked string at MIDI note m from t0: twelve harmonics (1/h, the higher ones dying sooner), a pick's click */
static void pluck(float *x, int n, double t0, int m, float amp)
{
    const double f = 440.0 * pow(2.0, (m - 69) / 12.0);
    const int i0 = (int)(t0 * SR);
    for (int h = 1; h <= 12 && h * f < 8000.0; h++) {
        const double tau = 1.6 / (1.0 + 0.35 * h) * (110.0 / f > 2.0 ? 2.0 : (110.0 / f < 0.4 ? 0.4 : 110.0 / f));
        for (int i = i0; i < n; i++) {
            const double t = (double)(i - i0) / SR;
            if (t > 6.0 * tau) break;
            x[i] += (float)(amp / h * exp(-t / tau) * sin(2 * M_PI * h * f * t * (1.0 + 0.0004 * h * h)));
        }
    }
    for (int i = i0; i < i0 + 60 && i < n; i++) x[i] += amp * 0.4f * rnd() * (1.0f - (float)(i - i0) / 60.0f);
}
static void base(px_preset_t *p, const uint8_t k[5])
{
    px_preset_factory(p, 0);
    for (int b = 0; b < PX_NBLK; b++) p->on[b] = 0;
    p->p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
    px_order_default(p->order);
    p->on[PX_B_SYN] = 1; p->type[PX_B_SYN] = PX_SYN_RHODES; memcpy(p->p[PX_B_SYN], k, 5);
}
/* the strikes: block, band */
static int sb_blk[512], sb_m[512], nstr;
static void run(const uint8_t k[5], int n)
{
    px_preset_t p; base(&p, k);
    px_engine_init(&e, (float)SR); px_engine_set(&e, &p);
    nstr = 0;
    int seen = 0;
    for (int i = 0; i + 64 <= n; i += 64) {
        px_engine_process(&e, in + i, out + i, 64);
        const px_rh_t *r = &e.syn_rh;
        if (r->strikes > seen) {
            for (int m = 0; m < PX_RH_NB && nstr < 512; m++)
                if (r->vo[m] >= 0 && r->sb[m] == (int16_t)(r->blk - 1)) { sb_blk[nstr] = i + 64; sb_m[nstr] = PX_RH_LO + m; nstr++; }
            seen = r->strikes;
        }
    }
}
static void say_strikes(const char *what)
{
    printf("  %s:", what);
    for (int i = 0; i < nstr; i++) printf(" %.3f %s%d", sb_blk[i] / (double)SR, NM[sb_m[i] % 12], sb_m[i] / 12 - 1);
    printf("\n");
}
static const uint8_t NOON[5] = {50, 50, 50, 50, 0};
/* every strike in [a, b) seconds is one of the pitch classes in pcs (bit c: C .. B); the count and whether the root is there */
static int chord_ok(double a, double b, unsigned pcs, int root, int *count, int *has_root, int *adjacent)
{
    int good = 1, ms[16], k = 0;
    *count = 0; *has_root = 0; *adjacent = 0;
    for (int i = 0; i < nstr; i++) {
        const double t = sb_blk[i] / (double)SR;
        if (t < a || t >= b) continue;
        if (!(pcs >> (sb_m[i] % 12) & 1u)) good = 0;
        if (sb_m[i] % 12 == root) *has_root = 1;
        if (k < 16) ms[k++] = sb_m[i];
        (*count)++;
    }
    for (int i = 0; i < k; i++) for (int j = 0; j < k; j++) if (ms[i] - ms[j] == 1) *adjacent = 1;
    return good;
}
static float *wav(const char *path, int *n)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    static uint8_t b[4 << 20];
    const size_t sz = fread(b, 1, sizeof b, f);
    fclose(f);
    for (size_t p = 12; p + 8 <= sz;) {
        const uint32_t len = b[p + 4] | b[p + 5] << 8 | b[p + 6] << 16 | (uint32_t)b[p + 7] << 24;
        if (!memcmp(b + p, "data", 4)) {
            int c = (int)(len / 2); if (c > NS) c = NS;
            memset(in, 0, sizeof in);
            for (int i = 0; i < c; i++) in[i] = 0.15f * (float)(int16_t)(b[p + 8 + 2 * i] | b[p + 9 + 2 * i] << 8) / 32768.0f;   /* (x 0.15: the pedal's level) */
            *n = c; return in;
        }
        p += 8 + len + (len & 1);
    }
    return NULL;
}
int main(void)
{
    /* 1. one note */
    {
        static const int NOTE[3] = {57, 40, 76};
        for (int j = 0; j < 3; j++) {
            memset(in, 0, sizeof in);
            pluck(in, NS, 0.3, NOTE[j], 0.12f);
            run(NOON, SR * 3);
            const double lat = nstr ? sb_blk[0] / (double)SR - 0.3 : -1.0;
            char w[160]; snprintf(w, sizeof w, "one note, %s%d: one strike on it, %.0f ms after the pick (40 to 70)", NM[NOTE[j] % 12], NOTE[j] / 12 - 1, lat * 1000.0);
            ok(nstr == 1 && sb_m[0] == NOTE[j] && lat >= 0.040 && lat <= 0.070, w);
            if (nstr != 1) say_strikes("struck");
        }
    }
    /* 2. chords, strummed down (a string every 15 ms) */
    {
        static const struct { const char *name; int n, m[6], root; unsigned pcs; } CH[3] = {
            {"C major (C3 E3 G3 C4 E4)", 5, {48, 52, 55, 60, 64}, 0, 1u << 0 | 1u << 4 | 1u << 7},
            {"A minor 7 (A2 E3 G3 C4 E4)", 5, {45, 52, 55, 60, 64}, 9, 1u << 9 | 1u << 0 | 1u << 4 | 1u << 7},
            {"E major (E2 B2 E3 G#3 B3 E4)", 6, {40, 47, 52, 56, 59, 64}, 4, 1u << 4 | 1u << 11 | 1u << 8}};
        for (int c = 0; c < 3; c++) {
            memset(in, 0, sizeof in);
            for (int j = 0; j < CH[c].n; j++) pluck(in, NS, 0.3 + 0.015 * j, CH[c].m[j], 0.07f);
            run(NOON, SR * 3);
            int cnt, root, adj;
            const int good = chord_ok(0.3, 3.0, CH[c].pcs, CH[c].root, &cnt, &root, &adj);
            char w[200]; snprintf(w, sizeof w, "%s: %d notes struck, all the chord's, the root among them, none side by side", CH[c].name, cnt);
            ok(good && root && cnt >= 3 && cnt <= 6 && !adj, w);
            say_strikes("struck");
        }
    }
    /* 3. a chord after a chord: C major, then A minor (A2 E3 A3 C4 E4) 1.2 s on; the G3 and the C3 let go */
    {
        memset(in, 0, sizeof in);
        static const int C1[5] = {48, 52, 55, 60, 64}, C2[5] = {45, 52, 57, 60, 64};
        for (int j = 0; j < 5; j++) pluck(in, NS, 0.3 + 0.015 * j, C1[j], 0.07f);
        for (int i = (int)(1.5 * SR); i < NS; i++) in[i] *= expf(-(float)(i - (int)(1.5 * SR)) / (0.01f * SR));   /* (the strings muted) */
        for (int j = 0; j < 5; j++) pluck(in, NS, 1.5 + 0.015 * j, C2[j], 0.07f);
        run(NOON, SR * 3);
        const px_rh_t *r = &e.syn_rh;
        int g3 = r->vo[55 - PX_RH_LO] >= 0 && e.syn_rhv[r->vo[55 - PX_RH_LO]].on;
        int a2 = 0; for (int i = 0; i < nstr; i++) if (sb_m[i] == 45 || sb_m[i] == 57) a2 = 1;
        ok(!g3 && a2, "a chord after a chord: the first one's G3 let go, the second one's A struck");
        say_strikes("struck");
    }
    /* 4. silence, hum, hiss */
    {
        memset(in, 0, sizeof in);
        run(NOON, SR * 3);
        int quiet = nstr == 0;
        for (int i = 0; i < SR * 3; i++) {
            const double t = (double)i / SR;
            in[i] = (float)(0.006 * sin(2 * M_PI * 50 * t) + 0.003 * sin(2 * M_PI * 150 * t) + 0.002 * sin(2 * M_PI * 250 * t)) + 0.002f * rnd();
        }
        run(NOON, SR * 3);
        ok(quiet && nstr == 0, "silence, then hum (50 Hz, 3rd, 5th) and hiss: nothing struck");
        if (nstr) say_strikes("struck");
    }
    /* 5. the bundled loops */
    {
        static const char *L[3] = {"assets/loops/chords.wav", "assets/loops/arpeggio.wav", "assets/loops/lead.wav"};
        for (int l = 0; l < 3; l++) {
            int n;
            if (!wav(L[l], &n)) { printf("%s: not found (run from the repository)\n", L[l]); failed++; continue; }
            run(NOON, n + SR);
            int finite = 1, most = 0; float pk = 0.0f;
            for (int i = 0; i < n + SR - 64; i++) { if (!isfinite(out[i])) finite = 0; if (fabsf(out[i]) > pk) pk = fabsf(out[i]); }
            for (int i = 0; i < nstr; i++) { int c = 0; for (int j = 0; j < nstr; j++) if (sb_blk[j] == sb_blk[i]) c++; if (c > most) most = c; }
            char w[200]; snprintf(w, sizeof w, "%s: %d strikes, %d at most at a pick, the output finite, its peak %.2f", L[l] + 13, nstr, most, pk);
            ok(nstr >= 4 && most <= 6 && finite && pk < 0.95f, w);
            say_strikes("struck");
        }
        char t[16];
        px_param_text(PX_B_SYN, PX_SYN_RHODES, 0, 50, t);
        char w[80]; snprintf(w, sizeof w, "DECAY's text at noon: \"%s\"", t);
        ok(!strcmp(t, "2.8 S"), w);
    }
    /* 6. the sound: an A3's pitch, its harmonics' fall, the tremolo */
    {
        memset(in, 0, sizeof in);
        pluck(in, NS, 0.3, 57, 0.12f);
        static const uint8_t K0[5] = {50, 50, 0, 0, 0};
        run(K0, SR * 3);
        const int a = (int)(0.6 * SR), b = (int)(1.6 * SR);
        double best = 0, bf = 0;
        for (double f = 215.0; f <= 225.0; f += 0.01) {
            double c = 0, s = 0;
            for (int k = a; k < b; k += 2) { const double w = 2 * M_PI * f * k / SR; c += out[k] * cos(w); s += out[k] * sin(w); }
            if (c * c + s * s > best) { best = c * c + s * s; bf = f; }
        }
        const double cents = 1200.0 * log2(bf / 220.0);
        char w[120]; snprintf(w, sizeof w, "a struck A3 plays %.2f Hz (%+.1f cents)", bf, cents);
        ok(fabs(cents) < 3.0, w);
        /* its 3rd harmonic against its fundamental, 0.1 s and 1.0 s after the strike */
        double r1, r2;
        {
            double h[2][2];
            for (int q = 0; q < 2; q++) {
                const int s0 = (int)((q ? 1.35 : 0.40) * SR), s1 = s0 + SR / 10;
                for (int hh = 0; hh < 2; hh++) {
                    const double f = 220.0 * (hh ? 3 : 1); double c = 0, s = 0;
                    for (int k = s0; k < s1; k++) { const double w2 = 2 * M_PI * f * k / SR; c += out[k] * cos(w2); s += out[k] * sin(w2); }
                    h[q][hh] = sqrt(c * c + s * s);
                }
            }
            r1 = 20 * log10(h[0][1] / h[0][0]); r2 = 20 * log10(h[1][1] / h[1][0]);
        }
        snprintf(w, sizeof w, "its 3rd harmonic against the fundamental: %.1f dB just after the strike, %.1f dB 1 s on", r1, r2);
        ok(r2 < r1 - 6.0, w);
        /* TREMOLO 100: the level's swing over 50 ms windows on the held note, against TREMOLO 0 */
        double sw[2];
        for (int q = 0; q < 2; q++) {
            static uint8_t K[5] = {90, 50, 0, 0, 0};
            K[3] = q ? 100 : 0;
            run(K, SR * 3);
            double lo = 1e9, hi = 0;
            for (int s0 = (int)(0.8 * SR); s0 + SR / 40 <= (int)(1.3 * SR); s0 += SR / 200) {
                double m = 0; for (int k = s0; k < s0 + SR / 40; k++) m += out[k] * out[k];
                m = sqrt(m); if (m < lo) lo = m; if (m > hi) hi = m;
            }
            sw[q] = 20 * log10(hi / lo);
        }
        snprintf(w, sizeof w, "TREMOLO 100 moves the level by %.1f dB, 0 by %.1f dB", sw[1], sw[0]);
        ok(sw[1] > 12.0 && sw[1] < 24.0 && sw[0] < 2.5, w);
    }
    printf(failed ? "%d FAILED\n" : "all RHODES tests passed\n", failed);
    return failed ? 1 : 0;
}
