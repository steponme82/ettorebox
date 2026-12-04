/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the pedal's screen on the PC: firmware/ui.h + ui_text.h + fonts.h drawn into a 240x240 RGB565
 * frame buffer, exactly as the pedal streams it (window + pixels). Writes PPM screenshots of a script of actions.
 *   cc -O1 -Iengine -Ifirmware -o build/uisim tests/uisim.c engine/px_dsp.c firmware/px_math.c -lm
 *   build/uisim OUTDIR        -> OUTDIR/NN_name.ppm ; also checks that every pixel is drawn on each full page
 * With -DPX_OWN_FX=1 (the Bluetooth audio image's): then SYN PAD's left footswitch and the two effects' pages too.
 * The frame buffer starts (and is re-poisoned before each full page) in magenta: any pixel left magenta after a
 * full redraw is a gap in the page's layout. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"
#if PX_OWN_FX   /* test build 51: what the engine is told (openpocket.c: px_exp_dual, px_exp_place), seen here */
static int uis_dual = -2, uis_dual_n, uis_place = -1, uis_wah = -1;
#define PX_EXP_DUAL(b) (uis_dual = (int)(b), uis_dual_n++)
#define PX_EXP_PLACE(at) (uis_place = (int)(at))
#define PX_WAH_SPOT(v) (uis_wah = (int)(v))              /* (ettorebox beta 64: the engine's px_wah_spot) */
#endif
#define PXM_MS() (ug.now)                                 /* (beta 55: MIDI's clock, the simulated one: ui.h's ug.now) */
#include "../firmware/px_midi.h"
#if PX_OWN_FX
static int a_in_gain_n;                                  /* test build 39: INPUT applied (px_audio.h's, counted here) */
static void a_in_gain_apply(void) { a_in_gain_n++; }
static int a_tails_n;                                    /* test build 40: TAILS to the engine (px_audio.h's, counted here) */
static void a_tails_apply(void) { a_tails_n++; }
static int a_inz_n;
static void a_inz_apply(void) { a_inz_n++; }      /* (test build 46: IN-Z to the input, counted) */
#endif

#include "simlcd.h"
#define POISON 0xF81F

static void fm1_wdt_feed(void) { }
static void fm1_delay_ms(int ms) { (void)ms; }

static px_preset_t PRESET;
static uint32_t cur_preset = 0;
static uint32_t master_vol = 80;
static px_preset_t saved[52];
static int saved_ok[52];
static void st_get(uint32_t k, px_preset_t *p) { if (saved_ok[k]) *p = saved[k]; else px_preset_factory(p, (int)k); }
#if PX_OWN_FX
static char uis_scn[52][PX_SC_N][PX_SCN_LEN];             /* (test build 50: the slots' scene names, as px_store.h keeps them) */
static void px_scn_load(uint32_t slot) { memcpy(px_scn, uis_scn[slot < 52u ? slot : 0u], sizeof px_scn); memcpy(px_scn_saved, px_scn, sizeof px_scn); }
static px_sr_t uis_sr[52];                                /* (beta 56: the slots' scene records, as px_scstore.h keeps them) */
static uint8_t uis_sr_ok[52];
static void px_sr_load(uint32_t slot)
{
    if (slot < 52u && uis_sr_ok[slot]) px_sr = uis_sr[slot];
    else { memset(&px_sr, 0xFF, sizeof px_sr); px_sr.slot = (uint8_t)slot; px_sr.flags = 0; }
    px_sr_loaded();
}
static uint8_t uis_bpm[52];                               /* (beta 55: the slots' tempo, as px_store.h keeps it: 0 none) */
static uint32_t st_tempo(uint32_t k) { return k < 52u && saved_ok[k] ? uis_bpm[k] : 0u; }
static int st_save(uint32_t k, const px_preset_t *p) { saved[k] = *p; saved_ok[k] = 1; memcpy(uis_scn[k], px_scn, sizeof px_scn);
                                                       uis_bpm[k] = (uint8_t)(px_sync_uses(p) ? pxt_bpm() : 0u);
                                                       uis_sr[k] = px_sr; uis_sr[k].slot = (uint8_t)k; uis_sr_ok[k] = 1; return 0; }
#else
static int st_save(uint32_t k, const px_preset_t *p) { saved[k] = *p; saved_ok[k] = 1; return 0; }
#endif
#if PX_OWN_FX
static int st_reset(uint32_t k) { saved_ok[k] = 0; uis_sr_ok[k] = 0; return 0; }
#else
static int st_reset(uint32_t k) { saved_ok[k] = 0; return 0; }
#endif
static int st_saved(uint32_t k) { return saved_ok[k]; }
#if PX_OWN_FX
static void load_preset(uint32_t i) { st_get(i, &PRESET); PX_SC_LOAD(i); }
#else
static void load_preset(uint32_t i) { st_get(i, &PRESET); }
#endif
static int a_level_db(int ch) { return ch ? -84 : -62; }
static uint8_t a_pf[PX_NBLK + 1] = {0, 0, 0, 0, 0, 0, 3, 0, 0, 5, 7, 0, 64};   /* v38: CPU per block (the tuner's footer) */
static uint32_t a_wcut = 2;                            /* v39: wet blocks cut short */
static volatile uint8_t a_tmute;
static int bat_mv = 3920, bat_usb_mv = 0;
static int32_t bat_raw[5] = {612, 1, 0, 3, 91};   /* bat_read's raw values (the tuner page shows them) */
static int bat_pct = -1;                /* (-1: the gauge from bat_mv) */

static void b_num(char *d, uint32_t v) { char t[12]; int n = 0; while (*d) d++; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v); while (n) *d++ = t[--n]; *d = 0; }
static void b_str(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static int midi_saved;
static void midi_persist(void) { midi_saved++; }
static int learn_saved;
static void learn_persist(void) { learn_saved++; }   /* (test build 46: a control learned or cleared, written) */
/* user slots for the list settings (F7): NAM slot 3 and IR slots 2 and 5 hold something, the others are empty */
int px_nam_user(int slot, char *name12, float *level_db, float *w) { (void)w; if (slot != 2) return 0; strcpy(name12, "MY AMP"); if (level_db) *level_db = 0; return 1; }
int px_ir_user(int slot, char *name12, float *h) { (void)h; if (slot != 1 && slot != 4) return 0; strcpy(name12, slot == 1 ? "V30 4X12" : "GREENBACK"); return 1; }
#if PX_OWN_FX                                           /* the Bluetooth audio image's SYN PAD: its catches and fades counted */
static int n_catch, n_fade;
#define PX_PAD_PRESS() (n_catch++)
#define PX_PAD_STOP() (n_fade++)
static int usb_apply_n;                                 /* test build 41: SETTINGS' USB PORT to the port (px_usb.h's, counted) */
static uint32_t usb_note;                               /* and the footswitch's note the host gives PLAY (px_usbhost.h pxu_note) */
#define PX_USB_MODE_APPLY() (usb_apply_n++)
#if PX_OWN_FX && OP_UAUDIO
static volatile uint8_t a_ua;                           /* test build 43: USB audio on (px_audio.h's), and the streams the USB */
static uint32_t ua_stat0;                               /* line shows (px_uaudio.h ed_ua_stat 0: 1 records, 4 plays) */
static uint32_t ed_ua_stat(uint32_t k) { return k ? 0u : ua_stat0; }
#endif
#define PX_UI_NOTE() usb_note
#endif
#include "ui_text.h"
#if PX_OWN_FX
static float uis_pk;                                    /* test build 53: the guitar's peak at the converter, as the test plays */
#define PX_IN_PEAK() uis_pk
#endif
#include "ui.h"

static void shot(const char *dir, const char *name)
{
    static int n;
    char p[512];
    snprintf(p, sizeof p, "%s/%02d_%s.ppm", dir, ++n, name);
    FILE *f = fopen(p, "wb");
    fprintf(f, "P6\n240 240\n255\n");
    for (int i = 0; i < 240 * 240; i++) {
        uint16_t c = fb[i];
        unsigned char rgb[3] = {(unsigned char)(((c >> 11) & 31) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)};
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    int holes = 0;
    for (int i = 0; i < 240 * 240; i++) holes += fb[i] == POISON;
    printf("%-28s %6lu px sent%s", name, px_sent, holes ? "" : "\n");
    if (holes) printf("   %d pixels never drawn (magenta)\n", holes);
    px_sent = 0;
}
static void poison(void) { for (int i = 0; i < 240 * 240; i++) fb[i] = POISON; }
static void status(void) { ui_status("DSP 42%", 0); }
static void full(void) { poison(); uc.screen = -1; ui_invalidate(); ui_render(); status(); }
static void midi_next(void)            /* (PUSH on a SETTINGS row; beta 62: on BASE SWITCHES its page opens, and HOME goes back,
                                        * on the next row: what a player does to pass it) */
{
    midi_push();
#if PX_OWN_FX
    if (ui_mode == M_SWED) ui_action(UB_HOME);
#endif
}


/* ---- the design review's quick wins (F1, F2, F3, F4, F13): text that fits, and the state each screen shows ---- */
static int count_col(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t col)
{
    int n = 0;
    for (uint32_t j = y; j < y + h; j++) for (uint32_t i = x; i < x + w; i++) n += fb[j * 240u + i] == col;
    return n;
}
static void play_again(void) { poison(); uc.screen = -1; ui_invalidate(); ui_render(); }
static int quick_wins(const char *d)
{
    char c[16];
    /* F1: every load text the main loop can build fits the box it is drawn in (it used to cut "BYP 2C 150%" to "BYP 2C 15") */
    for (uint32_t l = 0; l <= 999u; l++)
        for (int m = 0; m < 8; m++) {
            int safe = m & 1, bypass = (m >> 1) & 1, late = (m >> 2) & 1;
            ui_load_text(c, l, safe, bypass, late);
            if (ft_width(&FT_SM, c) > ST_W) { printf("F1: \"%s\" is %u px, the box %u\n", c, ft_width(&FT_SM, c), ST_W); return 1; }
        }
    ui_load_text(c, 150, 0, 1, 0);
    if (strcmp(c, "PEAK 150%")) { printf("F1: a peak of 150%% reads \"%s\"\n", c); return 1; }
    ui_load_text(c, 88, 0, 0, 1);
    if (strcmp(c, "DSP 88%!")) { printf("F11: a late block reads \"%s\"\n", c); return 1; }
    if (ft_width(&FT_SM, "KNOB: SELECT  PUSH: EDIT") > ST_X - 2u) { printf("F1: the longest hint no longer fits beside the load figure\n"); return 1; }
    /* F1: overload is a red banner with an instruction, on PLAY (top bar) and on a block page (footer) */
    load_preset(9); cur_preset = 9; ui_blk = PX_B_AMP; ui_home(); play_again(); ui_status("DSP 42%", UI_ST_NORM);
    if (count_col(0, 0, 240, 3, C_ALERT)) { printf("F1: PLAY shows the banner without an overload\n"); return 1; }
    ui_status("PEAK 150%", UI_ST_BYPASS); ui_render(); shot(d, "play_overload_banner");
    if (count_col(0, 0, 240, S_H, C_ALERT) < 240 * 5 || count_col(0, F_Y + 3u, 240, 15, WHT) == 0) { printf("F1: PLAY overload: no red bar, or no instruction in the footer\n"); return 1; }
    ui_push(); ui_render(); shot(d, "edit_overload_banner");
    if (count_col(0, F_Y, 240, 18, C_ALERT) < 240 * 3 || count_col(0, F_Y + 3u, 240, 15, WHT) == 0) { printf("F1: block page overload: the footer is not red\n"); return 1; }
    ui_status("DSP 42%", UI_ST_NORM); ui_render();
    if (count_col(0, F_Y, 240, 18, C_ALERT)) { printf("F1: the footer stays red after the overload ends\n"); return 1; }
    ui_home(); play_again(); ui_status("DSP 42%", UI_ST_NORM);
    if (count_col(0, 0, 240, S_H, C_ALERT)) { printf("F1: the top bar stays red after the overload ends\n"); return 1; }
    /* F2: LOADING shows amber on the MODEL row being edited (the name greys), and amber in the corner on PLAY (the amp name greys) */
    {
        play_again(); ui_status("DSP 61%", UI_ST_NORM);
#if PX_OWN_FX   /* (ettorebox beta 64: no amp on PLAY, the scene in its place: the corner alone reads LOADING) */
        ui_status("DSP 61%", UI_ST_LOADING); ui_render(); shot(d, "play_loading");
        if (!count_col(ST_X, 3, ST_W, 15, UI_ACC)) { printf("F2: PLAY: the corner must read LOADING in amber\n"); return 1; }
        ui_status("DSP 61%", UI_ST_NORM); ui_render();
#else
        int amp = count_col(94, P_NUM_Y + 4u, 142, 23, BLK_COL[PX_B_AMP]);
        ui_status("DSP 61%", UI_ST_LOADING); ui_render(); shot(d, "play_loading");
        if (!amp || count_col(94, P_NUM_Y + 4u, 142, 23, BLK_COL[PX_B_AMP]) || !count_col(ST_X, 3, ST_W, 15, UI_ACC)) { printf("F2: PLAY: the amp name must grey and the corner read LOADING in amber\n"); return 1; }
        ui_status("DSP 61%", UI_ST_NORM); ui_render();
        if (count_col(94, P_NUM_Y + 4u, 142, 23, BLK_COL[PX_B_AMP]) != amp) { printf("F2: PLAY: the amp name must come back when the model plays\n"); return 1; }
#endif
        ui_push(); poison(); ui_render(); ui_status("DSP 61%", UI_ST_NORM);
        int row = count_col(BAR_X, E_P0 + 5u, 130, 15, UI_ACC);
        ui_status("DSP 61%", UI_ST_LOADING); ui_render(); shot(d, "edit_model_loading");
        if (count_col(BAR_X, E_P0 + 5u, 130, 15, UI_ACC) <= row || count_col(140, E_P0 + 1u, 90, 23, UI_TXT)) { printf("F2: block page: the MODEL row must read LOADING in amber, the name in grey\n"); return 1; }
        if (count_col(ST_X, F_Y + 3u, ST_W, 15, UI_ACC)) { printf("F2: block page: the corner keeps the load figure\n"); return 1; }
        ui_status("DSP 61%", UI_ST_NORM); ui_render();
        if (count_col(BAR_X, E_P0 + 5u, 130, 15, UI_ACC) != row) { printf("F2: block page: the MODEL row must come back\n"); return 1; }
        ui_home(); play_again(); ui_status("DSP 42%", UI_ST_NORM);
    }
    /* F3: a footswitch on a block page goes back to PLAY (on the block it was on); the band carries the preset number */
    ui_blk = PX_B_AMP; ui_mode = M_EDIT; ui_item = 2;
    ui_preset_step(1);
    if (ui_mode != M_CHAIN || ui_item != 0 || ui_blk != PX_B_AMP || cur_preset != 10) { printf("F3: a footswitch on a block page must return to PLAY\n"); return 1; }
    ui_preset_step(-1);
    if (cur_preset != 9) { printf("F3: the footswitch must still change the preset\n"); return 1; }
    ui_enter_block(PX_B_AMP); poison(); uc.screen = -1; ui_invalidate(); ui_render();
    int band = count_col(8, 6, 24, 19, BLK);
    cur_preset = 11; load_preset(11); ui_render(); shot(d, "edit_band_after_midi_change");   /* (a Program Change keeps the page) */
    if (!band || count_col(8, 6, 24, 19, BLK) == band) { printf("F3: the band must show the new preset number after a MIDI change\n"); return 1; }
    ui_home(); cur_preset = 9; load_preset(9);
    /* F4: while EDITED shows, the footer names SAVE (ettorebox beta 64: PLAY's chain has no footer: EDITED at its top row's
     * right; under the chain the LEVEL row only, nothing amber) */
    play_again(); ui_status("DSP 42%", UI_ST_NORM);
#if PX_OWN_FX
    if (count_col(150, PT_ROW, 86, 23, UI_ACC)) { printf("F4: EDITED shows without an edit\n"); return 1; }
    PRESET.p[PX_B_AMP][1] ^= 7u; ui_render(); shot(d, "play_edited_save_hint");
    if (!count_col(150, PT_ROW, 86, 23, UI_ACC)) { printf("F4: an edit, but the preset's row does not read EDITED\n"); return 1; }
    if (count_col(0, GR_Y1, 240, 240u - GR_Y1, UI_ACC) || count_col(0, GR_Y1, 240, LV_Y - GR_Y1, UI_BG) != 240 * (int)(LV_Y - GR_Y1) ||
        count_col(0, LV_Y + 23u, 240, 240u - LV_Y - 23u, UI_BG) != 240 * (int)(240u - LV_Y - 23u) || !count_col(4, LV_Y, 60, 23, UI_DIM) ||
        !count_col(150, LV_Y, 82, 23, UI_TXT)) { printf("F4: PLAY's chain: under it the LEVEL row only, nothing amber\n"); return 1; }
    load_preset(9); ui_render();
    if (count_col(150, PT_ROW, 86, 23, UI_ACC)) { printf("F4: EDITED stays after the edit is gone\n"); return 1; }
#else
    if (count_col(0, F_Y + 3u, 240, 15, UI_ACC)) { printf("F4: SAVE is named without an edit\n"); return 1; }
    PRESET.p[PX_B_AMP][1] ^= 7u; ui_render(); shot(d, "play_edited_save_hint");
    if (!count_col(0, F_Y + 3u, 240, 15, UI_ACC)) { printf("F4: EDITED shows, but the footer does not name SAVE\n"); return 1; }
    load_preset(9); ui_render();
    if (count_col(0, F_Y + 3u, 240, 15, UI_ACC)) { printf("F4: the SAVE hint stays after the edit is gone\n"); return 1; }
#endif
    /* F13: the label of an off tile reads (contrast of at least 2.5 against the tile; the old one was 1.5 to 3.2) */
    for (int b = 0; b < PX_NBLK; b++) {
        uint16_t fg = ft_mix(BLK_COL[b], C_OFF, 11);
        if (fg == C_OFF || fg == BLK_COL[b]) { printf("F13: block %d: an off label must differ from its tile and from an on tile\n", b); return 1; }
    }
    return 0;
}

/* ---- the full overhaul (v42): the design review's F4 to F17, through ui.h's own controls (ui_buttons, ui_turn, ui_action) ---- */
static uint32_t T = 100000u;                            /* the simulated clock (ms); ui_buttons runs every 5 ms as the main loop */
static void hold(uint32_t mask, uint32_t ms) { for (uint32_t t = 0; t < ms; t += 5u) { ui_buttons(T, mask); T += 5u; } }
static void tap(int b) { hold(1u << b, 40); hold(0, 5); }
#define CHECK(c, m) do { if (!(c)) { printf("%s\n", m); return 1; } } while (0)
/* the diagnostics as pictures (v42): each figure beside its graphic, colours by state, two pages turned by the knob */
static int px_at(uint32_t x, uint32_t y, uint16_t c) { return fb[y * 240u + x] == c; }
static int diagnostics(const char *d)
{
    char b[48];
    ui_dg.load = 61; ui_dg.peak = 70; ui_dg.cores = 2; ui_dg.split = 1; ui_dg.guard = 93; ui_dg.cl[0] = 52; ui_dg.cl[1] = 56;
    ui_dg.late = 0; ui_dg.bypass = 0;
    diag_draw(); shot(d, "diagnostics");
    CHECK(dg_page == 0 && count_col(10, 60, 220, 6, GRN) && !count_col(10, 60, 220, 6, UI_ACC), "diag: a load of 61 % is a green bar");
    CHECK(px_at(10 + dg_w(93, 100, 220) - 1, 58, WHT) && px_at(10 + dg_w(93, 100, 220) - 1, 67, WHT), "diag: the guard's tick at 93 %");
    CHECK(count_col(88, 93, 144, 6, GRN) && count_col(88, 109, 144, 6, GRN), "diag: a bar for each core");
    {
        uint8_t top[DG_BLK];
        int n = dg_top(top, DG_BLK);
        CHECK(n == 4 && top[0] == PX_NBLK && top[1] == PX_B_REVERB && top[2] == PX_B_DELAY && top[3] == PX_B_CAB, "diag: CPU per block, costliest first");
        CHECK(count_col(52, 165, 148, 5, UI_ACC) && !count_col(52, 180, 148, 5, UI_ACC), "diag: the heaviest block highlighted, the others not");
    }
    CHECK(count_col(2, 122, 76, 18, GRN) && !count_col(2, 122, 76, 18, RED), "diag: no late block: a green chip");
    ui_dg.load = 86; diag_draw();
    CHECK(count_col(10, 60, 220, 6, UI_ACC) && !count_col(10, 60, 220, 6, GRN), "diag: above 80 % the load turns amber");
    ui_dg.late = 1; bat_raw[2] = 3; diag_draw(); shot(d, "diagnostics_late");
    CHECK(count_col(10, 60, 220, 6, RED) && count_col(2, 122, 76, 18, RED), "diag: a late block: the load and its chip in red");
    ui_dg.late = 0; bat_raw[2] = 0; ui_dg.load = 61; ui_dg.split = 0; diag_draw();
    CHECK(!count_col(88, 93, 144, 6, GRN), "diag: no layer split: no core bars (CPU0 --)");
    ui_dg.split = 1;
    /* every figure fits its box at its widest */
    dg_pct(b, "DSP ", 999); CHECK(ft_width(&FT_MD, b) <= 120u, "diag: DSP 999% fits");
    dg_pct(b, "PEAK ", 999); CHECK(ft_width(&FT_SM, b) <= 104u, "diag: PEAK 999% fits");
    CHECK(ft_width(&FT_SM, "CPU1 100%") <= 78u && ft_width(&FT_SM, "LATE 9999") <= 70u && ft_width(&FT_SM, "CLIP 9999") <= 70u
          && ft_width(&FT_SM, "BYPASS OFF") <= 76u && ft_width(&FT_SM, "PK 999%") <= 64u && ft_width(&FT_SM, "CORES 2C") <= 80u
          && ft_width(&FT_SM, "GUARD 93%") <= 80u, "diag: the chips and core figures fit");
    CHECK(ft_width(&FT_SM, "SOFT CLIP: 99999 BLOCKS") <= 204u && ft_width(&FT_SM, "RAW  C9 4095  CH 1") <= DG_W
          && ft_width(&FT_SM, "R -199 DB") <= 74u && ft_width(&FT_SM, "CUT 9999") <= 84u, "diag: page 2's figures fit");
    /* the knob turns the page; both pages are drawn whole */
    poison(); ui_turn(1, 0); CHECK(dg_page == 1, "diag: the knob turns to page 2");
    diag_draw(); shot(d, "diagnostics_2");
    CHECK(count_col(82, 58, 150, 8, GRN) && count_col(82, 58, 150, 8, ui_dark(RED)), "diag: an input meter, green, with its clip zone");
    CHECK(!px_at(DG_X, 112, RED), "diag: no recent soft clip: the marker is dark");
    bat_raw[3]++; diag_draw(); CHECK(px_at(DG_X + 2, 114, RED), "diag: a new soft clip lights the marker");
    for (int i = 0; i < 25; i++) diag_draw();
    CHECK(!px_at(DG_X + 2, 114, RED), "diag: the marker goes dark again");
    CHECK(count_col(DG_X + 3, 159, 40, 16, GRN), "diag: the battery's cell is filled");
    poison(); ui_turn(-1, 0); diag_draw(); shot(d, "diagnostics_1_again");
    CHECK(dg_page == 0, "diag: and back to page 1");
    return 0;
}
static int overhaul(const char *d)
{
    char c[16];
    load_preset(9); cur_preset = 9; ui_blk = PX_B_AMP; ui_mode = M_CHAIN; ui_item = 0; full();
    /* F6: a click of PUSH on PLAY opens the block at its release, no wait; a 2nd one within 350 ms makes it MOVE */
    hold(1u << UB_PUSH, 60); CHECK(ui_mode == M_CHAIN, "F6: PUSH acts at its release");
    hold(0, 5); CHECK(ui_mode == M_BLOCK && ui_blk == PX_B_AMP, "F6: one click opens the block at once");
    hold(1u << UB_PUSH, 60); hold(0, 5); CHECK(ui_mode == M_MOVE && ui_blk == PX_B_AMP, "F6: a 2nd click within 350 ms: MOVE");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "MOVE: HOME puts the block back");
    tap(UB_PUSH); hold(0, 400); tap(UB_PUSH); CHECK(ui_mode == M_EDIT, "F6: a 2nd click after 350 ms edits the model, as on any block page");
    tap(UB_HOME);
    tap(UB_PUSH); ui_turn(1, 0); ui_turn(-1, 0); tap(UB_PUSH); CHECK(ui_mode == M_EDIT, "F6: the knob between the clicks: no MOVE");
    tap(UB_HOME);
    hold(1u << UB_PUSH, 850); CHECK(ui_mode == M_SAVE, "hold PUSH: SAVE");
    hold(0, 5); CHECK(ui_mode == M_SAVE, "the release of that hold stays on SAVE");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "HOME leaves SAVE");
    hold(1u << UB_FX, 850); hold(0, 5); CHECK(ui_mode == M_MIDI, "hold FX: MIDI");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "HOME leaves MIDI");
    /* F5: both footswitches: the first acts at once, the other within 150 ms takes that step back and opens the tuner (ettorebox
     * beta 54: held 0.7 s; let go sooner, the footswitches' next mode, feet_modes) */
    hold(1u << UB_FSUP, 60); CHECK(cur_preset == 10, "F5: the first footswitch acts at its press");
    poison();
    hold(1u << UB_FSUP | 1u << UB_FSDN, 750);
    CHECK(ui_mode == M_TUNER && cur_preset == 9 && a_tmute, "F5: both footswitches: the step back, the tuner, muted");
    tuner_draw(108.0f); shot(d, "tuner_flat");
    CHECK(count_col(10, 76, 46, 23, UI_ACC) && !count_col(184, 76, 46, 23, UI_ACC), "F12: flat: an arrow on the left, toward in tune");
    CHECK(count_col(0, 30, 240, 30, UI_BG) == 240 * 30 && count_col(0, 206, 240, 16, UI_BG) == 240 * 16, "F12: no diagnostics on the tuner page");
    tuner_draw(112.5f); CHECK(!count_col(10, 76, 46, 23, UI_ACC) && count_col(184, 76, 46, 23, UI_ACC), "F12: sharp: the arrow on the right");
    tuner_draw(110.0f); CHECK(!count_col(10, 76, 46, 23, UI_ACC) && !count_col(184, 76, 46, 23, UI_ACC), "F12: in tune: no arrow");
    hold(0, 300);
    hold(1u << UB_FSDN, 40); hold(1u << UB_FSDN | 1u << UB_FSUP, 40); hold(0, 300);
    CHECK(ui_mode == M_CHAIN && cur_preset == 9 && !a_tmute, "F5: both footswitches leave the tuner, the preset as it was");
    tap(UB_FSUP); hold(0, 200); tap(UB_FSDN); hold(0, 200);
    CHECK(ui_mode == M_CHAIN && cur_preset == 9, "F5: footswitches 200 ms apart are two presses");
    tap(UB_FSUP); tap(UB_FSDN); hold(0, 200);
    CHECK(ui_mode == M_CHAIN && cur_preset == 9, "F5: one footswitch released before the other goes down: two presses");
    /* F12: hold HOME: the tuner; held on: the diagnostics (the photo the release notes ask for), with the sound on */
    hold(1u << UB_HOME, 750); CHECK(ui_mode == M_TUNER, "hold HOME 0.7 s: the tuner");
    poison();
    hold(1u << UB_HOME, 700); CHECK(ui_mode == M_DIAG && !a_tmute, "F12: HOME held on: the diagnostics, the sound on");
    hold(0, 5); CHECK(ui_mode == M_DIAG, "the release leaves the diagnostics open");
    if (diagnostics(d)) return 1;
    tap(UB_FX); CHECK(ui_mode == M_CHAIN, "any control leaves the diagnostics");
    full();
    /* F11: the load figure in plain words, amber when high, red when a block ran late */
    CHECK(ui_load_kind(85, 0, 0, 0, 0) == UI_ST_HIGH && ui_load_kind(80, 0, 0, 0, 0) == UI_ST_NORM && ui_load_kind(85, 1, 0, 0, 0) == UI_ST_NORM
          && ui_load_kind(85, 0, 0, 1, 0) == UI_ST_LATE && ui_load_kind(85, 0, 1, 1, 0) == UI_ST_BYPASS && ui_load_kind(5, 0, 1, 1, 1) == UI_ST_LOADING,
          "F11: the load's kind");
    ui_load_text(c, 42, 0, 0, 0); CHECK(!strcmp(c, "DSP 42%"), "F11: the load reads DSP 42%");
    ui_status("DSP 85%", UI_ST_HIGH); ui_render(); shot(d, "play_dsp_high");
    CHECK(count_col(ST_X, 3, ST_W, 15, UI_ACC) && !count_col(ST_X, 3, ST_W, 15, RED), "F11: a high load in amber");
    ui_status("DSP 91%!", UI_ST_LATE); ui_render(); CHECK(count_col(ST_X, 3, ST_W, 15, RED), "F11: a late block in red");
    ui_status("DSP 42%", UI_ST_NORM); ui_render();
    /* F8: HOME on PLAY: the preset list; the knob browses without loading, PUSH loads, HOME goes back */
    poison(); tap(UB_HOME); CHECK(ui_mode == M_LIST, "F8: HOME on PLAY: the preset list"); ui_render(); shot(d, "preset_list");
    for (int i = 0; i < 3; i++) ui_turn(1, 0);
    ui_render(); shot(d, "preset_list_browsed");
    CHECK(cur_preset == 9 && ls_at == 12, "F8: the knob browses without loading");
    tap(UB_PUSH); CHECK(cur_preset == 12 && ui_mode == M_CHAIN, "F8: PUSH loads the preset shown and returns to PLAY");
    tap(UB_HOME); ui_turn(-1, 0); tap(UB_HOME); CHECK(ui_mode == M_CHAIN && cur_preset == 12, "F8: HOME leaves the list without loading");
    tap(UB_HOME); tap(UB_FSUP); CHECK(ui_mode == M_CHAIN && cur_preset == 13, "F8: a footswitch on the list steps and shows PLAY");
    tap(UB_HOME); tap(UB_AMP); CHECK(ui_mode == M_BLOCK && ui_blk == PX_B_AMP && PRESET.on[PX_B_AMP], "F8: a block button on the list opens it, without switching it");
    ui_home(); full();
    /* F4: one unsaved edit survives a preset change and comes back with its slot */
    load_preset(9); cur_preset = 9; full();
    PRESET.p[PX_B_AMP][1] ^= 7u;
    uint8_t ed = PRESET.p[PX_B_AMP][1];
    ui_preset_step(1); CHECK(cur_preset == 10 && !ui_dirty(), "F4: the next preset plays as saved");
    ui_preset_step(-1); ui_render(); shot(d, "play_edit_kept");
    CHECK(ui_dirty() && PRESET.p[PX_B_AMP][1] == ed, "F4: back on the edited preset: the edit is back, EDITED");
    ui_preset_step(1); ui_preset_step(1); ui_preset_step(-1); ui_preset_step(-1);
    CHECK(ui_dirty() && PRESET.p[PX_B_AMP][1] == ed, "F4: the edit waits while other presets play");
    ui_preset_step(1); PRESET.p[PX_B_AMP][2] ^= 3u; ui_preset_step(-1);
    CHECK(!ui_dirty(), "F4: an edit elsewhere takes the place of the first");
    ui_preset_step(1); CHECK(ui_dirty(), "F4: that edit is kept in turn");
    load_preset(10); PRESET.p[PX_B_AMP][1] ^= 5u; { px_preset_t q = PRESET; ui_preset_step(1); st_save(10, &q); st_gen++; } ui_preset_step(-1);
    CHECK(!ui_dirty() && st_saved(10), "F4: a slot saved over meanwhile: the kept edit is dropped");
    st_reset(10); st_gen++; load_preset(9); cur_preset = 9;
    /* F7: a list setting steps one filled item a detent, fast or not, skips empty slots, stops at the last; it shows its place */
    PRESET.type[PX_B_AMP] = PX_AMP_NAM; PRESET.on[PX_B_AMP] = 1; PRESET.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(0);
    ui_blk = PX_B_AMP; ui_mode = M_EDIT; ui_item = 2; full();
    for (int i = 1; i < PX_NAM_NFACT; i++) { ui_turn(1, i & 1); CHECK(px_nam_model(PRESET.p[PX_B_AMP][0]) == i, "F7: one model a detent, fast or not"); }
    ui_turn(1, 0); CHECK(px_nam_model(PRESET.p[PX_B_AMP][0]) == PX_NAM_NFACT + 2, "F7: the empty user slots are skipped");
    ui_turn(1, 0); CHECK(px_nam_model(PRESET.p[PX_B_AMP][0]) == PX_NAM_NFACT + 2, "F7: it stops at the last filled one");
    ui_render(); shot(d, "edit_nam_model_list");
    { int n, at = ui_list_place(PX_B_AMP, PX_NAM_N, PX_NAM_NFACT + 2, &n); CHECK(n == 13 && at == 13, "F7: its place: 13 of 13"); }
    for (int i = 0; i < 40; i++) ui_turn(-1, 1);
    CHECK(px_nam_model(PRESET.p[PX_B_AMP][0]) == 0, "F7: back to the first model, and no further");
