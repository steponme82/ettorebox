/* SPDX-License-Identifier: GPL-3.0-only
 * ettorebox beta 55: tempo sync on the PC (engine/px_dsp.c px_tempo, px_tempo_block; docs/MANUAL.md "Tempo"), with the pedal's
 * libm:
 *   cc -O2 -DPX_OWN_FX=1 -Iengine tests/engine/tempo.c engine/px_dsp.c firmware/px_math.c -lm -o build/tempo && build/tempo
 * (tests/run_tests.sh builds it as the Bluetooth audio image builds the engine, PX_DLY_SHORT's 780 ms, and with the host's
 * defaults, TIME up to 2 s)
 * Checks, through the engine's own preset path, px_tempo between blocks and px_tempo_block before each, as px_audio.h does:
 *   - up to 100 nothing changes: a preset with a free TIME, FLANGER RATE and LFO WAH RATE plays the same samples with a tempo
 *     handed over and taps every block as without
 *   - the texts: 101 = 1/16 .. 111 = 4 BARS where the setting takes them; ROTARY and DIMENSION, the other settings: 100's
 *   - TIME: 1/8. at 100 BPM is 450 ms, to the fraction of a tick, and the echo comes then; a note longer than TIME's top
 *     plays it whole up to the 1 s top (beta 56; 780 ms before); REVERSE kept within 250..500 ms by halves and doubles
 *   - RATE: FLANGER 1 BAR at 120 BPM 0.5 Hz; OPTO TREMOLO 1/8 at 120 BPM 4 Hz, 1/16 at 200 BPM 6.67 Hz (its 10 Hz top,
 *     halved), its release positive; BIAS TREMOLO 4 BARS at 120 BPM 1 Hz (its bottom, doubled); SLICER 1/16 at 120 BPM a
 *     step every 125 ms (the pattern a bar); LFO WAH 1/4 at 90 BPM 1.5 Hz
 *   - a tempo change: the synced rate and TIME follow, MIX and FDBK stay where they glide
 *   - the beat: a tap finds OPTO TREMOLO's LFO off the beat; it comes to it (loudest on the beat: 3/4 of a cycle) within a
 *     cycle, never going backwards nor faster than twice its own speed; off, it is put on the beat at once
 *   - px_sync_uses: a note value counts where its model takes it (not ROTARY's, nor SLICER's past 1/4) */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"
#if !PX_OWN_FX
#error "tempo sync is the Bluetooth audio image's: build with -DPX_OWN_FX=1"
#endif

#define SR 44100.0f
#define FR 128                                         /* frames a block (firmware/px_audio.h A_FR) */
#define N (690 * FR)                                   /* (about 2 s, whole blocks) */
static px_engine e;
static float in[N], o1[N], o2[N];
static int failed;
static void ok(int c, const char *what) { printf("%-100s %s\n", what, c ? "ok" : "FAIL"); if (!c) failed++; }
static int near(float a, float b, float tol) { return fabsf(a - b) <= tol; }

static void preset(px_preset_t *p)
{
    px_preset_factory(p, 0);
    for (int b = 0; b < PX_NBLK; b++) p->on[b] = 0;
    p->p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
}
static void set(px_preset_t *p, int b, int t, int v)
{
    p->on[b] = 1; p->type[b] = (uint8_t)t; p->p[b][0] = (uint8_t)v;
}
static const char *text(int b, int t, int v)
{
    static char buf[16];
    if (!px_param_text(b, t, 0, v, buf)) strcpy(buf, "-");
    return buf;
}
static float hz_of(float inc) { return inc * SR; }
static void blk(const float *x, float *y)               /* one audio block: the engine runs 64 frames at a time (PX_MAX_BLOCK) */
{
    for (int o = 0; o < FR; o += PX_MAX_BLOCK) px_engine_process(&e, x + o, y + o, PX_MAX_BLOCK);
}
static void start(const px_preset_t *p, float beat_ms)
{
    px_engine_init(&e, SR);
    px_tempo(&e, beat_ms, 0.0f);                       /* (before the preset: its TIME comes in at once) */
    px_engine_set(&e, p);
}
/* plays the input through p; taps: a tempo handed over and px_tempo_block each block (as the firmware), else neither */
static void play(const px_preset_t *p, float *y, int taps)
{
    start(p, 500.0f);
    for (int k = 0; k < N; k += FR) {
        if (taps) { if (k % (FR * 40) == 0) px_tempo(&e, 480.0f + (float)(k % 7), (float)(k % 300)); px_tempo_block(&e, FR); }
        blk(in + k, y + k);
    }
}
static float ph_wrap(float d) { return d - floorf(d + 0.5f); }

