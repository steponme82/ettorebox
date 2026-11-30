/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the factory NAM models an image leaves out (test build 28: engine/px_nam_factory.h PXN_KEEP), on a PC:
 *   cc -O2 -DPXN_KEEP=0x93u -Iengine tests/engine/nam_keep.c engine/px_dsp.c firmware/px_math.c -lm -o build/nam_keep
 * (the Bluetooth audio image's set: TWIN, AC15, JCM900, MARK IV; built without PXN_KEEP every model is its own)
 * Checks: only the kept models' weights are built in; each of the 12 knob places plays a model, a kept one its own and a left
 * out one the closest kept (the cleans TWIN, the Marshalls and the crunch JCM900, the high gains MARK IV), sample for sample
 * as that model, and shows that model's name; the user slots keep their places.
 * ettorebox beta 56 (-DPXN_KEEP=0u, its Bluetooth image): none built in; the places empty (NO MODEL, the amp dry as on an
 * empty user slot), the user slots where they were, the start-up's timing of the network on made-up weights. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "px_dsp.h"
#include "px_nam.h"
#include "px_nam_factory.h"

#define SR 44100.0f
#define N (44100 / 2)
#define B 64
static px_engine e;
static float in[N];
static int failed;
static void ok(int c, const char *what) { printf("%-96s %s\n", what, c ? "ok" : "FAIL"); if (!c) failed++; }
#if PXN_KEEP == 0u
static uint32_t clk;
static uint32_t fake_ticks(void) { return clk += 1000u; }   /* (a clock for px_nam_check: each reading 1000 ticks later) */
#endif

static void run(int m, float *y)
{
    px_preset_t p;
    px_preset_factory(&p, 0);
    for (int b = 0; b < PX_NBLK; b++) p.on[b] = 0;
    p.p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
    p.on[PX_B_AMP] = 1; p.type[PX_B_AMP] = PX_AMP_NAM;
    p.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(m);
    px_engine_init(&e, SR);
    px_engine_set(&e, &p);
    for (int k = 0; k < N; k += B) px_engine_process(&e, in + k, y + k, N - k < B ? N - k : B);
}

int main(void)
{
    for (int k = 0; k < N; k++) in[k] = 0.25f * sinf(6.2831853f * 110.0f * (float)k / SR) * (k < N / 2 ? 1.0f : 0.3f);
    printf("PXN_KEEP 0x%03X: %u of %d factory models built in, %u bytes of weights\n", (unsigned)PXN_KEEP, (unsigned)PXN_NROWS,
           PX_NAM_NFACT, (unsigned)(PXN_NROWS * PXN_NW * sizeof(float)));
#if PXN_KEEP == 0u
    /* ettorebox beta 56's Bluetooth image: none built in. The 12 places stay (the MODEL knob and saved presets keep their
     * numbers), empty: named NO MODEL, skipped by the lists, the amp dry on one as on an empty user slot; the start-up still
     * times the network's ways of running, on made-up weights */
    static float dry[N], out1[N];
    ok(PXN_NROWS == 0u, "beta 56's Bluetooth image: no factory model's weights built in");
    int empty = 1, same = 1;
    run(PX_NAM_NFACT, dry);                            /* (U1, an empty user slot: the amp dry) */
    for (int m = 0; m < PX_NAM_NFACT; m++) {
        char nm[16];
        if (px_nam_name(m, nm) || strcmp(nm, "NO MODEL")) { empty = 0; printf("  model %d: name %s\n", m, nm); }
        run(m, out1);
        if (memcmp(out1, dry, sizeof dry)) { same = 0; printf("  model %d does not play as an empty slot\n", m); }
    }
    ok(empty, "the 12 factory places are empty: NO MODEL, and px_nam_name says so (the lists skip them)");
    ok(same, "a preset on a factory place plays as on an empty user slot: the amp dry, nothing loaded");
    {
        char nm[16];
        int u = px_nam_name(PX_NAM_NFACT, nm);
        ok(!u && !strcmp(nm, "U1 EMPTY") && px_nam_model(px_nam_knob(PX_NAM_NFACT)) == PX_NAM_NFACT,
           "the user slots keep their places on the knob (U1 after the 12 empty places)");
    }
    {
        int timed = 0;
        px_nam_check(fake_ticks);
        for (int k = 0; k < PXN_MODES; k++) if (px_nam_tuned(k)) timed++;
        ok(timed > 0, "the start-up still times the network's ways of running, with no factory model to load");
    }
#elif PXN_KEEP == 0x93u
    static const char *const WANT[PX_NAM_NFACT] = {"TWIN", "AC15", "TWIN", "TWIN", "JCM900", "JCM900", "JCM900", "MARK IV",
                                                   "JCM900", "MARK IV", "MARK IV", "MARK IV"};
    static const int PLAYS[PX_NAM_NFACT] = {0, 1, 0, 0, 4, 4, 4, 7, 4, 7, 7, 7};
    static float out[PX_NAM_NFACT][N];
    ok(PXN_NROWS == 4u && sizeof PXN_FW == 4u * sizeof PXN_FW[0], "the Bluetooth audio image's set: 4 models' weights built in");
    int names = 1, same = 1, differ = 1;
    for (int m = 0; m < PX_NAM_NFACT; m++) {
        char nm[16];
        if (!px_nam_name(m, nm) || strcmp(nm, WANT[m])) { names = 0; printf("  model %d: name %s, want %s\n", m, nm, WANT[m]); }
        run(m, out[m]);
    }
    for (int m = 0; m < PX_NAM_NFACT; m++) if (memcmp(out[m], out[PLAYS[m]], sizeof out[m])) { same = 0; printf("  model %d differs from %d\n", m, PLAYS[m]); }
    if (!memcmp(out[0], out[4], sizeof out[0]) || !memcmp(out[4], out[7], sizeof out[0]) || !memcmp(out[0], out[1], sizeof out[0])) differ = 0;
    ok(names, "every knob place shows the model that plays (a left-out one: the closest kept)");
    ok(same, "a left-out model plays the closest kept one, sample for sample");
    ok(differ, "the four kept models still sound different from one another");
    {
        char nm[16];
        int u = px_nam_name(PX_NAM_NFACT, nm);
        ok(!u && !strcmp(nm, "U1 EMPTY") && px_nam_model(px_nam_knob(PX_NAM_NFACT)) == PX_NAM_NFACT,
           "the user slots keep their places on the knob (U1 after the 12 factory places)");
    }
#else
    int own = 1;
    for (int m = 0; m < PX_NAM_NFACT; m++) {
        char nm[16];
        px_nam_name(m, nm);
        if (strncmp(nm, PXN_FNAME[m], 11)) own = 0;
    }
    ok(PXN_NROWS == (unsigned)PX_NAM_NFACT && own, "no PXN_KEEP: all 12 models built in, each with its own name");
#endif
#if defined(PX_FACTORY) && !PX_FACTORY
    {   /* ettorebox beta 56, the Bluetooth image (firmware/build.sh PX_FACTORY 0): a slot never saved is USER nn, the first of the
         * player's own NAM places (a full-rig profile there; empty: the guitar dry), a little room, no cabinet (the USB block, off) */
        px_preset_t q; px_preset_factory(&q, 4);
        ok(!strcmp(q.name, "USER 05") && q.on[PX_B_AMP] && q.type[PX_B_AMP] == PX_AMP_NAM && px_nam_model(q.p[PX_B_AMP][0]) == PX_NAM_NFACT &&
           !q.on[PX_B_CAB] && q.on[PX_B_REVERB], "PX_FACTORY 0: USER 05, the first user NAM place, a room, no cabinet");
    }
#endif
#if !PX_AMP_FIT
    {   /* ettorebox beta 57, the Bluetooth image (firmware/build.sh PX_AMP_FIT 0): no fitted amps. Their types hidden (named ""),
         * NAM still type 8, so a preset goes back to beta 56 as it is; an old preset's fitted amp loads as a NAM one on the first
         * user place, its GAIN, BASS, MID and TREBLE kept (px_amp_fix, through px_usb_fix: the store's loads, the editor's) */
        int hidden = 1;
        for (int t = 0; t < PX_AMP_COUNT; t++) if (px_type_name(PX_B_AMP, t)[0]) hidden = 0;
        ok(hidden && !strcmp(px_type_name(PX_B_AMP, PX_AMP_NAM), "NAM") && px_ntypes(PX_B_AMP) == PX_AMP_NTYPES,
           "PX_AMP_FIT 0: the 8 fitted amps hidden (named \"\"), NAM still type 8");
        px_preset_t q; px_preset_factory(&q, 0);
        q.type[PX_B_AMP] = PX_AMP_JCM900; q.on[PX_B_AMP] = 1;
        q.p[PX_B_AMP][0] = 70; q.p[PX_B_AMP][1] = 40; q.p[PX_B_AMP][2] = 55; q.p[PX_B_AMP][3] = 60; q.p[PX_B_AMP][4] = 30;
        px_usb_fix(&q);
        ok(q.type[PX_B_AMP] == PX_AMP_NAM && px_nam_model(q.p[PX_B_AMP][0]) == PX_NAM_NFACT && q.p[PX_B_AMP][1] == 70 &&
           q.p[PX_B_AMP][2] == 40 && q.p[PX_B_AMP][3] == 55 && q.p[PX_B_AMP][4] == 60,
           "PX_AMP_FIT 0: a JCM900 preset loads as NAM on the first user place, GAIN 70, BASS 40, MID 55, TREBLE 60 kept");
        px_preset_t r = q; px_usb_fix(&r);
        ok(!memcmp(&r, &q, sizeof q), "PX_AMP_FIT 0: a NAM amp is left as it is (the fix twice: the same preset)");
        static px_engine en; static float in[64], out[64];
        px_engine_init(&en, 44100.0f); px_engine_set(&en, &q);
        int fin = 1;
        for (int k0 = 0; k0 < 200 * 64; k0 += 64) {
            for (int k = 0; k < 64; k++) in[k] = 0.2f * sinf((float)(k0 + k) * 0.05f);
            px_engine_process(&en, in, out, 64);
            for (int k = 0; k < 64; k++) if (!isfinite(out[k])) fin = 0;
        }
        ok(fin, "PX_AMP_FIT 0: the engine plays it (an empty place: the guitar dry), every sample finite");
    }
#endif
    printf("\n%s\n", failed ? "NAM keep tests FAILED" : "all NAM keep tests passed");
    return failed ? 1 : 0;
}