#if !PX_OWN_FX   /* (ettorebox beta 56: no IR in the Bluetooth image: the USB block in its place, tested in quick_wins' usb_block) */
    PRESET.type[PX_B_CAB] = PX_CAB_IR; PRESET.on[PX_B_CAB] = 1; PRESET.p[PX_B_CAB][0] = (uint8_t)px_ir_knob(1); PRESET.p[PX_B_CAB][1] = 30; PRESET.p[PX_B_CAB][2] = 0;
    ui_blk = PX_B_CAB; ui_mode = M_EDIT; ui_item = 2; full(); shot(d, "edit_user_ir_list");
    ui_turn(1, 0); CHECK(px_ir_slot(PRESET.p[PX_B_CAB][0]) == 4, "F7: USER IR: the next filled slot");
    ui_turn(1, 0); CHECK(px_ir_slot(PRESET.p[PX_B_CAB][0]) == 4, "F7: USER IR: stops at the last filled slot");
#else
    {   /* ettorebox beta 56: the CAB's place is the USB block: its models and settings by name, its levels in dB */
        char t[16];
        CHECK(!strcmp(px_block_label(PX_B_CAB), "USB") && px_ntypes(PX_B_CAB) == PX_USB_COUNT && !strcmp(px_type_name(PX_B_CAB, PX_USB_LOOP), "USB LOOP") &&
              px_nparams(PX_B_CAB, PX_USB_LOOP) == 3 && px_nparams(PX_B_CAB, PX_USB_SEND) == 1 && !strcmp(px_param_name(PX_B_CAB, PX_USB_LOOP, 2), "MIX"),
              "USB block: LOOP (SEND, RETURN, MIX), SEND and RETURN (LEVEL)");
        CHECK(px_param_text(PX_B_CAB, PX_USB_LOOP, 0, 80, t) && !strcmp(t, "0 DB"), "USB block: 80 is 0 DB");
        CHECK(px_param_text(PX_B_CAB, PX_USB_LOOP, 0, 71, t) && !strcmp(t, "-4.5 DB"), "USB block: half a dB a step");
        CHECK(px_param_text(PX_B_CAB, PX_USB_SEND, 0, 0, t) && !strcmp(t, "OFF"), "USB block: 0 is OFF");
        CHECK(px_param_text(PX_B_CAB, PX_USB_LOOP, 2, 35, t) && !strcmp(t, "35%"), "USB block: MIX in %");
        px_preset_t q; px_preset_factory(&q, 3);
        CHECK(!q.on[PX_B_CAB] && q.type[PX_B_CAB] == PX_USB_LOOP && q.p[PX_B_CAB][4] == PX_USB_MARK, "USB block: off in a preset made here");
        q.on[PX_B_CAB] = 1; q.type[PX_B_CAB] = 4; q.p[PX_B_CAB][4] = 0;   /* (a 4x12 V30 saved before 56) */
        px_usb_fix(&q);
        CHECK(!q.on[PX_B_CAB] && q.type[PX_B_CAB] == PX_USB_LOOP && q.p[PX_B_CAB][0] == 80 && q.p[PX_B_CAB][2] == 100,
              "USB block: a cabinet saved before 56 comes back as the block, off");
        PRESET.type[PX_B_CAB] = PX_USB_LOOP; PRESET.on[PX_B_CAB] = 1; PRESET.p[PX_B_CAB][4] = PX_USB_MARK;
        ui_blk = PX_B_CAB; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "usb_block_page");
        PRESET.on[PX_B_CAB] = 0;
    }
#endif
    {   /* F17: the cut frequencies with their unit */
        char b[16];
        strcpy(b, "89"); ui_hz_text(b, 0); CHECK(!strcmp(b, "89 HZ"), "F17: Hz");
        strcpy(b, "6325"); ui_hz_text(b, 0); CHECK(!strcmp(b, "6.3 KHZ"), "F17: kHz");
        strcpy(b, "20000"); ui_hz_text(b, 1); CHECK(!strcmp(b, "OFF"), "F17: HIGH CUT at 0 is off");
#if !PX_OWN_FX   /* (the IR's cuts: no IR in the Bluetooth image, beta 56) */
        for (int v = 0; v <= 100; v++)
            for (int k = 1; k <= 2; k++) {
                px_param_text(PX_B_CAB, PX_CAB_IR, k, v, b); ui_hz_text(b, k == 2 && v == 0);
                CHECK(ft_width(&FT_MD, b) <= 90u, "F17: a cut frequency does not fit its box");
            }
#endif
    }
    /* F14: on PLAY, the line under the tiles names a NAM amp's model and a user IR (ettorebox beta 64: no such line, the AMP's
     * page names it: the model changed, the chain's place and the place under it stay as they were) */
    ui_home(); ui_blk = PX_B_AMP; full();
#if PX_OWN_FX
    {
        const int m0 = count_col(0, GR_Y0, 240, 240u - GR_Y0, UI_BG);
        PRESET.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(5); ui_render(); shot(d, "play_info_nam_model");
        CHECK(count_col(0, GR_Y0, 240, 240u - GR_Y0, UI_BG) == m0, "F14: PLAY's chain shows no model");
    }
#else
    int m0 = count_col(62, P_INFO_Y, 132, 23, UI_TXT);
    PRESET.p[PX_B_AMP][0] = (uint8_t)px_nam_knob(5); ui_render(); shot(d, "play_info_nam_model");
    CHECK(count_col(62, P_INFO_Y, 132, 23, UI_TXT) != m0, "F14: the line under the tiles follows the NAM model");
#endif
    /* F9: the block page's selection goes in the order drawn: ON at the top, MODEL, the settings */
    ui_blk = PX_B_AMP; ui_mode = M_BLOCK; ui_item = 0;
    ui_turn(-1, 0); CHECK(ui_item == 1u, "F9: back from MODEL: ON");
    ui_turn(1, 0); CHECK(ui_item == 0u, "F9: on from ON: MODEL");
    ui_turn(1, 0); CHECK(ui_item == 2u, "F9: on from MODEL: the first setting");
    ui_item = 1; ui_turn(-1, 0); CHECK((int)ui_item == ui_nitems() - 1, "F9: back from ON: the last setting");
    ui_turn(1, 0); CHECK(ui_item == 1u, "F9: on from the last setting: ON");
    /* F10: FX steps through its blocks in the preset's chain order, as the tiles read */
    load_preset(9); cur_preset = 9; ui_home();
    for (int i = 0, last = -1; i < 7; i++) {
        tap(UB_FX);
        int pos = ui_pos_of(ui_blk);
        CHECK(ui_mode == M_BLOCK && ui_is_fx(ui_blk) && pos > last, "F10: FX goes on along the chain");
        last = pos;
    }
    tap(UB_FX); CHECK(ui_blk == PRESET.order[0] || ui_pos_of(ui_blk) < 3, "F10: after the last, FX starts again from the first");
    /* F17: SYN's page is SYNTH; a block of one model shows no arrows */
    CHECK(!strcmp(ui_block_name(PX_B_SYN), "SYNTH"), "F17: SYN's page is SYNTH");
    ui_blk = PX_B_GATE; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_gate_no_arrows");
    CHECK(px_ntypes(PX_B_GATE) == 1 && !count_col(8, E_TYPE_Y, 20, 23, UI_ACC), "F17: NOISE GATE: no arrows");
    /* F15, F16: SAVE says a copy keeps its name; RESTORE FACTORY says RESTORE and does nothing on a factory sound */
    ui_home(); load_preset(9); cur_preset = 9; full();
    poison(); save_open(); save_knob(1); save_draw(); shot(d, "save_copy_keeps_name");
    CHECK(count_col(0, 186, 240, 15, UI_DIM), "F15: SAVE to another slot says the name stays");
    while (sv_dest != SV_FACTORY) save_knob(-1);
    save_draw(); shot(d, "save_restore_nothing");
    CHECK(sv_dest == SV_FACTORY && !st_saved(9), "F16: RESTORE FACTORY");
    tap(UB_PUSH); CHECK(ui_mode == M_SAVE && !st_saved(9), "F16: PUSH does nothing when there is nothing to restore");
    tap(UB_HOME); CHECK(ui_mode == M_CHAIN, "HOME leaves SAVE");
    full();
    return 0;
}

#if PX_OWN_FX
/* ---- the Bluetooth audio image's own effects (PX_OWN_FX): SYN PAD's left footswitch against v42's controls (ui_buttons
 * as the main loop runs it, every 5 ms), and the two effects' pages. Ettorebox beta 62: the footswitches step the presets with
 * the pad's catch on the left in SCENES with SCENE FOOTSW on PRESETS (as PRESETS did up to beta 61), and in STOMP; PRESETS
 * steps the presets and nothing else ---- */
static void pad_start(int on)
{
    px_live = 2; px_sc_feet = 1;
    cur_preset = 9; load_preset(9); ui_kept_slot = ~0u; ui_mode = M_CHAIN; ui_item = 0; ui_blk = PX_B_AMP; a_tmute = 0;
    PRESET.type[PX_B_SYN] = PX_SYN_PAD; PRESET.on[PX_B_SYN] = (uint8_t)on;
    n_catch = n_fade = 0; hold(0, 400);
}
static int pad_gestures(const char *d)
{
    const uint32_t FSL = UB_FSDN, FSR = UB_FSUP;
    px_preset_t was;
    pad_start(0); tap(FSL); CHECK(cur_preset == 8 && n_catch == 0, "PAD off: the left footswitch steps back, as on v42");
    pad_start(0); hold(1u << FSL, 40); hold(1u << FSL | 1u << FSR, 750); hold(0, 300);
    CHECK(ui_mode == M_TUNER && cur_preset == 9 && a_tmute, "PAD off: left then right within 150 ms: the tuner, the preset as it was");
    tuner_close();
    pad_start(0); hold(1u << FSR, 40); hold(1u << FSR | 1u << FSL, 750); hold(0, 300);
    CHECK(ui_mode == M_TUNER && cur_preset == 9, "PAD off: right then left: the tuner, the preset as it was");
    tuner_close();
    pad_start(1); was = PRESET; tap(FSL);
    CHECK(n_catch == 1 && n_fade == 0 && cur_preset == 9 && !memcmp(&was, &PRESET, sizeof was) && ui_mode == M_CHAIN,
          "PAD on: the left footswitch catches the chord; preset, sound and page unchanged");
    pad_start(1); ui_mode = M_BLOCK; ui_blk = PX_B_SYN; ui_item = 2; tap(FSL);
    CHECK(n_catch == 1 && ui_mode == M_BLOCK && ui_blk == PX_B_SYN && ui_item == 2, "PAD on, on the SYN page: a catch leaves the page as it is");
    pad_start(1); tap(FSR); CHECK(cur_preset == 10 && n_catch == 0, "PAD on: the right footswitch still steps on");
    pad_start(1); hold(1u << FSL, 40); hold(1u << FSL | 1u << FSR, 750); hold(0, 300);
    CHECK(ui_mode == M_TUNER && a_tmute && cur_preset == 9 && n_catch == 1 && n_fade == 1,
          "PAD on: left then right within 150 ms: the tuner, the pad let go, the preset as it was");
    hold(1u << FSL, 40); hold(0, 300);
    CHECK(ui_mode == M_CHAIN && n_catch == 1 && !a_tmute, "PAD on: in the tuner the left footswitch only leaves it (no catch)");
    pad_start(1); hold(1u << FSR, 40); hold(1u << FSR | 1u << FSL, 750); hold(0, 300);
    CHECK(ui_mode == M_TUNER && cur_preset == 9 && n_catch == 0 && n_fade == 0, "PAD on: right then left: the step back and the tuner, no catch");
    tap(FSR); hold(0, 300);
    pad_start(1); hold(1u << FSL, 750); hold(0, 50);
    CHECK(n_catch == 1 && n_fade == 1 && cur_preset == 9 && ui_mode == M_CHAIN, "PAD on: the left held 0.7 s: caught, then faded; once");
    pad_start(1); hold(1u << FSL, 400); hold(0, 600);
    CHECK(n_catch == 1 && n_fade == 0, "PAD on: held 0.4 s: no fade");
    pad_start(1); hold(1u << FSL, 300); hold(1u << FSL | 1u << FSR, 600); hold(0, 300);
    CHECK(n_catch == 1 && n_fade == 0 && cur_preset == 10 && ui_mode == M_CHAIN,
          "PAD on: right pressed 0.3 s into a left hold: a step on, and the hold no longer fades");
    pad_start(1); hold(1u << UB_PUSH, 850); hold(0, 5); tap(FSL);
    CHECK(ui_mode == M_SAVE && n_catch == 0, "PAD on: on SAVE the left footswitch does nothing, as on v42");
    tap(UB_HOME);
    pad_start(1); tap(UB_HOME); tap(FSL);
    CHECK(ui_mode == M_LIST && n_catch == 1 && cur_preset == 9, "PAD on: on the preset list a catch, and the list stays");
    tap(UB_HOME);
    pad_start(1); PRESET.type[PX_B_SYN] = PX_SYN_STRINGS; tap(FSL);
    CHECK(cur_preset == 8 && n_catch == 0, "another SYN model on: the left footswitch steps back");
    pad_start(1); tap(FSL); hold(0, 200); tap(FSL); hold(0, 200);
    CHECK(n_catch == 2 && cur_preset == 9, "PAD on: two presses 0.2 s apart: two catches (the next chord)");
    pad_start(1); px_live = 0; tap(FSL); hold(0, 200);
    CHECK(n_catch == 0 && cur_preset == 8, "PAD on, PRESETS (beta 62): the left footswitch steps back, no catch");
    pad_start(1); px_live = 1; px_sc_feet = 0; px_g6 = PX_G6_DEF; tap(FSL); hold(0, 200);
    CHECK(n_catch == 1 && cur_preset == 9 && !px_boost, "PAD on, STOMP: the left footswitch catches (not FOOT L's BOOST)");
    tap(FSR); hold(0, 200);
    CHECK(n_catch == 1 && cur_preset == 9, "PAD on, STOMP: the right does FOOT R's job (TAP), no preset's step");
    pad_start(1); px_sc_feet = 0; tap(FSL); hold(0, 200); tap(FSR); hold(0, 200);
    CHECK(n_catch == 1 && cur_preset == 9 && !px_sc.set, "PAD on, SCENES with none stored: the left catches, the right does nothing");
    {   /* every value text of PAD's, LOW OCTAVE's and TREBLE BOOST's settings fits the EDIT page's value box (FT_MD, 90 px) */
        char b[16]; uint32_t wmax = 0; int bad = 0;
        static const int BT[3][2] = {{PX_B_SYN, PX_SYN_PAD}, {PX_B_PITCH, PX_PIT_LOWOCT}, {PX_B_DRIVE, PX_DRV_TREBLE}};
        for (int i = 0; i < 3; i++) for (int k = 0; k < 5; k++) for (int v = 0; v <= 100; v++) {
            if (!px_param_text(BT[i][0], BT[i][1], k, v, b)) continue;
            uint32_t w = ft_width(&FT_MD, b); if (w > wmax) wmax = w; if (w > 90u) { bad++; if (bad < 4) printf("too wide: %s (%u px)\n", b, w); }
        }
        CHECK(!bad && wmax > 0, "PAD's, LOW OCTAVE's and TREBLE BOOST's value texts fit the EDIT page's box");
    }
    /* their pages, drawn whole: the model, the settings in plain values */
    pad_start(1); ui_blk = PX_B_SYN; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_syn_pad");
    {   /* ettorebox beta 58: RHODES' page, its five rows (DECAY in seconds) */
        const uint8_t t0 = PRESET.type[PX_B_SYN];
        PRESET.type[PX_B_SYN] = PX_SYN_RHODES; { static const uint8_t K[5] = {50, 50, 50, 50, 0}; memcpy(PRESET.p[PX_B_SYN], K, 5); }
        ui_blk = PX_B_SYN; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_syn_rhodes");
        CHECK(ui_nitems() == 7 && !strcmp(px_type_name(PX_B_SYN, PX_SYN_RHODES), "RHODES"), "RHODES: its page has MODEL, ON and five settings");
        PRESET.type[PX_B_SYN] = t0;
    }
    {   /* ettorebox beta 59: ACOUSTIC's page (GUITAR a list, "GUITAR 1/9" and the body's full name; PIEZO; BASS and TREBLE in dB)
         * and PITCH's 12-STRING; SYN's model row turned all the way round never stops on a model left out of the lists */
        const uint8_t t0 = PRESET.type[PX_B_SYN], t1 = PRESET.type[PX_B_PITCH];
        PRESET.type[PX_B_SYN] = PX_SYN_ACOU; { static const uint8_t K[5] = {5, 25, 70, 50, 50}; memcpy(PRESET.p[PX_B_SYN], K, 5); }
        ui_blk = PX_B_SYN; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_syn_acoustic");
        CHECK(ui_nitems() == 7 && ui_list_n(PX_B_SYN, PX_SYN_ACOU, 0) == PX_AC_GUITARS && !strcmp(px_type_name(PX_B_SYN, PX_SYN_ACOU), "ACOUSTIC"),
              "ACOUSTIC: its page has MODEL, ON and five settings, GUITAR a list of nine bodies");
        PRESET.type[PX_B_PITCH] = PX_PIT_12STR; { static const uint8_t K[5] = {70, 0, 50, 0, 0}; memcpy(PRESET.p[PX_B_PITCH], K, 5); }
        ui_blk = PX_B_PITCH; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_pitch_12string");
        CHECK(ui_nitems() == 5 && !strcmp(px_type_name(PX_B_PITCH, PX_PIT_12STR), "12-STRING"), "PITCH's 12-STRING: MODEL, ON and three settings");
        int left = 0, seen = 0;
        ui_blk = PX_B_SYN; ui_mode = M_EDIT; ui_item = 0;
        for (int i = 0; i < 2 * PX_SYN_COUNT; i++) {
            ui_turn(1, 0);
            if (!px_type_listed(PX_B_SYN, PRESET.type[PX_B_SYN])) left++;
            if (PRESET.type[PX_B_SYN] == PX_SYN_ACOU) seen++;
        }
        CHECK(!left && seen == 2, "SYN's model row: ACOUSTIC twice in two turns round, never PWM SYNTH, TAPE FLUTE, SYN's 12-STRING or OLD ACOUSTIC");
        {   /* and MOD's 80S RACK: five settings, COMP 0 OFF */
            const uint8_t t2 = PRESET.type[PX_B_MOD];
            char t[12];
            PRESET.type[PX_B_MOD] = PX_MOD_RACK; { static const uint8_t K[5] = {50, 60, 70, 40, 0}; memcpy(PRESET.p[PX_B_MOD], K, 5); }
            ui_blk = PX_B_MOD; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_mod_80s_rack");
            px_param_text(PX_B_MOD, PX_MOD_RACK, 4, 0, t);
            CHECK(ui_nitems() == 7 && !strcmp(px_type_name(PX_B_MOD, PX_MOD_RACK), "80S RACK") && !strcmp(t, "OFF"),
                  "MOD's 80S RACK: MODEL, ON and five settings, COMP 0 OFF");
            PRESET.type[PX_B_MOD] = t2;
        }
        {   /* and SYN's FEEDBACKER: DELAY and RISE in seconds, HARMONIC by name */
            const uint8_t t4 = PRESET.type[PX_B_SYN];
            PRESET.type[PX_B_SYN] = PX_SYN_FDBK; { static const uint8_t K[5] = {60, 40, 75, 70, 50}; memcpy(PRESET.p[PX_B_SYN], K, 5); }
            ui_blk = PX_B_SYN; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_syn_feedbacker");
            CHECK(ui_nitems() == 7 && !strcmp(px_type_name(PX_B_SYN, PX_SYN_FDBK), "FEEDBACKER"), "SYN's FEEDBACKER: MODEL, ON and five settings");
            PRESET.type[PX_B_SYN] = t4;
        }
        {   /* and PITCH's SMART HARM: KEY AUTO, SCALE the key heard ("-": none yet), the voices +3RD and +5TH */
            const uint8_t t3 = PRESET.type[PX_B_PITCH];
            PRESET.type[PX_B_PITCH] = PX_PIT_SHARM; { static const uint8_t K[5] = {3, 25, 53, 76, 60}; memcpy(PRESET.p[PX_B_PITCH], K, 5); }
            ui_blk = PX_B_PITCH; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_pitch_smart_harm");
            CHECK(ui_nitems() == 7 && !strcmp(px_type_name(PX_B_PITCH, PX_PIT_SHARM), "SMART HARM") && px_hm_key() < 0,
                  "PITCH's SMART HARM: MODEL, ON and five settings, nothing heard yet");
            PRESET.p[PX_B_PITCH][0] = 80; hold(0, 10); full(); shot(d, "edit_pitch_smart_harm_a");   /* (KEY A, SCALE MAJOR) */
            PRESET.type[PX_B_PITCH] = t3;
        }
        ui_mode = M_BLOCK;
        PRESET.type[PX_B_SYN] = t0; PRESET.type[PX_B_PITCH] = t1;
    }
    load_preset(9); PRESET.on[PX_B_PITCH] = 1; PRESET.type[PX_B_PITCH] = PX_PIT_LOWOCT;
    { static const uint8_t K[5] = {40, 70, 100, 33, 50}; memcpy(PRESET.p[PX_B_PITCH], K, 5); }
    ui_blk = PX_B_PITCH; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_pitch_low_octave");
    load_preset(9); PRESET.on[PX_B_DRIVE] = 1; PRESET.type[PX_B_DRIVE] = PX_DRV_TREBLE;   /* test build 40 */
    { static const uint8_t K[5] = {75, 100, 50, 0, 0}; memcpy(PRESET.p[PX_B_DRIVE], K, 5); }
    ui_blk = PX_B_DRIVE; ui_mode = M_BLOCK; ui_item = 0; full(); shot(d, "edit_drive_treble_boost");
    px_live = 0; px_sc_feet = 0; ui_home(); load_preset(9); full();
    return 0;
}
static int footer_has(uint16_t col) { return count_col(0, F_Y + 3u, ST_X - 2u, 15, col) > 0; }
/* (beta 62: a SWITCHES tile as drawn, against one drawn here with the texts and colours expected: 1 the same) */
static uint16_t tile_px[74u * 46u];
static int tile_is(uint32_t t, const char *l, const char *u, uint16_t bg, uint16_t fg)
{
    const uint32_t top = t < 3u, w = top ? 74u : 56u, x = top ? 5u + t * 78u : 5u + (t - 3u) * 58u, y = T_Y0 + 2u + (top ? 0u : 50u);
    const uint32_t k = lv_key[t];
    int same = 1;
    for (uint32_t r = 0; r < 46u; r++) memcpy(tile_px + r * w, fb + (y + r) * 240u + x, w * sizeof fb[0]);
    lv_key[t] = 0u;
    (void)lv_tile(t, x, y, w, 1u, bg, fg, l, SW_KEY[SW_TILE[t]], u);
    for (uint32_t r = 0; r < 46u && same; r++) same = !memcmp(tile_px + r * w, fb + (y + r) * 240u + x, w * sizeof fb[0]);
    for (uint32_t r = 0; r < 46u; r++) memcpy(fb + (y + r) * 240u + x, tile_px + r * w, w * sizeof fb[0]);
    lv_key[t] = k;
    return same;
}
/* ettorebox beta 56, beta 62: PLAY's SWITCHES view (px_live 1, STOMP): seven tiles as the controls lie, FOOT L, FOOT R and the
 * expression pedal above, the Chocolate's A-D under, each with its job in the scene playing: the scene's own, else the base's
 * (SETTINGS' BASE SWITCHES: FOOT L BOOST, FOOT R TAP at first). The knob picks a tile (a ring), the footer says its job; PUSH
 * opens its menu at once, as Helix does: the knob steps the job, PUSH goes on to its parts (a setting's ON and OFF values, two
 * models, the pedal's heel, toe and two jobs) and to FOR THIS SCENE / FOR THIS PRESET, then back to PLAY; HOME there keeps it
 * for this scene. A change is EDITED, SAVE keeps it. The footswitches do FOOT L's and FOOT R's jobs (none: nothing, never a
 * preset's step), the Chocolate's taps A-D's */