int main(void)
{
    px_preset_t p;
    for (int k = 0; k < N; k++) in[k] = 0.3f * sinf(6.2831853f * 220.0f * (float)k / SR) * (k % 22050 < 11025 ? 1.0f : 0.2f);

    /* up to 100: the same samples */
    preset(&p);
    set(&p, PX_B_DELAY, PX_DLY_DIGITAL, 39); p.p[PX_B_DELAY][1] = 40; p.p[PX_B_DELAY][2] = 40;
    set(&p, PX_B_MOD, PX_MOD_FLANGER, 50);
    set(&p, PX_B_SFX, PX_SFX_LFOWAH, 50);
    play(&p, o1, 0); play(&p, o2, 1);
    ok(!memcmp(o1, o2, sizeof o1), "free TIME, FLANGER RATE, LFO WAH RATE: the same samples with a tempo and taps as without");
    p.type[PX_B_SFX] = PX_SFX_SLICER; p.type[PX_B_MOD] = PX_MOD_OPTOTREM; p.type[PX_B_DELAY] = PX_DLY_TAPE;
    play(&p, o1, 0); play(&p, o2, 1);
    ok(!memcmp(o1, o2, sizeof o1), "free TAPE TIME, OPTO TREMOLO RATE, SLICER RATE: the same samples too");

    /* the texts and the tops */
    ok(!strcmp(text(PX_B_DELAY, PX_DLY_DIGITAL, 101), "1/16") && !strcmp(text(PX_B_DELAY, PX_DLY_REVERSE, 105), "1/8.")
       && !strcmp(text(PX_B_DELAY, PX_DLY_DUAL, 108), "1/2"), "TIME: 101 1/16, 105 1/8., 108 1/2");
    ok(!strcmp(text(PX_B_MOD, PX_MOD_FLANGER, 109), "1 BAR") && !strcmp(text(PX_B_MOD, PX_MOD_VIBRATO, 111), "4 BARS")
       && !strcmp(text(PX_B_SFX, PX_SFX_SLICER, 106), "1/4") && !strcmp(text(PX_B_SFX, PX_SFX_LFOWAH, 104), "1/4T"),
       "RATE: 109 1 BAR, 111 4 BARS, SLICER 106 1/4, LFO WAH 104 1/4T");
    ok(!strcmp(text(PX_B_MOD, PX_MOD_ROTARY, 105), "FAST") && !strcmp(text(PX_B_MOD, PX_MOD_DIMENSION, 105), "4")
       && !strcmp(text(PX_B_DELAY, PX_DLY_DIGITAL, 109), text(PX_B_DELAY, PX_DLY_DIGITAL, 100)),
       "ROTARY, DIMENSION and TIME past 1/2: 100's text");
    ok(px_sync_top(PX_B_DELAY, PX_DLY_LOFI, 0) == 108 && px_sync_top(PX_B_MOD, PX_MOD_CHORUS, 0) == 111
       && px_sync_top(PX_B_MOD, PX_MOD_ROTARY, 0) == 100 && px_sync_top(PX_B_MOD, PX_MOD_DIMENSION, 0) == 100
       && px_sync_top(PX_B_SFX, PX_SFX_SLICER, 0) == 106 && px_sync_top(PX_B_SFX, PX_SFX_RING, 0) == 100
       && px_sync_top(PX_B_DELAY, PX_DLY_DIGITAL, 1) == 100 && px_sync_top(PX_B_REVERB, 0, 0) == 100,
       "tops: TIME 108, RATE 111, ROTARY / DIMENSION / RING / FDBK / REVERB 100, SLICER 106");

    /* TIME */
    const float top = PX_DLY_SHORT ? 1000.0f : 2000.0f, tick = SR * 0.5f * 0.001f;   /* (beta 56: 1 s in the image) */   /* (ticks a ms: the line's half rate) */
    preset(&p); set(&p, PX_B_DELAY, PX_DLY_DIGITAL, 105); p.p[PX_B_DELAY][1] = 0; p.p[PX_B_DELAY][2] = 100;
    start(&p, 600.0f);
    ok(near(e.dly_tgt, 450.0f * tick, 0.01f), "1/8. at 100 BPM: 450 ms to the tick (the line glides there from where it was)");
    memset(in, 0, sizeof in); in[4410] = 1.0f;
    for (int k = 0; k < N; k += FR) { px_tempo_block(&e, FR); blk(in + k, o1 + k); }
    int at = 6615; for (int k = 6615; k < 30000; k++) if (fabsf(o1[k]) > fabsf(o1[at])) at = k;
    ok(abs(at - (4410 + 19845)) <= 3, "its echo 450 ms after the click (within 3 samples)");
    p.p[PX_B_DELAY][0] = 106; start(&p, 1000.0f);
    ok(near(e.dly_tgt, (top < 1000.0f ? 500.0f : 1000.0f) * tick, 0.01f),
       PX_DLY_SHORT ? "1/4 at 60 BPM: 1000 ms (TIME's top 1 s)" : "1/4 at 60 BPM: 1000 ms (TIME's top 2 s)");
    p.type[PX_B_DELAY] = PX_DLY_REVERSE;
    const float rv[3][3] = {{103, 500.0f, 250.0f}, {101, 500.0f, 250.0f}, {106, 500.0f, 500.0f}};   /* (beta 56: REVERSE to 500 ms) */
    int rok = 1;
    for (int i = 0; i < 3; i++) { p.p[PX_B_DELAY][0] = (uint8_t)rv[i][0]; start(&p, rv[i][1]); rok &= near(e.dly_tgt, rv[i][2] * tick, 0.01f); }
    ok(rok, "REVERSE at 120 BPM: 1/8 250 ms, 1/16 doubled to 250, 1/4 halved under its top");

    /* RATE */
    preset(&p); set(&p, PX_B_MOD, PX_MOD_FLANGER, 109); start(&p, 500.0f);
    ok(near(hz_of(e.mod_inc), 0.5f, 1e-4f), "FLANGER 1 BAR at 120 BPM: 0.5 Hz");
    p.type[PX_B_MOD] = PX_MOD_OPTOTREM; p.p[PX_B_MOD][0] = 103; start(&p, 500.0f);
    ok(near(hz_of(e.mod_inc), 4.0f, 1e-4f), "OPTO TREMOLO 1/8 at 120 BPM: 4 Hz");
    p.p[PX_B_MOD][0] = 101; start(&p, 300.0f);
    ok(near(hz_of(e.mod_inc), 20.0f / 3.0f, 1e-3f) && e.trem_rel > 0.0f && e.trem_rel < 1.0f,
       "OPTO TREMOLO 1/16 at 200 BPM: 6.67 Hz (13.3 halved under its 10 Hz), its release positive");
    p.type[PX_B_MOD] = PX_MOD_BIASTREM; p.p[PX_B_MOD][0] = 111; start(&p, 500.0f);
    ok(near(hz_of(e.mod_inc), 1.0f, 1e-4f), "BIAS TREMOLO 4 BARS at 120 BPM: 1 Hz (0.125 doubled to its bottom)");
    preset(&p); set(&p, PX_B_SFX, PX_SFX_SLICER, 101); start(&p, 500.0f);
    ok(near(e.sfx_inc * 16.0f * SR, 8.0f, 1e-3f), "SLICER 1/16 at 120 BPM: 8 steps a second, the pattern a bar");
    p.type[PX_B_SFX] = PX_SFX_LFOWAH; p.p[PX_B_SFX][0] = 106; start(&p, 60000.0f / 90.0f);
    ok(near(hz_of(e.sfx_inc), 1.5f, 1e-4f), "LFO WAH 1/4 at 90 BPM: 1.5 Hz");

    /* a tempo change: the synced follow, what glides stays */
    preset(&p); set(&p, PX_B_DELAY, PX_DLY_TAPE, 105); set(&p, PX_B_MOD, PX_MOD_CHORUS, 106);
    start(&p, 500.0f);
    const float mix = e.dly_mix, fb = e.dly_fb;
    e.dly_mix = 0.123f; e.dly_fb = 0.321f;            /* (as if gliding) */
    px_tempo(&e, 400.0f, -1.0f);
    ok(near(e.dly_tgt, 300.0f * tick, 0.01f) && near(hz_of(e.mod_inc), 2.5f, 1e-4f) && e.dly_mix == 0.123f && e.dly_fb == 0.321f,
       "150 BPM: TAPE 1/8. to 300 ms, CHORUS 1/4 to 2.5 Hz; MIX and FDBK left gliding");
    (void)mix; (void)fb;

    /* the beat */
    preset(&p); set(&p, PX_B_MOD, PX_MOD_OPTOTREM, 103); p.p[PX_B_MOD][1] = 80;
    for (int k = 0; k < FR; k++) in[k] = 0.1f * sinf(6.2831853f * 220.0f * (float)k / SR);
    start(&p, 500.0f);
    for (int k = 0; k < 37 * FR; k += FR) blk(in, o1);   /* (no tempo blocks: its LFO wherever) */
    px_tempo(&e, 500.0f, 0.0f);                       /* a tap: the downbeat now */
    const float inc = 4.0f / SR;
    float prev = e.mod_ph, worst = 0.0f, err = 1.0f;
    int back = 0, fast = 0, blocks = 0;
    for (int b = 0; b < 200; b++) {
        px_tempo_block(&e, FR);
        blk(in, o1);
        const float step = ph_wrap(e.mod_ph - prev);
        if (step < -1e-6f) back = 1;
        if (step > 2.0f * inc * FR + 1e-5f) fast = 1;
        if (step > worst) worst = step;
        prev = e.mod_ph;
        err = fabsf(ph_wrap(e.mod_ph - ((float)((b + 1) * FR) * inc + 0.75f)));
        if (err > 0.01f) blocks = b + 1;
    }
    ok(blocks * FR < (int)(SR / 4.0f) && err < 0.001f, "after a tap OPTO TREMOLO's LFO comes on the beat within a cycle (250 ms)");
    ok(!back && !fast, "it never goes backwards, nor faster than twice its own speed");
    p.on[PX_B_MOD] = 0; start(&p, 500.0f);
    for (int k = 0; k < 11 * FR; k += FR) blk(in, o1);
    px_tempo(&e, 500.0f, 0.0f); px_tempo_block(&e, FR);
    ok(near(e.mod_ph, 0.75f, 1e-6f), "off, it is put on the beat at once (loudest: 3/4 of a cycle)");

    /* px_sync_uses */
    preset(&p);
    int u0 = px_sync_uses(&p);
    set(&p, PX_B_MOD, PX_MOD_ROTARY, 105); int u1 = px_sync_uses(&p);
    set(&p, PX_B_SFX, PX_SFX_SLICER, 107); int u2 = px_sync_uses(&p);
    set(&p, PX_B_DELAY, PX_DLY_DIGITAL, 101); p.on[PX_B_DELAY] = 0; int u3 = px_sync_uses(&p);
    ok(!u0 && !u1 && !u2 && u3, "a note value counts where its model takes it (not ROTARY's, nor SLICER's past 1/4; an off block's too)");

    printf(failed ? "tempo: %d FAILED\n" : "tempo: all ok\n", failed);
    return failed != 0;
}
