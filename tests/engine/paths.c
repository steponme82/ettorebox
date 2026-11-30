/* SPDX-License-Identifier: GPL-3.0-only
 * ettorebox beta 56: one parallel section, Helix's path B (engine/px_dsp.c px_engine_path, px_merge; px_dsp.h), the Bluetooth
 * audio image's (-DPX_OWN_FX=1):
 *  1. none, or one whose path B has no block and gain 0: the chain bit for bit as without;
 *  2. a DELAY on path B beside a REVERB on path A: the two sounds added, each as it plays alone (within the limiter's reach);
 *  3. path B's gain 0: path A alone, bit for bit; path A's gain 0: path B alone;
 *  4. the shape changed (split, merge, a block moved to B): a full change; a gain changed: a knob's, which glides (no step);
 *  5. a section across a NAM amp on two cores (PRE, NAM and POST a block apart, as firmware/px_audio.h runs them; path B
 *     carried from PRE to POST): the plain engine's output bit for bit, one block later;
 *  6. never the AMP on path B: the AMP marked for B plays on A.
 *   cc -O2 -DPX_OWN_FX=1 -Iengine tests/engine/paths.c engine/px_dsp.c firmware/px_math.c -lm -o build/paths && build/paths */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"

#define SR 44100.0f
#define FR 128
#define NB 700                                         /* 2 s */
#define N (FR * NB)
static px_engine e;
static float in[N], o_a[N], o_b[N], o_c[N], o_d[N];
static int failed;
static void ok(int c, const char *what) { printf("%-112s %s\n", what, c ? "ok" : "FAIL"); if (!c) failed++; }
static px_path_t none = {0xFFu, 0xFFu, 0u, 1.0f, 1.0f};

static void run(const px_preset_t *p, const px_path_t *pt, float *y)
{
    px_engine_path(pt);
    px_engine_init(&e, SR);
    px_engine_set(&e, p);
    for (int k = 0; k < N; k += 64) px_engine_process(&e, in + k, y + k, 64);
    px_engine_path(&none);
}
/* as firmware/px_audio.h's two cores: PRE on this block, POST on the previous block's network output (one block later) */
static void run_pipe(const px_preset_t *p, const px_path_t *pt, float *y)
{
    static float nb[2][FR];
    px_engine_path(pt);
    px_engine_init(&e, SR);
    px_engine_set(&e, p);
    memset(nb, 0, sizeof nb);
    int cur = 0;
    for (int k = 0; k < N; k += FR) {
        if (k) for (int o = 0; o < FR; o += 64) px_engine_part(&e, nb[cur ^ 1] + o, y + k - FR + o, 64, PX_PART_POST);
        for (int o = 0; o < FR; o += 64) px_engine_part(&e, in + k + o, nb[cur] + o, 64, PX_PART_PRE);
        for (int o = 0; o < FR; o += 64) px_engine_part(&e, nb[cur] + o, nb[cur] + o, 64, PX_PART_NAM);
        cur ^= 1;
    }
    px_engine_path(&none);
}
static float maxdiff(const float *x, const float *y, int a, int b)
{
    float m = 0; for (int k = a; k < b; k++) { const float d = fabsf(x[k] - y[k]); if (d > m) m = d; } return m;
}
static float maxstep(const float *y, int a, int b) { float m = 0; for (int k = a + 1; k < b; k++) { const float d = fabsf(y[k] - y[k - 1]); if (d > m) m = d; } return m; }
static float peak(const float *y) { float m = 0; for (int k = 0; k < N; k++) if (fabsf(y[k]) > m) m = fabsf(y[k]); return m; }
static int col_of(const px_preset_t *p, int b) { for (int i = 0; i < PX_NBLK; i++) if (p->order[i] == b) return i; return -1; }
static void guitar(float level)
{
    const int a = (int)(0.05f * SR), b = a + (int)(0.6f * SR);
    for (int k = 0; k < N; k++) {
        const float t = (float)(k - a) / SR, g = k >= a && k < b ? level * expf(-t * 2.0f) : 0.0f;
        in[k] = g * (sinf(6.2831853f * 110.0f * t) + 0.4f * sinf(6.2831853f * 220.0f * t) + 0.2f * sinf(6.2831853f * 330.0f * t));
    }
}
static void preset(px_preset_t *p, int dly, int rev, int nam)
{
    px_preset_factory(p, 0);
    for (int b = 0; b < PX_NBLK; b++) p->on[b] = 0;
    px_order_default(p->order);
    p->p[PX_B_GATE][PX_PATCH_LEVEL] = 50;
    if (nam) {
        p->on[PX_B_DRIVE] = 1; p->type[PX_B_DRIVE] = PX_DRV_TS9; memset(p->p[PX_B_DRIVE], 50, 5);
        p->on[PX_B_AMP] = 1; p->type[PX_B_AMP] = PX_AMP_NAM; memset(p->p[PX_B_AMP], 50, 5); p->p[PX_B_AMP][0] = 0;
    }
    p->on[PX_B_DELAY] = (uint8_t)dly; p->type[PX_B_DELAY] = PX_DLY_DIGITAL; memset(p->p[PX_B_DELAY], 50, 5);
    p->on[PX_B_REVERB] = (uint8_t)rev; p->type[PX_B_REVERB] = PX_REV_HALL; memset(p->p[PX_B_REVERB], 50, 5);
}