static int switches_view(const char *d)
{
    char bpm[16] = "";
    const uint32_t A = 3u * PX_SW_A, B = 3u * (PX_SW_A + 1u), C = 3u * (PX_SW_A + 2u);
    px_g6 = PX_G6_DEF; px_boost = 0; px_sc_feet = 0; sw_sel = 0;
    memset(&px_sc_tab[9], 0, sizeof px_sc_tab[9]);
    ui_home(); load_preset(9); cur_preset = 9;
    PRESET.type[PX_B_DRIVE] = PX_DRV_TS9; PRESET.p[PX_B_DRIVE][0] = 50u;   /* (its first setting a plain 0..100) */
    saved[9] = PRESET; saved_ok[9] = 1; st_gen++; load_preset(9);
    px_live = 1; hold(0, 10); full(); shot(d, "switches_view_base");
    b_num(bpm, pxt_bpm()); b_str(bpm, " BPM");
    CHECK(ui_live() && !px_sw_has(0) && px_sw_job(0, 0) == PX_J_BOOST && px_sw_job(0, 1) == PX_J_TAP && px_sw_job(0, PX_SW_A) == PX_J_NONE &&
          px_sw_exp_job(0) == PX_E_AUTO && !ui_dirty(),
          "switches: a scene without its own: the base's, FOOT L BOOST, FOOT R TAP, A-D nothing, the pedal its own");
    CHECK(tile_is(0, "+6", "BOOST", C_OFF, UI_DIM) && tile_is(1, "TAP", bpm, C_OFF, UI_TXT) && tile_is(2, "AUTO", "WAH VOL", C_OFF, UI_TXT) &&
          tile_is(3, "-", "", C_OFF, UI_DIM) && tile_is(6, "-", "", C_OFF, UI_DIM),
          "switches: the tiles, L +6 BOOST, R TAP and the tempo, EXP AUTO above; A-D nothing under");
    CHECK(count_col(5, T_Y0, 74, 1, WHT) == 74 && count_col(83, T_Y0, 74, 1, WHT) == 0 && footer_has(UI_DIM),
          "switches: the knob's tile, FOOT L, ringed; the footer says its job");
    ui_turn(1, 0); hold(0, 10); ui_render();
    CHECK(sw_sel == 1u && count_col(83, T_Y0, 74, 1, WHT) == 74 && count_col(5, T_Y0, 74, 1, WHT) == 0, "switches: the knob: FOOT R's tile");
    for (int i = 0; i < 6; i++) ui_turn(1, 0);
    hold(0, 10); ui_render();
    CHECK(sw_sel == 0u && count_col(5, T_Y0, 74, 1, WHT) == 74, "switches: seven tiles round, FOOT L again");
    for (int i = 0; i < 3; i++) ui_turn(1, 0);
    hold(0, 10); ui_render(); shot(d, "switches_view_knob_a");
    CHECK(SW_TILE[sw_sel] == PX_SW_A && count_col(5, T_Y0 + 50u, 56, 1, WHT) == 56, "switches: FOOT L, FOOT R, EXP, then A");
    /* A: DRIVE's first setting between two values, 30 at a press and 20 at the next, for the preset (no scenes yet) */
    tap(UB_PUSH); hold(0, 10); ui_render(); shot(d, "switches_menu_a");
    CHECK(ui_mode == M_SWED && swe.open && swe.direct && swe.row == PX_SW_A && !swe.part && swe.all && px_sw_has(0) &&
          px_sw_job(0, 0) == PX_J_BOOST && !px_sr.sw[0][A],
          "switches: PUSH on A: its menu at once; the scene's own from now on, each the base's until set; FOR THIS PRESET (no scenes)");
    ui_turn(1, 0);
    const int nothing = px_sr.sw[0][A] == (uint8_t)(PX_J_NOTHING << 4) && px_sw_job(0, PX_SW_A) == PX_J_NONE;
    ui_turn(1, 0);
    const int boost = px_sw_job(0, PX_SW_A) == PX_J_BOOST;
    ui_turn(1, 0);
    CHECK(nothing && boost && px_sw_job(0, PX_SW_A) == PX_J_TAP, "switches: A's list: BASE, NOTHING, BOOST, TAP");
    {
        int i = 0;
        while (i < 300 && px_sr.sw[0][A] != (uint8_t)(PX_J_PARAM << 4 | PX_B_DRIVE)) { ui_turn(1, 0); i++; }
        CHECK(i > PX_NBLK && i < 300 && px_sw_job(0, PX_SW_A) == PX_J_PARAM && px_sr.sw[0][A + 2u] == 50u && px_sr.sw[0][A + 1u] == 70u,
              "switches: then each block ON/OFF, then the settings: DRIVE's first, OFF its value now (50), ON 20 more");
    }
    tap(UB_PUSH); hold(0, 10); ui_render(); shot(d, "switches_menu_a_on");
    for (int i = 0; i < 8; i++) ui_turn(-1, 1);       /* (70 - 8 x 5 = 30: turned fast, 5 a detent) */
    CHECK(swe.part == 1u && px_sr.sw[0][A + 1u] == 30u, "switches: PUSH: its ON value, the knob turned fast 5 a detent: 30");
    tap(UB_PUSH);
    for (int i = 0; i < 30; i++) ui_turn(-1, 0);
    hold(0, 10); ui_render(); shot(d, "switches_menu_a_off");
    CHECK(swe.part == 2u && px_sr.sw[0][A + 2u] == 20u, "switches: PUSH: its OFF value, 1 a detent: 20");
    tap(UB_PUSH); hold(0, 10); ui_render(); shot(d, "switches_menu_a_scope");
    CHECK(swe.part == 3u && swe.all && swe.part == swe_parts(), "switches: PUSH: the last part, FOR THIS PRESET");
    tap(UB_PUSH); hold(0, 10); full(); shot(d, "switches_view_a_param");
    {
        int all = 1;
        for (uint32_t n = 0; n < PX_SC_N; n++)
            all &= px_sw_has(n) && px_sr.sw[n][A] == (uint8_t)(PX_J_PARAM << 4 | PX_B_DRIVE) && px_sr.sw[n][A + 1u] == 30u &&
                   px_sr.sw[n][A + 2u] == 20u && px_sw_job(n, 0) == PX_J_BOOST && px_sw_job(n, 1) == PX_J_TAP;
        CHECK(all && ui_mode == M_CHAIN && ui_live() && ui_dirty(),
              "switches: PUSH: back to PLAY; A the same in the four scenes, the others the base's; EDITED");
    }
    PRESET.p[PX_B_DRIVE][0] = 50u;
    ui_sw_do(PX_SW_A, T); hold(0, 10); ui_render(); shot(d, "switches_view_a_at_30");
    CHECK(PRESET.p[PX_B_DRIVE][0] == 30u && count_col(5, T_Y0 + 52u, 56, 46, BLK_COL[PX_B_DRIVE]) > 0,
          "switches: A's tap (the Chocolate): DRIVE's setting at 30, its tile lit");
    ui_sw_do(PX_SW_A, T); hold(0, 10); ui_render();
    CHECK(PRESET.p[PX_B_DRIVE][0] == 20u && count_col(5, T_Y0 + 52u, 56, 46, BLK_COL[PX_B_DRIVE]) == 0, "switches: A's next tap: 20, the tile dark");
    ui_sw_do(PX_SW_A, T); hold(0, 10);
    CHECK(PRESET.p[PX_B_DRIVE][0] == 30u, "switches: and 30 again");
    /* FOOT L: the DELAY on and off, for this scene only; FOOT R: NOTHING (the base's TAP not taken), for the preset */
    for (int i = 0; i < 3; i++) ui_turn(-1, 0);
    tap(UB_PUSH); hold(0, 10); ui_render(); shot(d, "switches_menu_l_base");
    CHECK(swe.open && swe.row == 0u && !px_sr.sw[0][0], "switches: the knob back on FOOT L, PUSH: its menu, on the base's job");
    {
        int i = 0;
        while (i < 300 && px_sr.sw[0][0] != (uint8_t)(PX_J_ON << 4 | PX_B_DELAY)) { ui_turn(1, 0); i++; }
        CHECK(i < 300, "switches: FOOT L: DELAY ON/OFF in its list");
    }
    tap(UB_PUSH); ui_turn(1, 0); hold(0, 10); ui_render(); shot(d, "switches_menu_l_scene");
    CHECK(swe.part == 1u && swe.part == swe_parts() && !swe.all, "switches: PUSH: no parts, the last: the knob turns it to FOR THIS SCENE");
    tap(UB_PUSH);
    CHECK(ui_mode == M_CHAIN && px_sw_job(0, 0) == PX_J_ON && px_sw_job(1, 0) == PX_J_BOOST, "switches: FOOT L the DELAY in this scene, the base's BOOST in the others");
    ui_turn(1, 0); tap(UB_PUSH); ui_turn(1, 0); tap(UB_PUSH); tap(UB_PUSH);
    CHECK(ui_mode == M_CHAIN && px_sr.sw[0][3] == (uint8_t)(PX_J_NOTHING << 4) && px_sr.sw[3][3] == (uint8_t)(PX_J_NOTHING << 4) &&
          px_sw_job(0, 1) == PX_J_NONE && px_sw_job(3, 1) == PX_J_NONE, "switches: FOOT R: NOTHING in the four scenes");
    hold(0, 10); full(); shot(d, "switches_view_l_r");
    CHECK(tile_is(1, "-", "", C_OFF, UI_DIM), "switches: FOOT R's tile: nothing");
    {
        px_preset_t was;
        PRESET.on[PX_B_DELAY] = 0;
        tap(UB_FSDN); hold(0, 10); ui_render(); shot(d, "switches_view_delay_on");
        CHECK(PRESET.on[PX_B_DELAY] && cur_preset == 9u && !px_boost && count_col(5, T_Y0 + 2u, 74, 46, BLK_COL[PX_B_DELAY]) > 0,
              "switches: FOOT L: DELAY on, its tile in its colour, the preset kept");
        was = PRESET;
        tap(UB_FSUP); hold(0, 300);
        CHECK(cur_preset == 9u && !memcmp(&was, &PRESET, sizeof was), "switches: FOOT R on NOTHING: nothing at all, no preset's step");
        tap(UB_FSDN); hold(0, 10);
        CHECK(!PRESET.on[PX_B_DELAY] && cur_preset == 9u, "switches: FOOT L again: DELAY off");
    }
    /* EXP: DELAY's third setting, heel 30, toe 70, two jobs, for the preset */
    ui_turn(1, 0); tap(UB_PUSH); hold(0, 10); ui_render(); shot(d, "switches_menu_exp");
    CHECK(swe.open && swe.row == PX_SW_N && px_sw_exp_job(0) == PX_E_AUTO, "switches: EXP's tile: its menu, on the base's AUTO");
    {
        int i = 0;
        while (i < 200 && !(px_sr.sw[0][PX_SW_EXP] == (uint8_t)(PX_E_SET << 4 | PX_B_DELAY) && (px_sr.sw[0][PX_SW_EXP + 1u] & 7u) == 2u)) {
            ui_turn(1, 0); i++;
        }
        CHECK(i < 200 && i > 2, "switches: EXP: AUTO, NOTHING, then each block's settings: DELAY's third reached");
    }
    tap(UB_PUSH); for (int i = 0; i < 6; i++) ui_turn(1, 1);    /* (HEEL 30) */
    tap(UB_PUSH); for (int i = 0; i < 6; i++) ui_turn(-1, 1);   /* (TOE 70) */
    tap(UB_PUSH); ui_turn(1, 0); hold(0, 10); ui_render(); shot(d, "switches_menu_exp_two_jobs");
    CHECK(px_sr.sw[0][PX_SW_EXP + 2u] == 30u && px_sr.sw[0][PX_SW_EXP + 3u] == 70u && (px_sr.sw[0][PX_SW_EXP + 1u] & PX_E_DUAL) &&
          px_sw_dual(0) == PX_B_DELAY && uis_dual == PX_B_DELAY,
          "switches: EXP: heel 30, toe 70, two jobs (the volume while DELAY is off), the engine told");
    tap(UB_PUSH); tap(UB_PUSH); hold(0, 10); full(); shot(d, "switches_view_set");
    CHECK(ui_mode == M_CHAIN && px_sw_dual(3) == PX_B_DELAY && px_sr.sw[3][PX_SW_EXP + 2u] == 30u,
          "switches: PUSH, PUSH: FOR THIS PRESET, back to PLAY; the pedal the same in the four scenes");
    {   /* the page's texts fit its 162 px: each item of the list, on a scene's page and the base's; a setting's at any of its
         * values, its ON and OFF parts, and as a scene's BASE; the pedal on each setting, with the volume too; every block's two
         * models */
        for (int b = 0; b < PX_NBLK; b++)
            for (int t = 0; t < px_ntypes(b); t++) {
                char x[40] = "";
                b_str(x, px_block_label(b)); b_str(x, " B "); b_str(x, px_type_name(b, t));
                if (ft_width(&FT_SM, x) > 162u) { printf("switches: \"%s\" does not fit the page's value\n", x); return 1; }
            }
        const px_preset_t keep = PRESET;
        const px_g6_t gkeep = px_g6;
        uint8_t skeep[sizeof swe], tkeep[PX_SR_SW];
        uint8_t *const own = px_sr.sw[px_sc.cur & 3u], *const base = px_g6.base;
        memcpy(skeep, &swe, sizeof swe); memcpy(tkeep, own, PX_SR_SW);
        int bad = 0;
        char x[64];
#define SWE_FITS(r) do { swe_text((r), x); if (ft_width(&FT_SM, x) > 162u && bad++ < 4) printf("switches: \"%s\" does not fit the page's value\n", x); } while (0)
        swe.open = 1; swe.all = 0;
        for (uint32_t sb = 0; sb < 2u; sb++) {
            uint32_t it, n;
            swe.base = (uint8_t)sb; swe.row = PX_SW_A; swe.part = 0;
            n = swj_walk(~0u, ~0u, &it);
            for (uint32_t i = 0; i < n; i++) { swj_walk(i, ~0u, &it); swj_set(swe_tab() + A, it); SWE_FITS(PX_SW_A); }
        }
        for (int b = 1; b < PX_NBLK; b++)
            for (int t = 0; t < px_ntypes(b); t++) {
                PRESET.type[b] = (uint8_t)t;
                for (int k = 0; k < px_nparams(b, t) && k < PX_NPAR; k++) {
                    for (uint32_t v = 0; v <= 100u; v++) {     /* (ON v, OFF 100 - v) */
                        own[A] = base[A] = (uint8_t)((PX_J_PARAM + (uint32_t)k) << 4 | (uint32_t)b);
                        own[A + 1u] = base[A + 1u] = (uint8_t)v; own[A + 2u] = base[A + 2u] = (uint8_t)(100u - v);
                        swe.row = PX_SW_A;
                        for (uint32_t sb = 0; sb < 2u; sb++) {
                            swe.base = (uint8_t)sb;
                            for (uint32_t p = 0; p < 3u; p++) { swe.part = (uint8_t)p; SWE_FITS(PX_SW_A); }
                        }
                        swe.base = 0; swe.part = 0; own[A] = 0; SWE_FITS(PX_SW_A);   /* ("BASE: ...") */
                    }
                    for (uint32_t dual = 0; dual < 2u; dual++) {
                        own[PX_SW_EXP] = base[PX_SW_EXP] = (uint8_t)(PX_E_SET << 4 | (uint32_t)b);
                        own[PX_SW_EXP + 1u] = base[PX_SW_EXP + 1u] = (uint8_t)((uint32_t)k | (dual ? PX_E_DUAL : 0u));
                        swe.row = PX_SW_N; swe.part = 0;
                        swe.base = 1; SWE_FITS(PX_SW_N);
                        swe.base = 0; SWE_FITS(PX_SW_N);
                        own[PX_SW_EXP] = (uint8_t)(PX_E_AUTO << 4); SWE_FITS(PX_SW_N);   /* ("BASE: ...") */
                    }
                }
            }
        base[PX_SW_EXP] = (uint8_t)(PX_E_AUTO << 4); swe.base = 0; swe.row = PX_SW_N; swe.part = 0; SWE_FITS(PX_SW_N);   /* ("BASE: AUTO") */
#undef SWE_FITS
        PRESET = keep; px_g6 = gkeep; memcpy(&swe, skeep, sizeof swe); memcpy(own, tkeep, PX_SR_SW);
        char t[48] = "EXP: ";
        sw_exp_text(t, 236u);
        CHECK(!bad && strstr(t, " + VOL") && ft_width(&FT_SM, t) <= 236u,
              "switches: the page's texts fit: every job, setting and value, ON and OFF, BASE; the footer's EXP line says the two jobs");
    }
    /* the base's D on BOOST: a scene without D's own follows it, its tile lit while the boost is on */
    px_g6.base[3u * (PX_SW_A + 3u)] = (uint8_t)(PX_J_BOOST << 4); px_boost = 1; hold(0, 10); full(); shot(d, "switches_view_boost");
    CHECK(px_sw_job(0, PX_SW_A + 3u) == PX_J_BOOST && count_col(179, T_Y0 + 52u, 56, 46, RED) > 0, "switches: the base's D on BOOST: its tile lit while on");
    px_boost = 0; px_g6.base[3u * (PX_SW_A + 3u)] = 0;
    ui_action(UA_SAVE); save_confirm(); hold(0, 10);
    CHECK(!ui_dirty() && uis_sr_ok[9] && uis_sr[9].sw[0][0] == (uint8_t)(PX_J_ON << 4 | PX_B_DELAY) && !uis_sr[9].sw[1][0] &&
          uis_sr[9].sw[2][A] == (uint8_t)(PX_J_PARAM << 4 | PX_B_DRIVE), "switches: SAVE keeps them, the base's places too");
    /* HOME in a menu: what was set kept for this scene alone, back to PLAY */
    sw_sel = 4u; tap(UB_PUSH); ui_turn(1, 0); tap(UB_HOME); hold(0, 10);
    CHECK(ui_mode == M_CHAIN && px_sr.sw[0][B] == (uint8_t)(PX_J_NOTHING << 4) && !px_sr.sw[1][B] && ui_dirty(),
          "switches: HOME in B's menu: NOTHING kept for this scene alone, back to PLAY");
    px_sr.sw[0][C] = (uint8_t)(PX_J_SCENE << 4); px_sr.sw[0][C + 1u] = 1u;
    ui_sw_do(PX_SW_A + 2u, T); hold(0, 10);
    CHECK(px_sc.cur == 1u && px_sc.set == 3u && px_sw_job(1, PX_SW_A) == PX_J_PARAM && px_sw_job(1, 0) == PX_J_BOOST,
          "switches: C on SCENE 2, its tap: SCENE 2, new, its switches its own (FOOT L the base's)");
    px_sr.sw[1][C] = (uint8_t)(PX_J_PREV << 4);
    ui_sw_do(PX_SW_A + 2u, T); hold(0, 10);
    CHECK(cur_preset == 8u, "switches: C on PREV PRESET in SCENE 2: the previous preset");
    ui_preset_step(1); hold(0, 10);
    CHECK(cur_preset == 9u && px_sw_job(0, 0) == PX_J_ON && px_sw_job(0, PX_SW_A) == PX_J_PARAM, "switches: back on 9: its switches");
    {   /* ettorebox beta 63: a Chocolate button pressed twice (px_midi_io.h): its job done at the first press, what it changes
         * kept first (ui_choc_keep); the second press (or the other button of its pair, with it) takes it back (ui_choc_back)
         * before the preset steps: a setting, a block, the boost, a preset step, a HOLD (its release then leaves the block alone) */
        const uint32_t sc = px_sc.cur;
        px_sr.flags |= (uint8_t)(0x10u << (sc & 3u));
        const uint8_t dv = PRESET.p[PX_B_DRIVE][0];
        ui_choc_keep(PX_SW_A); ui_sw_do(PX_SW_A, T);
        const int set = PRESET.p[PX_B_DRIVE][0] != dv;
        ui_choc_back();
        CHECK(set && PRESET.p[PX_B_DRIVE][0] == dv && cur_preset == 9u, "twice: A's job (DRIVE's setting) taken back");
        px_sr.sw[sc][B] = (uint8_t)(PX_J_ON << 4 | PX_B_DELAY);
        const uint8_t on = PRESET.on[PX_B_DELAY];
        ui_choc_keep(PX_SW_A + 1u); ui_sw_do(PX_SW_A + 1u, T);
        const int flip = PRESET.on[PX_B_DELAY] != on;
        ui_choc_back();
        CHECK(flip && PRESET.on[PX_B_DELAY] == on, "twice: B's DELAY on and off taken back");
        px_sr.sw[sc][B] = (uint8_t)(PX_J_BOOST << 4); px_sr.sw[sc][B + 1u] = px_sr.sw[sc][B + 2u] = 0u;
        px_boost = 0;
        ui_choc_keep(PX_SW_A + 1u); ui_sw_do(PX_SW_A + 1u, T);
        const int bst = px_boost;
        ui_choc_back();
        CHECK(bst && !px_boost, "twice: B's BOOST taken back");
        px_sr.sw[sc][B] = (uint8_t)(PX_J_HOLD << 4 | PX_B_DELAY);
        const uint8_t on2 = PRESET.on[PX_B_DELAY];
        ui_choc_keep(PX_SW_A + 1u); ui_sw_hold(PX_SW_A + 1u, 1);
        const int down = PRESET.on[PX_B_DELAY] != on2;
        ui_choc_back();
        const uint8_t back = PRESET.on[PX_B_DELAY];
        PRESET.on[PX_B_DELAY] = (uint8_t)!on2;           /* (the next preset's, say: the release must leave it) */
        ui_sw_hold(PX_SW_A + 1u, 0);
        CHECK(down && back == on2 && PRESET.on[PX_B_DELAY] == !on2, "twice: B's HOLD taken back; its release then nothing");
        PRESET.on[PX_B_DELAY] = on2;
        px_sr.sw[sc][B] = (uint8_t)(PX_J_NEXT << 4);
        ui_choc_keep(PX_SW_A + 1u); ui_sw_do(PX_SW_A + 1u, T); hold(0, 10);
        const uint32_t nx = cur_preset;
        ui_choc_back(); hold(0, 10);
        CHECK(nx == 10u && cur_preset == 9u, "twice: B's NEXT PRESET taken back, the preset as it was");
    }
    px_boost = 0; px_g6 = PX_G6_DEF; sw_sel = 0;
    saved_ok[9] = 0; uis_sr_ok[9] = 0; memset(&px_sc_tab[9], 0, sizeof px_sc_tab[9]); st_gen++;
    px_live = 0; ui_home(); load_preset(9); hold(0, 10); full();
    return 0;
}
/* test build 49: scenes (px_midi.h px_sc): CAB held turns PLAY's view round; in SCENES' view the knob picks one, PUSH recalls
 * it, the footswitches step them (beta 56: the Chocolate's A-D held; beta 60: their long presses, px_midi_io.h); the one playing
 * keeps what is switched; SAVE writes them */
static int scenes(const char *d)
{
    learn_saved = 0;
    px_live = 0; px_sc_rule = 0; px_sc_feet = 0;
    ui_home(); load_preset(9); cur_preset = 9; hold(0, 10); full();
    CHECK(px_sc.set == 0u && px_sc.cur == 0u, "scenes: a preset without any: none, the first playing");
    hold(1u << UB_CAB, 850); hold(0, 10);
    CHECK(px_live == 1u && ui_mode == M_CHAIN, "scenes: CAB held: PLAY's view SWITCHES");
    tap(UB_AMP); hold(1u << UB_CAB, 850); hold(0, 10);
    CHECK(px_live == 2u && ui_mode == M_CHAIN, "scenes: CAB held on a block page: back to PLAY, SCENES");
    tap(UB_CAB); CHECK(ui_mode == M_BLOCK && ui_blk == PX_B_CAB, "scenes: CAB pressed: its page, as before (at the release)");
    ui_home(); hold(0, 10); full(); shot(d, "scenes_view");
    CHECK(ui_live() && count_col(5, T_Y0 + 2u, 113, 46, UI_ACC) > 0 && count_col(122, T_Y0 + 2u, 113, 46, UI_ACC) == 0,
          "scenes: SCENES' view, SCENE 1 lit (playing)");
    const uint8_t dly = PRESET.on[PX_B_DELAY];
    ui_turn(1, 0); tap(UB_PUSH); hold(0, 10); ui_render(); shot(d, "scenes_recall_2");
    CHECK(sc_sel == 1u && px_sc.cur == 1u && px_sc.set == 3u && PRESET.on[PX_B_DELAY] == dly && ui_dirty(),
          "scenes: the knob on SCENE 2, PUSH: a new one, as things are; the first kept; EDITED (not saved)");
    PRESET.on[PX_B_DELAY] = (uint8_t)!dly;            /* (in SCENE 2, DELAY switched) */
    tap(UB_FSDN); hold(0, 10);
    CHECK(px_sc.cur == 0u && PRESET.on[PX_B_DELAY] == dly && cur_preset == 9u, "scenes: the left footswitch: SCENE 1, its DELAY back");
    tap(UB_FSUP); hold(0, 10);
    CHECK(px_sc.cur == 1u && PRESET.on[PX_B_DELAY] == !dly, "scenes: the right footswitch: SCENE 2 as it was left");
    tap(UB_FSDN); tap(UB_FSDN); hold(0, 10);
    CHECK(px_sc.cur == 3u && px_sc.set == 0x0Bu, "scenes: round, SCENE 4 (new)");
    ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(-1, 0); tap(UB_PUSH);
    ui_action(UA_SAVE); save_confirm(); hold(0, 10); ui_render(); shot(d, "scenes_saved");
    CHECK(cur_preset == 9u && px_sc_tab[9].set == 0x0Bu && px_sc_tab[9].cur == 0u && !ui_dirty() && px_sc.cur == 0u,
          "scenes: SAVE: written with the sound, nothing EDITED, the preset in SCENE 1");
    ui_scene_recall(1); hold(0, 10);
    CHECK(px_sc.cur == 1u && PRESET.on[PX_B_DELAY] == !dly && !ui_dirty(), "scenes: a recall is no change (not EDITED)");
    load_preset(9); hold(0, 10);
    CHECK(px_sc.cur == 0u && px_sc.set == 0x0Bu, "scenes: the preset loaded again: its scenes, in the one it was saved in");
    {   /* both footswitches: the tuner, the first one's scene step taken back */
        const uint32_t c0 = px_sc.cur;
        hold(1u << UB_FSUP, 40); hold(1u << UB_FSUP | 1u << UB_FSDN, 750); hold(0, 10);
        CHECK(ui_mode == M_TUNER && px_sc.cur == c0, "scenes: both footswitches held: the tuner, the scene as it was");
        tap(UB_HOME); hold(0, 10);
    }
    px_sc_feet = 1; ui_home(); hold(0, 10);
    tap(UB_FSUP); CHECK(cur_preset == 10u, "scenes: SCENE FOOTSW PRESETS: the footswitches change the preset");
    tap(UB_FSDN); px_sc_feet = 0; hold(0, 10);
    {   /* PLAY's top: the scene playing where EDITED goes */
        ui_scene_recall(1); px_live = 0; hold(0, 10); full(); shot(d, "scenes_play_top");
        CHECK(count_col(182, P_NUM_Y + 29u, 54, 15, UI_ACC) > 0 && !ui_dirty(), "scenes: on PLAY, SCENE 2 where EDITED goes");
    }
    {   /* test build 50: the scenes' names (typed in the web editor): on the tiles and PLAY's top, EDITED until SAVE */
        memcpy(px_scn[1], "CHS", 3); memcpy(px_scn[0], "V", 1);
        CHECK(ui_dirty(), "names: a name typed: EDITED");
        char t[10];
        px_scene_label(t, 1, 0);
        const int l1 = !strcmp(t, "CHS");
        px_scene_label(t, 0, 1);
        const int l0 = !strcmp(t, "V");
        px_scene_label(t, 2, 0);
        const int l2 = !strcmp(t, "SCENE 3");
        px_scene_label(t, 3, 1);
        CHECK(l1 && l0 && l2 && !strcmp(t, "SC 4"), "names: a name, else SCENE n (SC n narrow)");
        px_live = 2; hold(0, 10); full(); shot(d, "scenes_named");
        ui_action(UA_SAVE); save_confirm(); hold(0, 10);
        CHECK(!ui_dirty() && !memcmp(uis_scn[9][1], "CHS", 3), "names: SAVE writes them, EDITED gone");
        px_live = 0; ui_scene_recall(1); hold(0, 10); full(); shot(d, "scenes_named_play_top");
        CHECK(count_col(182, P_NUM_Y + 29u, 54, 15, UI_ACC) > 0 && !ui_dirty(), "names: CHS on PLAY's top where EDITED goes");
        load_preset(10); load_preset(9);
        CHECK(!memcmp(px_scn[1], "CHS", 3) && px_scn[2][0] == 0, "names: the preset loaded again has them");
        memset(uis_scn, 0, sizeof uis_scn); memset(px_scn, 0, sizeof px_scn); memset(px_scn_saved, 0, sizeof px_scn_saved);
    }
    {   /* ettorebox beta 59: HOLD on FOOT L (the DELAY): on while held, off at the release; its tile says HOLD; the SWITCHES page's
         * list has a HOLD for each block (beta 62: after the settings) */
        const px_sr_t keep_sr = px_sr;
        const uint8_t dl = PRESET.on[PX_B_DELAY];
        PRESET.on[PX_B_DELAY] = 0;
        px_sw_clear(px_sc.cur);
        px_sr.sw[px_sc.cur & 3u][0] = (uint8_t)(PX_J_HOLD << 4 | PX_B_DELAY);
        px_live = 1u; ui_home(); hold(0, 10); full(); shot(d, "switches_hold");
        hold(1u << UB_FSDN, 300);
        const int held_on = PRESET.on[PX_B_DELAY] == 1;
        ui_render(); shot(d, "switches_hold_down");
        hold(0, 50);
        CHECK(held_on && PRESET.on[PX_B_DELAY] == 0 && px_sw_job(px_sc.cur, 0) == PX_J_HOLD,
              "HOLD on FOOT L: the DELAY on while held, off again at the release");
        uint8_t s3[3] = {0, 0, 0};
        uint32_t it = 0, nh = 0;
        swe.base = 0;
        swj_set(s3, PX_J_HOLD << 4 | PX_B_DELAY);
        const uint32_t n = swj_walk(~0u, ~0u, &it);
        for (uint32_t x = 0; x < n; x++) { (void)swj_walk(x, ~0u, &it); nh += (it >> 4) == PX_J_HOLD; }
        CHECK((s3[0] >> 4) == PX_J_HOLD && (s3[0] & 15u) == PX_B_DELAY && swj_of(s3) == (PX_J_HOLD << 4 | PX_B_DELAY) &&
              swj_walk(~0u, swj_of(s3), &it) < n && nh == PX_NBLK, "HOLD in the SWITCHES page's list: one for each block");
        px_sr = keep_sr; PRESET.on[PX_B_DELAY] = dl; px_live = 0; ui_home(); hold(0, 10); full();
    }
    {   /* ettorebox beta 59: names of up to 8 letters: SAVE writes them whole; PLAY's top takes room from the USB block's model,
         * a SCENES tile too wide for its letters draws them smaller, a SWITCHES tile SC 1 above and the name under, the SWITCHES
         * page's title whole (preset 9 as it was afterwards) */
        const px_preset_t keep9 = saved[9];
        const px_sr_t keep_sr9 = uis_sr[9];
        const px_sc_t keep_sc9 = px_sc_tab[9];
        const int keep_ok9 = saved_ok[9], keep_srok9 = uis_sr_ok[9];
        memcpy(px_scn[0], "RITORNEL", 8); memcpy(px_scn[1], "WWWWWWWW", 8); memcpy(px_scn[3], "SOLO", 4);
        char t[10];
        px_scene_label(t, 0, 0);
        CHECK(!strcmp(t, "RITORNEL"), "names (beta 59): a name of 8 letters, whole");
        ui_scene_recall(0); px_live = 0;
        PRESET.on[PX_B_CAB] = 1; PRESET.type[PX_B_CAB] = PX_USB_RET;
        ui_action(UA_SAVE); save_confirm(); hold(0, 10);
        CHECK(!ui_dirty() && !memcmp(uis_scn[9][0], "RITORNEL", 8) && !memcmp(uis_scn[9][1], "WWWWWWWW", 8), "names (beta 59): SAVE writes all 8 letters");
        full(); shot(d, "scenes_named8_play_top");
        /* (beta 64: the scene in its amber panel under the preset's row, its number and its name black on amber, inside the
         * panel's edges; no USB block's model, no amp) */
        const int pan = count_col(4, PT_SC, 232, PT_SCH, UI_ACC);
        CHECK(pan > 232 * PT_SCH / 2 && count_col(100, PT_SC + 9u, 128, 45, BLK) > 0 && count_col(4, PT_SC, 8, PT_SCH, BLK) == 0 &&
              count_col(228, PT_SC, 8, PT_SCH, BLK) == 0 && count_col(150, PT_ROW, 86, 23, UI_ACC) == 0,
              "names (beta 64): RITORNEL in the scene's panel, nothing past its edges, no EDITED");
        ui_scene_recall(3); hold(0, 10); full(); shot(d, "scenes_named8_play_top_short");
        CHECK(!ui_dirty() && count_col(150, PT_ROW, 86, 23, UI_ACC) == 0 && count_col(4, PT_SC, 232, PT_SCH, UI_ACC) > pan,
              "names (beta 64): a short name, more amber around it");
        px_live = 2; hold(0, 10); full(); shot(d, "scenes_named8");
        px_sw_clear(px_sc.cur);
        px_sr.sw[px_sc.cur & 3u][0] = (uint8_t)(PX_J_SCENE << 4); px_sr.sw[px_sc.cur & 3u][1] = 0;
        px_sr.sw[px_sc.cur & 3u][3] = (uint8_t)(PX_J_SCENE << 4); px_sr.sw[px_sc.cur & 3u][4] = 3;
        px_live = 1; hold(0, 10); full(); shot(d, "switches_named8");
        CHECK(px_sw_job(px_sc.cur, 0) == PX_J_SCENE && px_sw_job(px_sc.cur, 1) == PX_J_SCENE, "names (beta 59): two switches recall RITORNEL and SOLO");
        tap(UB_PUSH); hold(0, 10); ui_render(); shot(d, "switches_page_named8");
        CHECK(ui_mode == M_SWED, "names (beta 59): the SWITCHES page, the scene's name in its title");
        swe_close(); hold(0, 10);
        px_live = 0; ui_scene_recall(1); hold(0, 10); full(); shot(d, "scenes_named8_play_top_wide");
        CHECK(count_col(4, PT_SC, 8, PT_SCH, BLK) == 0 && count_col(228, PT_SC, 8, PT_SCH, BLK) == 0 && count_col(60, PT_SC + 9u, 168, 45, BLK) > 0,
              "names (beta 64): eight wide letters smaller, inside the panel");
        ui_scene_recall(2); hold(0, 10); full(); shot(d, "scenes_unnamed_play_top");
        CHECK(count_col(60, PT_SC + 9u, 168, 45, BLK) > 0, "names (beta 64): a scene without a name reads SCENE by its number");
        saved[9] = keep9; uis_sr[9] = keep_sr9; saved_ok[9] = keep_ok9; uis_sr_ok[9] = (uint8_t)keep_srok9; px_sc_tab[9] = keep_sc9;
        memset(uis_scn, 0, sizeof uis_scn); st_gen++;
        px_live = 0; load_preset(9); ui_home(); hold(0, 10); full();
        CHECK(!ui_dirty() && px_scn[0][0] == 0 && !PRESET.on[PX_B_CAB], "names (beta 59): preset 9 as it was");
    }
    {   /* beta 56: each scene its own switches; a new scene starts with those of the one left; a change is EDITED */
        ui_scene_recall(0); px_sw_clear(0); px_sr.sw[0][0] = (uint8_t)(PX_J_ON << 4 | PX_B_DELAY);
        px_sc.set &= (uint8_t)~4u;                     /* (SCENE 3 not made yet) */
        ui_scene_recall(2);
        CHECK(px_sw_has(2) && px_sw_job(2, 0) == PX_J_ON && (px_sr.sw[2][0] & 15u) == PX_B_DELAY, "scenes: a new scene: the switches of the one left");
        px_sr.sw[2][0] = (uint8_t)(PX_J_TAP << 4);
        ui_scene_recall(0);
        CHECK(px_sw_job(0, 0) == PX_J_ON && px_sw_job(2, 0) == PX_J_TAP && ui_dirty(), "scenes: each its own; a change is EDITED");
    }
    px_live = 0; memset(&px_sc, 0, sizeof px_sc); memset(px_sc_tab, 0, sizeof px_sc_tab); ui_home(); full();
    return 0;
}
/* ettorebox beta 64: a block page's ON a green box with black letters, OFF a red one with white letters; a page left as it was
 * goes back by itself after UI_BACK without a touch (a block's, the preset list, SETTINGS), one changed with the pedal's controls
 * stays, SETTINGS waits while a controller sends, the tuner never goes */
static int beta64(const char *d)
{
    px_live = 0; px_g6 = PX_G6_DEF; px_boost = 0;
    memset(&px_sc_tab[9], 0, sizeof px_sc_tab[9]);
    ui_home(); load_preset(9); cur_preset = 9; hold(0, 10); full();
    const uint8_t on0 = PRESET.on[PX_B_DELAY], p0 = PRESET.p[PX_B_DELAY][0];
    PRESET.on[PX_B_DELAY] = 1;
    ui_enter_block(PX_B_DELAY); hold(0, 10); ui_render(); shot(d, "b64_block_on_green");
    CHECK(count_col(178, 6, 52, 19, GRN) > 52 * 19 / 2 && count_col(182, 8, 44, 15, BLK) > 0, "beta 64: ON, a green box, black letters");
    PRESET.on[PX_B_DELAY] = 0; hold(0, 10); ui_render(); shot(d, "b64_block_off_red");
    CHECK(count_col(178, 6, 52, 19, RED) > 52 * 19 / 2 && count_col(182, 8, 44, 15, WHT) > 0, "beta 64: OFF, a red box, white letters");
    ui_item = 1; hold(0, 10); ui_render(); shot(d, "b64_block_off_selected");
    CHECK(count_col(176, 4, 56, 2, WHT) > 40 && count_col(178, 6, 52, 19, RED) > 52 * 19 / 2, "beta 64: the knob on it: a white ring");
    ui_home(); hold(0, 10);
    ui_enter_block(PX_B_DELAY); hold(0, UI_BACK - 100u);
    CHECK(ui_mode == M_BLOCK, "beta 64: a block's page stays while it is looked at");
    hold(0, 200); ui_render();
    CHECK(ui_mode == M_CHAIN, "beta 64: a block's page left as it was: back to PLAY");
    ui_enter_block(PX_B_DELAY); hold(0, 3000); ui_turn(1, 0); hold(0, 3000);
    CHECK(ui_mode == M_BLOCK, "beta 64: the knob walking the rows is a touch: the count starts again");
    hold(0, 2100);
    CHECK(ui_mode == M_CHAIN, "beta 64: then back");
    ui_enter_block(PX_B_DELAY); ui_item = 2; tap(UB_PUSH); ui_turn(1, 0); hold(0, UI_BACK + 500u);
    CHECK(ui_mode == M_EDIT && PRESET.p[PX_B_DELAY][0] != p0, "beta 64: a value changed: the page stays");
    tap(UB_HOME); hold(0, 10);
    CHECK(ui_mode == M_CHAIN, "beta 64: HOME as always");
    ui_enter_block(PX_B_DELAY); hold(0, UI_BACK + 100u);
    CHECK(ui_mode == M_CHAIN, "beta 64: back on PLAY, the next page starts as it is");
    ui_enter_block(PX_B_DELAY); ui_item = 1; tap(UB_PUSH); hold(0, UI_BACK + 500u);
    CHECK(ui_mode == M_BLOCK && PRESET.on[PX_B_DELAY], "beta 64: ON pressed: the page stays");
    ui_home(); hold(0, 10);
    ui_enter_block(PX_B_DELAY); hold(0, 10); ui_enter_block(PX_B_DELAY); hold(0, UI_BACK + 500u);
    CHECK(ui_mode == M_BLOCK && !PRESET.on[PX_B_DELAY], "beta 64: OFF by its button pressed again: the page stays");
    ui_home(); hold(0, 10);
    tap(UB_HOME); hold(0, 10);
    CHECK(ui_mode == M_LIST, "beta 64: HOME, the preset list");
    ui_turn(1, 0); hold(0, UI_BACK + 100u); ui_render();
    CHECK(ui_mode == M_CHAIN && cur_preset == 9, "beta 64: the list goes back, no preset loaded");
    ui_action(UA_MIDI); hold(0, 10);
    CHECK(ui_mode == M_MIDI, "beta 64: SETTINGS open");
    hold(0, UI_BACK + 100u); ui_render();
    CHECK(ui_mode == M_CHAIN, "beta 64: SETTINGS left as it was goes back");
    ui_action(UA_MIDI); hold(0, 3000); mid_in_n++; hold(0, 3000);
    CHECK(ui_mode == M_MIDI, "beta 64: SETTINGS waits while a controller sends");
    hold(0, 2100);
    CHECK(ui_mode == M_CHAIN, "beta 64: then back");
    ui_action(UA_MIDI); hold(0, 10); ui_turn(1, 0); hold(0, UI_BACK + 500u);
    CHECK(ui_mode == M_MIDI, "beta 64: a row of SETTINGS set: it stays");
    ui_turn(-1, 0); tap(UB_HOME); hold(0, 10);
    ui_action(UA_TUNER); hold(0, UI_BACK + 500u);
    CHECK(ui_mode == M_TUNER, "beta 64: the tuner never goes by itself");
    tap(UB_HOME); hold(0, 10);
    PRESET.on[PX_B_DELAY] = on0; PRESET.p[PX_B_DELAY][0] = p0;
    load_preset(9); cur_preset = 9; ui_home(); hold(0, 10); full();
    /* the LEVEL row under the chain (the user: the scene's volume at hand on the main screen, with the knob): the knob's last
     * stop, a step back from the chain's first block; PUSH sets it (amber), the knob 0.3 dB a detent, 1.5 dB turned fast; PUSH or
     * HOME done, or 5 s without a touch; PUSH held and the knob: at once, nothing at the release; each scene its own level */
    ui_order_fix(); ui_lv = 0; ui_pt = 0; ui_blk = PRESET.order[0]; ui_render();
    const uint8_t l0 = PRESET.p[PX_B_GATE][PX_PATCH_LEVEL];
    ui_turn(-1, 0); hold(0, 10); ui_render(); shot(d, "b64_level_selected");
    CHECK(ui_lv == 1u && !ui_pt && ui_mode == M_CHAIN, "beta 64: LEVEL, a step back from the chain's first block");
    CHECK(count_col(4, LV_Y, 60, 23, WHT) > 0 && !count_col(0, GR_Y0, 240, GR_Y1 - GR_Y0, WHT), "beta 64: LEVEL white, no block ringed");
    ui_turn(1, 0); hold(0, 10);
    CHECK(!ui_lv && ui_blk == PRESET.order[0], "beta 64: a step on, the first block again");
    ui_turn(-1, 0); tap(UB_PUSH); hold(0, 10);
    CHECK(ui_lv == 2u && ui_mode == M_CHAIN, "beta 64: PUSH on LEVEL: its setting, no page");
    ui_turn(1, 0); hold(0, 10); ui_render(); shot(d, "b64_level_setting");
    CHECK(PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] == l0 + 1u && ui_dirty(), "beta 64: the knob: 0.3 dB up, EDITED");
    CHECK(count_col(4, LV_Y, 60, 23, UI_ACC) > 0 && count_col(150, LV_Y, 82, 23, UI_ACC) > 0, "beta 64: LEVEL and its value amber");
    ui_turn(-1, 1); hold(0, 10);
    CHECK(PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] == l0 - 4u, "beta 64: turned fast, 1.5 dB a detent");
    tap(UB_PUSH); hold(0, 10); ui_render();
    CHECK(ui_lv == 1u && !count_col(150, LV_Y, 82, 23, UI_ACC), "beta 64: PUSH again: done, LEVEL still selected");
    ui_turn(1, 0); hold(0, 10);
    CHECK(!ui_lv && PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] == l0 - 4u, "beta 64: then the knob walks the chain");
    ui_turn(-1, 0); tap(UB_PUSH); hold(0, UI_BACK - 100u);
    CHECK(ui_lv == 2u, "beta 64: the setting waits while the level is looked at");
    ui_turn(1, 0); hold(0, UI_BACK - 100u);
    CHECK(ui_lv == 2u, "beta 64: a turn, the count starts again");
    hold(0, 200);
    CHECK(ui_lv == 1u && ui_mode == M_CHAIN, "beta 64: 5 s without a touch: done");
    tap(UB_PUSH); hold(0, 10); tap(UB_HOME); hold(0, 10);
    CHECK(ui_lv == 1u && ui_mode == M_CHAIN, "beta 64: HOME ends the setting, no preset list");
    tap(UB_HOME); hold(0, 10);
    CHECK(ui_mode == M_LIST, "beta 64: HOME again, the list as always");
    tap(UB_HOME); hold(0, 10);
    {
        const uint8_t l1 = PRESET.p[PX_B_GATE][PX_PATCH_LEVEL];
        hold(1u << UB_PUSH, 100); ui_turn(1, 0); ui_turn(1, 0); hold(1u << UB_PUSH, UI_HOLD_PUSH + 200u); hold(0, 10);
        CHECK(PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] == l1 + 2u && ui_lv == 1u && ui_mode == M_CHAIN,
              "beta 64: PUSH held and the knob on LEVEL: the level at once, no setting or SAVE at the release");
    }
    PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] = 0; ui_render();
    {
        char t[12]; t[0] = 0;
        px_param_text(PX_B_GATE, PRESET.type[PX_B_GATE], PX_PATCH_LEVEL, 100, t);
        CHECK(ft_width(&FT_MD, t) <= ft_width(&FT_MD, "+15.0 DB"), "beta 64: the widest level fits its place");
    }
    ui_enter_block(PX_B_DELAY); hold(0, 10); ui_home(); hold(0, 10);
    CHECK(!ui_lv && ui_blk == PX_B_DELAY, "beta 64: a block's page opened: LEVEL let go, the block selected");
    load_preset(9); cur_preset = 9; ui_home(); hold(0, 10);
    px_sc.set = 3u; px_sc.cur = 0; px_sc.mask[0] = px_sc.mask[1] = (uint16_t)sc_now(); sc_snap_put(0); sc_snap_put(1);
    ui_order_fix(); ui_lv = 0; ui_pt = 0; ui_blk = PRESET.order[0];
    ui_turn(-1, 0); tap(UB_PUSH); ui_turn(1, 1); hold(0, 10);
    const uint8_t s1 = PRESET.p[PX_B_GATE][PX_PATCH_LEVEL];
    ui_scene_recall(1); hold(0, 10); full(); shot(d, "b64_level_scene2");
    CHECK(PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] == s1 - 5u && ui_lv == 2u, "beta 64: scene 2, its own level; the setting goes on");
    ui_turn(-1, 0); hold(0, 10);
    ui_scene_recall(0); hold(0, 10);
    CHECK(PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] == s1, "beta 64: scene 1, its level as set");
    ui_scene_recall(1); hold(0, 10);
    CHECK(PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] == s1 - 6u, "beta 64: scene 2, its level as set");
    px_live = 2; hold(0, 10);
    CHECK(ui_lv == 1u, "beta 64: another view of PLAY: the setting done");
    px_live = 0; ui_lv = 0; px_sr.flags = 0; memset(&px_sc_tab[9], 0, sizeof px_sc_tab[9]);
    load_preset(9); cur_preset = 9; ui_home(); hold(0, 10); full();
    return 0;
}
/* ettorebox beta 60: SCENES' view (px_live 2) has a top of its own, for playing live (ui.h draw_play_top leaves it to draw_live's
 * sv_rows): the preset's number and name in one row, EDITED at its right (beta 64: no amp); small, what a press of the Chocolate's
 * A-D does in the scene playing, two by two, each in its colour (a block's while it is on, dark while off; the boost red while on),
 * a letter dark when its number is OFF; EXP and the expression pedal's job, or NO NUMBER (EXP CC) while EXP CC is OFF; the line
 * at y 112; the scene tiles from y 122, LONG A..LONG D under their names, nothing where that long number is OFF. Every pixel
 * drawn: coming into the view, leaving it, coming back from a block page, the boost's background */
static int scenes_top(const char *d)
{
    const uint32_t y1 = P_NUM_Y + 2u, ya = P_NUM_Y + 29u, yc = P_NUM_Y + 47u, ye = P_NUM_Y + 65u;
    const uint32_t ul = T_Y0 + 2u + 27u, ul2 = T_Y0 + 2u + 50u + 27u;   /* (the tiles' lines under: scenes 1-2, 3-4) */
    px_live = 0; px_sc_feet = 0; px_g6 = PX_G6_DEF; px_boost = 0;
    memset(&px_sc_tab[9], 0, sizeof px_sc_tab[9]);
    ui_home(); load_preset(9); cur_preset = 9; hold(0, 10); full();
    px_sw_clear(0);                                    /* (scene 1's own switches: A the DELAY on/off, B scene 2, C TAP, D HOLD
                                                        * the REVERB; the pedal on DELAY's third setting, two jobs) */
    px_sr.sw[0][3u * PX_SW_A] = (uint8_t)(PX_J_ON << 4 | PX_B_DELAY);
    px_sr.sw[0][3u * (PX_SW_A + 1u)] = (uint8_t)(PX_J_SCENE << 4); px_sr.sw[0][3u * (PX_SW_A + 1u) + 1u] = 1u;
    px_sr.sw[0][3u * (PX_SW_A + 2u)] = (uint8_t)(PX_J_TAP << 4);
    px_sr.sw[0][3u * (PX_SW_A + 3u)] = (uint8_t)(PX_J_HOLD << 4 | PX_B_REVERB);
    px_sr.sw[0][PX_SW_EXP] = (uint8_t)(PX_E_SET << 4 | PX_B_DELAY); px_sr.sw[0][PX_SW_EXP + 1u] = (uint8_t)(2u | PX_E_DUAL);
    px_sr.sw[0][PX_SW_EXP + 2u] = 20u; px_sr.sw[0][PX_SW_EXP + 3u] = 80u;
    px_g6.exp_cc = 117u;
    PRESET.on[PX_B_DELAY] = 1; PRESET.on[PX_B_REVERB] = 0;
    px_live = 2; hold(0, 10); full(); shot(d, "scenes_top");
    CHECK(ui_live() && px_sc.cur == 0u && px_sw_job(0, PX_SW_A) == PX_J_ON && ui_dirty(), "scenes top: SCENES' view, scene 1 its own switches (EDITED)");
    CHECK(count_col(4, y1, 30, 23, UI_ACC) > 0 && count_col(34, y1, 120, 23, UI_TXT) > 0 && count_col(150, P_NUM_Y + 6u, 86, 15, UI_ACC) > 0,
          "scenes top: row 1, the number amber, the name, EDITED amber at the right");
    CHECK(count_col(4, ya, 13, 15, UI_ACC) > 0 && count_col(18, ya, 100, 15, BLK_COL[PX_B_DELAY]) > 0,
          "scenes top: A, its letter amber, its job (DLY and its model) in the DELAY's colour, on");
    CHECK(count_col(122, ya, 13, 15, UI_ACC) > 0 && count_col(136, ya, 100, 15, UI_TXT) > 0 && count_col(18, yc, 100, 15, UI_TXT) > 0,
          "scenes top: B's SCENE 2 and C's TAP and its tempo");
    CHECK(count_col(136, yc, 100, 15, UI_DIM) > 0 && !count_col(136, yc, 100, 15, BLK_COL[PX_B_REVERB]),
          "scenes top: D's REV HOLD dark (the REVERB off)");
    CHECK(count_col(4, ye, 34, 15, UI_ACC) > 0 && count_col(40, ye, 196, 15, UI_TXT) > 0, "scenes top: EXP, its job (DLY's setting + VOL)");
    CHECK(count_col(16, P_NAME_Y + 36u, 208, 1, C_LINE) == 208, "scenes top: the line at y 112");
    /* (x 236-239: the two-job pedal's line at the screen's edge, test build 51, red while the DELAY is on: none of the rows there) */
    CHECK(count_col(0, P_NUM_Y, 236, y1 - P_NUM_Y, UI_BG) == (int)(236u * (y1 - P_NUM_Y)) &&
          count_col(0, y1 + 23u, 236, ya - y1 - 23u, UI_BG) == (int)(236u * (ya - y1 - 23u)) &&
          count_col(0, ya + 15u, 236, yc - ya - 15u, UI_BG) == (int)(236u * (yc - ya - 15u)) &&
          count_col(0, yc + 15u, 236, ye - yc - 15u, UI_BG) == (int)(236u * (ye - yc - 15u)) &&
          count_col(0, ye + 15u, 236, P_NAME_Y + 36u - ye - 15u, UI_BG) == (int)(236u * (P_NAME_Y + 36u - ye - 15u)) &&
          count_col(0, P_NAME_Y + 37u, 236, T_Y0 - P_NAME_Y - 37u, UI_BG) == (int)(236u * (T_Y0 - P_NAME_Y - 37u)) &&
          count_col(0, P_NUM_Y, 4, P_NAME_Y + 36u - P_NUM_Y, UI_BG) == (int)(4u * (P_NAME_Y + 36u - P_NUM_Y)) &&
          count_col(236, P_NUM_Y, 4, T_Y0 - P_NUM_Y, RED) == (int)(4u * (T_Y0 - P_NUM_Y)),
          "scenes top: the rows apart (nothing between them, at the left edge or by the line), the edge's red line beside them");
    CHECK(count_col(8, ul, 107, 15, BLK) > 0 && count_col(125, ul2, 107, 15, UI_TXT) > 0,
          "scenes top: the tiles say LONG A (scene 1, playing: dark on amber) .. LONG D");
    {   /* the texts it draws: A-D's jobs in 100 px, EXP's in 196 (ft_box leaves out what does not fit) */
        char t[40]; uint16_t c;
        for (uint32_t i = 0; i < 4u; i++) { sv_job(PX_SW_A + i, t, &c); if (ft_width(&FT_SM, t) > 100u) { printf("scenes top: \"%s\" does not fit\n", t); return 1; } }
        t[0] = 0; sw_exp_text(t, 196u);
        CHECK(ft_width(&FT_SM, t) <= 196u && strstr(t, " + VOL") && ft_width(&FT_SM, "NO NUMBER (EXP CC)") <= 196u, "scenes top: EXP's texts fit");
    }
    ui_action(UA_SAVE); save_confirm(); hold(0, 10); ui_render(); shot(d, "scenes_top_saved");
    CHECK(!ui_dirty() && !count_col(150, P_NUM_Y + 6u, 86, 15, UI_ACC) && !count_col(150, P_NUM_Y + 6u, 86, 15, UI_DIM),
          "scenes top: saved, EDITED gone, nothing in its place (beta 64: no amp)");
    px_g6.choc[1] = 0xFFu; px_g6.lng[3] = 0xFFu; px_g6.exp_cc = 0xFFu;
    hold(0, 10); ui_render(); shot(d, "scenes_top_offs");
    CHECK(count_col(122, ya, 13, 15, UI_DIM) > 0 && !count_col(122, ya, 13, 15, UI_ACC), "scenes top: CHOC B OFF, its letter dark");
    CHECK(!count_col(4, ye, 236, 15, UI_ACC) && !count_col(40, ye, 196, 15, UI_TXT) && count_col(40, ye, 196, 15, UI_DIM) > 0,
          "scenes top: EXP CC OFF: EXP dark, NO NUMBER (EXP CC)");
    CHECK(!count_col(125, ul2, 107, 15, UI_TXT) && count_col(8, ul, 107, 15, BLK) > 0, "scenes top: LONG D OFF: nothing under SCENE 4");
    ui_sw_do(PX_SW_A, T); hold(0, 10); ui_render();    /* (A's press: the DELAY off) */
    CHECK(!PRESET.on[PX_B_DELAY] && !count_col(18, ya, 100, 15, BLK_COL[PX_B_DELAY]) && count_col(18, ya, 100, 15, UI_DIM) > 0,
          "scenes top: A's press, the DELAY off: its job dark");
    ui_sw_do(PX_SW_A + 1u, T); hold(0, 10); ui_render(); shot(d, "scenes_top_scene_2");   /* (B's press: scene 2, new, its
                                                        * switches those of scene 1) */
    CHECK(px_sc.cur == 1u && count_col(136, ya, 100, 15, UI_ACC) > 0 && count_col(125, ul, 107, 15, BLK) > 0,
          "scenes top: B's press: scene 2 plays, B's SCENE 2 amber, its tile lit");
    px_sr.sw[1][3u * PX_SW_A] = 0; px_g6.base[3u * PX_SW_A] = (uint8_t)(PX_J_BOOST << 4);   /* (A the base's, the boost; off) */
    hold(0, 10); ui_render();
    CHECK(count_col(18, ya, 100, 15, UI_DIM) > 0 && !count_col(18, ya, 100, 15, RED), "scenes top: A the base's BOOST: BOOST +6, dark while off");
    poison(); px_boost = 1; hold(0, 10); ui_render(); shot(d, "scenes_top_boost_on");   /* (another background: all drawn again) */
    CHECK(ui_bg_now == UI_BOOST_BG && count_col(18, ya, 100, 15, RED) > 0, "scenes top: the boost on: A's BOOST +6 red, on dark red");
    px_boost = 0; hold(0, 10); ui_render();
    tap(UB_AMP); hold(0, 10); ui_render();             /* (the AMP's page over the screen, then back) */
    CHECK(ui_mode == M_BLOCK && ui_blk == PX_B_AMP, "scenes top: the AMP's page");
    poison(); tap(UB_HOME); hold(0, 10); ui_render(); shot(d, "scenes_top_back");
    CHECK(ui_mode == M_CHAIN && ui_live() && count_col(4, y1, 30, 23, UI_ACC) > 0 && count_col(16, P_NAME_Y + 36u, 208, 1, C_LINE) == 208,
          "scenes top: HOME, back in SCENES' view, its top drawn again");
    poison(); px_live = 0; hold(0, 10); ui_render(); shot(d, "scenes_top_left_for_chain");
    CHECK(!ui_live() && count_col(6, P_NUM_Y, 84, 45, UI_ACC) > 0, "scenes top: PLAY VIEW CHAIN: the big number again");
    poison(); px_live = 2; hold(0, 10); ui_render(); shot(d, "scenes_top_again");
    CHECK(ui_live() && count_col(0, P_NAME_Y + 37u, 236, T_Y0 - P_NAME_Y - 37u, UI_BG) == (int)(236u * (T_Y0 - P_NAME_Y - 37u)) &&
          count_col(4, y1, 30, 23, UI_ACC) > 0, "scenes top: SCENES' view again");
    px_g6 = PX_G6_DEF; px_boost = 0;
    saved_ok[9] = 0; uis_sr_ok[9] = 0; memset(&px_sc_tab[9], 0, sizeof px_sc_tab[9]); st_gen++;
    px_live = 0; ui_home(); load_preset(9); hold(0, 10); full();
    return 0;
}
/* test build 41: the USB footswitch's notes on the footer (px_usbhost.h pxu_note): PLAY across the footer, a block page in the
 * hint's box beside the load figure; an overload's instruction first; the hint back when the note ends */