int main(void)
{
    char what[200];
    px_preset_t p;
    guitar(0.1f);

    /* 1. none; a section with path B empty at gain 0 */
    preset(&p, 1, 1, 0);
    run(&p, &none, o_a);
    {
        const int cd = col_of(&p, PX_B_DELAY), cr = col_of(&p, PX_B_REVERB);
        px_path_t dry = {(uint8_t)cd, (uint8_t)(cr + 1), 0u, 1.0f, 0.0f};
        run(&p, &dry, o_b);
        ok(maxdiff(o_a, o_b, 0, N) == 0.0f && peak(o_a) > 1e-3f, "a section with nothing on path B at gain 0: the chain bit for bit as with none");
    }

    /* 2. DELAY on path B beside the REVERB on path A: the two sounds added */
    {
        const int cd = col_of(&p, PX_B_DELAY), cr = col_of(&p, PX_B_REVERB);
        ok(cd + 1 == cr, "(the default order: DELAY right before REVERB)");
        px_path_t par = {(uint8_t)cd, (uint8_t)(cr + 1), (uint16_t)(1u << PX_B_DELAY), 1.0f, 1.0f};
        run(&p, &par, o_b);
        px_preset_t pa; preset(&pa, 0, 1, 0); run(&pa, &none, o_c);   /* (the reverb alone) */
        px_preset_t pb; preset(&pb, 1, 0, 0); run(&pb, &none, o_d);   /* (the delay alone) */
        float m = 0;
        for (int k = 0; k < N; k++) { const float d = fabsf(o_b[k] - (o_c[k] + o_d[k])); if (d > m) m = d; }
        const float ser = maxdiff(o_b, o_a, 0, N);
        snprintf(what, sizeof what, "DELAY on path B, REVERB on path A: the reverb alone plus the delay alone (%.1e off; the chain in series %.1e away)", m, ser);
        ok(m < 2e-5f && ser > 1e-3f, what);

        /* 3. a path's gain 0: the other path alone */
        par.gb = 0.0f; run(&p, &par, o_b);
        ok(maxdiff(o_b, o_c, 0, N) < 2e-6f, "path B's gain 0: the reverb alone (path A)");
        par.gb = 1.0f; par.ga = 0.0f; run(&p, &par, o_b);
        ok(maxdiff(o_b, o_d, 0, N) < 2e-6f, "path A's gain 0: the delay alone (path B)");

        /* 4. the shape a full change; the gains a knob's, which glide */
        px_engine_path(&none); px_engine_init(&e, SR); px_engine_set(&e, &p);
        par.ga = 1.0f; par.gb = 1.0f;
        px_engine_path(&par);
        const int full = px_engine_change(&e, &p) == PX_CH_FULL;
        px_engine_set(&e, &p);
        px_path_t g2 = par; g2.gb = 0.5f; px_engine_path(&g2);
        const int knob = px_engine_change(&e, &p) == PX_CH_KNOBS;
        px_path_t m2 = par; m2.mg = (uint8_t)(cr); px_engine_path(&m2);
        const int full2 = px_engine_change(&e, &p) == PX_CH_FULL;
        px_engine_path(&none);
        const int full3 = px_engine_change(&e, &p) == PX_CH_FULL;
        ok(full && knob && full2 && full3, "a section added, its merge moved or the section gone: a full change; path B's gain: a knob's");
        /* the glide: a held tone through both paths, path B's gain from 1 to 0 in one knob change */
        for (int k = 0; k < N; k++) in[k] = 0.1f * sinf(6.2831853f * 220.0f * (float)k / SR);
        px_preset_t pq; preset(&pq, 0, 0, 0); pq.on[PX_B_EQ] = 1; pq.type[PX_B_EQ] = 0; memset(pq.p[PX_B_EQ], 50, 5);
        const int ce = col_of(&pq, PX_B_EQ);
        px_path_t pe = {(uint8_t)ce, (uint8_t)(ce + 1), (uint16_t)(1u << PX_B_EQ), 1.0f, 1.0f};
        px_engine_path(&pe); px_engine_init(&e, SR); px_engine_set(&e, &pq);
        for (int k = 0; k < N; k += 64) {
            if (k == N / 2) { pe.gb = 0.0f; px_engine_path(&pe); if (px_engine_change(&e, &pq) == PX_CH_KNOBS) px_engine_knobs(&e, &pq); }
            px_engine_process(&e, in + k, o_b + k, 64);
        }
        px_engine_path(&none);
        const float st = maxstep(o_b, N / 2 - 64, N / 2 + 256), st0 = maxstep(o_b, N / 4, N / 4 + 320);
        snprintf(what, sizeof what, "path B's gain 1 -> 0 while a tone plays: it glides (the largest step %.4f, the tone's own %.4f)", st, st0);
        ok(st < st0 * 1.6f, what);
        guitar(0.1f);
    }

    /* 5. across a NAM amp on two cores: DRIVE on path B, the NAM amp on path A, the merge after the amp */
    {
        px_preset_t q; preset(&q, 1, 0, 1);
        const int cdv = col_of(&q, PX_B_DRIVE), ca = col_of(&q, PX_B_AMP);
        px_path_t x = {(uint8_t)cdv, (uint8_t)(ca + 1), (uint16_t)(1u << PX_B_DRIVE), 1.0f, 0.7f};
        run(&q, &x, o_a);
        run_pipe(&q, &x, o_b);
        const float d = maxdiff(o_a, o_b, 0, N - FR);
        px_path_t none2 = none; run(&q, &none2, o_c);
        snprintf(what, sizeof what, "a section across a NAM amp on two cores (path B from PRE to POST): the plain engine's output, one block later (%.1e)", d);
        ok(d == 0.0f && maxdiff(o_a, o_c, 0, N) > 1e-4f, what);

        /* 6. the AMP never on path B */
        px_path_t xa = {(uint8_t)cdv, (uint8_t)(ca + 1), (uint16_t)(1u << PX_B_AMP), 1.0f, 0.0f};
        run(&q, &xa, o_b);
        px_path_t xn = {(uint8_t)cdv, (uint8_t)(ca + 1), 0u, 1.0f, 0.0f};
        run(&q, &xn, o_d);
        ok(maxdiff(o_b, o_d, 0, N) == 0.0f, "the AMP marked for path B plays on path A (never on B)");
    }

    printf(failed ? "paths test FAILED\n" : "paths test passed\n");
    return failed ? 1 : 0;
}