/* test build 51, beta 56: a two-job pedal, the scene's (its EXP job on a block's setting, + VOL): the line at the screen's right
 * edge green while the block is off (the pedal is the volume), red while it is on; the engine told the block; each scene its own */
static int two_jobs(const char *d)
{
    const int all = (int)(EXL_W * (F_Y - S_H - 8u));
#define EXL_N(c) count_col(EXL_X, S_H + 4u, EXL_W, F_Y - S_H - 8u, c)
    const uint8_t keep_cc = px_g6.exp_cc;
    px_live = 0; px_sc_feet = 0; px_g6.exp_cc = 0xFFu;
    memset(&px_sc_tab[9], 0, sizeof px_sc_tab[9]);
    ui_home(); load_preset(9); cur_preset = 9; hold(0, 10); full();
    CHECK(px_sw_dual(0) < 0 && uis_dual == -1 && EXL_N(GRN) == 0 && EXL_N(RED) == 0,
          "two jobs: a scene without one: no line, the engine told none");
    {   /* ettorebox beta 64: the line for the pedal's every job, once EXP CC has a number: AUTO green while it is the volume, red
         * while a WAH or a WHAMMY has it; a setting red while its block is on, none while off; NOTHING none */
        const uint8_t st = PRESET.type[PX_B_SFX], so = PRESET.on[PX_B_SFX], pt = PRESET.type[PX_B_PITCH], po = PRESET.on[PX_B_PITCH];
        PRESET.on[PX_B_SFX] = 0; PRESET.on[PX_B_PITCH] = 0; hold(0, 10); full();
        CHECK(px_sw_exp_job(0) == PX_E_AUTO && EXL_N(GRN) == 0, "the line (beta 64): AUTO without EXP CC: none");
        px_g6.exp_cc = 11u; hold(0, 10); full(); shot(d, "exp_line_auto_volume");
        CHECK(ui_exp_job() == 0 && EXL_N(GRN) == all, "the line (beta 64): AUTO, no wah, no whammy: green, the volume");
        PRESET.type[PX_B_SFX] = PX_SFX_WAH; PRESET.on[PX_B_SFX] = 1; hold(0, 10); full(); shot(d, "exp_line_auto_wah");
        CHECK(ui_exp_job() == 1 && EXL_N(RED) == all, "the line (beta 64): AUTO, a WAH on: red");
        PRESET.type[PX_B_SFX] = PX_SFX_LFOWAH; hold(0, 10); full();
        CHECK(ui_exp_job() == 1 && EXL_N(RED) == all, "the line (beta 64): AUTO, an AUTO WAH on: red");
        PRESET.on[PX_B_SFX] = 0; PRESET.type[PX_B_PITCH] = PX_PIT_WHAMMY; PRESET.on[PX_B_PITCH] = 1; hold(0, 10); full();
        CHECK(ui_exp_job() == 1 && EXL_N(RED) == all, "the line (beta 64): AUTO, a WHAMMY on: red");
        ui_enter_block(PX_B_DELAY); hold(0, 10); ui_render(); shot(d, "exp_line_block_page");
        CHECK(EXL_N(RED) > 0, "the line (beta 64): on a block page too");
        ui_home(); hold(0, 10); full();
        PRESET.on[PX_B_PITCH] = 0;
        px_sw_clear(0);
        px_sr.sw[0][PX_SW_EXP] = (uint8_t)(PX_E_SET << 4 | PX_B_DELAY); px_sr.sw[0][PX_SW_EXP + 1u] = 0;
        PRESET.on[PX_B_DELAY] = 1; hold(0, 10); full();
        CHECK(ui_exp_job() == 1 && EXL_N(RED) == all, "the line (beta 64): a DELAY setting, the DELAY on: red");
        PRESET.on[PX_B_DELAY] = 0; hold(0, 10); full();
        CHECK(ui_exp_job() < 0 && EXL_N(RED) == 0 && EXL_N(GRN) == 0, "the line (beta 64): its block off: none");
        px_sr.sw[0][PX_SW_EXP] = (uint8_t)(PX_E_NONE << 4); hold(0, 10); full();
        CHECK(ui_exp_job() < 0 && EXL_N(RED) == 0 && EXL_N(GRN) == 0, "the line (beta 64): NOTHING: none");
        PRESET.type[PX_B_SFX] = st; PRESET.on[PX_B_SFX] = so; PRESET.type[PX_B_PITCH] = pt; PRESET.on[PX_B_PITCH] = po;
    }
    PRESET.type[PX_B_SFX] = PX_SFX_WAH; PRESET.on[PX_B_SFX] = 0;
    px_sw_clear(0);
    px_sr.sw[0][PX_SW_EXP] = (uint8_t)(PX_E_SET << 4 | PX_B_SFX); px_sr.sw[0][PX_SW_EXP + 1u] = PX_E_DUAL;
    px_midi_dual_sync(cur_preset);
    hold(0, 10); full(); shot(d, "two_jobs_play_green");
    CHECK(uis_dual == PX_B_SFX && ui_exp_job() == 0 && count_col(EXL_X, S_H + 4u, EXL_W, F_Y - S_H - 8u, GRN) == all,
          "two jobs: the pedal on the WAH's PEDAL + VOL, SFX off: the engine told, the line green (the volume)");
    PRESET.on[PX_B_SFX] = 1; hold(0, 10); full(); shot(d, "two_jobs_play_red");
    CHECK(ui_exp_job() == 1 && count_col(EXL_X, S_H + 4u, EXL_W, F_Y - S_H - 8u, RED) == all, "two jobs: SFX on: red (the pedal is the wah)");
    PRESET.on[PX_B_SFX] = 0;
    ui_scene_recall(1); hold(0, 10); full();           /* (SCENE 2, new: SCENE 1's switches) */
    CHECK(px_sw_dual(1) == PX_B_SFX && uis_dual == PX_B_SFX, "two jobs: a new scene keeps the one left's pedal");
    px_sr.sw[1][PX_SW_EXP] = (uint8_t)(PX_E_NONE << 4); px_midi_dual_sync(cur_preset);
    hold(0, 10); full(); shot(d, "two_jobs_scene_2_none");
    CHECK(uis_dual == -1 && count_col(EXL_X, S_H + 4u, EXL_W, F_Y - S_H - 8u, GRN) == 0, "two jobs: SCENE 2's pedal does nothing: no line");
    ui_scene_recall(0); hold(0, 10); full();
    CHECK(uis_dual == PX_B_SFX && count_col(EXL_X, S_H + 4u, EXL_W, F_Y - S_H - 8u, GRN) == all, "two jobs: SCENE 1 again: its own, green");
    px_sr.sw[0][PX_SW_EXP] = (uint8_t)(PX_E_SET << 4 | PX_B_GATE);
    CHECK(px_sw_exp_job(0) == PX_E_AUTO && px_sw_dual(0) < 0, "two jobs: never PRESET LVL's (the GATE's): read as the pedal's own");
    load_preset(10); cur_preset = 10; hold(0, 10); full(); shot(d, "two_jobs_other_preset");
    CHECK(uis_dual == -1 && px_sw_exp_job(px_sc.cur) == PX_E_AUTO && EXL_N(ui_exp_job() ? RED : GRN) == all,
          "two jobs: another preset: the engine told none, the line AUTO's (beta 64)");
    memset(&px_sc_tab[9], 0, sizeof px_sc_tab[9]);
    load_preset(9); cur_preset = 9; ui_home(); hold(0, 10);
    px_g6.exp_cc = keep_cc;
#undef EXL_N
    return 0;
}
/* ---- test build 53: the GT page is the preset's input: GTR TONE, PICKUP, INPUT; a scene's tone over the preset's ---- */
static int gt_tone(void) { return (int)px_gt_tone(PRESET.p[PX_B_GATE][PX_GT_TONE]); }
static int gt_input(const char *d)
{
    learn_saved = 0;
    px_live = 0; px_inz = 1; px_pickup = 0; px_in_db = -10;          /* SETTINGS: SMOOTH, SINGLE, -10 dB */
    ui_home(); load_preset(9); cur_preset = 9; px_sc.set = 0; hold(0, 10); full();
    CHECK(PRESET.p[PX_B_GATE][PX_GT_TONE] == 0 && PRESET.p[PX_B_GATE][PX_GT_INPUT] == 0, "GT input: a factory preset has 0 in both: SETTINGS'");
    {
        const px_in_t w = px_in_eff(&PRESET, 0, 0);
        CHECK(w.inz == 1 && w.pickup == 0 && w.db == -10, "GT input: SETTINGS' own where the preset asks nothing");
    }
    ui_enter_block(PX_B_GATE); ui_item = 0; hold(0, 10); ui_render(); shot(d, "gt_input_page");
    CHECK(ui_nitems() == 8 && E_P0 + 6u * UI_ROW_S <= F_Y - 2u, "GT input: six rows, 25 px each, above the footer");
    CHECK(count_col(0, E_P0 + 5u * UI_ROW_S + 1u, 240, UI_ROW_S - 2u, UI_TXT) > 0, "GT input: INPUT, the sixth row, drawn");
    for (int i = 0; i < 4; i++) ui_turn(1, 0);                       /* MODEL, THRESH, RELEASE, PRESET LVL, GTR TONE */
    CHECK(ui_item == 2u + PX_GT_TONE, "GT input: the knob walks down to GTR TONE");
    tap(UB_PUSH); CHECK(ui_mode == M_EDIT, "GT input: PUSH edits GTR TONE");
    ui_turn(-1, 0); CHECK(PRESET.p[PX_B_GATE][PX_GT_TONE] == 0, "GT input: SETTINGS first: the knob stops there");
    ui_turn(1, 0); CHECK(gt_tone() == 1, "GT input: one detent, one item: BRIGHT");
    for (int i = 0; i < 20; i++) ui_turn(1, 1);
    CHECK(gt_tone() == 9, "GT input: turned on fast, one item a detent all the same: MUDDY, the last, where it stops");
    for (int i = 0; i < 5; i++) ui_turn(-1, 0);
    CHECK(gt_tone() == 4, "GT input: five back: WARM");
    hold(0, 10); ui_render(); shot(d, "gt_input_tone_warm");
    tap(UB_PUSH); ui_turn(1, 0); tap(UB_PUSH);                       /* PICKUP */
    CHECK(ui_mode == M_EDIT && ui_item == 3u + PX_GT_TONE, "GT input: PICKUP, the next row");
    ui_turn(1, 0); ui_turn(1, 0); ui_turn(1, 0); ui_turn(1, 0);
    CHECK(px_gt_pickup(PRESET.p[PX_B_GATE][PX_GT_TONE]) == 3 && gt_tone() == 4, "GT input: P90, the last; the tone kept (one setting holds both)");
    ui_turn(-1, 0);
    CHECK(px_gt_pickup(PRESET.p[PX_B_GATE][PX_GT_TONE]) == 2, "GT input: back one: HUMBUCK");
    tap(UB_PUSH); ui_turn(1, 0); tap(UB_PUSH);                       /* INPUT */
    CHECK(ui_mode == M_EDIT && ui_item == 2u + PX_GT_INPUT + 1u, "GT input: INPUT, the last row");
    for (int i = 0; i < 14; i++) ui_turn(1, 0);
    CHECK(PRESET.p[PX_B_GATE][PX_GT_INPUT] == 14, "GT input: 14 detents: +3 DB");
    hold(0, 10); ui_render(); shot(d, "gt_input_input_plus3");
    {
        const px_in_t w = px_in_eff(&PRESET, 0, 0);
        CHECK(w.inz == PX_INZ_ORDER[3] && w.pickup == 1 && w.db == 3, "GT input: the preset's WARM, HUMBUCK, +3 dB over SETTINGS'");
        char b[16];
        ui_gt_text((int)PX_GT_TONE, 0, b); CHECK(!strcmp(b, "SETTINGS"), "GT input: 0 reads SETTINGS");
        ui_gt_text((int)PX_GT_TONE, 4, b); CHECK(!strcmp(b, "WARM"), "GT input: the tones by their sound");
        ui_gt_text((int)PX_GT_TONE + 1, 2, b); CHECK(!strcmp(b, "HUMBUCK"), "GT input: the pickups by name");
        ui_gt_text((int)PX_GT_INPUT + 1, 14, b); CHECK(!strcmp(b, "+3 DB"), "GT input: INPUT in dB");
        ui_gt_text((int)PX_GT_INPUT + 1, 1, b); CHECK(!strcmp(b, "-10 DB"), "GT input: INPUT from -10 DB");
        ui_gt_text((int)PX_GT_INPUT + 1, 11, b); CHECK(!strcmp(b, "0 DB"), "GT input: 0 DB");
        CHECK(ft_width(&FT_MD, "SETTINGS") <= 230u - E_LIST_X && ft_width(&FT_MD, "HUMBUCK") <= 230u - E_LIST_X &&
              ft_width(&FT_SM, "GTR TONE") < E_LIST_X - BAR_X, "GT input: the texts fit their boxes");
    }
    tap(UB_PUSH); ui_turn(-1, 0); ui_turn(-1, 0);                     /* (GTR TONE, selected) */
    hold(1u << UB_FX, 850); hold(0, 10);
    CHECK(ui_mode == M_MIDI, "GT input: hold FX on GTR TONE: SETTINGS, as on every row but INPUT (beta 56: nothing learned on a row)");
    midi_close(); ui_enter_block(PX_B_GATE); ui_item = 2u + PX_GT_TONE; hold(0, 10); full();
    ui_turn(1, 0); ui_turn(1, 0); hold(0, 2600);                       /* (INPUT again) */
    {   /* the input check, this patch's INPUT +3 DB: the footer says what to do */
        char t[40]; uint16_t c = 0;
        uis_pk = 0.0f; hold(0, 3100); ui_render();
        CHECK(ui_learn_line(t, &c) && !strcmp(t, "PLAY HARD TO CHECK"), "input check: nothing played: PLAY HARD TO CHECK");
        uis_pk = 0.05f; hold(0, 50); ui_render(); shot(d, "gt_input_check_low");
        if (!(ui_learn_line(t, &c) && !strncmp(t, "LOW +13 DB", 10) && c == UI_ACC)) printf("(%s)\n", t);
        CHECK(!strncmp(t, "LOW +13 DB", 10) && c == UI_ACC, "input check: peaks of 0.05 at +3 DB: LOW +13 DB, in amber");
        uis_pk = 0.2f; hold(0, 50);
        CHECK(ui_learn_line(t, &c) && !strncmp(t, "GOOD", 4) && c == GRN, "input check: 0.2: GOOD, in green");
        uis_pk = 0.6f; hold(0, 50);
        CHECK(ui_learn_line(t, &c) && !strncmp(t, "HOT -9 DB", 9), "input check: 0.6: HOT -9 DB");
        CHECK(ft_width(&FT_SM, t) <= ST_X - 4u, "input check: the line fits the footer's box");
        uis_pk = 0.98f; hold(0, 50); ui_render(); shot(d, "gt_input_check_clips");
        CHECK(ui_learn_line(t, &c) && !strcmp(t, "CLIPS: GUITAR DOWN") && c == RED, "input check: the converter clips: the guitar's volume, in red");
        uis_pk = 0.0f; hold(0, 3100);
    }
    {   /* hold FX on INPUT: the page; nothing set until PUSH */
        hold(1u << UB_FX, 850); hold(0, 10); ui_render(); shot(d, "gt_input_check_listen");
        CHECK(ui_mode == M_GAIN && ig.step == IG_LISTEN && !ig.from && !ig.scene, "input check: hold FX on INPUT: its page, PLAY HARD");
        hold(0, 2000);
        CHECK(ig.step == IG_LISTEN && !ig.t0, "input check: it waits for the first note");
        uis_pk = 0.05f; hold(0, 1000); ui_render();
        CHECK(ig.t0 && ig.step == IG_LISTEN, "input check: listening from the first note");
        hold(0, 3100); ui_render(); shot(d, "gt_input_check_result_low");
        CHECK(ig.step == IG_RESULT && ig.v == IC_LOW && ig.chg == 13 && PRESET.p[PX_B_GATE][PX_GT_INPUT] == 14,
              "input check: after 4 s: LOW, +13 DB, nothing set yet");
        tap(UB_PUSH); hold(0, 10); ui_render(); shot(d, "gt_input_check_set");
        CHECK(ui_mode == M_BLOCK && ui_item == 3u + PX_GT_INPUT && PRESET.p[PX_B_GATE][PX_GT_INPUT] == 21 && ul.note == UL_INSET,
              "input check: PUSH: the patch's INPUT to +10 DB (its end), back on the row, INPUT SET +10 DB");
        uis_pk = 0.0f; hold(0, 3100);
        hold(1u << UB_FX, 850); hold(0, 10); uis_pk = 0.6f; hold(0, 4200);
        CHECK(ui_mode == M_GAIN && ig.step == IG_RESULT && ig.v == IC_HOT, "input check: 0.6 at +10 DB: HOT");
        tap(UB_HOME); hold(0, 10);
        CHECK(ui_mode == M_BLOCK && PRESET.p[PX_B_GATE][PX_GT_INPUT] == 21, "input check: HOME: nothing changed");
        uis_pk = 0.0f; hold(0, 3100);
        hold(1u << UB_FX, 850); hold(0, 15100); ui_render(); shot(d, "gt_input_check_nothing");
        CHECK(ig.step == IG_RESULT && ig.v == IC_QUIET, "input check: 15 s of nothing: NOTHING HEARD");
        tap(UB_PUSH); hold(0, 10);
        CHECK(ui_mode == M_BLOCK && PRESET.p[PX_B_GATE][PX_GT_INPUT] == 21, "input check: PUSH there: back, nothing changed");
    }
    {   /* a scene playing: the knob picks the patch or the scene; the scene's step, a change until SAVE, which keeps it */
        px_sc.set = 3u; px_sc.cur = 1; px_sc.mask[0] = px_sc.mask[1] = (uint16_t)sc_now(); px_si = 0;
        px_sc_tab[9] = px_sc; px_si_put(9, 0);
        hold(1u << UB_FX, 850); hold(0, 10);
        CHECK(ui_mode == M_GAIN && ig.scene == 2, "input check: SCENE 2 playing: its page knows it");
        uis_pk = 0.05f; hold(0, 4200); ui_render();
        CHECK(ig.step == IG_RESULT && ig.v == IC_LOW && ig.chg == 6 && !ig.where, "input check: LOW +6, for the patch to begin with");
        ui_turn(1, 0); hold(0, 10); ui_render(); shot(d, "gt_input_check_scene");
        CHECK(ig.where == 1, "input check: the knob: this scene");
        tap(UB_PUSH); hold(0, 10);
        CHECK(ui_mode == M_BLOCK && px_si_step(px_si, 1) == 4 && px_scene_in_db() == 6 && PRESET.p[PX_B_GATE][PX_GT_INPUT] == 21 &&
              px_si != px_si_get(9), "input check: SCENE 2 +6 DB over the patch, the patch as it was: a change until SAVE");
        const px_in_t w = px_in_eff(&PRESET, px_scene_tone(), px_scene_in_db());
        CHECK(w.db == 16, "input check: SCENE 2 plays at the patch's +10 and its +6: +16 DB");
        uis_pk = 0.0f; hold(0, 3100);
        ui_home(); hold(0, 10); hold(1u << UB_PUSH, 850); hold(0, 5); tap(UB_PUSH); hold(0, 10);
        CHECK(px_si_get(9) == px_si && px_si_step(px_si_get(9), 1) == 4, "input check: SAVE keeps SCENE 2's step");
        px_si = 0; px_si_put(9, 0); px_sc.set = 0; px_sc_tab[9].set = 0;
        PRESET.p[PX_B_GATE][PX_GT_INPUT] = 14;
    }
    {   /* SETTINGS' INPUT: every preset on SETTINGS; hold FX there too; leaving saves it, as any change there */
        ui_home(); hold(0, 10); px_in_db = -10;
        midi_open(); while (mi_row != MI_INPUT) midi_next();
        const int s0 = midi_saved;
        uis_pk = 0.05f; hold(0, 50); midi_draw(); shot(d, "settings_input_check");
        hold(1u << UB_FX, 850); hold(0, 10);
        CHECK(ui_mode == M_GAIN && ig.from == 1, "input check: from SETTINGS' INPUT");
        hold(0, 4200);
        CHECK(ig.step == IG_RESULT && ig.v == IC_LOW, "input check: LOW from SETTINGS too");
        tap(UB_PUSH); hold(0, 10);
        CHECK(ui_mode == M_MIDI && mi_row == MI_INPUT && px_in_db == 10, "input check: SETTINGS' INPUT to +10 DB, back on its row");
        midi_close();
        CHECK(midi_saved == s0 + 1, "input check: leaving SETTINGS saves it");
        px_in_db = -10; uis_pk = 0.0f; hold(0, 3100);
        ui_enter_block(PX_B_GATE); ui_item = 0; hold(0, 10);
    }
    px_cc_build();
    CHECK(px_cc_tab[36].kind == PXM_NONE && px_cc_tab[37].kind == PXM_NONE && px_cc_tab[35].kind == PXM_PARAM,
          "GT input: CC 36 and 37 are no Control Change; 35 (PRESET LVL) still is");
    {   /* scenes: SCENE 2's own NATURAL over the preset's WARM; kept when the scene playing stores its blocks, and by SAVE */
        px_sc.set = 3u; px_sc.cur = 0; px_sc.mask[0] = (uint16_t)sc_now();
        px_sc.mask[1] = (uint16_t)(sc_now() | 2u << PX_SC_TONE_SH);
        CHECK(px_scene_tone() == 0, "GT input: SCENE 1 has no tone of its own: the preset's");
        ui_scene_recall(1);
        CHECK(px_sc.cur == 1 && px_scene_tone() == 2, "GT input: SCENE 2's own tone");
        const px_in_t w = px_in_eff(&PRESET, px_scene_tone(), px_scene_in_db());
        CHECK(w.inz == 0 && w.pickup == 1 && w.db == 3, "GT input: the scene's NATURAL over the preset's WARM; its PICKUP and INPUT stay");
        PRESET.on[PX_B_DELAY] ^= 1u;
        const uint32_t dl = PRESET.on[PX_B_DELAY];
        ui_scene_recall(0);
        CHECK(px_sc_tone(px_sc.mask[1]) == 2 && (px_sc.mask[1] >> PX_B_DELAY & 1u) == dl, "GT input: SCENE 2 kept what was switched, and its tone");
        ui_scene_recall(1); ui_home(); hold(0, 10);
        hold(1u << UB_PUSH, 850); hold(0, 5); tap(UB_PUSH); hold(0, 10);
        CHECK(px_sc_tone(px_sc_tab[9].mask[1]) == 2 && px_sc_tab[9].cur == 1, "GT input: SAVE writes SCENE 2 with its tone");
    }
    px_inz = 0; px_pickup = 0; px_in_db = 0; px_sc.set = 0; px_sc_tab[9].set = 0; px_si = 0; px_si_put(9, 0); uis_pk = 0.0f;
    load_preset(9); cur_preset = 9; ui_home(); hold(0, 10);
    return 0;
}
static int usb_notes(const char *d)
{
    static const uint32_t N[] = {PXU_OK, PXU_NOMIDI, PXU_LOW, PXU_LOST};
    static const char *const SHOT[] = {"play_usb_footsw_connected", "play_usb_no_midi", "play_usb_low_speed", "play_usb_footsw_lost"};
    for (uint32_t i = 0; i < 4u; i++)
        CHECK(ft_width(&FT_SM, UI_NOTE[N[i]]) <= ST_X - 2u, "a footswitch note fits a block page's hint box");
    ui_home(); load_preset(9); cur_preset = 9; usb_note = 0; full();
    /* (beta 64: PLAY's chain has no hint: under it the LEVEL row, a note on the strip in its place; the LEVEL row selected keeps
     * its place) */
#define LV_ROW() (count_col(4, LV_Y, 60, 23, UI_DIM) > 0 && !count_col(0, GR_Y1, 240, 240u - GR_Y1, UI_PANEL) && \
                  !count_col(0, GR_Y1, 240, 240u - GR_Y1, RED) && !count_col(0, GR_Y1, 240, 240u - GR_Y1, GRN))
    CHECK(LV_ROW(), "PLAY's chain: no hint under it, the LEVEL row");
    for (uint32_t i = 0; i < 4u; i++) {
        usb_note = N[i]; ui_render(); shot(d, SHOT[i]);
        CHECK(count_col(0, F_Y + 3u, 240, 15, N[i] == PXU_OK ? GRN : RED) > 0 && count_col(0, F_Y, 240, 3, UI_PANEL) == 240 * 3,
              "PLAY: the note in its colour, on the footer's strip");
    }
    ui_lv = 1; ui_render(); shot(d, "play_usb_lost_level_selected");
    CHECK(count_col(4, LV_Y, 60, 23, WHT) > 0 && !count_col(0, GR_Y1, 240, 240u - GR_Y1, UI_PANEL) && !count_col(0, GR_Y1, 240, 240u - GR_Y1, RED),
          "PLAY: the LEVEL row selected keeps its place over the note");
    ui_lv = 0; ui_render();
    CHECK(count_col(0, F_Y + 3u, 240, 15, RED) > 0, "  the note back once it is left");
    usb_note = 0; ui_render();
    CHECK(LV_ROW(), "PLAY: the note ends, the LEVEL row back under the chain");
    ui_blk = PX_B_DELAY; ui_mode = M_BLOCK; ui_item = 0; full();
    const int corner = count_col(ST_X, F_Y + 3u, ST_W, 15, UI_DIM);
    usb_note = PXU_LOST; ui_render(); shot(d, "edit_usb_footsw_lost");
    CHECK(count_col(0, F_Y + 3u, ST_X - 2u, 15, RED) > 0 && count_col(ST_X, F_Y + 3u, ST_W, 15, UI_DIM) == corner && corner > 0,
          "a block page: the note in the hint's box, the load figure kept");
    ui_home(); full(); ui_status("PEAK 150%", UI_ST_BYPASS); ui_render(); shot(d, "play_usb_lost_overload");
    CHECK(count_col(0, F_Y + 3u, 240, 15, WHT) > 0 && count_col(0, F_Y + 3u, 240, 15, RED) == 0,
          "an overload's instruction goes before the footswitch's note");
    ui_status("DSP 42%", UI_ST_NORM); ui_render();
    CHECK(count_col(0, F_Y + 3u, 240, 15, RED) > 0, "  and the note comes back after it");
    usb_note = 0; full();
    return 0;
}
/* ettorebox beta 54: the footswitches' modes. Both, let go within 0.7 s: the next mode, PLAY's next view (CHAIN the presets,
 * SWITCHES the STOMP, SCENES), the three in turn in every preset; held 0.7 s: the tuner. Beta 62: PRESETS steps the presets and
 * nothing else; STOMP does each footswitch's job (the scene's own, else the base's: FOOT L BOOST and FOOT R TAP at first), and one
 * with none does nothing; SCENES steps the scenes, and with none stored does nothing (none made). A mode this preset has nothing
 * for says (EMPTY) in amber */
static void feet_both(uint32_t first, uint32_t ms)     /* (the first footswitch, the other 40 ms later, both let go after ms) */
{
    hold(1u << first, 40); hold(3u, ms); hold(0, 10);
}
static int feet_modes(const char *d)
{
    static const char *const T[] = {"FOOTSW: SCENES (EMPTY)", "FOOTSW: STOMP (EMPTY)", "FOOTSW: SCENES", "FOOTSW: STOMP"};
    px_preset_t was;
    for (uint32_t i = 0; i < sizeof T / sizeof T[0]; i++) CHECK(ft_width(&FT_SM, T[i]) <= ST_X - 2u, "feet: the notes fit a block page's hint box");
    px_live = 0; px_sc_feet = 0; px_g6 = PX_G6_DEF; px_boost = 0;
    memset(&px_sc_tab[12], 0, sizeof px_sc_tab[12]); memset(&px_sc_tab[13], 0, sizeof px_sc_tab[13]);
    ui_home(); load_preset(12); cur_preset = 12; hold(0, 3000); full();
    CHECK(!ui_pad_on(), "feet: preset 12 has no PAD on");
    /* PRESETS: the presets, nothing else (the base's BOOST is STOMP's) */
    tap(UB_FSUP); hold(0, 300);
    CHECK(cur_preset == 13u && !px_boost, "feet: PRESETS: the right footswitch, the next preset");
    tap(UB_FSDN); hold(0, 300);
    CHECK(cur_preset == 12u && !px_boost, "feet: PRESETS: the left, back to 12, no boost");
    /* no scene, no switch of its own: STOMP has the base's jobs; SCENES none */
    feet_both(UB_FSUP, 60); ui_render(); shot(d, "feet_stomp_base");
    CHECK(px_live == 1u && cur_preset == 12u && ui_mode == M_CHAIN && ui_live() && ul.note == UL_FEET && ul.cc == 1u && footer_has(GRN),
          "feet: both, let go: the step taken back; STOMP with the base's BOOST and TAP (not EMPTY), the seven tiles");
    hold(0, 2600);
    tap(UB_FSDN); hold(0, 300);
    CHECK(px_boost && cur_preset == 12u, "feet: STOMP: the left, the base's BOOST: on, the preset kept");
    tap(UB_FSDN); hold(0, 300);
    CHECK(!px_boost && cur_preset == 12u, "feet: STOMP: the left again: the boost off");
    tap_n = 0; pxt_set(500.0f, 0, 0u);
    tap(UB_FSUP); hold(0, 355); tap(UB_FSUP); hold(0, 100);
    CHECK(pxt_bpm() == 150u && cur_preset == 12u, "feet: STOMP: the right, the base's TAP: two taps 400 ms apart, 150 BPM, no preset's step");
    hold(0, 2600);
    feet_both(UB_FSUP, 60); ui_render(); shot(d, "feet_scenes_empty");
    CHECK(px_live == 2u && cur_preset == 12u && ui_live() && ul.cc == (2u | 4u) && footer_has(UI_ACC) && !footer_has(GRN) &&
          !px_sc.set && !ui_dirty(), "feet: both again: SCENES, none stored: (EMPTY), its tiles; the right's tap taken back, no scene made");
    hold(0, 2600);
    was = PRESET;
    tap(UB_FSUP); hold(0, 300); tap(UB_FSDN); hold(0, 300);
    CHECK(cur_preset == 12u && !px_sc.set && !ui_dirty() && !memcmp(&was, &PRESET, sizeof was),
          "feet: SCENES with none: both footswitches do nothing (no preset's step, no scene made)");
    px_sc_feet = 1;
    tap(UB_FSUP); hold(0, 300);
    CHECK(cur_preset == 13u, "feet: SCENES with SCENE FOOTSW on PRESETS: the next preset");
    tap(UB_FSDN); hold(0, 300); px_sc_feet = 0;
    feet_both(UB_FSDN, 60); ui_render();
    CHECK(px_live == 0u && cur_preset == 12u && ul.cc == 0u && footer_has(GRN) && !px_sc.set,
          "feet: both a third time (the first footswitch did nothing): PRESETS");
    hold(0, 2600);
    /* the base cleared: STOMP (EMPTY), and there the footswitches do nothing */
    memset(px_g6.base, 0, 3u * PX_SW_N);
    feet_both(UB_FSUP, 60); ui_render(); shot(d, "feet_stomp_empty");
    CHECK(px_live == 1u && ul.cc == (1u | 4u) && footer_has(UI_ACC) && cur_preset == 12u, "feet: no jobs anywhere: STOMP (EMPTY)");
    hold(0, 2600);
    was = PRESET;
    tap(UB_FSUP); hold(0, 300); tap(UB_FSDN); hold(0, 300);
    CHECK(cur_preset == 12u && !memcmp(&was, &PRESET, sizeof was) && !px_boost, "feet: STOMP (EMPTY): the footswitches do nothing");
    px_g6 = PX_G6_DEF;
    feet_both(UB_FSUP, 60); hold(0, 2600);
    feet_both(UB_FSUP, 60); hold(0, 2600);
    CHECK(px_live == 0u && cur_preset == 12u, "feet: round to PRESETS");
    /* the scene's own switches (the SWITCHES page sets them; here at once, stored with the preset): FOOT L on DRIVE */
    px_sw_clear(0); px_sr.sw[0][0] = (uint8_t)(PX_J_ON << 4 | PX_B_DRIVE);
    (void)st_save(12, &PRESET); st_gen++; px_sr_loaded();
    feet_both(UB_FSDN, 60); full(); shot(d, "feet_stomp");
    CHECK(px_live == 1u && cur_preset == 12u && ul.note == UL_FEET && ul.cc == 1u && ui_live() && px_sw_job(0, 0) == PX_J_ON,
          "feet: both: STOMP, FOOTSW: STOMP, the scene's switches");
    PRESET.on[PX_B_DRIVE] = 0;
    tap(UB_FSDN); hold(0, 10);
    CHECK(PRESET.on[PX_B_DRIVE] && cur_preset == 12u && !px_boost, "feet: STOMP: the left, its own DRIVE on (not the base's BOOST), the preset kept");
    tap(UB_FSDN); hold(0, 10); ui_render(); shot(d, "feet_stomp_off");
    CHECK(!PRESET.on[PX_B_DRIVE] && cur_preset == 12u, "feet: STOMP: the left again: DRIVE off");
    px_sr.sw[0][3] = (uint8_t)(PX_J_NOTHING << 4);
    was = PRESET;
    tap(UB_FSUP); hold(0, 300);
    CHECK(cur_preset == 12u && px_live == 1u && !memcmp(&was, &PRESET, sizeof was), "feet: STOMP: the right on NOTHING here: nothing");
    px_sr.sw[0][3] = 0;
    /* both, the left first: its switch taken back exactly; the next mode, no scene here: SCENES (EMPTY), then PRESETS */
    PRESET.on[PX_B_DRIVE] = 1;
    feet_both(UB_FSDN, 60);
    CHECK(PRESET.on[PX_B_DRIVE] == 1 && px_live == 2u && ul.cc == (2u | 4u) && cur_preset == 12u,
          "feet: both in STOMP: the left's switch taken back as it was; no scene: SCENES (EMPTY)");
    hold(0, 2600);
    feet_both(UB_FSUP, 60);
    CHECK(px_live == 0u && ul.cc == 0u && cur_preset == 12u && !px_sc.set, "feet: both again: PRESETS, no scene made");
    /* held 0.7 s: the tuner, the mode kept */
    feet_both(UB_FSUP, 750);
    CHECK(ui_mode == M_TUNER && cur_preset == 12u && px_live == 0u, "feet: both held 0.7 s: the tuner, the mode kept");
    tap(UB_HOME); hold(0, 10);
    CHECK(ui_mode == M_CHAIN, "feet: HOME leaves the tuner");
    /* scenes stored: the round is PRESETS, STOMP, SCENES, PRESETS */
    px_sc.set = 3u; px_sc.cur = 0; px_sc.mask[0] = (uint16_t)sc_now(); px_sc.mask[1] = (uint16_t)(sc_now() ^ 1u << PX_B_MOD);
    px_sc_tab[12] = px_sc;
    for (uint32_t k = 0; k < 3u; k++) {
        feet_both(UB_FSUP, 60);
        CHECK(px_live == (k + 1u) % 3u && ul.cc == (k + 1u) % 3u && cur_preset == 12u && px_sc.cur == 0u,
              "feet: with scenes: PRESETS, STOMP, SCENES, PRESETS; each first step taken back");
    }
    /* FOOT R on SCENE 2 in SCENE 1, on SCENE 1 in SCENE 2: in STOMP to SCENE 2 and back; a scene sets every block's on and off */
    px_sr.sw[0][3] = (uint8_t)(PX_J_SCENE << 4); px_sr.sw[0][4] = 1;
    px_sw_clear(1); px_sr.sw[1][3] = (uint8_t)(PX_J_SCENE << 4); px_sr.sw[1][4] = 0;
    px_live = 1u; ui_home(); hold(0, 10);
    const uint8_t mod = PRESET.on[PX_B_MOD];
    full(); shot(d, "feet_stomp_scene");
    tap(UB_FSUP); hold(0, 10);
    CHECK(px_sc.cur == 1u && PRESET.on[PX_B_MOD] == !mod && cur_preset == 12u, "feet: STOMP: the right: SCENE 2, its MOD");
    tap(UB_FSUP); hold(0, 10);
    CHECK(px_sc.cur == 0u && PRESET.on[PX_B_MOD] == mod, "feet: STOMP: the right in SCENE 2 (its own: SCENE 1): back to SCENE 1");
    feet_both(UB_FSUP, 60);
    CHECK(px_sc.cur == 0u && px_live == 2u && ul.cc == 2u, "feet: both, the right first: its scene taken back, then SCENES");
    hold(0, 2600);
    px_live = 0; px_g6 = PX_G6_DEF; memset(&px_sc_tab[12], 0, sizeof px_sc_tab[12]); memset(&px_sc_tab[13], 0, sizeof px_sc_tab[13]);
    saved_ok[12] = 0; uis_sr_ok[12] = 0; st_gen++;
    ui_home(); load_preset(12); full();
    return 0;
}
#endif

#if PX_OWN_FX
/* ettorebox beta 55: TIME and RATE go on past 100 into note values, one a detent, TIME's values past its top passed by; a scene's
 * FOOT L on TAP (beta 56: the SWITCHES page) taps the tempo in STOMP: the footer says TEMPO, PLAY's SWITCHES view has its tile;
 * a tap does not make the preset EDITED; SAVE keeps the tempo with a preset that has a note value, and its load brings it back
 * (one without leaves the tempo as it is) */
static int tempo_notes(const char *d)
{
    int i;
    CHECK(ft_width(&FT_SM, "TEMPO 300 BPM") <= ST_X - 2u, "tempo: the note fits a block page's hint box");
    learn_saved = 0;
    px_live = 0; px_sc_feet = 0;
    memset(&px_sc_tab[14], 0, sizeof px_sc_tab[14]);
    ui_home(); load_preset(14); cur_preset = 14; hold(0, 3000);
    PRESET.on[PX_B_DELAY] = 1; PRESET.type[PX_B_DELAY] = PX_DLY_DIGITAL; PRESET.on[PX_B_MOD] = 1; PRESET.type[PX_B_MOD] = PX_MOD_OPTOTREM;
    saved[14] = PRESET; saved_ok[14] = 1; uis_bpm[14] = 0; st_gen++;
    /* TIME: up past its top into the notes, one a detent at any speed, back down to its top */
    const int cap = px_dly_value_for_ms(PX_DLY_DIGITAL, 1e6f);
    ui_blk = PX_B_DELAY; ui_mode = M_EDIT; ui_item = 2; PRESET.p[PX_B_DELAY][0] = (uint8_t)(cap > 3 ? cap - 3 : 0); full();
    ui_turn(1, 1); CHECK(PRESET.p[PX_B_DELAY][0] == cap, "tempo: TIME turned fast stops at its top first");
    ui_turn(1, 1); CHECK(PRESET.p[PX_B_DELAY][0] == 101, "tempo: then 1/16");
    for (i = 0; i < 3; i++) ui_turn(1, 1);
    ui_render(); shot(d, "tempo_time_note");
    CHECK(PRESET.p[PX_B_DELAY][0] == 104 && uc.val[0] == 104, "tempo: one note a detent, turned fast too (1/4T), and drawn");
    for (i = 0; i < 9; i++) ui_turn(1, 0);
    CHECK(PRESET.p[PX_B_DELAY][0] == 108, "tempo: TIME's last note 1/2");
    for (i = 0; i < 8; i++) ui_turn(-1, 1);
    CHECK(PRESET.p[PX_B_DELAY][0] == cap, "tempo: down from 1/16, TIME's top");
    PRESET.p[PX_B_DELAY][0] = 80; ui_turn(1, 0);
    CHECK(PRESET.p[PX_B_DELAY][0] == (cap <= 80 ? 101 : 81), "tempo: from a value past TIME's top, up: 1/16");
    /* RATE: OPTO TREMOLO's to 4 BARS; ROTARY's SPEED none */
    ui_blk = PX_B_MOD; ui_item = 2; PRESET.p[PX_B_MOD][0] = 100; ui_turn(1, 0); ui_turn(1, 0);
    CHECK(PRESET.p[PX_B_MOD][0] == 102, "tempo: RATE past 100: 1/8T");
    PRESET.type[PX_B_MOD] = PX_MOD_ROTARY; PRESET.p[PX_B_MOD][0] = 100; ui_turn(1, 0);
    CHECK(PRESET.p[PX_B_MOD][0] == 100, "tempo: ROTARY's SPEED takes none");
    PRESET.p[PX_B_MOD][0] = 105; full();
    CHECK(uc.val[0] == 100, "tempo: a note value kept from another model shows as 100 there");
    PRESET.type[PX_B_MOD] = PX_MOD_OPTOTREM; PRESET.p[PX_B_MOD][0] = 103;
    PRESET.p[PX_B_DELAY][0] = 105;                        /* (1/8., 1/8: the preset has note values) */
    saved[14] = PRESET; st_gen++;
    /* the scene's FOOT L on TAP, stored with the preset */
    px_sw_clear(0); px_sr.sw[0][0] = (uint8_t)(PX_J_TAP << 4);
    saved[14] = PRESET; uis_sr[14] = px_sr; uis_sr[14].slot = 14; uis_sr_ok[14] = 1; st_gen++; px_sr_loaded();
    /* STOMP: the left footswitch taps; the footer says the tempo, the tile shows it; not EDITED */
    ui_home(); hold(0, 10);
    feet_both(UB_FSDN, 60); hold(0, 2600); full();
    CHECK(px_live == 1u && ui_live() && px_sw_job(0, 0) == PX_J_TAP, "tempo: STOMP: FOOT L's tile, TAP");
    tap_n = 0; pxt_set(500.0f, 0, 0u);
    tap(UB_FSDN); hold(0, 455); tap(UB_FSDN); hold(0, 455); tap(UB_FSDN); hold(0, 100);
    ui_render(); shot(d, "tempo_stomp_tap");
    CHECK(pxt.ms > 495.0f && pxt.ms < 505.0f && pxt.down_seq == pxt.seq && ul.note == UL_TAP && footer_has(GRN) && cur_preset == 14u,
          "tempo: three taps 500 ms apart: 120 BPM, the downbeat on the last, TEMPO in the footer, no preset's step");
    hold(0, 2100);                                    /* (a pause: the taps start over) */
    tap(UB_FSDN); hold(0, 355); tap(UB_FSDN); hold(0, 100); ui_render();
    CHECK(pxt_bpm() == 150u && tile_is(0, "TAP", "150 BPM", C_OFF, UI_TXT) && !ui_dirty(),
          "tempo: after a pause, two taps 400 ms apart: 150 BPM, the tile shows it; a tap is no edit");
    /* SAVE keeps it; another preset without a note value leaves it; its own comes back */
    pxt_set(500.0f, 0, 0u);
    CHECK(st_save(14, &PRESET) == 0 && st_tempo(14) == 120u, "tempo: SAVE keeps 120 BPM with a preset that has a note value");
    pxt_set(60000.0f / 90.0f, 0, 0u);
    cur_preset = 3; load_preset(3);
    CHECK(pxt_bpm() == 90u, "tempo: a preset without one leaves the tempo as it is");
    cur_preset = 14; load_preset(14);
    CHECK(pxt_bpm() == 120u, "tempo: preset 14 comes back at its own 120 BPM");
    PRESET.p[PX_B_DELAY][0] = 50; PRESET.p[PX_B_MOD][0] = 50;
    CHECK(st_save(14, &PRESET) == 0 && st_tempo(14) == 0u, "tempo: saved without note values: none kept");
    uis_sr_ok[14] = 0; px_live = 0; ui_home(); load_preset(14); hold(0, 3000);
    return 0;
}
/* ettorebox beta 56: the chain as Helix draws it (ui.h draw_grid) and path B. In MOVE the left footswitch puts the block held on
 * path B (a section around it), moved along it widens the section; the knob stops at the split and the merge; PUSH on one opens
 * path B's page (A and B levels, REMOVE); PUSH twice on one moves it; PUSH held and the knob turned changes the selected block's
 * model in place; SAVE keeps the section */
static int helix_grid(const char *d)
{
    px_live = 0; px_g6 = PX_G6_DEF; px_boost = 0;
    memset(&px_sc_tab[9], 0, sizeof px_sc_tab[9]);
    ui_home(); load_preset(9); cur_preset = 9; ui_pt = 0; hold(0, 10); full(); shot(d, "grid_plain");
    const int ca = ui_pos_of(PX_B_AMP);
    {
        uint32_t ya[2], yb, yr;
        gr_rows(ya, &yb, &yr);
        CHECK(!px_path_on() && ya[0] >= GR_Y0 && ya[1] + GR_BH <= GR_Y1 &&
              count_col(GR_X(ca % 6), ya[ca / 6], GR_BW, GR_BH, PRESET.on[PX_B_AMP] ? BLK_COL[PX_B_AMP] : C_OFF) > 0,
              "grid: no path B: two rows, the AMP's box on its own");
    }
    PRESET.on[PX_B_DELAY] = PRESET.on[PX_B_REVERB] = 1;
    ui_blk = PX_B_DELAY; full();
    tap(UB_PUSH); tap(UB_PUSH); hold(0, 10);
    CHECK(ui_mode == M_MOVE && ui_blk == PX_B_DELAY, "grid: PUSH twice on DELAY: MOVE");
    tap(UB_FSDN); hold(0, 10); ui_render(); shot(d, "grid_move_down");
    const int cd = ui_pos_of(PX_B_DELAY);
    CHECK(px_path_on() && px_sr.path[0] == cd && px_sr.path[1] == cd + 1 && (px_path_bm() >> PX_B_DELAY & 1u) && cur_preset == 9u,
          "grid: in MOVE the left footswitch puts DELAY on path B, a section around it, no preset's step");
    ui_turn(1, 0); hold(0, 10);                        /* (DELAY one column on: REVERB now beside it on path A) */
    const int cd2 = ui_pos_of(PX_B_DELAY), cr = ui_pos_of(PX_B_REVERB);
    CHECK(cd2 == cd + 1 && cr == cd && px_sr.path[0] == cd && px_sr.path[1] == cd + 2,
          "grid: moved along, DELAY keeps on path B and the section widens: REVERB on path A beside it");
    tap(UB_PUSH); hold(0, 10); full(); shot(d, "grid_parallel");
    {
        uint32_t ya[2], yb, yr;
        gr_rows(ya, &yb, &yr);
        CHECK(ui_mode == M_CHAIN && ui_dirty() && count_col(GR_X(cd2 % 6), yb, GR_BW, GR_BH, BLK_COL[PX_B_DELAY]) > 0 &&
              count_col(GR_X(cr % 6), ya[cr / 6], GR_BW, GR_BH, BLK_COL[PX_B_REVERB]) > 0,
              "grid: PUSH: dropped, EDITED; DELAY on path B's row, REVERB on path A's");
    }
    int i = 0;
    while (i < 30 && ui_pt != 2u) { ui_turn(1, 0); i++; }
    hold(0, 10); ui_render(); shot(d, "grid_merge_selected");
    CHECK(ui_pt == 2u, "grid: the knob stops at the merge");
    tap(UB_PUSH); hold(0, 400); ui_render(); shot(d, "path_page");
    CHECK(ui_mode == M_PATH, "grid: PUSH on the merge: path B's page");
    ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(-1, 0); tap(UB_PUSH); ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(-1, 0);
    hold(0, 10); ui_render(); shot(d, "path_page_levels");
    CHECK(px_path_lvl(0) == PX_PL_DEF - 3u && px_path_lvl(1) == PX_PL_DEF - 6u, "path B's page: path A -3 DB, path B -6 DB");
    {
        px_path_t pt; px_path_get(&pt);
        CHECK(pt.sp == cd && pt.mg == cd + 2 && (pt.bm >> PX_B_DELAY & 1u) && fabsf(pt.ga - 0.7079f) < 0.001f && fabsf(pt.gb - 0.5012f) < 0.001f,
              "path B: the engine gets the section and the gains (-3 dB, -6 dB)");
    }
    tap(UB_HOME); hold(0, 10);
    CHECK(ui_mode == M_CHAIN && ui_pt == 2u, "path B's page: HOME back to PLAY, the merge still selected");
    tap(UB_PUSH); tap(UB_PUSH); hold(0, 10);
    CHECK(ui_mode == M_MOVE && ui_pt == 2u, "grid: PUSH twice on the merge: MOVE it");
    ui_turn(1, 0); hold(0, 10);
    const int mg2 = px_sr.path[1];
    ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(-1, 0); hold(0, 10);
    CHECK(mg2 == cd + 3 - (cd + 3 > (cd / 6) * 6 + 6) && px_sr.path[1] == cd + 2, "grid: the merge moves within its half, never past path B's blocks");
    tap(UB_PUSH); hold(0, 10);
    ui_pt = 0; ui_blk = PX_B_REVERB; hold(0, 10);
    const uint8_t t0 = PRESET.type[PX_B_REVERB];
    hold(1u << UB_PUSH, 100); ui_turn(1, 0); hold(1u << UB_PUSH, 100); hold(0, 10);
    CHECK(PRESET.type[PX_B_REVERB] == (t0 + 1) % px_ntypes(PX_B_REVERB) && ui_mode == M_CHAIN,
          "grid: PUSH held and the knob turned: the selected block's next model, no page opened, no SAVE");
    ui_action(UA_SAVE); save_confirm(); hold(0, 10);
    CHECK(!ui_dirty() && uis_sr_ok[9] && uis_sr[9].path[0] == cd && uis_sr[9].path[1] == cd + 2, "grid: SAVE keeps path B");
    load_preset(10); cur_preset = 10; load_preset(9); cur_preset = 9; hold(0, 10);
    CHECK(px_path_on() && px_sr.path[0] == cd && (px_path_bm() >> PX_B_DELAY & 1u), "grid: the preset loaded again has its path B");
    ui_pt = 1; tap(UB_PUSH); hold(0, 400); tap(UB_PUSH); tap(UB_PUSH); tap(UB_PUSH); hold(0, 10);   /* (the split's page: A, B, REMOVE) */
    CHECK(ui_mode == M_CHAIN && !px_path_on() && ui_pt == 0u && ui_dirty(), "path B's page: REMOVE takes the section away");
    CHECK(ft_width(&FT_SM, "KNOB: MOVE   FOOTSW: PATH A/B") <= 240u && ft_width(&FT_SM, "A -30 DB  B -30 DB") <= 142u &&
          ft_width(&FT_SM, "MOVE A DOT: PUSH IT TWICE") <= 240u && ft_width(&FT_SM, "A BLOCK TO B: MOVE, LEFT FOOTSW") <= 240u, "grid: the texts fit");
    saved_ok[9] = 0; uis_sr_ok[9] = 0; memset(&px_sc_tab[9], 0, sizeof px_sc_tab[9]); st_gen++;
    ui_home(); load_preset(9); hold(0, 10); full();
#if !PX_AMP_FIT
    /* beta 57: no fitted amp in this image: the preset plays a NAM amp, and neither PUSH held with the knob nor the AMP's
     * model row reaches a fitted one */
    ui_pt = 0; ui_blk = PX_B_AMP; hold(0, 10);
    CHECK(PRESET.type[PX_B_AMP] == PX_AMP_NAM, "no fitted amps: the preset loaded plays a NAM amp");
    hold(1u << UB_PUSH, 100); ui_turn(1, 0); ui_turn(-1, 0); ui_turn(-1, 0); hold(1u << UB_PUSH, 100); hold(0, 10);
    CHECK(PRESET.type[PX_B_AMP] == PX_AMP_NAM && ui_mode == M_CHAIN, "no fitted amps: PUSH held and the knob on the AMP: still NAM");
    ui_mode = M_EDIT; ui_item = 0; ui_turn(1, 0); ui_turn(-1, 0); ui_turn(-1, 0); ui_turn(4, 1);
    CHECK(PRESET.type[PX_B_AMP] == PX_AMP_NAM, "no fitted amps: the AMP's model row: NAM, its only model");
    ui_home(); load_preset(9); hold(0, 10); full();
#endif
    return 0;
}
/* ettorebox beta 55: the WAH's AUTO OFF, its fifth setting: the page has five rows, OFF to begin with, one tenth of a second a
 * detent (ten: 1.0 S); the other SFX models keep their own rows */
/* ettorebox beta 56: the boost. Its press switches the boost on, the background turns dark red and "BOOST +6" takes VOL's
 * place, the engine gets the preset's level 6 dB up (px_boost_apply, px_audio.h's ui_to_px); the other footswitch soon after
 * takes it back (both: the tuner or the mode); a second press, off. BOOST STAYS off: a preset loaded starts without it; on: it
 * stays. In SETTINGS the left footswitch still moves the row. Beta 62: a switch's job, FOOT L's in the base at first (STOMP);
 * PRESETS has none */
static int boost(const char *d)
{
    px_preset_t pp;
    load_preset(9); cur_preset = 9; ui_mode = M_CHAIN; ui_item = 0; px_live = 0; px_sc_feet = 0; hold(0, 10); full();
    const uint32_t lv = PRESET.p[PX_B_GATE][PX_PATCH_LEVEL];
    px_g6 = PX_G6_DEF; px_boost = 0;
    tap(UB_FSDN); hold(0, 300);
    CHECK(!px_boost && cur_preset == 8u, "boost: PRESETS: the left footswitch steps back, no boost");
    ui_goto(9); px_live = 1; hold(0, 10); full();
    tap(UB_FSDN); hold(0, 300); ui_render(); shot(d, "boost_on");
    pp = PRESET; px_boost_apply(&pp, cur_preset);
    CHECK(px_boost && cur_preset == 9u && ui_bg_now == UI_BOOST_BG && count_col(0, S_H, 240, P_NUM_Y - S_H, UI_BOOST_BG) == 240 * (P_NUM_Y - S_H) &&
          pp.p[PX_B_GATE][PX_PATCH_LEVEL] == px_boost_level(lv, 6u) && px_boost_level(50u, 6u) == 70u,
          "boost: STOMP, FOOT L the base's BOOST: on, no preset step, the background dark red, the level 6 dB up (20 steps)");
    CHECK(count_col(0, 3, 66, 15, UI_BOOST_BG) > 300, "boost: BOOST +6 on dark red in VOL's place");
    tap(UB_FSDN); hold(0, 300); ui_render(); shot(d, "boost_off");
    pp = PRESET; px_boost_apply(&pp, cur_preset);
    CHECK(!px_boost && ui_bg_now == UI_BG0 && count_col(0, S_H, 240, P_NUM_Y - S_H, UI_BG0) == 240 * (P_NUM_Y - S_H) && pp.p[PX_B_GATE][PX_PATCH_LEVEL] == lv,
          "boost: a second press, off: the background and the level as they were");
    feet_both(UB_FSDN, 60); hold(0, 10);
    CHECK(!px_boost, "boost: both footswitches: the boost switched by the first is taken back");
    hold(0, 2600); px_live = 1; ui_mode = M_CHAIN; full();
    tap(UB_FSDN); hold(0, 300);
    CHECK(px_boost, "boost: on again");
    ui_goto(10); hold(0, 10); ui_render();
    CHECK(!px_boost && ui_bg_now == UI_BG0, "boost: BOOST STAYS off: the next preset starts without it");
    px_g6.flags |= PX_G6_KEEP;
    tap(UB_FSDN); hold(0, 300); ui_goto(11); hold(0, 10); ui_render();
    CHECK(px_boost && ui_bg_now == UI_BOOST_BG, "boost: BOOST STAYS on: it stays on in the next preset");
    px_g6.boost[11] = 1u + 12u;
    pp = PRESET; px_boost_apply(&pp, cur_preset);
    CHECK(pp.p[PX_B_GATE][PX_PATCH_LEVEL] == px_boost_level(PRESET.p[PX_B_GATE][PX_PATCH_LEVEL], 12u) &&
          px_boost_level(90u, 12u) == 127u && px_boost_level(10u, 6u) == 13u && px_boost_level(0u, 6u) == 0u,
          "boost: each preset its own amount (12 dB here); the level capped at +23 dB, the low steps 2 dB each, silence stays");
    midi_open(); midi_draw();
    tap(UB_FSDN); hold(0, 10);
    CHECK(px_boost && mi_row != 0u, "boost: in SETTINGS the left footswitch moves the row, the boost stays");
    midi_close();
    px_boost = 0; px_g6 = PX_G6_DEF; px_live = 0; hold(0, 10); full();
    return 0;
}
/* ettorebox beta 56: whole scenes. A scene keeps each block's model and settings besides its on and off: two scenes with
 * another amp and another EQ give them back at each recall; SAVE writes them; the preset loaded again gives each its own; a
 * recall is no change, an edit in a scene left behind is; the GT's GTR TONE + PICKUP and INPUT stay the preset's; a preset
 * with scenes from before 56 (no sounds kept) is not EDITED by a recall */
/* (the block whose model the scenes change: the AMP's, TWIN and 5150; beta 57's Bluetooth image has no fitted amps, so there
 * the DRIVE's, TS9 and KLON: a scene keeps any block's model the same way) */
#if PX_AMP_FIT
#define SS_B PX_B_AMP
#define SS_T1 PX_AMP_TWIN
#define SS_T2 PX_AMP_5150
#else
#define SS_B PX_B_DRIVE
#define SS_T1 PX_DRV_TS9
#define SS_T2 PX_DRV_KLON
#endif
static int scene_sounds(const char *d)
{
    px_live = 2; px_sc_feet = 0;
    ui_home(); load_preset(20); cur_preset = 20; hold(0, 10); full();
    CHECK(px_sc.set == 0u && px_sr.flags == 0u, "scene sounds: a preset without scenes");
    ui_scene_recall(0);                                /* (SCENE 1: as things are) */
    PRESET.type[SS_B] = SS_T1; PRESET.p[SS_B][0] = 30; PRESET.on[PX_B_EQ] = 1; PRESET.p[PX_B_EQ][0] = 70;
    ui_scene_recall(1);                                /* (SCENE 2: new, as things are, then its own amp and EQ) */
    PRESET.type[SS_B] = SS_T2; PRESET.p[SS_B][0] = 80; PRESET.p[PX_B_EQ][0] = 25;
    ui_scene_recall(0); hold(0, 10); full(); shot(d, "scene_sounds_1");
    CHECK(PRESET.type[SS_B] == SS_T1 && PRESET.p[SS_B][0] == 30 && PRESET.p[PX_B_EQ][0] == 70,
          "scene sounds: SCENE 1 back: its model (the AMP's TWIN, or the DRIVE's TS9; its first setting 30) and its EQ");
    ui_scene_recall(1);
    CHECK(PRESET.type[SS_B] == SS_T2 && PRESET.p[SS_B][0] == 80 && PRESET.p[PX_B_EQ][0] == 25 && ui_dirty(),
          "scene sounds: SCENE 2: its own model (5150, or KLON; 80) and EQ; EDITED (not saved)");
    ui_action(UA_SAVE); save_confirm(); hold(0, 10);
    CHECK(!ui_dirty() && uis_sr_ok[20] && (uis_sr[20].flags & 3u) == 3u, "scene sounds: SAVE writes both sounds, nothing EDITED");
    load_preset(20); hold(0, 10);
    const int two = px_sc.cur == 1u && PRESET.type[SS_B] == SS_T2;
    ui_scene_recall(0);
    CHECK(two && PRESET.type[SS_B] == SS_T1 && PRESET.p[PX_B_EQ][0] == 70 && !ui_dirty(),
          "scene sounds: loaded again: in SCENE 2 as saved; SCENE 1 recalled, its model; a recall is no change");
    PRESET.p[PX_B_EQ][0] = 71;                         /* (an edit in SCENE 1, then left) */
    ui_scene_recall(1);
    CHECK(PRESET.p[PX_B_EQ][0] == 25 && ui_dirty(), "scene sounds: an edit in a scene left behind is EDITED");
    ui_scene_recall(0);
    CHECK(PRESET.p[PX_B_EQ][0] == 71, "scene sounds: and kept in it until the preset changes");
    {
        const uint8_t pick = PRESET.p[PX_B_GATE][PX_GT_TONE], in = PRESET.p[PX_B_GATE][PX_GT_INPUT];
        PRESET.p[PX_B_GATE][PX_GT_TONE] = (uint8_t)(pick == 12u ? 13u : 12u); PRESET.p[PX_B_GATE][PX_GT_INPUT] = 7;
        ui_scene_recall(1);
        CHECK(PRESET.p[PX_B_GATE][PX_GT_TONE] != pick && PRESET.p[PX_B_GATE][PX_GT_INPUT] == 7,
              "scene sounds: the GT's GTR TONE + PICKUP and INPUT stay the preset's in every scene");
        PRESET.p[PX_B_GATE][PX_GT_TONE] = pick; PRESET.p[PX_B_GATE][PX_GT_INPUT] = in;
    }
    load_preset(21); cur_preset = 21; hold(0, 10);
    px_sc.set = 3u; px_sc.mask[0] = px_sc.mask[1] = (uint16_t)sc_now(); px_sc_tab[21] = px_sc;   /* (scenes from before 56) */
    saved[21] = PRESET; saved_ok[21] = 1; st_gen++;
    ui_scene_recall(1); ui_scene_recall(0);
    CHECK(!ui_dirty() && (px_sr.flags & 3u) == 3u, "scene sounds: a preset with scenes from before 56: a recall is no change, the sounds taken as left");
    memset(&px_sc_tab[21], 0, sizeof px_sc_tab[21]); saved_ok[20] = saved_ok[21] = 0; uis_sr_ok[20] = uis_sr_ok[21] = 0;
    px_live = 0; load_preset(9); cur_preset = 9; hold(0, 10); full();
    return 0;
}
static int wah_auto_off(const char *d)
{
    ui_home(); load_preset(9); cur_preset = 9; hold(0, 3000);
    PRESET.type[PX_B_SFX] = PX_SFX_WAH; PRESET.on[PX_B_SFX] = 1;
    ui_enter_block(PX_B_SFX); hold(0, 10); full(); shot(d, "wah_auto_off_page");
    CHECK(ui_np() == 5 && PRESET.p[PX_B_SFX][4] == 0, "wah: five settings, AUTO OFF the fifth, OFF in a factory preset");
    ui_mode = M_EDIT; ui_item = 6; full(); shot(d, "wah_auto_off_edit_off");
    for (int i = 0; i < 10; i++) ui_turn(1, 0);
    ui_render(); shot(d, "wah_auto_off_edit_1s");
    CHECK(PRESET.p[PX_B_SFX][4] == 10 && uc.val[4] == 10, "wah: AUTO OFF up ten detents: 1.0 S, and drawn");
    PRESET.type[PX_B_SFX] = PX_SFX_AUTOWAH; ui_mode = M_BLOCK; ui_item = 0; full();
    CHECK(ui_np() == 4, "wah: the ENVELOPE WAH keeps its four");
    ui_home(); load_preset(9); hold(0, 3000);
    return 0;
}
#endif
int main(int argc, char **argv)
{
    const char *d = argc > 1 ? argv[1] : ".";
    load_preset(9);
    cur_preset = 9;
    ui_blk = PX_B_AMP;
    full(); shot(d, "play");
    ui_knob(1, 0); ui_render(); shot(d, "play_knob_next_block");
    ui_knob(-1, 0); ui_push(); poison(); ui_render(); status(); shot(d, "edit_amp_model");
    ui_knob(1, 0); ui_knob(1, 0); ui_render(); shot(d, "edit_amp_gain_selected");
    ui_push(); for (int i = 0; i < 8; i++) ui_knob(1, 0); ui_render(); shot(d, "edit_amp_gain_editing");
    ui_push(); ui_home(); poison(); ui_render(); status(); shot(d, "play_edited");
    ui_enter_block(PX_B_DELAY); poison(); ui_render(); status(); shot(d, "edit_delay");
    ui_knob(1, 0); ui_render(); shot(d, "edit_delay_onoff_selected");
    ui_enter_block(PX_B_DELAY); ui_render(); shot(d, "edit_delay_off");
    ui_home(); ui_blk = PX_B_GATE; ui_mode = M_BLOCK; full(); shot(d, "edit_gate_preset_level");
    ui_home(); cur_preset = 13; load_preset(13); ui_blk = PX_B_REVERB; poison(); ui_render(); status(); shot(d, "play_smooth_lead");
    ui_move_start(); ui_knob(-1, 0); ui_render(); shot(d, "play_move");
    ui_move_cancel(); cur_preset = 23; load_preset(23); master_vol = 100; bat_mv = 3640; full(); ui_status("PEAK 97%", UI_ST_BYPASS); ui_render(); shot(d, "play_acoustic_bypass_vol100_bat12");
    bat_usb_mv = 5000; ui_render(); shot(d, "play_usb");
    bat_usb_mv = 0; bat_mv = 3920; master_vol = 80;
    save_open(); save_draw(); shot(d, "save");
    save_knob(1); save_draw(); shot(d, "save_other_slot");
    save_close(); ui_render(); status();
    tuner_open(); tuner_draw(110.5f); shot(d, "tuner_a_flat");
    {   /* v37: no battery reading: the icon shows an empty cell and "--" (it was hidden) */
        int m = bat_mv; bat_mv = 0; tuner_close(); poison(); ui_render(); status(); shot(d, "play_battery_unknown"); bat_mv = m;
        tuner_open(); tuner_draw(110.5f);
    }
    tuner_draw(110.0f); shot(d, "tuner_a_ok");
    tuner_close(); poison(); ui_render(); status(); shot(d, "play_after_tuner");
    px_midi_cfg_unpack(&mid_cfg, 0);
    midi_open(); midi_draw(); shot(d, "midi_defaults");
    midi_knob(1); midi_knob(1); midi_draw(); shot(d, "midi_channel_2");
    midi_push(); midi_knob(1); mid_usb_up = 1; mid_last[0] = PXM_CC; mid_last[1] = 25; mid_last[2] = 127; midi_draw(); shot(d, "midi_send_off_host_cc");
    midi_push(); midi_knob(1); mid_last[0] = PXM_PC; mid_last[1] = 11; midi_draw(); shot(d, "midi_clock_on_pc");
    mid_c1_off = 2; midi_draw(); shot(d, "midi_core2_off_late"); mid_c1_off = 0; midi_draw();   /* v41: the 2nd core retired */
#if !PX_OWN_FX
    /* v42: the fourth row, USB AUDIO: the setting follows the row only when the page is left */
    midi_push(); midi_knob(1); midi_draw(); shot(d, "midi_usb_audio_on");
    if (px_ua_on) { printf("midi: USB AUDIO must not change while the page is open\n"); return 1; }
#endif
#if PX_OWN_FX   /* test build 39: a fifth row, SWITCH (MOMENT / LATCH), and the controls learned on the pedal counted */
    midi_push(); midi_knob(1);
    mid_last[0] = PXM_CC; mid_last[1] = 80; mid_last[2] = 127; midi_draw(); shot(d, "midi_switch_latch");
    if (!mid_cfg.each) { printf("midi: SWITCH must turn to LATCH\n"); return 1; }
    {   /* test build 47: PLAY VIEW (CHAIN / SWITCHES, 49: / SCENES), after SWITCH, at once; 49: SCENE+SWITCH and SCENE FOOTSW */
        midi_push();
        if (mi_row != MI_LIVE || px_live) { printf("midi: PLAY VIEW must follow SWITCH, CHAIN at first\n"); return 1; }
        midi_knob(1); midi_draw(); shot(d, "midi_play_view_switches");
        if (px_live != 1u) { printf("midi: PLAY VIEW must turn to SWITCHES\n"); return 1; }
        midi_knob(1);
        if (px_live != 2u) { printf("midi: PLAY VIEW must turn to SCENES\n"); return 1; }
        midi_knob(1); midi_knob(-1);
        if (px_live != 2u) { printf("midi: PLAY VIEW must go round SCENES -> CHAIN and back\n"); return 1; }
        midi_knob(-1); midi_knob(-1);
        if (px_live) { printf("midi: PLAY VIEW must turn back to CHAIN\n"); return 1; }
        midi_push();
        if (mi_row != MI_SCFEET || px_sc_feet) { printf("midi: SCENE FOOTSW must follow PLAY VIEW, SCENES at first\n"); return 1; }
        midi_knob(1);
        if (!px_sc_feet) { printf("midi: SCENE FOOTSW must turn to PRESETS\n"); return 1; }
        midi_knob(1);
        if (px_sc_feet) { printf("midi: SCENE FOOTSW must turn back\n"); return 1; }
        if (ft_width(&FT_SM, "SCENE FOOTSW") > 140u) { printf("midi: the scene row's text must fit\n"); return 1; }
        /* test build 51: VOL PEDAL, the expression pedal's volume: AT INPUT at first, BEFORE DLY; heard at once */
        midi_push();
        if (mi_row != MI_VOLAT || px_vol_at) { printf("midi: VOL PEDAL must follow SCENE FOOTSW, AT INPUT at first\n"); return 1; }
        midi_knob(1); midi_draw(); shot(d, "midi_vol_pedal");
        if (px_vol_at != 1u || uis_place != 1) { printf("midi: VOL PEDAL must turn to BEFORE DLY, heard at once\n"); return 1; }
        midi_knob(1);
        if (px_vol_at || uis_place != 0) { printf("midi: VOL PEDAL must turn back to AT INPUT\n"); return 1; }
        if (ft_width(&FT_SM, "BEFORE DLY") > 92u || ft_width(&FT_SM, "VOL PEDAL") > 140u) { printf("midi: VOL PEDAL's texts must fit\n"); return 1; }
        /* ettorebox beta 63: CHOC BLUETOOTH, OFF at first (the pedal never looks for the Chocolate; the phone, the editor and the
         * music as before), then DOUBLE TAP PREV and DOUBLE TAP NEXT, OFF at first: the button pressed twice for the previous
         * preset and for the next, OFF or A-D, the knob skipping the other row's button: px_g6's flags, saved */
        midi_push();
        if (mi_row != MI_CHOCBT || (px_g6.flags & PX_G6_CHOCBT)) { printf("midi: CHOC BLUETOOTH must follow VOL PEDAL, OFF at first\n"); return 1; }
        midi_draw(); shot(d, "midi_choc_bt_off");
        midi_knob(1); midi_draw(); shot(d, "midi_choc_bt_on");
        if (!(px_g6.flags & PX_G6_CHOCBT)) { printf("midi: CHOC BLUETOOTH must turn ON\n"); return 1; }
        midi_knob(-1);
        if (px_g6.flags & PX_G6_CHOCBT) { printf("midi: CHOC BLUETOOTH must turn back OFF\n"); return 1; }
        midi_push();
        if (mi_row != MI_TWP || px_twice_btn(PX_G6_TWP) || px_twice_btn(PX_G6_TWN)) { printf("midi: DOUBLE TAP PREV must follow, both OFF at first\n"); return 1; }
        midi_draw(); shot(d, "midi_twice_prev_off");
        midi_knob(1); midi_draw(); shot(d, "midi_twice_prev_a");
        if (px_twice_btn(PX_G6_TWP) != 1u) { printf("midi: DOUBLE TAP PREV must step to A\n"); return 1; }
        midi_knob(-1); midi_knob(-1);
        if (px_twice_btn(PX_G6_TWP) != 4u) { printf("midi: DOUBLE TAP PREV must go round OFF -> D\n"); return 1; }
        midi_push();
        if (mi_row != MI_TWN || px_twice_btn(PX_G6_TWN)) { printf("midi: DOUBLE TAP NEXT must follow, OFF\n"); return 1; }
        midi_knob(-1);
        if (px_twice_btn(PX_G6_TWN) != 3u || px_twice_btn(PX_G6_TWP) != 4u) { printf("midi: DOUBLE TAP NEXT must skip D (the previous's): C\n"); return 1; }
        midi_knob(1);
        if (px_twice_btn(PX_G6_TWN) != 0u) { printf("midi: DOUBLE TAP NEXT must skip D again, up to OFF\n"); return 1; }
        px_g6.base[3u * (PX_SW_A + 3u)] = (uint8_t)(PX_J_TAP << 4);   /* (D taps the tempo, as the user's) */
        mi_row = MI_TWP; midi_draw(); shot(d, "midi_twice_prev_d_tap");
        px_g6.base[3u * (PX_SW_A + 3u)] = 0;
        mi_row = MI_TWN; midi_knob(1); midi_knob(1); midi_draw(); shot(d, "midi_twice_next_b");
        if (px_twice_btn(PX_G6_TWN) != 2u || (px_g6.flags & 0xFCu) != (4u << PX_G6_TWP | 2u << PX_G6_TWN)) { printf("midi: DOUBLE TAP NEXT must be B, the flags D and B\n"); return 1; }
        {
            const char *const L[] = {"CHOC BLUETOOTH", "DOUBLE TAP PREV", "DOUBLE TAP NEXT"};
            const char *const H[] = {"NOT LINKED: PHONE, MUSIC STAY", "THE PEDAL LINKS IT BY ITSELF", "OFF: EACH BUTTON ITS OWN JOB",
                                     "A TWICE: THE PREVIOUS PRESET", "D TWICE: THE NEXT PRESET", "NOT WHILE D TAPS THE TEMPO",
                                     "NOT WHILE D HOLDS A BLOCK", "NOT WHILE D STEPS PRESETS"};
            for (uint32_t k = 0; k < 3u; k++)
                if (ft_width(&FT_SM, L[k]) > 140u) { printf("midi: \"%s\" is %u px, the names 140\n", L[k], ft_width(&FT_SM, L[k])); return 1; }
            for (uint32_t k = 0; k < 8u; k++)
                if (ft_width(&FT_SM, H[k]) > 236u) { printf("midi: \"%s\" is %u px, the line 236\n", H[k], ft_width(&FT_SM, H[k])); return 1; }
        }
        px_g6.flags &= PX_G6_KEEP;                     /* (none again, as the tests after these expect) */
        mi_row = MI_TWN;
        /* ettorebox beta 56: the controller: CHOC A-D (CC 1-4 at first), EXP CC, what the pedal sends at its heel and toe
         * (0, 127). A number by the knob (OFF, 0..125), or the last message's, holding FX; the heel and the toe never the same.
         * Beta 60: LONG A-D after CHOC D (the numbers the Chocolate sends for its long presses, CC 51-54 at first), by the knob
         * and holding FX as CHOC's; then EXP CC, OFF at first (no number until set) */
        midi_push();
        if (mi_row != MI_CHOCA || px_g6.choc[0] != 1u) { printf("midi: CHOC A must follow DOUBLE TAP NEXT, CC 1 at first\n"); return 1; }
        midi_knob(-1); midi_knob(-1);
        if (px_g6.choc[0] != 0xFFu) { printf("midi: CHOC A must step down to OFF\n"); return 1; }
        midi_knob(-1);
        if (px_g6.choc[0] != 125u) { printf("midi: CHOC A must go round OFF -> 125 (126 and 127 are the footswitches')\n"); return 1; }
        mid_last[0] = PXM_CC; mid_last[1] = 20; mid_last[2] = 127;
        ui_action(UA_MIDI); midi_draw(); shot(d, "midi_choc_a_taken");
        if (px_g6.choc[0] != 20u) { printf("midi: holding FX on CHOC A must take the last message's CC 20\n"); return 1; }
        midi_push(); midi_push(); midi_push(); midi_push();
        if (mi_row != MI_LONGA || MI_LONGA != MI_CHOCD + 1u || px_g6.lng[0] != 51u || px_g6.lng[1] != 52u || px_g6.lng[2] != 53u ||
            px_g6.lng[3] != 54u) {
            printf("midi: LONG A must follow CHOC D, LONG A-D on CC 51-54 at first\n"); return 1;
        }
        midi_draw(); shot(d, "midi_long_a");
        if (!count_col(4, 36, 232, 120, UI_TXT)) { printf("midi: the LONG rows must be drawn\n"); return 1; }
        midi_knob(1);
        if (px_g6.lng[0] != 52u) { printf("midi: LONG A must step up by one, CC 52\n"); return 1; }
        for (int i = 0; i < 53; i++) midi_knob(-1);
        if (px_g6.lng[0] != 0xFFu) { printf("midi: LONG A must step down past CC 0 to OFF\n"); return 1; }
        midi_draw(); shot(d, "midi_long_a_off");
        midi_knob(-1);
        if (px_g6.lng[0] != 125u) { printf("midi: LONG A must go round OFF -> 125 (126 and 127 are the footswitches')\n"); return 1; }
        mid_last[0] = PXM_CC; mid_last[1] = 90; mid_last[2] = 127;
        ui_action(UA_MIDI); midi_draw(); shot(d, "midi_long_a_taken");
        if (px_g6.lng[0] != 90u || px_g6.choc[0] != 20u) { printf("midi: holding FX on LONG A must take the last message's CC 90 (CHOC A kept)\n"); return 1; }
        mid_last[1] = 126; ui_action(UA_MIDI);
        if (px_g6.lng[0] != 90u) { printf("midi: holding FX on LONG A must not take CC 126 (the left footswitch's)\n"); return 1; }
        midi_push();
        mid_last[0] = PXM_PC; mid_last[1] = 7; ui_action(UA_MIDI);
        if (mi_row != MI_LONGB || px_g6.lng[1] != 52u) { printf("midi: LONG B must follow LONG A, and holding FX must not take a Program Change\n"); return 1; }
        midi_knob(-1);
        if (px_g6.lng[1] != 51u || px_g6.lng[0] != 90u) { printf("midi: LONG B must step on its own\n"); return 1; }
        midi_push(); midi_push();
        if (mi_row != MI_LONGD || MI_LONGD != MI_LONGA + 3u) { printf("midi: LONG C and LONG D must follow\n"); return 1; }
        if (ft_width(&FT_SM, "LONG A") > 140u || ft_width(&FT_SM, "LONG D") > 140u) { printf("midi: the LONG rows' names must fit\n"); return 1; }
        midi_push();
        if (mi_row != MI_EXPCC || MI_EXPCC != MI_LONGD + 1u || px_g6.exp_cc != 0xFFu) { printf("midi: EXP CC must follow LONG D, OFF at first\n"); return 1; }
        midi_draw(); shot(d, "midi_exp_cc_off");
        mid_last[0] = PXM_CC; mid_last[1] = 117; mid_last[2] = 64; ui_action(UA_MIDI);
        if (px_g6.exp_cc != 117u) { printf("midi: holding FX on EXP CC must take the pedal's CC 117\n"); return 1; }
        midi_push();
        mid_last[1] = 117; mid_last[2] = 9; ui_action(UA_MIDI);
        if (mi_row != MI_EXPLO || px_g6.exp_lo != 9u) { printf("midi: EXP HEEL must take the pedal's value holding FX\n"); return 1; }
        midi_push();
        ui_action(UA_MIDI);
        if (px_g6.exp_hi != 127u) { printf("midi: EXP TOE must never take the heel's value\n"); return 1; }
        mid_last[2] = 110; ui_action(UA_MIDI); midi_draw(); shot(d, "midi_exp_toe_taken");
        if (px_g6.exp_hi != 110u) { printf("midi: EXP TOE must take the pedal's value holding FX\n"); return 1; }
        mid_last[1] = 7; mid_last[2] = 50; ui_action(UA_MIDI);
        if (px_g6.exp_hi != 110u) { printf("midi: EXP TOE must take only the expression pedal's own number\n"); return 1; }
        for (int i = 0; i < 200; i++) midi_knob(-1);
        if (px_g6.exp_hi != 0u || !px_g6_valid(&px_g6)) { printf("midi: EXP TOE must step past the heel down to 0, still valid\n"); return 1; }
        if (ft_width(&FT_SM, "HOLD FX TAKES CC 117 = 127") > 236u || ft_width(&FT_SM, "PRESS IT, THEN HOLD FX") > 236u ||
            ft_width(&FT_SM, "CC 125") > 92u) {
            printf("midi: the controller rows' texts must fit\n"); return 1;
        }
        px_g6 = PX_G6_DEF;
        /* ettorebox beta 64: WAH SWEET SPOT, after EXP TOE: EVEN at first, then 20% .. 80% by 5 (EVEN again under 20), heard at
         * once (the engine's px_wah_spot), saved on leaving; the line under the rows says it in the user's words */
        midi_push();
        if (mi_row != MI_WAHSPOT || MI_WAHSPOT != MI_EXPHI + 1u || px_wahspot) { printf("midi: WAH SWEET SPOT must follow EXP TOE, EVEN at first\n"); return 1; }
        midi_draw(); shot(d, "midi_wah_spot_even");
        {
            const uint32_t g0 = mi_g6_orig;
            midi_knob(1);
            if (px_wahspot != 20u || uis_wah != 20) { printf("midi: WAH SWEET SPOT from EVEN: 20%%, heard at once\n"); return 1; }
            for (int i = 0; i < 9; i++) midi_knob(1);
            midi_draw(); shot(d, "midi_wah_spot_65");
            if (px_wahspot != 65u || uis_wah != 65 || mi_g6_sum() == g0) { printf("midi: WAH SWEET SPOT 65%%, a change SETTINGS saves\n"); return 1; }
            for (int i = 0; i < 10; i++) midi_knob(1);
            if (px_wahspot != 80u) { printf("midi: WAH SWEET SPOT must stop at 80%%\n"); return 1; }
            for (int i = 0; i < 20; i++) midi_knob(-1);
            if (px_wahspot != 0u || uis_wah != 0 || mi_g6_sum() != g0) { printf("midi: WAH SWEET SPOT under 20%%: EVEN again\n"); return 1; }
            if (ft_width(&FT_SM, "MOST SENSITIVE AT 80%") > 236u || ft_width(&FT_SM, "EVEN ALL ALONG THE PEDAL") > 236u) {
                printf("midi: WAH SWEET SPOT's line must fit\n"); return 1;
            }
            px_wahspot = 0;
        }
        /* ettorebox beta 62: BASE SWITCHES, after EXP TOE: PUSH opens the SWITCHES page on the base (each switch's job in every
         * preset, a scene's own over it): the same rows and lists without BASE, NOTHING first; HOME back to SETTINGS on the next
         * row, and leaving SETTINGS writes it; the knob there does nothing. Beta 56: the boost's rows: whether it stays across
         * presets (OFF), this preset's amount (+6 DB by default, 0 to 12) */
        midi_push();
        if (mi_row != MI_BASE || px_sw_job_of(px_g6.base) != PX_J_BOOST || px_sw_job_of(px_g6.base + 3u) != PX_J_TAP) {
            printf("midi: BASE SWITCHES must follow EXP TOE, FOOT L BOOST and FOOT R TAP at first\n"); return 1;
        }
        {
            const uint8_t ua = mi_ua;
            midi_knob(1); midi_knob(1);
            if (mi_ua != ua || mi_row != MI_BASE || ui_mode != M_MIDI) { printf("midi: the knob on BASE SWITCHES must do nothing\n"); return 1; }
        }
        midi_draw(); shot(d, "midi_base_switches");
        midi_push();
        if (ui_mode != M_SWED || !swe.base || swe.open || swe.row) { printf("midi: PUSH on BASE SWITCHES must open the base's page, on its rows\n"); return 1; }
        swe_draw(); shot(d, "switches_base_page");
        ui_turn(1, 0); ui_turn(1, 0); ui_action(UB_PUSH);   /* (CHOC A, open: NOTHING, BOOST, TAP) */
        ui_turn(1, 0); ui_turn(1, 0); swe_draw(); shot(d, "switches_base_choc_a_tap");
        if (!swe.open || swe_parts() != 0u || px_sw_job_of(px_g6.base + 3u * PX_SW_A) != PX_J_TAP) {
            printf("midi: the base's CHOC A must turn to TAP (NOTHING first, then BOOST), no parts\n"); return 1;
        }
        ui_action(UB_PUSH);
        for (int i = 0; i < 4; i++) ui_turn(1, 0);     /* (EXP: AUTO, then NOTHING) */
        ui_action(UB_PUSH); ui_turn(1, 0); ui_action(UB_PUSH);
        if (swe.open || px_sw_exp_job_of(px_g6.base + PX_SW_EXP) != PX_E_NONE || px_g6.base[0] != (uint8_t)(PX_J_BOOST << 4) ||
            px_g6.base[3] != (uint8_t)(PX_J_TAP << 4)) {
            printf("midi: the base's EXP must turn from AUTO to NOTHING, PUSH back to the rows; FOOT L and FOOT R as they were\n"); return 1;
        }
        ui_action(UB_HOME);
        if (ui_mode != M_MIDI || mi_row != MI_BKEEP || mi_g6_sum() == mi_g6_orig) {
            printf("midi: HOME on the base's page must go back to SETTINGS on BOOST STAYS, the base changed (written on leaving)\n"); return 1;
        }
        memcpy(px_g6.base, PX_G6_DEF.base, sizeof px_g6.base);
        if (mi_row != MI_BKEEP || (px_g6.flags & PX_G6_KEEP)) { printf("midi: BOOST STAYS must follow, OFF at first\n"); return 1; }
        midi_knob(1);
        if (!(px_g6.flags & PX_G6_KEEP)) { printf("midi: BOOST STAYS must turn ON\n"); return 1; }
        midi_knob(1);
        midi_push();
        if (mi_row != MI_BDB || px_boost_db(cur_preset) != 6u) { printf("midi: BOOST HERE must follow, +6 DB by default\n"); return 1; }
        midi_knob(1); midi_draw(); shot(d, "midi_boost_here_7");
        if (px_boost_db(cur_preset) != 7u) { printf("midi: BOOST HERE must step by 1 dB\n"); return 1; }
        for (int i = 0; i < 20; i++) midi_knob(1);
        const uint32_t top = px_boost_db(cur_preset);
        for (int i = 0; i < 20; i++) midi_knob(-1);
        if (top != 12u || px_boost_db(cur_preset) != 0u) { printf("midi: BOOST HERE must stop at +12 DB and at +0 DB\n"); return 1; }
        px_g6.boost[cur_preset] = 0;
        if (ft_width(&FT_SM, "BASE SWITCHES") > 140u || ft_width(&FT_SM, "PUSH") > 92u || ft_width(&FT_SM, "+12 DB") > 92u ||
            ft_width(&FT_SM, "PUSH: SWITCHES FOR ALL PRESETS") > 236u) {
            printf("midi: the base's and the boost rows' texts must fit\n"); return 1;
        }
    }
    {   /* INPUT: -10..+10 dB, applied at once (each knob step), saved on leaving with the rest */
        const int n0 = a_in_gain_n;
        midi_push(); midi_knob(1); midi_knob(1); midi_knob(1); midi_draw(); shot(d, "midi_input_plus3");
        if (px_in_db != 3 || a_in_gain_n - n0 != 3) { printf("midi: INPUT must step by 1 dB and apply each step\n"); return 1; }
        for (int i = 0; i < 30; i++) midi_knob(1);
        if (px_in_db != PX_IN_DB_MAX) { printf("midi: INPUT must stop at +10 dB\n"); return 1; }
        for (int i = 0; i < 40; i++) midi_knob(-1);
        if (px_in_db != PX_IN_DB_MIN) { printf("midi: INPUT must stop at -10 dB\n"); return 1; }
        midi_draw(); shot(d, "midi_input_minus10");
        px_in_db = 3;
    }
    {   /* test build 46: GUITAR TONE (47: named by its sound, BRIGHT, NATURAL .. MUDDY, round both ways; its value redrawn as
         * the knob turns, which 46 did not) and PICKUP (SINGLE, HUMBUCK, P90, round), each to the input at once */
        const int z0 = a_inz_n;
        midi_push(); if (mi_row != MI_INZ) { printf("midi: GUITAR TONE must follow INPUT\n"); return 1; }
        midi_draw(); px_sent = 0;
        midi_knob(1); midi_draw();
        if (px_sent == 0) { printf("midi: GUITAR TONE's value must be drawn anew as the knob turns\n"); return 1; }
        midi_knob(1); midi_draw(); shot(d, "midi_tone_warm");
        if (px_inz != 2u || a_inz_n != z0 + 2) { printf("midi: GUITAR TONE must step NATURAL -> SMOOTH -> WARM, each applied at once\n"); return 1; }
        midi_knob(-1); midi_knob(-1); midi_knob(-1); midi_draw(); shot(d, "midi_tone_bright");
        if (px_inz != 8u) { printf("midi: GUITAR TONE must step back past NATURAL to BRIGHT\n"); return 1; }
        midi_knob(-1);
        if (px_inz != 7u) { printf("midi: GUITAR TONE must go round BRIGHT -> MUDDY\n"); return 1; }
        midi_knob(1); midi_knob(1);
        if (px_inz != 0u) { printf("midi: GUITAR TONE must go round MUDDY -> BRIGHT -> NATURAL\n"); return 1; }
        for (uint32_t i = 0; i < PX_INZ_N; i++)
            if (ft_width(&FT_SM, PX_INZ_NAME[i]) > 92u) { printf("midi: GUITAR TONE's names must fit\n"); return 1; }
        px_sent = 0;
        midi_push(); midi_knob(1); midi_draw(); shot(d, "midi_pickup_humbuck");
        if (px_pickup != 1u || a_inz_n != z0 + 9) { printf("midi: PICKUP must step SINGLE -> HUMBUCK, applied at once\n"); return 1; }
        midi_knob(1); midi_knob(1);
        if (px_pickup != 0u) { printf("midi: PICKUP must go round to SINGLE\n"); return 1; }
        midi_knob(-1);
        if (px_pickup != 2u) { printf("midi: PICKUP must step back SINGLE -> P90\n"); return 1; }
        px_pickup = 0;
    }
    {   /* ettorebox beta 53: SETTINGS' EQ, after PICKUP: BASS, MID, MID FREQ, MID WIDTH, TREBLE. Flat at first; the dB stop at
         * -12 and +12, MID FREQ at 160 and 5000 HZ, MID WIDTH at VERY WIDE and VERY NARROW (no going round: the next step is
         * never the far end); each value drawn anew as the knob turns; the names and the longest values fit */
        static const int8_t F[PX_EQ_N] = {0, 0, 7, 2, 0};
        midi_push();
        if (mi_row != MI_EQB || memcmp(px_eq, F, sizeof F)) { printf("midi: EQ BASS must follow PICKUP, the EQ flat at first (MID at 800 HZ, MEDIUM)\n"); return 1; }
        midi_draw(); px_sent = 0;
        midi_knob(1); midi_draw();
        if (px_eq[PX_EQ_BASS] != 1 || px_sent == 0) { printf("midi: EQ BASS must step 0 -> +1 DB, drawn anew\n"); return 1; }
        for (int i = 0; i < 20; i++) midi_knob(1);
        if (px_eq[PX_EQ_BASS] != 12) { printf("midi: EQ BASS must stop at +12 DB\n"); return 1; }
        for (int i = 0; i < 30; i++) midi_knob(-1);
        if (px_eq[PX_EQ_BASS] != -12) { printf("midi: EQ BASS must stop at -12 DB\n"); return 1; }
        px_eq[PX_EQ_BASS] = 3;
        midi_push(); midi_knob(-1); midi_knob(-1);
        if (mi_row != MI_EQM || px_eq[PX_EQ_MID] != -2) { printf("midi: EQ MID must follow EQ BASS, 0 -> -2 DB\n"); return 1; }
        midi_push(); midi_knob(1);
        if (mi_row != MI_EQF || PX_EQ_HZ[px_eq[PX_EQ_FREQ]] != 1000u) { printf("midi: EQ MID FREQ must follow, 800 -> 1000 HZ\n"); return 1; }
        for (int i = 0; i < 20; i++) midi_knob(1);
        if (PX_EQ_HZ[px_eq[PX_EQ_FREQ]] != 5000u) { printf("midi: EQ MID FREQ must stop at 5000 HZ\n"); return 1; }
        for (int i = 0; i < 20; i++) midi_knob(-1);
        if (PX_EQ_HZ[px_eq[PX_EQ_FREQ]] != 160u) { printf("midi: EQ MID FREQ must stop at 160 HZ\n"); return 1; }
        px_eq[PX_EQ_FREQ] = 9;                         /* (1250 HZ) */
        midi_push(); midi_knob(-1);
        if (mi_row != MI_EQW || px_eq[PX_EQ_WIDTH] != 1) { printf("midi: EQ MID WIDTH must follow, MEDIUM -> WIDE\n"); return 1; }
        midi_knob(-1); midi_knob(-1);
        if (px_eq[PX_EQ_WIDTH] != 0) { printf("midi: EQ MID WIDTH must stop at VERY WIDE\n"); return 1; }
        for (int i = 0; i < 9; i++) midi_knob(1);
        if (px_eq[PX_EQ_WIDTH] != 4) { printf("midi: EQ MID WIDTH must stop at VERY NARROW\n"); return 1; }
        midi_knob(-1);
        midi_push(); midi_knob(1); midi_knob(1);
        if (mi_row != MI_EQT || px_eq[PX_EQ_TREB] != 2) { printf("midi: EQ TREBLE must follow, 0 -> +2 DB\n"); return 1; }
        midi_draw(); shot(d, "midi_eq");
        static const char *const N[5] = {"EQ BASS", "EQ MID", "EQ MID FREQ", "EQ MID WIDTH", "EQ TREBLE"};
        for (uint32_t i = 0; i < 5u; i++) if (ft_width(&FT_SM, N[i]) > 130u) { printf("midi: the EQ's names must fit\n"); return 1; }
        for (uint32_t i = 0; i < 5u; i++) if (ft_width(&FT_SM, PX_EQ_WNAME[i]) > 92u) { printf("midi: EQ MID WIDTH's names must fit\n"); return 1; }
        if (ft_width(&FT_SM, "5000 HZ") > 92u || ft_width(&FT_SM, "-12 DB") > 92u) { printf("midi: the EQ's values must fit\n"); return 1; }
        memcpy(px_eq, F, sizeof F);
    }
    {   /* test build 40: TAILS (ON / OFF, to the engine at once) and BT POWER (HIGH, MID, LOW, round) */
        const int t0 = a_tails_n;
        midi_push(); midi_knob(1);
        if (!px_tails || a_tails_n != t0 + 1) { printf("midi: TAILS must turn on and go to the engine\n"); return 1; }
        midi_push(); midi_knob(1);
        if (px_bt_pwr != 1u) { printf("midi: BT POWER must step HIGH -> MID\n"); return 1; }
        midi_knob(1); midi_knob(1);
        if (px_bt_pwr != 0u) { printf("midi: BT POWER must go round LOW -> HIGH\n"); return 1; }
        midi_knob(-1);
        if (px_bt_pwr != 2u) { printf("midi: BT POWER must step back HIGH -> LOW\n"); return 1; }
        midi_draw(); shot(d, "midi_tails_on_bt_low");
    }
    {   /* test build 42: OUTPUT (MONO, STEREO, GTR+BASS, round both ways), at once (the audio reads it each block), before USB PORT */
        midi_push();
        if (mi_row != MI_OUT || px_out_mode) { printf("midi: OUTPUT must follow BT POWER, MONO at first\n"); return 1; }
        midi_knob(1);
        if (px_out_mode != 1u) { printf("midi: OUTPUT must step MONO -> STEREO\n"); return 1; }
        midi_draw(); shot(d, "midi_output_stereo");
        midi_knob(1);
        if (px_out_mode != 2u) { printf("midi: OUTPUT must step STEREO -> GTR+BASS\n"); return 1; }
        midi_knob(1); midi_knob(-1);
        if (px_out_mode != 2u) { printf("midi: OUTPUT must go round GTR+BASS -> MONO and back\n"); return 1; }
        if (ft_width(&FT_SM, "GTR+BASS") > 92u || ft_width(&FT_SM, "STEREO") > 92u || ft_width(&FT_SM, "OUTPUT") > 140u) { printf("midi: OUTPUT's texts must fit\n"); return 1; }
        midi_draw(); shot(d, "midi_output_gtr_bass");
    }
    {   /* test build 41: USB PORT, the last row: COMPUTER / FOOTSW, to the port at once; in FOOTSW the USB line says what the
         * host sees, each text whole on the line */
        static const uint8_t ST[] = {PXU_OFF, PXU_WAIT, PXU_NOMIDI, PXU_LOW, PXU_OK, PXU_LOST};
        static const char *const SHOT[] = {"midi_usb_footsw_starting", "midi_usb_footsw_nothing_attached", "midi_usb_footsw_no_midi",
                                           "midi_usb_footsw_low_speed", "midi_usb_footsw_connected", "midi_usb_footsw_lost"};
        const int a0 = usb_apply_n;
        midi_push();
        if (mi_row != MI_USB || MI_USB != MI_OUT + 1u) { printf("midi: USB PORT must follow OUTPUT\n"); return 1; }
        midi_draw(); shot(d, "midi_usb_port_computer");
        if (ft_width(&FT_SM, "COMPUTER") > 92u) { printf("midi: COMPUTER must fit the value's box\n"); return 1; }
        midi_knob(1);
        if (!px_usb_foot || usb_apply_n != a0 + 1) { printf("midi: USB PORT must turn to FOOTSW and go to the port at once\n"); return 1; }
        for (uint32_t i = 0; i < sizeof ST; i++) {
            char t[48] = "FOOTSW: ";
            static const char *const UST[] = {"STARTING", "NOTHING ATTACHED", "NO MIDI INTERFACE", "LOW SPEED DEVICE", "CONNECTED", "LOST"};
            strcat(t, UST[ST[i]]);
            if (ft_width(&FT_SM, t) > 236u) { printf("midi: \"%s\" does not fit the USB line\n", t); return 1; }
            px_uh.st = ST[i]; midi_draw(); shot(d, SHOT[i]);
            const uint16_t want = ST[i] == PXU_OK ? GRN : ST[i] <= PXU_WAIT ? UI_ACC : RED;
            if (!count_col(0, 162, 240, 15, want)) { printf("midi: the USB line must read \"%s\" in its colour\n", t); return 1; }
        }
        px_uh.st = PXU_OK; mid_last[0] = PXM_CC; mid_last[1] = 118; mid_last[2] = 127; midi_draw(); shot(d, "midi_usb_footsw_connected_cc");
        midi_knob(-1);
        if (px_usb_foot || usb_apply_n != a0 + 2) { printf("midi: USB PORT must come back to COMPUTER at once\n"); return 1; }
        px_uh.st = PXU_OFF;
    }
#if OP_UAUDIO
    {   /* test build 43: USB AUDIO, USB SEND, USB RETURN, GUITAR, the last four rows; the page scrolls to them */
        midi_push();
        if (mi_row != MI_UAUDIO || MI_UAUDIO != MI_USB + 1u || MI_UGTR != MI_ROWS - 1u) { printf("midi: USB AUDIO's rows must follow USB PORT, GUITAR last\n"); return 1; }
        midi_knob(1); midi_draw(); shot(d, "midi_usb_audio_on");
        if (px_ua_on) { printf("midi: USB AUDIO must not change while the page is open\n"); return 1; }
        /* the selected row the last of the 8 shown, the bar at the right edge */
        if (count_col(100, 36 + 7 * 15, 30, 3, C_CARD) < 60 || !count_col(237, 36, 2, 120, UI_DIM)) { printf("midi: the page must scroll to the selected row and show its bar\n"); return 1; }
        midi_push();                                    /* USB SEND: OUTPUT, DI, DI + OUT, round both ways, at once */
        if (PX_UA_SEND(px_ua_route) != 0u) { printf("midi: USB SEND must be OUTPUT at first\n"); return 1; }
        midi_knob(1); if (PX_UA_SEND(px_ua_route) != 1u) { printf("midi: USB SEND must step OUTPUT -> DI\n"); return 1; }
        midi_knob(1); midi_draw(); shot(d, "midi_usb_send_di_out");
        if (PX_UA_SEND(px_ua_route) != 2u) { printf("midi: USB SEND must step DI -> DI + OUT\n"); return 1; }
        midi_knob(1); if (PX_UA_SEND(px_ua_route) != 0u) { printf("midi: USB SEND must go round DI + OUT -> OUTPUT\n"); return 1; }
        midi_knob(-1); if (PX_UA_SEND(px_ua_route) != 2u) { printf("midi: USB SEND must step back OUTPUT -> DI + OUT\n"); return 1; }
        midi_push();                                    /* USB RETURN: along this preset's chain, INPUT .. OUTPUT, round */
        {
            uint8_t ord[PX_NBLK];
            if (px_order_valid(PRESET.order)) memcpy(ord, PRESET.order, PX_NBLK); else px_order_default(ord);
            if (PX_UA_RET(px_ua_route) != 0u) { printf("midi: USB RETURN must be OUTPUT at first\n"); return 1; }
            midi_knob(1); if (PX_UA_RET(px_ua_route) != 1u) { printf("midi: USB RETURN must step OUTPUT -> INPUT\n"); return 1; }
            for (int i = 1; i < PX_NBLK; i++) {
                midi_knob(1);
                if (PX_UA_RET(px_ua_route) != 2u + ord[i]) { printf("midi: USB RETURN must step to before the preset's block %d\n", i); return 1; }
                char t[24] = "BEFORE "; strcat(t, px_block_label(ord[i]));
                if (ft_width(&FT_SM, t) > 92u) { printf("midi: \"%s\" must fit the value's box\n", t); return 1; }
            }
            midi_knob(1); if (PX_UA_RET(px_ua_route) != 0u) { printf("midi: USB RETURN must go round to OUTPUT after the last block\n"); return 1; }
            midi_knob(-1); if (PX_UA_RET(px_ua_route) != 2u + ord[PX_NBLK - 1]) { printf("midi: USB RETURN must step back OUTPUT -> before the last block\n"); return 1; }
            while (PX_UA_RET(px_ua_route) != 2u + PX_B_DELAY) midi_knob(-1);
            if (PX_UA_SEND(px_ua_route) != 2u) { printf("midi: USB RETURN must leave USB SEND as it is\n"); return 1; }
            mid_usb_up = 1; a_ua = 1; ua_stat0 = 5u;
            midi_draw(); shot(d, "midi_usb_return_before_dly_rec_play");
        }
        midi_push();                                    /* GUITAR: MIX / CUT */
        if (PX_UA_CUT(px_ua_route)) { printf("midi: GUITAR must be MIX at first\n"); return 1; }
        midi_knob(1); midi_draw(); shot(d, "midi_usb_guitar_cut");
        if (!PX_UA_CUT(px_ua_route) || PX_UA_RET(px_ua_route) != 2u + PX_B_DELAY || PX_UA_SEND(px_ua_route) != 2u) { printf("midi: GUITAR must turn to CUT, the others as they were\n"); return 1; }
        if (!px_ua_route_valid(px_ua_route)) { printf("midi: the routing must stay a valid byte\n"); return 1; }
        a_ua = 0; ua_stat0 = 0;
    }
#endif
#endif
    midi_push(); poison(); uc.screen = -1; ui_invalidate(); ui_render(); status();
    if (midi_saved != 1 || ui_mode != M_CHAIN) { printf("midi: leaving the page after a change must save once and return to the chain\n"); return 1; }
    if (!px_ua_on) { printf("midi: leaving the page must set USB AUDIO as the row showed\n"); return 1; }
    midi_open(); midi_close();
    if (midi_saved != 1) { printf("midi: leaving without a change must not save\n"); return 1; }
#if PX_OWN_FX && OP_UAUDIO
    if (px_ua_route != (2u | 4u | (2u + PX_B_DELAY) << 3)) { printf("midi: USB SEND, USB RETURN and GUITAR must stay as set after leaving\n"); return 1; }
#endif
    midi_open(); while (mi_row != MI_UAUDIO) midi_next(); midi_knob(-1); midi_close();   /* (USB AUDIO) */
    if (midi_saved != 2 || px_ua_on) { printf("midi: USB AUDIO off again must save once more\n"); return 1; }
#if PX_OWN_FX
    {   /* test build 41: USB PORT alone changed: nothing is saved (every power-on is COMPUTER), and FOOTSW stays after the page */
        midi_open(); while (mi_row != MI_USB) midi_next();
        midi_knob(1); midi_close();
        if (midi_saved != 2 || !px_usb_foot) { printf("midi: USB PORT must not be saved, and must stay FOOTSW after leaving\n"); return 1; }
        px_usb_foot = 0;
    }
    {   /* test build 42: OUTPUT alone changed: saved on leaving */
        const int s0 = midi_saved;
        const uint8_t b0 = px_out_mode;
        midi_open(); while (mi_row != MI_OUT) midi_next();
        midi_knob(1); midi_close();
        if (midi_saved != s0 + 1 || px_out_mode == b0) { printf("midi: OUTPUT changed alone must be saved on leaving\n"); return 1; }
        px_out_mode = 0;
    }
    {   /* ettorebox beta 60: a LONG row alone changed: saved on leaving (the globals' record) */
        const int s0 = midi_saved;
        px_g6 = PX_G6_DEF;
        midi_open(); while (mi_row != MI_LONGC) midi_next();
        midi_knob(1); midi_close();
        if (midi_saved != s0 + 1 || px_g6.lng[2] != 54u) { printf("midi: LONG C changed alone must be saved on leaving\n"); return 1; }
        px_g6 = PX_G6_DEF;
    }
    {   /* ettorebox beta 53: an EQ row alone changed: saved on leaving; back as it was: not saved */
        const int s0 = midi_saved;
        midi_open(); while (mi_row != MI_EQF) midi_next();
        midi_knob(-1); midi_close();
        if (midi_saved != s0 + 1 || px_eq[PX_EQ_FREQ] != 6) { printf("midi: EQ MID FREQ changed alone must be saved on leaving\n"); return 1; }
        midi_open(); while (mi_row != MI_EQF) midi_next();
        midi_knob(1); midi_knob(-1); midi_close();
        if (midi_saved != s0 + 1) { printf("midi: the EQ as it was must not be saved again\n"); return 1; }
        px_eq[PX_EQ_FREQ] = 7;
    }
    {   /* test build 47: the footswitches walk the rows (the right one down, the left one up, round); PLAY VIEW alone
         * changed: saved on leaving */
        const int s0 = midi_saved;
        midi_open();
        ui_action(UB_FSUP); ui_action(UB_FSUP);
        if (ui_mode != M_MIDI || mi_row != 2u) { printf("midi: the right footswitch must go down a row\n"); return 1; }
        ui_action(UB_FSDN); ui_action(UB_FSDN); ui_action(UB_FSDN);
        if (mi_row != MI_ROWS - 1u) { printf("midi: the left footswitch must go up a row, round to the last\n"); return 1; }
        while (mi_row != MI_LIVE) ui_action(UB_FSUP);
        midi_knob(1); midi_close();
        if (midi_saved != s0 + 1 || !px_live) { printf("midi: PLAY VIEW changed alone must be saved on leaving\n"); return 1; }
        px_live = 0;
    }
#if OP_UAUDIO
    {   /* test build 43: GUITAR alone changed: saved on leaving */
        const int s0 = midi_saved;
        midi_open(); while (mi_row != MI_UGTR) midi_next();
        midi_knob(1); midi_close();
        if (midi_saved != s0 + 1 || PX_UA_CUT(px_ua_route)) { printf("midi: GUITAR changed alone must be saved on leaving\n"); return 1; }
        px_ua_route = 0;
    }
#endif
#endif
    mid_cfg.chan = 16; midi_open(); midi_knob(1); midi_draw(); shot(d, "midi_channel_wraps_to_omni");
    if (mid_cfg.chan != 0) { printf("midi: channel 16 + 1 must wrap to omni\n"); return 1; }
    midi_knob(-1); if (mid_cfg.chan != 16) { printf("midi: omni - 1 must wrap to 16\n"); return 1; }
#if PX_OWN_FX
    return quick_wins(d) || overhaul(d) || pad_gestures(d) || usb_notes(d) || switches_view(d) || scenes(d) || two_jobs(d) ||
           gt_input(d) || feet_modes(d) || tempo_notes(d) || wah_auto_off(d) || boost(d) || scene_sounds(d) || helix_grid(d) ||
           scenes_top(d) || beta64(d);
#else
    return quick_wins(d) || overhaul(d);
#endif
}
