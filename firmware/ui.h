/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket X — UI v4 (v36): a PLAY screen and an EDIT screen, like the big multi-effects (Helix / HX Stomp,
 * Boss GT / GX): the preset readable from a distance, the chain in colour, big clear settings. No flicker: nothing
 * is cleared, every element is a fixed box redrawn in one pixel stream, and only when it changed.
 *
 *  PLAY                                   EDIT (a block)
 *  +------------------------------+       +------------------------------+
 *  | VOL 80     EDITED     C1 42% |       |#AMP ######################ON#|  band in the block's colour
 *  | 07   JCM900                  |       | <         JCM900          >  |  model
 *  |      4x12 GREEN              |       | GAIN                     55  |
 *  |        BRIT CRUNCH           |       | ==========-----------------  |  up to 5 settings, bar + value
 *  | [GT][CMP][PIT][SFX][SYN][DRV]|       | BASS                     50  |
 *  | [AMP][CAB][EQ][MOD][DLY][REV]|       | ...                          |
 *  | AMP   JCM900             ON  |       |                              |
 *  | PUSH EDIT   FOOT: PRESETS    |       | PUSH EDIT   HOME BACK DSP 42%|
 *  +------------------------------+       +------------------------------+
 *
 * Controls (ui_buttons, ui_turn and ui_action below: the main loop and the simulator both use them):
 * KNOB = select / adjust; PUSH = open / edit / confirm; HOME = back to PLAY, on PLAY the preset list (v42), hold 0.7 s =
 * tuner, held on = diagnostics; FOOTSWITCHES = next / previous preset, both together = tuner (v42); in the Bluetooth audio
 * image (PX_OWN_FX), with a SYN PAD on, the left one is the pad's: a press catches the chord, held 0.7 s it fades;
 * AMP CAB DLY REV MOD = that block's page (press again = on/off); FX = the next of DRV, SFX, SYN, PIT, CMP, GT, EQ in the
 * preset's chain order (v42). Hold PUSH = SAVE (into one of the 52 slots, in flash). Hold FX = MIDI; in the Bluetooth audio
 * image, on a block page: LEARN its selected row (a controller's switch or pedal, this preset's own: test build 46).
 * Double-click PUSH on PLAY = MOVE the selected block: KNOB moves it along the chain, PUSH drops it, HOME puts it back.
 * The preset LEVEL (v36) is the GT page's 3rd setting ("PRESET LVL").
 */
#pragma once

enum { M_CHAIN, M_BLOCK, M_EDIT, M_TUNER, M_SAVE, M_MOVE, M_MIDI, M_LIST, M_DIAG, M_LEARN, M_GUIDE, M_GAIN, M_SWED, M_PATH };
#if PX_OWN_FX   /* test build 53: the pages' drawing compiled for size, not speed (the flash was 500 bytes short): they draw a few
                 * times a second at most, and the sound's code is elsewhere (the RAM). The release: as it was */
#define UI_SMALL __attribute__((minsize, noinline))
#define UI_LISTED(b, t) px_type_listed((b), (t))   /* (ettorebox beta 59: the models a block's lists offer) */
#else
#define UI_SMALL
#define UI_LISTED(b, t) (px_type_name((b), (t))[0] != 0)
#endif   /* (M_LEARN: test build 46;
                                                                                * M_GUIDE: 48) */
static uint32_t st_gen;                 /* bumped on each save: the "EDITED" reference reloads */
static void st_get(uint32_t k, px_preset_t *p);
static int st_save(uint32_t k, const px_preset_t *p);
static int st_reset(uint32_t k);
static int st_saved(uint32_t k);
static void save_draw(void);
static void midi_draw(void);
static void list_draw(void);
static uint32_t ui_mode = M_CHAIN, ui_blk = PX_B_AMP, ui_item = 0;
#define UI_PAGE (ui_mode == M_BLOCK || ui_mode == M_EDIT)   /* the block page has the focus */

#define C_OFF  0x2124                  /* a block switched off */
#define C_LINE 0x2945                  /* thin lines, connectors */
#define C_CARD 0x18E3                  /* a selected row */
#define C_BAR  0x3186                  /* the empty part of a bar */
#include "ui_colors.h"                 /* BLK_COL: the blocks' colours (also the web editor's, px_editor.h) */

/* geometry (font heights: FT_SM 15, FT_MD 23, FT_NM 32, FT_XL 45 px) */
#define S_H      20u                   /* status bar */
#define P_NUM_Y  26u                   /* PLAY: preset number */
#define P_NAME_Y 76u                   /* PLAY: preset name */
#define T_Y0     122u                  /* PLAY: 1st row of tiles */
#define T_DY     30u
#define T_COLS   6
#define T_PITCH  39u
#define T_W      35u
#define T_H      24u
#define P_INFO_Y 186u                  /* PLAY: the selected block */
#define F_Y      222u                  /* footer (both screens) */
#define E_BAND   30u                   /* EDIT: block band */
#define E_TYPE_Y 36u                   /* EDIT: model row */
#define E_P0     70u                   /* EDIT: 1st setting */
#define E_ROW    30u
#define BAR_X    10u
#define BAR_W    220u
#define ST_X     164u                  /* the load figure's box: top right of PLAY, bottom right of a block page */
#define ST_W     72u                   /* (wide enough for "SAFE 999%", 70 px, and "PEAK 999%", 71 px) */
#define C_ALERT  0xB000                /* the overload banner: white text on it reads (contrast 7.1) */
#if PX_OWN_FX   /* ettorebox beta 64: PLAY's top in CHAIN's and SWITCHES' views (draw_play_top), its chain (draw_grid) */
#define PT_ROW   24u                   /* the preset's row: its number, its name, EDITED */
#define PT_SC    52u                   /* the scene playing, big: a panel this high */
#define PT_SCH   64u
#define GR_Y0    120u                  /* the chain's rows, from here to GR_Y1; under them only what must be said (draw_hint) */
#define GR_Y1    212u
#endif

static void num3(char *b, uint32_t v)  /* number without leading zeros */
{
    int i = 0;
    if (v >= 100u) b[i++] = (char)('0' + v / 100u);
    if (v >= 10u) b[i++] = (char)('0' + (v / 10u) % 10u);
    b[i++] = (char)('0' + v % 10u); b[i] = 0;
}
static uint16_t ui_dark(uint16_t c)    /* a colour at ~1/3: the "off" version of a block colour */
{
    return (uint16_t)((((c >> 11) & 31u) / 3u) << 11 | (((c >> 5) & 63u) / 3u) << 5 | ((c & 31u) / 3u));
}

/* what the load figure stands for: the overload banner (BYPASS), LOADING a NAM model (amber on the MODEL row, the amp name
 * greyed on PLAY), a late block (the figure in red), little headroom left (v42: the figure in amber) */
enum { UI_ST_NORM, UI_ST_LATE, UI_ST_BYPASS, UI_ST_LOADING, UI_ST_HIGH };
#define UI_LOAD_HIGH 80u               /* above this load the figure turns amber */

/* ---- cache of what is on screen ---- */
static struct {
    int full, screen;                  /* screen: 0 PLAY, 1 EDIT, -1 another page was drawn over it */
    uint32_t preset, vol; char name[14];
    int dirty, amp_t, cab_t, amp_on, cab_on, amp_m, cab_m;
    uint8_t tile_on[PX_NBLK], tile_sel[PX_NBLK], tile_blk[PX_NBLK], tile_mv[PX_NBLK];
    int info_b, info_t, info_on, info_m;
    int blk, type, np, item, mode, on;
#if PX_OWN_FX
    uint8_t val[PX_NPAR + 1];          /* (test build 53: the GT page's six rows) */
    int8_t hmk;                        /* (beta 59: SMART HARM's SCALE row, the key heard on AUTO; -2 not AUTO) */
    uint32_t pt_row, pt_sc;            /* (beta 64: PLAY's top, as drawn: the preset's row; the scene, bit 0 its panel) */
    uint32_t lv; int lv_show;          /* (beta 64: PLAY's LEVEL row as drawn; shown: the strip under the chain says nothing) */
#else
    uint8_t val[PX_NPAR];
#endif
    int hint, amp_ld, row_ld; uint32_t bnum;
    char status[12]; int status_kind;
} uc;
static void ui_invalidate(void) { uc.full = 1; }
static int ui_np(void) { return px_nparams((int)ui_blk, PRESET.type[ui_blk]); }
#if PX_OWN_FX
/* test build 53: the GT page is the preset's input: THRESH, RELEASE, PRESET LVL, then GTR TONE, PICKUP and INPUT, six rows on its
 * five settings (px_midi.h PX_GT_TONE holds the tone + 10 x the pickup: rows 3 and 4; PX_GT_INPUT: row 5), each of the three
 * stepping one item a detent from SETTINGS (SETTINGS' own row) to its last, and stopping there. Rows of UI_ROW_S px fit six */
#define UI_ROW_S 25u
#define UI_GT_ROWS ((int)PX_GT_INPUT + 2)
static int ui_gt_row(int r) { return ui_blk == PX_B_GATE && r >= (int)PX_GT_TONE ? r : -1; }   /* 3, 4, 5, else -1 */
static int ui_nrows(void) { return ui_blk == PX_B_GATE ? UI_GT_ROWS : ui_np(); }
static uint32_t ui_row_h(void) { return ui_nrows() > PX_NPAR ? UI_ROW_S : E_ROW; }
#define UI_RH ui_row_h()                              /* (a row's height, its bar's place in it, the rows drawn) */
#define UI_BAR_DY (ui_row_h() == E_ROW ? 24u : 20u)   /* (25 px rows: the bar right under the value) */
#define UI_NROWS (ui_nrows() > PX_NPAR ? ui_nrows() : PX_NPAR)
static int ui_nitems(void) { return 2 + ui_nrows(); }  /* 0 = type, 1 = on/off, 2.. = parameters (GT: its six rows) */
#else
#define UI_RH E_ROW
#define UI_BAR_DY 24u
#define UI_NROWS PX_NPAR
static int ui_nitems(void) { return 2 + ui_np(); }     /* 0 = type, 1 = on/off, 2.. = parameters */
#endif
static const char *ui_block_name(int b) { return b == PX_B_SYN ? "SYNTH" : px_block_name(b); }   /* (the documents' name) */

/* v42: a setting that picks from a list (NAM MODEL, USER IR) steps one item a detent, skips the empty slots and shows its
 * place in the list. The stored value stays 0..100 (px_nam_knob, px_ir_knob): presets do not change. */
static int ui_list_n(int b, int t, int k)              /* the list's length, 0: not a list */
{
    if (k != 0) return 0;
#if PX_OWN_FX   /* (ettorebox beta 56: no IR any more: the NAM models' list only. Beta 59: and SYN ACOUSTIC's GUITAR, its bodies by
                 * their full names: "GUITAR 1/9", DREADNOUGHT) */
    if (b == PX_B_SYN) return t == PX_SYN_ACOU ? PX_AC_GUITARS : 0;
    return b == PX_B_AMP && t == PX_AMP_NAM ? PX_NAM_N : 0;
}
static int ui_list_of(int b, int v) { return b == PX_B_SYN ? px_ac_guitar(v) : px_nam_model(v); }
static int ui_list_val(int b, int i) { return b == PX_B_SYN ? px_ac_knob(i) : px_nam_knob(i); }
static int ui_list_name(int b, int i, char *nm12)
{
    if (b == PX_B_SYN) {
        const char *s = px_ac_name(i);
        int k = 0;
        for (; s[k] && k < 11; k++) nm12[k] = s[k];
        nm12[k] = 0;
        return 1;
    }
    return px_nam_name(i, nm12);
}
#else
    return b == PX_B_AMP && t == PX_AMP_NAM ? PX_NAM_N : b == PX_B_CAB && t == PX_CAB_IR ? PX_IR_N : 0;
}
static int ui_list_of(int b, int v) { return b == PX_B_AMP ? px_nam_model(v) : px_ir_slot(v); }
static int ui_list_val(int b, int i) { return b == PX_B_AMP ? px_nam_knob(i) : px_ir_knob(i); }
static int ui_list_name(int b, int i, char *nm12) { return b == PX_B_AMP ? px_nam_name(i, nm12) : px_ir_name(i, nm12); }
#endif
static int ui_list_place(int b, int n, int cur, int *count)   /* cur's place among the filled items (1..), 0: an empty one */
{
    char nm[12];
    int at = 0;
    *count = 0;
    for (int i = 0; i < n; i++) if (ui_list_name(b, i, nm)) { ++*count; if (i == cur) at = *count; }
    return at;
}
static void ui_order_fix(void) { if (!px_order_valid(PRESET.order)) px_order_default(PRESET.order); }
static int ui_pos_of(uint32_t b) { for (int i = 0; i < PX_NBLK; i++) if (PRESET.order[i] == b) return i; return 0; }

static int bat_percent(int mv)         /* a Li-ion cell at rest: 4.15 V full, 3.30 V empty */
{
    static const int16_t V[12] = {3300, 3500, 3630, 3690, 3720, 3750, 3790, 3840, 3900, 3970, 4050, 4150};
    static const int8_t P[12] = {0, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100};
    if (mv <= V[0]) return 0;
    for (int i = 1; i < 12; i++) if (mv < V[i]) return P[i - 1] + (P[i] - P[i - 1]) * (mv - V[i - 1]) / (V[i] - V[i - 1]);
    return 100;
}
/* battery, top centre of PLAY: a cell icon + "78%" (green / amber / red), "USB" when the 5 V supply is there, an empty cell and
 * "--" while there is no reading (v37: shown, not hidden: the raw readings are on the tuner page, bat_raw) */
static void draw_battery(int force)
{
    static int last = -100;
    int usb = bat_usb_mv > 4300, pct = bat_pct >= 0 ? bat_pct : bat_mv ? bat_percent(bat_mv) : -1, key = usb ? 1000 + (pct < 0 ? 0 : pct) : pct;
    if (!force && key == last) return;
    last = key;
    const uint32_t x = 84u, y = 4u;                    /* icon 22 x 12 + tip, then the text */
    uint16_t c = usb ? GRN : pct <= 15 ? RED : pct <= 30 ? YEL : GRN;
    lcd_rect(x, 0, 74, y, UI_PANEL); lcd_rect(x, y + 12u, 74, S_H - y - 12u, UI_PANEL);
    lcd_rect(x, y, 22, 1, UI_TXT); lcd_rect(x, y + 11u, 22, 1, UI_TXT);
    lcd_rect(x, y + 1u, 1, 10, UI_TXT); lcd_rect(x + 21u, y + 1u, 1, 10, UI_TXT);
    lcd_rect(x + 22u, y + 3u, 2, 6, UI_TXT); lcd_rect(x + 22u, y, 2, 3, UI_PANEL); lcd_rect(x + 22u, y + 9u, 2, 3, UI_PANEL);
    uint32_t f = pct < 0 ? (usb ? 18u : 0u) : (uint32_t)pct * 18u / 100u;
    if (f) lcd_rect(x + 2u, y + 2u, f, 8, c);
    if (f < 18u) lcd_rect(x + 2u + f, y + 2u, 18u - f, 8, UI_PANEL);
    lcd_rect(x + 1u, y + 1u, 1, 10, UI_PANEL); lcd_rect(x + 20u, y + 1u, 1, 10, UI_PANEL);
    lcd_rect(x + 2u, y + 1u, 18, 1, UI_PANEL); lcd_rect(x + 2u, y + 10u, 18, 1, UI_PANEL);
    char b[8] = "USB";
    if (!usb && pct < 0) { b[0] = '-'; b[1] = '-'; b[2] = 0; }
    else if (!usb) { num3(b, (uint32_t)pct); int i = 0; while (b[i]) i++; b[i] = '%'; b[i + 1] = 0; }
    lcd_rect(x + 24u, y, 4, 12, UI_PANEL);
    ft_box(x + 28u, 3, 46, b, &FT_SM, usb ? GRN : pct < 0 ? UI_DIM : (pct <= 15 ? RED : UI_TXT), UI_PANEL, 0);
}

/* ---- status bar / footer, shared ---- */
static px_preset_t ui_ref;             /* what the current slot holds */
static int ui_dirty(void)              /* the preset differs from what its slot holds (hold PUSH to save) */
{
    static uint32_t ref_slot = ~0u, ref_gen = ~0u;
    if (ref_slot != cur_preset || ref_gen != st_gen) { st_get(cur_preset, &ui_ref); ref_slot = cur_preset; ref_gen = st_gen; }
#if PX_OWN_FX
    {   /* test build 49: in a scene, the blocks' on and off against that scene as saved (a recall is no change); the other
         * scenes as kept against them as saved */
        const px_sc_t *t = &px_sc_tab[cur_preset < 52u ? cur_preset : 0u];
        uint8_t on[PX_NBLK], ty[PX_NBLK], pv[PX_NBLK][PX_NPAR], s[PX_SNAP_LEN];
        int d;
        const int snap = (t->set >> px_sc.cur & 1u) && (sr_saved_flags >> px_sc.cur & 1u);   /* (beta 56: the scene playing has a sound of its own as saved:
                                                        * its models and settings against that, not against the slot's) */
        memcpy(on, ui_ref.on, sizeof on); memcpy(ty, ui_ref.type, sizeof ty); memcpy(pv, ui_ref.p, sizeof pv);
        if (t->set >> px_sc.cur & 1u) for (int b = 0; b < PX_NBLK; b++) ui_ref.on[b] = (uint8_t)(t->mask[px_sc.cur] >> b & 1u);
        if (snap) {
            memcpy(ui_ref.type, PRESET.type, sizeof ty); memcpy(ui_ref.p, PRESET.p, sizeof pv);
            ui_ref.p[PX_B_GATE][PX_GT_TONE] = pv[PX_B_GATE][PX_GT_TONE];   /* (the guitar's input: against the slot's, as before) */
            ui_ref.p[PX_B_GATE][PX_GT_INPUT] = pv[PX_B_GATE][PX_GT_INPUT];
        }
        d = memcmp(&ui_ref, &PRESET, sizeof ui_ref) != 0 || t->set != px_sc.set || memcmp(px_scn, px_scn_saved, sizeof px_scn) != 0 ||
            px_si != px_si_get(cur_preset);            /* (test build 53: the scenes' INPUT steps) */
        memcpy(ui_ref.on, on, sizeof on); memcpy(ui_ref.type, ty, sizeof ty); memcpy(ui_ref.p, pv, sizeof pv);
        if (snap && !d) { px_snap_of(&PRESET, s); d = px_snap_hash(s) != sr_saved_h[px_sc.cur]; }
        if (sr_saved_flags && !d) d = px_sr.flags != sr_saved_flags;   /* (a preset from before 56: its scenes take their
                                                        * sounds as they are left, no change by itself) */
        for (uint32_t i = 0; !d && i < PX_SC_N; i++) d = i != px_sc.cur && (px_sc.set >> i & 1u) && px_sc.mask[i] != t->mask[i];
        for (uint32_t i = 0; !d && i < PX_SC_N; i++)
            d = i != px_sc.cur && (sr_saved_flags >> i & 1u) && px_snap_hash(&px_sr.snap[i][0][0]) != sr_saved_h[i];
        if (!d) d = px_sw_hash() != sr_saved_sw;      /* (beta 56: the scenes' switches) */
        return d;
    }
#endif
    return memcmp(&ui_ref, &PRESET, sizeof ui_ref) != 0;
}
static void draw_status(int force)
{
    if (uc.screen != 0) return;        /* (EDIT: its band takes the top) */
    if (uc.status_kind == UI_ST_BYPASS) {                /* overload: the whole bar is the banner */
        if (force) { lcd_rect(0, 0, 240, 3, C_ALERT); ft_box(0, 3, 240, "OVERLOAD: SOUND BYPASSED", &FT_SM, WHT, C_ALERT, 1); lcd_rect(0, 18, 240, S_H - 18u, C_ALERT); }
        return;
    }
#if PX_OWN_FX
    {   /* ettorebox beta 56: the boost on, "BOOST +6" on dark red in VOL's place */
        const uint32_t v = px_boost ? 1000u + px_boost_db(cur_preset) : master_vol;
        if (force || uc.vol != v) {
            char b[10] = "VOL ";
            if (px_boost) { memcpy(b, "BOOST +", 7); num3(b + 7, v - 1000u); }
            else num3(b + 4, master_vol);
            ft_box(0, 3, 66, b, &FT_SM, px_boost ? UI_TXT : UI_DIM, px_boost ? UI_BOOST_BG : UI_PANEL, 1);
            uc.vol = v;
        }
    }
#else
    if (force || uc.vol != master_vol) {
        char b[10] = "VOL "; num3(b + 4, master_vol);
        ft_box(0, 3, 66, b, &FT_SM, UI_DIM, UI_PANEL, 1);     /* (v36: 66 px; v35's 48 px cut "VOL 100" to "VOL 10") */
        uc.vol = master_vol;
    }
#endif
    lcd_rect(66, 0, 18, S_H, UI_PANEL); lcd_rect(158, 0, ST_X - 158u, S_H, UI_PANEL);
    draw_battery(force);
}
/* the DSP load, from the main loop: "DSP 42%", "DSP 88%!" (a block ran late), "SAFE 42%", "PEAK 150%" (bypassed). v42: which
 * cores ran is on the diagnostics page (ui_dg). Every text fits ST_W (tests/uisim.c checks the worst ones). */
static struct {                        /* the main loop's last DSP figures, for the diagnostics page */
    uint32_t load, peak, cl[2];        /* the load (the peak while bypassed), the peak since the preset, each core's (layer split) */
    uint8_t cores, split, guard, late, bypass;   /* cores: 0 C0, 1 C1, 2 both ("2C"); guard: the safety bypass's limit, % */
} ui_dg = {.guard = 85};
static void ui_load_text(char *c, uint32_t l, int safe, int bypass, int late)
{
    if (l > 999u) l = 999u;
    c[0] = 0;
    b_str(c, safe ? "SAFE " : bypass ? "PEAK " : "DSP ");
    b_num(c, l); b_str(c, "%");
    if (!safe && !bypass && late) b_str(c, "!");
}
static int ui_load_kind(uint32_t l, int safe, int bypass, int late, int loading)
{
    return loading ? UI_ST_LOADING : bypass ? UI_ST_BYPASS : late ? UI_ST_LATE : !safe && l > UI_LOAD_HIGH ? UI_ST_HIGH : UI_ST_NORM;
}
static void ui_status(const char *s, int kind)
{
    if (ui_mode == M_TUNER || ui_mode == M_SAVE || ui_mode == M_MIDI || ui_mode == M_LIST || ui_mode == M_DIAG) return;
#if PX_OWN_FX
    if (ui_mode == M_LEARN || ui_mode == M_GUIDE || ui_mode == M_GAIN || ui_mode == M_SWED || ui_mode == M_PATH) return;   /* (46: the preset's MIDI table, 48: the guided learn,
                                                            * pages of their own) */
#endif
    int same = uc.status_kind == kind;
    for (int i = 0; i < 12; i++) { if (uc.status[i] != s[i]) same = 0; if (!s[i]) break; }
    if (same && !uc.full) return;
    int was = uc.status_kind;
    for (int i = 0; i < 12; i++) { uc.status[i] = s[i]; if (!s[i]) break; }
    uc.status[11] = 0;
    uc.status_kind = kind;
    if ((was == UI_ST_BYPASS) != (kind == UI_ST_BYPASS)) { uc.full = 1; return; }   /* the banner comes or goes: redraw the page */
    if (kind == UI_ST_BYPASS) { uc.hint = -1; return; }                              /* (on PLAY the footer shows the peak; a block page's red footer has the instruction alone) */
    int ld = kind == UI_ST_LOADING && uc.screen == 0;     /* on a block page the MODEL row says it instead */
    ft_box(ST_X, uc.screen ? F_Y + 3u : 3u, ST_W, ld ? "LOADING" : s, &FT_SM, kind == UI_ST_LATE ? RED : ld || kind == UI_ST_HIGH ? UI_ACC : UI_DIM, UI_PANEL, 2);
}
#if PX_OWN_FX
/* test build 41: the USB footswitch's news on the footer, in place of the hint (px_usbhost.h pxu_note: CONNECTED, NO MIDI and
 * LOW SPEED for 3 s, LOST until the footswitch is back); an overload's instruction goes first. The includer gives the note
 * (openpocket.c: px_uh_note) */
#ifndef PX_UI_NOTE
#define PX_UI_NOTE() 0u
#endif
static const char *const UI_NOTE[PXU_LOST + 1] = {"", "", "USB: NO MIDI INTERFACE", "USB: LOW SPEED DEVICE", "USB FOOTSW CONNECTED",
                                                  "USB FOOTSW LOST"};
#endif
#if PX_OWN_FX
/* test build 46: controls learned live, a preset's own (px_midi.h mid_learn, mid_pl). On a block page, hold FX on ON or on a
 * setting: test build 48's guided learn (below, a page of its own); held on a row that has one, it clears it; on MODEL, the
 * preset's MIDI table. The footer says what happened, 2.5 s; a row that has one says its number while selected. (Hold FX on
 * PLAY: the SETTINGS page, as before) */
static void learn_persist(void);                       /* (px_midi_io.h: the store written, as a save) */
static void lt_open(void);                             /* (the preset's MIDI table, below) */
static void lt_draw(uint32_t now);
static void lt_target(char *t, uint32_t dst);
static int ui_live(void);                              /* (test build 47: PLAY's own view, below) */
static void swe_open_at(uint32_t i);                   /* (ettorebox beta 56: the SWITCHES page, below; beta 62: on a switch, */
static void swe_open_base(void);                       /*  or on the base) */
static void path_open(void);                           /* (ettorebox beta 56: path B's page, below) */
static void path_draw(void);
static uint8_t ui_pt;                                  /* (beta 56: on PLAY the split (1) or the merge (2) selected, else a block) */
static uint8_t ui_lv;                                  /* (beta 64: on PLAY the LEVEL row selected (1), its level being set (2)) */
static void swe_draw(void);
static void sw_exp_text(char *t, uint32_t w);
enum { UL_NONE, UL_DONE, UL_CLEARED, UL_FULL, UL_CANCEL, UL_NOCTL, UL_INSET, UL_FEET, UL_TAP };   /* (test build 53: UL_NOCTL a
                                                       * row with none, UL_INSET the input check's setting; beta 54: UL_FEET, the
                                                       * mode; beta 55: UL_TAP, the tempo a tap set) */
static struct { uint8_t note, cc; uint32_t note_t, sig, now; } ul;   /* (now: the last pass's time) */
#if PX_OWN_FX
static void ui_tap_note(void) { ul.note = UL_TAP; ul.note_t = ul.now; }   /* (beta 55: px_midi_io.h px_midi_tap, TEMPO 120 BPM) */
#endif
static void ui_src(char *t, uint32_t s)                /* a learned control's name: "CC 25", or the pedal's own footswitch (54) */
{
    if (s >= PXM_CC_FSL) { b_str(t, s == PXM_CC_FSL ? "FOOT L" : "FOOT R"); return; }
    b_str(t, "CC "); b_num(t, s);
}
static int ui_row_nums(uint32_t item, uint32_t *dsw, uint32_t *dval)   /* a row's numbers: 1 a setting, 0 ON, -1 none (MODEL) */
{
    if (item == 1u) { *dsw = PXM_CC_TOGGLE0 + ui_blk; *dval = PXM_CC_ON0 + ui_blk; return 0; }
    if (item >= 2u && ui_gt_row((int)item - 2) >= 0) return -2;   /* (test build 53: GTR TONE, PICKUP, INPUT: none) */
    if (item >= 2u) {
        *dsw = *dval = px_cc_param(ui_blk, item - 2u);
#if PX_OWN_FX
        if (item == 2u && px_sync_top((int)ui_blk, PRESET.type[ui_blk], 0) > 100) *dsw = PXM_CC_TAP;   /* (beta 55: TIME, RATE:
                                                       * a switch taps the tempo, a pedal moves the setting) */
#endif
        return 1;
    }
    return -1;
}
static int ui_learn_nums(uint32_t *dsw, uint32_t *dval) { return ui_row_nums(ui_item, dsw, dval); }   /* the selected row's */
static int ui_row_cc(uint32_t item)                    /* the control a row has in this preset, -1: none (its tag). Beta 56: none,
                                                        * nothing is learned on a row any more (the scenes' switches instead) */
{
    (void)item;
    return -1;
}
/* test build 48: the guided learn, a page of its own (46 and 47 asked in the footer, and any control but PUSH ended a pedal's
 * heel and toe with the whole range, saying LEARNED all the same). A step at a time, each saying what to do and with which
 * control: 1 PEDAL or SWITCH (the knob; PUSH: next); 2 the controller heard (a pedal at its first message; a switch pressed and
 * let go, or not, within 1.2 s); on a setting 3 the value at the heel (a switch: OFF) and 4 at the toe (ON), set with the
 * knob and heard, the pedal held there: where it is is taken too (its own travel, heel to toe); PUSH: next. HOME at any step:
 * nothing learned, nothing changed. Meanwhile the controller moves nothing; the setting's own value comes back at the end.
 * Test build 51: a pedal on a block's setting (not the GATE's) has a step 5, WHEN SFX IS OFF: VOLUME (a two-job pedal, px_midi.h
 * PXM_PL_DUAL: the block's on/off picks its job, the line at the screen's right edge says which) or NOTHING (as before).
 * VOLUME to begin with on a WAH's or AUTO WAH's sweep and a WHAMMY's PEDAL */
enum { LG_TYPE, LG_LISTEN, LG_LO, LG_HI, LG_DUAL };
#define LG_Y0 62u                                      /* (the steps, a row each) */
#define LG_ROW 19u                                     /* (test build 51: five of them) */
#define LG_BIG 158u                                    /* (the step's own: what to do, the value) */
static struct {
    uint8_t step, sw, knob, k, orig, lo, clo, src, pos, scene;   /* (scene, test build 49: 1 + the scene whose switch is learned) */
    uint8_t hi, chi, dual;                             /* (test build 51: the toe's, for after step 5; the choice there) */
    uint32_t blk, item, slot, dsw, dval, shown;
} lg;
static int lg_two(void) { return lg.knob && !lg.sw && px_midi_pl_dual_ok(lg.dval); }   /* (test build 51: a step 5) */
#if PX_OWN_FX
static int lg_tap(void) { return lg.sw && lg.dsw == PXM_CC_TAP; }   /* (beta 55: a switch on TIME or RATE: TAP, done when heard) */
#else
#define lg_tap() 0
#endif
static void lg_val(char *b, uint32_t v)                /* a setting's value as its page shows it */
{
    b[0] = 0;
    if (!px_param_text((int)lg.blk, PRESET.type[lg.blk], lg.k, (int)v, b)) num3(b, v);
}
static void lg_open(int knob, uint32_t dsw, uint32_t dval)
{
    char t[32] = "";
    memset(&lg, 0, sizeof lg);
    lg.knob = (uint8_t)knob; lg.sw = (uint8_t)!knob;   /* (on a setting a pedal, on ON a switch, to begin with) */
    lg.blk = ui_blk; lg.item = ui_item; lg.slot = cur_preset; lg.dsw = dsw; lg.dval = dval;
    if (knob) { lg.k = (uint8_t)(ui_item - 2u); lg.orig = PRESET.p[ui_blk][lg.k]; }
    lg.dual = (uint8_t)(knob && px_midi_dual_engine(&PRESET, ui_blk, lg.k));   /* (51: a wah's or whammy's: VOLUME) */
    lg.shown = ~0u; lg.pos = 0xFFu;
    ui_mode = M_GUIDE;
    lcd_rect(0, 30, 240, 210, UI_BG);
    lcd_rect(0, 0, 240, 30, UI_ACC);
    ft_box(8, 4, 100, "LEARN", &FT_MD, BLK, UI_ACC, 0);
    ft_box(108, 8, 128, "HOME: CANCEL", &FT_SM, BLK, UI_ACC, 2);
    lt_target(t, knob ? dval : dsw);                   /* ("GT PRESET LVL", "DLY ON/OFF") */
    ft_box(0, 34, 240, t, &FT_MD, UI_TXT, UI_BG, 1);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    uc.screen = -1;
}
static void lg_close(int note)                         /* back to the block page, the setting's own value back */
{
    px_learn_cancel(); mid_learn.hold = 0xFFu; mid_learn.keep = 0; mid_learn.pedal = 0;
    if (lg.knob && cur_preset == lg.slot) PRESET.p[lg.blk][lg.k] = lg.orig;
    ui_mode = lg.scene ? M_CHAIN : M_BLOCK; ui_blk = lg.blk; ui_item = lg.item;   /* (a scene's: back to PLAY) */
    if ((int)ui_item >= ui_nitems()) ui_item = 0;      /* (another preset meanwhile: its own rows) */
    ul.note = (uint8_t)note; ul.note_t = ul.now; ul.cc = lg.src;
    uc.screen = -1; ui_invalidate();
}
static void lg_finish(uint32_t hi, uint32_t chi)
{
    const uint32_t dst = mid_learn.rdst, mode = mid_learn.rmode | (lg_two() && lg.dual ? PXM_PL_DUAL : 0u);   /* (51) */
    if (px_midi_pl_put(lg.slot, lg.src, dst, mode, dst == lg.dsw ? lg.dval : lg.dsw, lg.knob ? lg.lo : 0u,
                       lg.knob ? hi : 100u)) { lg_close(UL_FULL); return; }
    if (lg.knob && !lg.sw) {                           /* (a pedal on a setting: its own travel) */
        const int i = px_midi_pl_row(lg.slot, dst, 0xFFu);
        if (i >= 0) { mid_pl[i].clo = lg.clo; mid_pl[i].chi = (uint8_t)chi; }
    }
    learn_persist();
    px_midi_dual_sync(cur_preset);                     /* (test build 51: the engine told) */
    lg_close(UL_DONE);
}
static void lg_arm(void)
{
    px_learn_arm(lg.slot, lg.dsw, lg.dval, lg.knob && !lg_tap(), ul.now);
    mid_learn.pedal = (uint8_t)!lg.sw; mid_learn.keep = 1;
}
static void lg_scene(uint32_t n)                       /* test build 49: a scene's switch, from SCENES' view: PRESS THE SWITCH */
{
    lg_open(0, PXM_CC_SCENE0 + n, PXM_CC_SCENE0 + n);
    lg.scene = (uint8_t)(1u + n); lg.step = LG_LISTEN;
    lg_arm();
}
static void lg_knob(int dd, int fast)
{
    if (lg.step == LG_TYPE) lg.sw ^= 1u;
    else if (lg.step == LG_DUAL) lg.dual ^= 1u;        /* (test build 51) */
    else if (lg.step >= LG_LO) {
        const int v = PRESET.p[lg.blk][lg.k] + dd * (fast ? 5 : 1);
        PRESET.p[lg.blk][lg.k] = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
    }
}
static void lg_tick(uint32_t now)
{
    uint32_t src = 0;
    if (ui_mode != M_GUIDE) return;
    if (cur_preset != lg.slot) { lg_close(UL_CANCEL); return; }   /* (another preset, from a controller or the editor) */
    if (lg.step != LG_LISTEN) return;
    const int r = px_learn_poll(now, &src);
    if (r == PXL_SILENT) { lg_arm(); return; }         /* (here it waits as long as it takes) */
    if (r != PXL_DONE) return;
    lg.src = (uint8_t)src;
    if (!lg.knob || lg_tap()) { lg_finish(100u, 127u); return; }   /* (ON, TAP: that is all) */
    mid_learn.hold = (uint8_t)src;                     /* (it moves nothing until it is done) */
    mid_learn.last = (uint8_t)(lg.sw ? 0u : mid_learn.last);
    lg.step = LG_LO;
}
static UI_SMALL void lg_draw(void)
{
    const int two = lg_two();
    const uint32_t v = lg.knob ? PRESET.p[lg.blk][lg.k] : 0u, n = lg.knob && !lg_tap() ? (two ? 5u : 4u) : 2u;
    const uint32_t key = lg.step | (uint32_t)lg.sw << 3 | v << 4 | (uint32_t)lg.src << 11 | (uint32_t)mid_learn.got << 18 |
                         (uint32_t)lg.lo << 19 | (uint32_t)lg.dual << 26 | (uint32_t)two << 27;
    char t[24];
    if (key != lg.shown) {
        static const char *const LG_STEP[2][4] = {{"1  PEDAL OR SWITCH", "2  MOVE THE PEDAL", "3  VALUE AT THE HEEL", "4  VALUE AT THE TOE"},
                                                  {"1  PEDAL OR SWITCH", "2  PRESS THE SWITCH", "3  VALUE AT OFF", "4  VALUE AT ON"}};
        static const char *const LG_SAY[2][4] = {{"WHAT WILL YOU USE?", "MOVE THE PEDAL", "PEDAL AT THE HEEL", "PEDAL AT THE TOE"},
                                                 {"WHAT WILL YOU USE?", "PRESS THE SWITCH", "SWITCH OFF", "SWITCH ON"}};
        lg.shown = key;
        for (uint32_t i = 0; i < 5u; i++) {
            const uint32_t y = LG_Y0 + i * LG_ROW, cur = i == lg.step;
            const uint16_t bg = cur ? C_CARD : UI_BG, fg = i < lg.step ? UI_TXT : cur ? UI_ACC : UI_DIM;
            if (i >= n) { lcd_rect(4, y, 232, LG_ROW - 2u, UI_BG); continue; }
            t[0] = 0;
            if (i == 0u) b_str(t, lg_tap() ? "TAP" : lg.sw ? "SWITCH" : "PEDAL");
            else if (i == 1u && lg.step > 1u) ui_src(t, lg.src);
            else if (i == 2u && lg.step > 2u) lg_val(t, lg.lo);
            else if (i == 3u && lg.step > 3u) lg_val(t, lg.hi);
            ui_rbox(4, y, 232, LG_ROW - 2u, 5, bg, UI_BG);
            if (i < 4u) ft_box(10, y + 1u, 150, LG_STEP[lg.sw][i], &FT_SM, fg, bg, 0);
            else { char r[16] = "5  "; b_str(r, px_block_label(lg.blk)); b_str(r, " OFF"); ft_box(10, y + 1u, 150, r, &FT_SM, fg, bg, 0); }
            ft_box(160, y + 1u, 70, t, &FT_SM, fg, bg, 2);
        }
        if (lg.step == LG_DUAL) {                      /* (test build 51: WHEN SFX IS OFF, the pedal is ...) */
            t[0] = 0; b_str(t, "WHEN "); b_str(t, px_block_label(lg.blk)); b_str(t, " IS OFF");
            ft_box(0, LG_BIG, 240, t, &FT_MD, UI_TXT, UI_BG, 1);
        } else ft_box(0, LG_BIG, 240, LG_SAY[lg.sw][lg.step], &FT_MD, UI_TXT, UI_BG, 1);
        t[0] = 0;
        if (lg.step == LG_TYPE) b_str(t, lg_tap() ? "TAP SWITCH" : lg.sw ? "SWITCH" : "PEDAL");
        else if (lg.step == LG_LISTEN) b_str(t, mid_learn.got ? "HEARD" : "LISTENING");
        else if (lg.step == LG_DUAL) b_str(t, lg.dual ? "VOLUME" : "NOTHING");
        else lg_val(t, v);
        ft_box(0, LG_BIG + 26u, 240, t, lg.step == LG_LISTEN ? &FT_MD : &FT_NM, lg.step == LG_LISTEN ? UI_DIM : UI_ACC, UI_BG, 1);
        if (lg.step == LG_LISTEN) lcd_rect(0, LG_BIG + 49u, 240, 9, UI_BG);   /* (FT_MD under FT_NM's height) */
        ft_box(0, F_Y + 3u, 240, lg.step == LG_TYPE ? "KNOB: CHOOSE    PUSH: NEXT" : lg.step == LG_LISTEN ? "HOME: CANCEL"
                                 : lg.step == LG_DUAL ? "KNOB: CHOOSE    PUSH: DONE"
                                 : lg.step == LG_LO || two ? "KNOB: VALUE    PUSH: NEXT" : "KNOB: VALUE    PUSH: DONE",
               &FT_SM, UI_ACC, UI_PANEL, 1);
        lg.pos = 0xFFu;
    }
    if (lg.step >= LG_LO && !lg.sw && mid_learn.last != lg.pos) {   /* (where the pedal is: a bar above the footer) */
        const uint32_t w = (uint32_t)mid_learn.last * 224u / 127u;
        lg.pos = mid_learn.last;
        lcd_rect(8, F_Y - 6u, w, 4, UI_ACC); lcd_rect(8u + w, F_Y - 6u, 224u - w, 4, C_BAR);
    } else if (lg.step < LG_LO && lg.pos != 0xFEu) { lg.pos = 0xFEu; lcd_rect(8, F_Y - 6u, 224, 4, UI_BG); }
}
/* ---- test build 53: the input check. The guitar's loudest lately (the includer's PX_IN_PEAK: px_audio.h a_in_peak_take, 1.0
 * the converter's full scale), held IC_HOLD ms, against the level the amps and drives were voiced for: a guitar played hard
 * peaking at 0.15 of the engine's full scale, -16.5 dB (tools/calib_levels.py, tools/sim GUITAR_LEVEL), 4 dB higher where a
 * synth follows the notes (its gate opens at a fixed level). The engine gets the converter x 0.5 x INPUT: at the engine a peak
 * is the converter's dB - 6 + INPUT. Within 3 dB: GOOD; else the dB to change. A clip at the converter (0.97 of its full scale)
 * INPUT cannot help: the guitar's volume can. The GT page's INPUT row says it in its footer, SETTINGS' INPUT row on its LAST
 * line; hold FX on either: the pedal sets it (ig, below) */
#ifndef PX_IN_PEAK
#if OP_BT_AUDIO
#error "the Bluetooth image gives the input check its peak (openpocket.c PX_IN_PEAK)"
#endif
#define PX_IN_PEAK() 0.0f                              /* (the simulators': nothing heard, unless they give their own) */
#endif
enum { IC_QUIET, IC_LOW, IC_GOOD, IC_HOT, IC_CLIP };
#define IC_HOLD 3000u
#define IC_QUIET_PK 0.0015f                            /* (-56 dB at the converter: nothing played) */
static struct { float pk, last; uint32_t pk_t, clip_t; } ic;
static void ic_tick(uint32_t now)
{
    const float p = PX_IN_PEAK();
    ic.last = p;
    if (p >= 0.97f) ic.clip_t = now | 1u;
    if (p >= ic.pk || now - ic.pk_t >= IC_HOLD) { ic.pk = p; ic.pk_t = now; }
}
static int ic_synth(void)                              /* a synth that follows the notes is on: it wants 4 dB more */
{
    const uint32_t t = PRESET.type[PX_B_SYN] % PX_SYN_COUNT;
    return PRESET.on[PX_B_SYN] && (t == PX_SYN_MONO || t == PX_SYN_PWM || t == PX_SYN_BASS || t == PX_SYN_FLUTE);
}
static UI_SMALL int ic_verdict(float pk, int db, int synth, int clipped, int *chg)
{
    *chg = 0;
    if (clipped) return IC_CLIP;
    if (pk < IC_QUIET_PK) return IC_QUIET;
    const float d = (synth ? -12.5f : -16.5f) - (8.6858896f * logf(pk) - 6.0206f + (float)db);   /* (20 log10) */
    *chg = (int)(d + (d >= 0.0f ? 0.5f : -0.5f));
    return *chg > 3 ? IC_LOW : *chg < -3 ? IC_HOT : IC_GOOD;
}
static int ic_db(int global) { return global ? px_in_db : px_in_eff(&PRESET, px_scene_tone(), px_scene_in_db()).db; }
static int ic_clipped(void) { return ic.clip_t && (int32_t)(ul.now - ic.clip_t) < (int32_t)IC_HOLD; }   /* (beta 59: clip_t,
                                                        * now | 1, can be 1 ms past now: a clip missed for that ms) */
/* the verdict as a line: "LOW +6 DB: AMP DRV" (the blocks of this preset that the level changes, as many as fit w px; "CLEAN"
 * where none does: INPUT is its volume), "GOOD", "HOT -3 DB", "CLIPS: GUITAR DOWN", "PLAY HARD TO CHECK" */
static UI_SMALL void ic_text(char *t, uint16_t *c, int global, uint32_t w)
{
    int chg;
    const int v = ic_verdict(ic.pk, ic_db(global), !global && ic_synth(), ic_clipped(), &chg);
    t[0] = 0;
    if (v == IC_CLIP) { b_str(t, "CLIPS: GUITAR DOWN"); *c = RED; return; }
    if (v == IC_QUIET) { b_str(t, "PLAY HARD TO CHECK"); *c = UI_DIM; return; }
    if (v == IC_GOOD) { b_str(t, "GOOD"); *c = GRN; }
    else { b_str(t, v == IC_LOW ? "LOW +" : "HOT -"); b_num(t, (uint32_t)(chg < 0 ? -chg : chg)); b_str(t, " DB"); *c = UI_ACC; }
    if (global) { if (ft_width(&FT_SM, t) + ft_width(&FT_SM, " FOR PRESETS ON SETTINGS") <= w) b_str(t, " FOR PRESETS ON SETTINGS"); return; }
    static const uint8_t R[6] = {PX_B_AMP, PX_B_DRIVE, PX_B_SYN, PX_B_COMP, PX_B_SFX, PX_B_GATE};
    const uint32_t sfx = PRESET.type[PX_B_SFX] % PX_SFX_COUNT;
    int n = 0;
    for (int i = 0; i < 6; i++) {
        const uint32_t b = R[i];
        if (!PRESET.on[b] || (b == PX_B_SFX && sfx != PX_SFX_AUTOWAH && sfx != PX_SFX_SYNTH)) continue;
        char x[8]; x[0] = 0; b_str(x, n ? " " : ": "); b_str(x, px_block_label((int)b));
        if (ft_width(&FT_SM, t) + ft_width(&FT_SM, x) > w) break;
        b_str(t, x); n++;
    }
    if (!n && ft_width(&FT_SM, t) + ft_width(&FT_SM, ": CLEAN") <= w) b_str(t, ": CLEAN");
}
/* hold FX on INPUT (the GT page's, or SETTINGS'): the pedal sets it from your playing. A page of its own: PLAY HARD (IG_LISTEN ms
 * from the first note: the loudest, and a clip at the converter), then what it heard and where it goes: the patch's INPUT or,
 * while a scene plays, that scene's step (the knob picks); PUSH sets it, HOME leaves things as they were. From SETTINGS: its INPUT,
 * every preset on SETTINGS. The preset changing meanwhile (a controller, the editor): left as it was */
enum { IG_LISTEN, IG_RESULT };
#define IG_LISTEN_MS 4000u
#define IG_WAIT_MS 15000u
static struct {
    uint8_t step, from, scene, where, v;               /* (from: 0 the GT page, 1 SETTINGS; scene: 1 + the scene playing) */
    int8_t chg;
    uint32_t t_open, t0, slot, shown;
    float pk;
    uint8_t clip, item;
} ig;
static void ig_frame(void)
{
    lcd_rect(0, 30, 240, 210, UI_BG);
    lcd_rect(0, 0, 240, 30, UI_ACC);
    ft_box(8, 4, 224, "INPUT CHECK", &FT_MD, BLK, UI_ACC, 0);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    uc.screen = -1;
}
static UI_SMALL void ig_open(int from)
{
    memset(&ig, 0, sizeof ig);
    ig.from = (uint8_t)from; ig.t_open = ul.now; ig.slot = cur_preset; ig.item = (uint8_t)ui_item; ig.shown = ~0u;
    if (!from && (px_sc.set >> (px_sc.cur & 3u) & 1u)) ig.scene = (uint8_t)(1u + (px_sc.cur & 3u));
    ui_mode = M_GAIN;
    ig_frame();
}
static void midi_frame_back(void);                    /* (below: SETTINGS again, as it was left) */
static UI_SMALL void ig_close(void)
{
    if (ig.from) { midi_frame_back(); return; }
    ui_mode = M_BLOCK; ui_blk = PX_B_GATE; ui_item = ig.item;
    if ((int)ui_item >= ui_nitems()) ui_item = 0;
    uc.screen = -1; ui_invalidate();
}
static UI_SMALL void ig_tick(uint32_t now)
{
    if (ui_mode != M_GAIN) return;
    if (!ig.from && cur_preset != ig.slot) { ig_close(); return; }
    if (ig.step != IG_LISTEN) return;
    if (!ig.t0) {
        if (ic.last >= IC_QUIET_PK) { ig.t0 = now | 1u; ig.pk = ic.last; }
        else if (now - ig.t_open >= IG_WAIT_MS) { ig.step = IG_RESULT; ig.v = IC_QUIET; }
        return;
    }
    if (ic.last > ig.pk) ig.pk = ic.last;
    if (ic.last >= 0.97f) ig.clip = 1;
    if (now - ig.t0 >= IG_LISTEN_MS) {
        int chg;
        ig.v = (uint8_t)ic_verdict(ig.pk, ic_db(ig.from), !ig.from && ic_synth(), ig.clip, &chg);
        ig.chg = (int8_t)chg; ig.step = IG_RESULT;
    }
}
static int ig_patch_db(void)                           /* the patch's INPUT in dB (SETTINGS' where it has none) */
{
    const uint32_t i = px_gt_input(PRESET.p[PX_B_GATE][PX_GT_INPUT]);
    return i ? (int)i - 1 + PX_IN_DB_MIN : px_in_db;
}
static uint32_t ig_step_for(int db)                    /* the scene step nearest db */
{
    uint32_t best = 0;
    for (uint32_t k = 1; k < 8u; k++) { const int a = PX_SI_DB[k] - db, b = PX_SI_DB[best] - db; if ((a < 0 ? -a : a) < (b < 0 ? -b : b)) best = k; }
    return best;
}
static UI_SMALL void ig_apply(void)
{
    if (ig.v != IC_LOW && ig.v != IC_HOT) return;
    ul.note = UL_INSET; ul.note_t = ul.now;
    if (ig.from) { px_in_db = (int8_t)px_in_db_clamp(px_in_db + ig.chg); a_in_gain_apply(); return; }
    if (ig.where && ig.scene) {
        const uint32_t n = ig.scene - 1u, st = ig_step_for(PX_SI_DB[px_si_step(px_si, n)] + ig.chg);
        px_si = (uint16_t)px_si_with(px_si, n, st);
        ul.cc = (uint8_t)(0x80u | n << 3 | st);         /* (the note: SCENE n +9 DB) */
        return;
    }
    const int db = px_in_db_clamp(ig_patch_db() + ig.chg);
    PRESET.p[PX_B_GATE][PX_GT_INPUT] = (uint8_t)(db + 1 - PX_IN_DB_MIN);
    ul.cc = (uint8_t)(db + 64);                         /* (the note: INPUT +6 DB) */
}
static void ig_knob(int dd) { (void)dd; if (ig.step == IG_RESULT && ig.scene && (ig.v == IC_LOW || ig.v == IC_HOT)) ig.where ^= 1u; }
static __attribute__((noinline)) void ig_db_text(char *t, int db) { if (db > 0) b_str(t, "+"); else if (db < 0) b_str(t, "-"); b_num(t, (uint32_t)(db < 0 ? -db : db)); b_str(t, " DB"); }
static UI_SMALL void ig_draw(void)
{
    const uint32_t key = ig.step | (uint32_t)ig.where << 2 | (uint32_t)(ig.t0 != 0) << 3 |
                         (uint32_t)(ig.t0 ? (ul.now - ig.t0) / 1000u : 0u) << 4 | (uint32_t)ig.v << 8;
    const float pk = ig.step == IG_LISTEN ? ic.last : ig.pk;
    char t[32];
    {   /* the level the chain gets, -40 .. 0 dB, the target's 6 dB marked: drawn every pass (it moves) */
        const float want = !ig.from && ic_synth() ? -12.5f : -16.5f;
        const float at = pk > 1e-6f ? 8.6858896f * logf(pk) - 6.0206f + (float)ic_db(ig.from) : -99.0f;
        const uint32_t X = 10u, W = 220u, Y = 150u;
        const int wa = (int)((want - 3.0f + 40.0f) * W / 40.0f), wb = (int)((want + 3.0f + 40.0f) * W / 40.0f);
        static int fb = -1;
        int f = (int)((at + 40.0f) * W / 40.0f);
        if (f < 0) f = 0;
        if (f > (int)W) f = (int)W;
        if (f != fb || ig.shown == ~0u) {
            fb = f;
            lcd_rect(X, Y, (uint32_t)f, 10, at > want + 3.0f ? UI_ACC : at >= want - 3.0f ? GRN : UI_DIM);
            lcd_rect(X + (uint32_t)f, Y, W - (uint32_t)f, 10, C_BAR);
            lcd_rect(X + (uint32_t)wa, Y + 12u, (uint32_t)(wb - wa), 3, GRN);   /* (where GOOD is) */
            ft_box(X + (uint32_t)wa - 20u, Y + 18u, (uint32_t)(wb - wa) + 40u, "GOOD", &FT_SM, GRN, UI_BG, 1);
        }
    }
    if (key == ig.shown) return;
    ig.shown = key;
    t[0] = 0;
    if (ig.from) b_str(t, "SETTINGS: INPUT");
    else { b_str(t, "PRESET "); b_num(t, cur_preset + 1u); if (ig.scene) { b_str(t, "  SCENE "); b_num(t, ig.scene); } }
    ft_box(0, 36, 240, t, &FT_SM, UI_DIM, UI_BG, 1);
    t[0] = 0;
    if (ig.step == IG_LISTEN) b_str(t, "PLAY HARD");
    else if (ig.v == IC_QUIET) b_str(t, "NOTHING HEARD");
    else if (ig.v == IC_CLIP) b_str(t, "GUITAR TOO HOT");
    else if (ig.v == IC_GOOD) b_str(t, "GOOD");
    else { b_str(t, ig.v == IC_LOW ? "LOW: " : "HOT: "); ig_db_text(t, ig.chg); }
    ft_box(0, 66, 240, t, &FT_MD, ig.step == IG_LISTEN ? UI_TXT : ig.v == IC_GOOD ? GRN : ig.v == IC_CLIP ? RED : UI_ACC, UI_BG, 1);
    t[0] = 0;
    if (ig.step == IG_LISTEN) {
        if (!ig.t0) b_str(t, "AS LOUD AS YOU PLAY LIVE");
        else { b_str(t, "LISTENING "); b_num(t, (IG_LISTEN_MS - (ul.now - ig.t0) + 999u) / 1000u); b_str(t, " S"); }
    } else if (ig.v == IC_CLIP) b_str(t, "TURN THE GUITAR DOWN");
    else if (ig.v == IC_QUIET) b_str(t, "PLAY, THEN TRY AGAIN");
    else if (ig.v == IC_GOOD) b_str(t, "NOTHING TO CHANGE");
    else if (ig.from) { b_str(t, "INPUT "); ig_db_text(t, px_in_db_clamp(px_in_db + ig.chg)); }
    else if (ig.where && ig.scene) {
        const uint32_t n = ig.scene - 1u;
        b_str(t, "SCENE "); b_num(t, ig.scene); b_str(t, " "); ig_db_text(t, PX_SI_DB[ig_step_for(PX_SI_DB[px_si_step(px_si, n)] + ig.chg)]);
    } else { b_str(t, "PATCH INPUT "); ig_db_text(t, px_in_db_clamp(ig_patch_db() + ig.chg)); }
    ft_box(0, 100, 240, t, &FT_SM, UI_TXT, UI_BG, 1);
    t[0] = 0;
    if (ig.step == IG_RESULT && ig.scene && (ig.v == IC_LOW || ig.v == IC_HOT)) b_str(t, ig.where ? "KNOB: THIS SCENE" : "KNOB: THE PATCH");
    ft_box(0, 122, 240, t, &FT_SM, UI_ACC, UI_BG, 1);
    ft_box(0, F_Y + 3u, 240, ig.step == IG_LISTEN ? "HOME: CANCEL" : (ig.v == IC_LOW || ig.v == IC_HOT) ? "PUSH: SET   HOME: CANCEL" : "PUSH: OK",
           &FT_SM, UI_ACC, UI_PANEL, 1);
}
static void ui_learn_hold(uint32_t now)
{
    uint32_t dsw, dval;
    const int knob = ui_learn_nums(&dsw, &dval);
    ul.note_t = now;
    if (knob == -2 && ui_gt_row((int)ui_item - 2) == UI_GT_ROWS - 1) { ig_open(0); return; }   /* (test build 53: INPUT: set it
                                                                                       * from the playing) */
    if (knob == -2) { ul.note = UL_NOCTL; return; }    /* (test build 53: GTR TONE, PICKUP) */
    if (knob < 0) { lt_open(); return; }               /* (on MODEL: the preset's MIDI table) */
    const int i = px_midi_pl_row(cur_preset, dsw, dval);
    if (i >= 0) {                                      /* the row has one: cleared */
        ul.cc = mid_pl[i].src; memset(&mid_pl[i], 0xFF, sizeof mid_pl[i]);
        ul.note = UL_CLEARED;
        learn_persist();
        return;
    }
    ul.note = UL_NONE;
    lg_open(knob, dsw, dval);
}
static void ui_learn_tick(uint32_t now)               /* every pass: the guided learn's progress; the page's tags */
{
    ul.now = now;
    ic_tick(now); ig_tick(now);                        /* (test build 53: the input check) */
    if (ul.note && now - ul.note_t >= 2500u) ul.note = UL_NONE;
}
static int ui_learn_line(char *t, uint16_t *c)        /* a block page's footer for the learn: 0 none, else *t in *c */
{
    uint32_t dsw, dval;
    t[0] = 0;
    if (!UI_PAGE && ui_mode != M_CHAIN) return 0;      /* (49: PLAY says what happened too) */
    switch (ul.note) {
    case UL_DONE: b_str(t, "LEARNED: "); ui_src(t, ul.cc); if (PXM_IS_HOLD(mid_learn.rmode)) b_str(t, " HELD"); *c = GRN; return 1;
    case UL_CLEARED: ui_src(t, ul.cc); b_str(t, " CLEARED"); *c = UI_ACC; return 1;
    case UL_FEET: {                                    /* (beta 54: both footswitches, the mode they are in now; ul.cc bit 2: this
                                                        * preset has nothing for it, in amber: there they step the presets) */
        static const char *const FEET[3] = {"PRESETS", "STOMP", "SCENES"};
        b_str(t, "FOOTSW: "); b_str(t, FEET[ul.cc & 3u]);
        if (ul.cc & 4u) b_str(t, " (EMPTY)");
        *c = ul.cc & 4u ? UI_ACC : GRN; return 1;
    }
    case UL_TAP: b_str(t, "TEMPO "); b_num(t, pxt_bpm()); b_str(t, " BPM"); *c = GRN; return 1;   /* (beta 55) */
    case UL_FULL: b_str(t, "LEARN: 64 IN USE, FULL"); *c = RED; return 1;
    case UL_CANCEL: b_str(t, "LEARN: CANCELLED"); *c = UI_DIM; return 1;
    case UL_NOCTL: b_str(t, "NOT FOR A CONTROLLER"); *c = UI_DIM; return 1;
    case UL_INSET:                                     /* (ul.cc: 0x80 | scene << 3 | step, else the INPUT's dB + 64) */
        if (ul.cc & 0x80u) { b_str(t, "SCENE "); b_num(t, (ul.cc >> 3 & 3u) + 1u); b_str(t, " "); ig_db_text(t, PX_SI_DB[ul.cc & 7u]); }
        else { b_str(t, "INPUT SET "); ig_db_text(t, (int)ul.cc - 64); }
        *c = GRN; return 1;
    }
    if (!UI_PAGE) return 0;
    (void)dsw; (void)dval;
    if (ui_gt_row((int)ui_item - 2) == UI_GT_ROWS - 1) { ic_text(t, c, 0, ST_X - 4u); return 1; }   /* (test build 53: INPUT: the
                                                                                                * check) */
    return 0;
}
/* ettorebox beta 56: PLAY's SWITCHES view, the scene playing's switches (px_midi.h px_sr.sw): each its job (a block lit while on,
 * its model under; the scene, lit while it plays; TAP and its tempo; the boost, dark red while on), its switch's letter at the
 * right. Ettorebox beta 62: seven tiles, as the controls lie: FOOT L, FOOT R and the expression pedal above, the Chocolate's A-D
 * under, each with the job it has here, the scene's own or the base's (SETTINGS' BASE SWITCHES; px_midi.h px_sw_at); a setting
 * between two values lit at its ON value. The knob picks a tile (a ring), the footer says its job in full ("(BASE)": the base's),
 * PUSH opens its menu (swe_open_at) */
static const char *const SW_KEY[PX_SW_N + 1u] = {"L", "R", "A", "B", "C", "D", "EXP"};
static const char *const SWE_NAME[PX_SW_N + 1u] = {"FOOT L", "FOOT R", "CHOC A", "CHOC B", "CHOC C", "CHOC D", "EXP"};
static const uint8_t SW_TILE[PX_SW_N + 1u] = {0u, 1u, PX_SW_N, 2u, 3u, 4u, 5u};   /* (the tiles in the knob's order) */
static uint8_t sw_sel;                                 /* (the knob's tile, 0..6 in SW_TILE's order) */
static uint32_t sv_hash(uint32_t h, const char *s) { while (*s) h = (h ^ (uint8_t)*s++) * 16777619u; return h; }
static void sw_val_text(char *t, uint32_t b, uint32_t k, uint32_t v)   /* block b's setting k at v, as its page says it ("30",
                                                        * "+5TH", a NAM model's name): 11 letters at most */
{
    char g[16];
    const int ty = PRESET.type[b];
    g[0] = 0;
    if (ui_list_n((int)b, ty, (int)k) ? !ui_list_name((int)b, ui_list_of((int)b, (int)v), g) : !px_param_text((int)b, ty, (int)k, (int)v, g)) {
        g[0] = 0; b_num(g, v);
    }
    g[11] = 0;
    b_str(t, g);
}
static void sw_job_text(char *t, const uint8_t *s, uint32_t w)   /* a switch's entry's job in words ("DLY ON/OFF", "DRV GAIN
                                                        * 30/20"), after what t holds, in w px with it: a setting's text drops the
                                                        * block, then the setting's name, then its values, until it fits */
{
    const uint32_t j = px_sw_job_of(s), b = s[0] & 15u;
    switch (j) {
    case PX_J_ON: b_str(t, px_block_label((int)b)); b_str(t, " ON/OFF"); break;
    case PX_J_AB: b_str(t, px_block_label((int)b)); b_str(t, " A/B"); break;
    case PX_J_SCENE: { char l[10]; px_scene_label(l, s[1] & 3u, 0); b_str(t, l); break; }
    case PX_J_HOLD: b_str(t, px_block_label((int)b)); b_str(t, " HOLD"); break;   /* (beta 59) */
    case PX_J_TAP: b_str(t, "TAP"); break;
    case PX_J_NEXT: b_str(t, "NEXT PRESET"); break;
    case PX_J_PREV: b_str(t, "PREV PRESET"); break;
    case PX_J_BOOST: b_str(t, "BOOST"); break;
    default:
        if (j >= PX_J_PARAM) {                         /* (beta 62: the block, the setting, its ON value / its OFF one) */
            const uint32_t k = j - PX_J_PARAM;
            char *e = t;
            while (*e) e++;
            for (uint32_t v = 0; v < 4u; v++) {        /* ("DRV GAIN 30/20", "GAIN 30/20", "30/20", "SYN GUITAR") */
                *e = 0;
                if (v == 0u || v == 3u) { b_str(t, px_block_label((int)b)); b_str(t, " "); }
                if (v != 2u) b_str(t, px_param_name((int)b, PRESET.type[b], (int)k));
                if (v == 3u) break;                    /* (its values too wide even alone) */
                if (v != 2u) b_str(t, " ");
                sw_val_text(t, b, k, s[1]); b_str(t, "/"); sw_val_text(t, b, k, s[2]);
                if (ft_width(&FT_SM, t) <= w) break;
            }
        } else b_str(t, "NOTHING");                    /* (NOTHING, or the base's none: "CHOC A: NOTHING (BASE)") */
        break;
    }
}
static void sw_exp_text_of(char *t, const uint8_t *e, uint32_t w)   /* an expression pedal's entry's job in words, after what t
                                                        * holds, in w px with it: shorter when it does not fit */
{
    const uint32_t j = px_sw_exp_job_of(e), b = e[0] & 15u, k = e[1] & 7u;
    char *x = t;
    while (*x) x++;
    if (j == PX_E_NONE) { b_str(t, "NOTHING"); return; }
    if (j == PX_E_AUTO) { b_str(t, "AUTO (WAH, WHAMMY, VOL)"); if (ft_width(&FT_SM, t) > w) { *x = 0; b_str(t, "AUTO"); } return; }
    for (uint32_t v = 0; v < 3u; v++) {                /* ("DLY TIME + VOL", "TIME + VOL", "DLY TIME") */
        *x = 0;
        if (v != 1u) { b_str(t, px_block_label((int)b)); b_str(t, " "); }
        b_str(t, px_param_name((int)b, PRESET.type[b], (int)k));
        if (v < 2u && (e[1] & PX_E_DUAL)) b_str(t, " + VOL");
        if (ft_width(&FT_SM, t) <= w) break;
    }
}
static void sw_exp_text(char *t, uint32_t w) { sw_exp_text_of(t, px_sw_exp_at(px_sc.cur), w); }   /* (in the scene playing, its
                                                        * own or the base's) */
#endif
static void draw_hint(int force)
{
    int h = (int)ui_mode, alert = uc.status_kind == UI_ST_BYPASS;
#if PX_OWN_FX
    const int bare = (h == M_CHAIN || h == M_MOVE) && !ui_live();   /* (beta 64: PLAY's chain: no hints, only what must be said:
                                                        * the overload, a USB note, a learn's line, MOVE's controls; else nothing) */
    int save = !alert && !bare && h == M_CHAIN && uc.dirty == 1;   /* EDITED shows on PLAY: the footer names SAVE */
    const int scv = h == M_CHAIN && px_live == 2u && ui_live();   /* (test build 49: SCENES' view: its own controls) */
#else
    int save = !alert && h == M_CHAIN && uc.dirty;       /* EDITED shows on PLAY: the footer names SAVE */
#endif
#if PX_OWN_FX
    uint32_t note = alert ? 0u : PX_UI_NOTE();
    if (note > PXU_LOST || !UI_NOTE[note][0]) note = 0;
    char lt[64]; uint16_t lc = UI_DIM; uint32_t lh = 0;   /* (test build 46: the learn's line, and its text in the key) */
    int ln = alert ? 0 : ui_learn_line(lt, &lc);
    if (!ln && !alert && !save && h == M_CHAIN && px_live == 1u && ui_live()) {   /* (beta 56: SWITCHES' view: the expression
                                                        * pedal's job. Beta 62: the knob's tile's job, "(BASE)" the base's) */
        const uint32_t i = SW_TILE[sw_sel % (PX_SW_N + 1u)];
        int base;
        lt[0] = 0; b_str(lt, SWE_NAME[i]); b_str(lt, ": ");
        if (i == PX_SW_N) {
            const uint8_t *const e = px_sw_exp_at(px_sc.cur);
            base = e == px_g6.base + PX_SW_EXP;
            sw_exp_text_of(lt, e, 236u - (base ? ft_width(&FT_SM, " (BASE)") : 0u));
        }
        else {
            const uint8_t *const w = px_sw_at(px_sc.cur, i);
            base = w == px_g6.base + 3u * i;
            sw_job_text(lt, w, 236u - (base ? ft_width(&FT_SM, " (BASE)") : 0u));
        }
        if (base) b_str(lt, " (BASE)");
        lc = UI_DIM; ln = 1;
    }
    for (int i = 0; ln && lt[i]; i++) lh = lh * 31u + (uint8_t)lt[i];
    const int say = bare && (((alert || note || ln) && !ui_lv) || h == M_MOVE);   /* (beta 64: else the LEVEL row there,
                                                        * draw_level; selected, it keeps its place over what the strip says) */
    uc.lv_show = bare && !say;
    int key = h | alert << 4 | save << 5 | (int)note << 6 | ln << 9 | (int)(lh & 0x3FFFFu) << 10 | say << 28 | scv << 29 | bare << 30;
#else
    int key = h | alert << 4 | save << 5;
#endif
    if (!force && uc.hint == key) return;
    uc.hint = key;
#if PX_OWN_FX
    if (bare) {                                          /* (under the chain: the footer's strip only while it says something) */
        if (!say) { uc.lv = ~0u; return; }             /* (beta 64: the LEVEL row, all of it, draw_level) */
        lcd_rect(0, GR_Y1, 240, F_Y - GR_Y1, UI_BG);
        lcd_rect(0, F_Y, 240, 3, UI_PANEL);
    }
#endif
    if (alert) {                                         /* overload: what to do (a block page's whole footer turns red) */
        char t[40]; t[0] = 0;
        b_str(t, uc.screen ? "OVERLOAD: TURN A BLOCK OFF" : "TURN A BLOCK OFF  ");
        if (!uc.screen) b_str(t, uc.status);
        if (uc.screen) lcd_rect(0, F_Y, 240, 3, C_ALERT);
        ft_box(0, F_Y + 3u, 240, t, &FT_SM, WHT, uc.screen ? C_ALERT : UI_PANEL, 1);
        return;
    }
#if PX_OWN_FX
    if (note) {                                          /* (the hint's box: a block page keeps its load figure) */
        ft_box(0, F_Y + 3u, uc.screen ? ST_X - 2u : 240u, UI_NOTE[note], &FT_SM, note == PXU_OK ? GRN : RED, UI_PANEL,
               uc.screen ? 0 : 1);
        return;
    }
    if (ln) { ft_box(0, F_Y + 3u, uc.screen ? ST_X - 2u : 240u, lt, &FT_SM, lc, UI_PANEL, uc.screen ? 0 : 1); return; }
#endif
    if (save) {
        ft_box(0, F_Y + 3u, 116, "PUSH: EDIT", &FT_SM, UI_DIM, UI_PANEL, 2);
        ft_box(116, F_Y + 3u, 124, "  HOLD: SAVE", &FT_SM, UI_ACC, UI_PANEL, 0);
        return;
    }
#if PX_OWN_FX
    const char *t = scv ? "KNOB: SCENE    PUSH: RECALL" : h == M_MOVE ? (ui_pt ? "KNOB: MOVE    PUSH: DROP" : "KNOB: MOVE   FOOTSW: PATH A/B")
#else
    const char *t = h == M_MOVE ? "KNOB: MOVE    PUSH: DROP"
#endif
                  : h == M_EDIT ? "KNOB: VALUE   PUSH: OK"
                  : h == M_BLOCK ? "KNOB: SELECT  PUSH: EDIT"
                  : "KNOB: BLOCK  PUSH: EDIT  HOME: LIST";
    ft_box(0, F_Y + 3u, uc.screen ? ST_X - 2u : 240u, t, &FT_SM, UI_DIM, UI_PANEL, uc.screen ? 0 : 1);
}

#if PX_OWN_FX
/* ---- test build 49: scenes (px_midi.h px_sc) ---- */
static void sw_map(uint8_t *to)                        /* what each controller number does in this preset: its own first */
{
    uint32_t i;
    memset(to, 0xFF, 128);
    for (i = 0; i < PXM_MAP_N; i++) if (mid_map[i].src < 128u) to[mid_map[i].src] = mid_map[i].dst;
    for (i = 0; i < PXM_PL_N; i++) if (mid_pl[i].slot == cur_preset && mid_pl[i].src < 128u) to[mid_pl[i].src] = mid_pl[i].dst;
}
static uint32_t sc_now(void) { uint32_t m = 0; for (int b = 0; b < PX_NBLK; b++) m |= (uint32_t)(PRESET.on[b] != 0) << b; return m; }
static int sw_blk(uint32_t d)                          /* the block a switch's number turns on and off (ON's two), else -1 */
{
    return d < 128u && (px_cc_tab[d].kind == PXM_TOGGLE || px_cc_tab[d].kind == PXM_ON) ? px_cc_tab[d].blk : -1;
}
/* ettorebox beta 56: a scene is a whole sound: besides its blocks' on and off (its mask), each block's model and settings
 * (px_midi.h px_sr). The scene playing keeps them as they are when it is left, or saved (SAVE folds it); a scene recalled
 * gives them back; one never stored begins as things are. A preset from before beta 56 has masks only: a scene takes its
 * sound the first time it is left */
static void sc_snap_put(uint32_t n)
{
    px_snap_of(&PRESET, &px_sr.snap[n][0][0]);
    px_sr.flags |= (uint8_t)(1u << n);
}
static void sc_snap_put_from(uint32_t n, const uint8_t *q)   /* (protocol 10: a scene's sound from the editor, as px_snap_of keeps it) */
{
    uint8_t *const d = &px_sr.snap[n][0][0];
    memcpy(d, q, PX_SNAP_LEN);
    d[PX_B_GATE * (1u + PX_NPAR) + 1u + PX_GT_TONE] = 0; d[PX_B_GATE * (1u + PX_NPAR) + 1u + PX_GT_INPUT] = 0;
#if !PX_AMP_FIT
    px_amp_fix(d + PX_B_AMP * (1u + PX_NPAR), d + PX_B_AMP * (1u + PX_NPAR) + 1u);   /* (beta 57: an older editor's fitted amp:
                                                        * a NAM one; a stored scene's is turned as it loads, px_scstore.h) */
#endif
    px_sr.flags |= (uint8_t)(1u << n);
}
static void sc_snap_get(uint32_t n)
{
    const uint8_t *s = &px_sr.snap[n][0][0];
    if (!(px_sr.flags >> n & 1u)) return;
    for (int b = 0; b < PX_NBLK; b++, s += 1u + PX_NPAR) {
        if (s[0] < (uint32_t)px_ntypes(b)) PRESET.type[b] = s[0];
        memcpy(PRESET.p[b], s + 1, b == PX_B_GATE ? PX_GT_TONE : PX_NPAR);   /* (the GT: not its GTR TONE + PICKUP, INPUT) */
    }
}
static void ui_scene_recall(uint32_t n)                /* (CC 65 to 68: px_midi_io.h; the footswitches; PUSH on a tile) */
{
    if (n >= PX_SC_N) return;                          /* (beta 56: no SWITCH WINS: a scene sets every block's on and off) */
    px_sc.mask[px_sc.cur] = (uint16_t)((px_sc.mask[px_sc.cur] & ~PX_SC_BLOCKS) | sc_now());   /* (the one playing keeps its
                                                     * state; test build 53: and its tone) */
    px_sc.set |= (uint8_t)(1u << px_sc.cur);
    sc_snap_put(px_sc.cur);                            /* (beta 56: and its sound) */
    const uint32_t was = px_sc.cur;
    px_sc.cur = (uint8_t)n;
    if (!(px_sc.set >> n & 1u)) {                      /* (new: as things are; beta 56: the switches of the one left, unless
                                                        * the editor gave it its own: SCENE 8) */
        px_sc.mask[n] = (uint16_t)sc_now(); px_sc.set |= (uint8_t)(1u << n); sc_snap_put(n);
        if (!px_sw_has(n)) { memcpy(px_sr.sw[n], px_sr.sw[was], PX_SR_SW); px_sr.flags |= (uint8_t)(px_sw_has(was) ? 0x10u << n : 0u); }
        return;
    }
    for (int b = 0; b < PX_NBLK; b++) PRESET.on[b] = (uint8_t)(px_sc.mask[n] >> b & 1u);
    sc_snap_get(n);                                    /* (beta 56: its models and settings) */
    px_midi_dual_sync(cur_preset);                     /* (beta 56: its expression pedal's two jobs) */
}
static void sc_fold(void)                              /* (SAVE: the scene playing as it is now) */
{
    if (px_sc.set) {
        px_sc.mask[px_sc.cur] = (uint16_t)((px_sc.mask[px_sc.cur] & ~PX_SC_BLOCKS) | sc_now());   /* (53: its tone kept) */
        px_sc.set |= (uint8_t)(1u << px_sc.cur);
        sc_snap_put(px_sc.cur);                        /* (beta 56: and its sound) */
    }
    px_sr.flags &= (uint8_t)(0xF0u | px_sc.set);        /* (beta 56: no sound kept for a scene there is not) */
}
static uint8_t sc_sel;                                 /* (SCENES' view: the tile the knob is on) */
static uint32_t ui_scn_hash(uint32_t n)                /* (beta 59: scene n's name, its 8 letters: drawn again when it changes) */
{
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < PX_SCN_LEN; i++) h = (h ^ (uint8_t)px_scn[n & 3u][i]) * 16777619u;
    return h ^ h >> 15;
}
#endif
/* ===================================================== PLAY ======== */
#if PX_OWN_FX
static uint32_t sv_key[6];                             /* (beta 60: SCENES' view's top rows, as drawn: draw_live sv_rows) */
static uint8_t sv_was;                                 /* (that view was drawn last) */
#endif
static void draw_play_top(int force)
{
#if PX_OWN_FX
    {   /* ettorebox beta 60: SCENES' view has a top of its own, for playing live (draw_live: the number and the name in one row,
         * then what A-D and the expression pedal do in the scene playing). Changing view: the area cleared, all drawn again */
        const uint8_t sv = (uint8_t)(px_live == 2u && ui_live());
        if (sv != sv_was || (sv && force)) {           /* (a whole redraw in it too: its rows' gaps are not the CHAIN layout's) */
            lcd_rect(0, S_H, 240, T_Y0 - 2u - S_H, UI_BG);   /* (beta 64: from the status bar down: PLAY's redraw leaves each view
                                                        * its own gaps) */
            if (sv) lcd_rect(16, P_NAME_Y + 36u, 208, 1, C_LINE);
            sv_was = sv; force = 1;
        }
        if (force) memset(sv_key, 0xFF, sizeof sv_key);
        if (sv) return;
    }
    {   /* ettorebox beta 64: the scene first (the user: the scene playing is what matters, the preset comes second, the amp not at
         * all). A row for the preset, its number and its name, EDITED at its right; under it the scene playing, big, black on
         * amber as SCENES' view lights it: its number and its name ("SCENE" while it has none). A preset without scenes: its
         * name there, big. No amp: its page says it. Each part drawn again when it changes, every box with its own background;
         * the gaps painted on a redraw */
        char num[4], t[16], sn[12];
        const uint32_t n = cur_preset + 1u, scn = px_sc.set != 0u, c = px_sc.cur & 3u;
        const int d = ui_dirty();                      /* EDITED: the sound differs from its saved slot */
        num[0] = (char)('0' + n / 10u); num[1] = (char)('0' + n % 10u); num[2] = 0;
        memcpy(t, PRESET.name, 14); t[14] = 0;
        if (force) {                                   /* (over the row, at its sides, between, beside the scene, under it) */
            lcd_rect(0, S_H, 240, PT_ROW - S_H, UI_BG);
            lcd_rect(0, PT_ROW, 4, 23, UI_BG); lcd_rect(236, PT_ROW, 4, 23, UI_BG);
            lcd_rect(0, PT_ROW + 23u, 240, PT_SC - PT_ROW - 23u, UI_BG);
            lcd_rect(0, PT_SC, 4, PT_SCH, UI_BG); lcd_rect(236, PT_SC, 4, PT_SCH, UI_BG);
            lcd_rect(0, PT_SC + PT_SCH, 240, T_Y0 - 2u - PT_SC - PT_SCH, UI_BG);
        }
        uint32_t h = sv_hash(sv_hash(2166136261u, num), scn ? t : "") ^ (uint32_t)d << 31;
        if (force || h != uc.pt_row) {                 /* the preset's row (its name in the panel when there are no scenes) */
            const uint32_t nw = ft_width(&FT_MD, num) + 8u, cw = d ? ft_width(&FT_SM, "EDITED") + 6u : 0u;
            uc.pt_row = h;
            ft_box(4, PT_ROW, nw, num, &FT_MD, UI_ACC, UI_BG, 0);
            ft_box(4u + nw, PT_ROW, 232u - nw - cw, scn ? t : "", &FT_MD, UI_TXT, UI_BG, 0);
            if (cw) {
                lcd_rect(236u - cw, PT_ROW, cw, 4, UI_BG); lcd_rect(236u - cw, PT_ROW + 19u, cw, 4, UI_BG);
                ft_box(236u - cw, PT_ROW + 4u, cw, "EDITED", &FT_SM, UI_ACC, UI_BG, 2);
            }
        }
        uc.dirty = d;                                  /* (the footer's SAVE, draw_hint) */
        px_scene_label(sn, c, 0);
        h = scn ? (sv_hash(2166136261u, sn) ^ c << 1) | 1u : sv_hash(2166136261u, t) & ~1u;
        if (force || h != uc.pt_sc) {
            if (force || (uc.pt_sc & 1u) != scn) {     /* (the panel or the plain background: on a redraw, and from one to the other) */
                if (scn) ui_rbox(4, PT_SC, 232, PT_SCH, 6, UI_ACC, UI_BG); else lcd_rect(4, PT_SC, 232, PT_SCH, UI_BG);
            }
            uc.pt_sc = h;
            if (scn) {                                 /* the number, a gap, the name or SCENE: centred, amber all around them */
                const char dg[2] = {(char)('1' + c), 0};
                const char *const nm = px_scn[c][0] ? sn : "SCENE";
                const op_font *f = &FT_NM;
                const uint32_t wd = ft_width(&FT_XL, dg), y0 = PT_SC + (PT_SCH - 45u) / 2u;
                uint32_t wn = ft_width(f, nm);
                if (wd + 12u + wn > 216u) { f = &FT_MD; wn = ft_width(f, nm); }   /* (a wide name: smaller) */
                if (wd + 12u + wn > 216u) wn = 216u - wd - 12u;
                const uint32_t xs = 12u + (216u - wd - 12u - wn) / 2u + wd, ny = y0 + (45u - f->h) / 2u, wc = 216u - xs;
                ft_box(12, y0, xs - 12u, dg, &FT_XL, BLK, UI_ACC, 2);
                lcd_rect(xs, y0, 12, 45, UI_ACC);
                lcd_rect(xs + 12u, y0, wc, ny - y0, UI_ACC);
                ft_box(xs + 12u, ny, wc, nm, f, BLK, UI_ACC, 0);
                lcd_rect(xs + 12u, ny + f->h, wc, y0 + 45u - ny - f->h, UI_ACC);
            } else ft_box(4, PT_SC + (PT_SCH - 32u) / 2u, 232, t, &FT_NM, UI_TXT, UI_BG, 1);
        }
    }
#else
    if (force || uc.preset != cur_preset) {
        char b[4]; uint32_t n = cur_preset + 1u;
        b[0] = (char)('0' + n / 10u); b[1] = (char)('0' + n % 10u); b[2] = 0;
        ft_box(6, P_NUM_Y, 84, b, &FT_XL, UI_ACC, UI_BG, 0);
        uc.preset = cur_preset;
    }
    int at = PRESET.type[PX_B_AMP], ct = PRESET.type[PX_B_CAB], ao = PRESET.on[PX_B_AMP], co = PRESET.on[PX_B_CAB];
    int am = at == PX_AMP_NAM ? px_nam_model(PRESET.p[PX_B_AMP][0]) : -1;   /* v37: a NAM amp shows its model */
    int ald = uc.status_kind == UI_ST_LOADING && at == PX_AMP_NAM;   /* a NAM model loads: the name greys until it plays */
    if (force || at != uc.amp_t || ao != uc.amp_on || am != uc.amp_m || ald != uc.amp_ld) {
        char nm[12];
        const char *an = px_type_name(PX_B_AMP, at);
        if (am >= 0) { px_nam_name(am, nm); an = nm; }
        ft_box(94, P_NUM_Y + 4u, 142, ao ? an : "NO AMP", &FT_MD, ao && !ald ? BLK_COL[PX_B_AMP] : UI_DIM, UI_BG, 0);
        uc.amp_t = at; uc.amp_on = ao; uc.amp_m = am; uc.amp_ld = ald;
    }
    int cm = ct == PX_CAB_IR ? px_ir_slot(PRESET.p[PX_B_CAB][0]) : -1;   /* v38: a user IR shows its name */
    if (force || ct != uc.cab_t || co != uc.cab_on || cm != uc.cab_m) {
        char nm[12];
        const char *cn = px_type_name(PX_B_CAB, ct);
        if (cm >= 0) { px_ir_name(cm, nm); cn = nm; }
        ft_box(94, P_NUM_Y + 29u, 88, co ? cn : "NO CAB", &FT_SM, UI_DIM, UI_BG, 0);
        uc.cab_t = ct; uc.cab_on = co; uc.cab_m = cm;
    }
    int d = ui_dirty();                                /* EDITED: the sound differs from its saved slot */
    if (force || d != uc.dirty) { ft_box(182, P_NUM_Y + 29u, 54, d ? "EDITED" : "", &FT_SM, UI_ACC, UI_BG, 2); uc.dirty = d; }
    int nchg = force;
    for (int i = 0; i < 14; i++) if (uc.name[i] != PRESET.name[i]) nchg = 1;
    if (nchg) {
        ft_box(0, P_NAME_Y, 240, PRESET.name, &FT_NM, UI_TXT, UI_BG, 1);
        for (int i = 0; i < 14; i++) uc.name[i] = PRESET.name[i];
    }
#endif
}
/* ---- chain tiles: position i shows block PRESET.order[i] ---- */
static uint32_t tile_x(int i) { return 4u + (uint32_t)(i % T_COLS) * T_PITCH; }
static uint32_t tile_y(int i) { return T_Y0 + (uint32_t)(i / T_COLS) * T_DY; }
static void draw_tile(int i)
{
    int b = PRESET.order[i];
    uint32_t x = tile_x(i), y = tile_y(i);
    int on = PRESET.on[b] != 0, sel = (b == (int)ui_blk), mv = sel && ui_mode == M_MOVE;
    uint16_t bg = mv ? UI_ACC : (on ? BLK_COL[b] : C_OFF), fg = (on || mv) ? BLK : ft_mix(BLK_COL[b], C_OFF, 11);   /* (an off label: the block's colour at 11/15, contrast 2.6 to 7.2) */
    ui_rbox(x - 2u, y - 2u, T_W + 4u, T_H + 4u, 5, sel ? WHT : UI_BG, UI_BG);   /* selection ring (or nothing) */
    ui_rbox(x, y, T_W, T_H, 4, bg, sel ? WHT : UI_BG);
    ft_box(x + 2u, y + 5u, T_W - 4u, px_block_label(b), &FT_SM, fg, bg, 1);
    uc.tile_on[i] = (uint8_t)on; uc.tile_sel[i] = (uint8_t)sel; uc.tile_blk[i] = (uint8_t)b; uc.tile_mv[i] = (uint8_t)mv;
}
#if PX_OWN_FX
/* test build 47: PLAY VIEW SWITCHES (px_midi.h px_live): in place of the chain's tiles and the selected block, the blocks this
 * preset's controller switches turn on and off (its own learned ON rows, then the editor's for every preset), in the order of
 * the controllers' numbers, big, each in its colour when on, with its model: 6 at most. The knob shows the chain for 5 s */
#define LV_MAX 6u
#define LV_PEEK 5000u
#define LV_TAP (PX_NBLK + PX_SC_N)                     /* (beta 55: a tap switch's tile) */
static uint32_t lv_n = ~0u, lv_key[LV_MAX + 1u], lv_peek_t;   /* (what each tile shows: drawn again when it changes; beta 62:
                                                        * SWITCHES' seven) */
static uint8_t lv_peek;
static uint32_t live_list(uint8_t *blk, uint8_t *cc)   /* (blk PX_NBLK + n: scene n; test build 49. Beta 54: the footswitches'
                                                        * first, the left's rows then the right's, then the controllers') */
{
    uint8_t to[128];
    uint32_t n = 0, j, i;
    sw_map(to);
    px_cc_build();
    for (j = 0; j < 2u * PXM_PL_N + PXM_CC_FSL && n < LV_MAX; j++) {
        const px_pl_t *e = &mid_pl[j % PXM_PL_N];
        const uint32_t a = j >= 2u * PXM_PL_N ? j - 2u * PXM_PL_N : j < PXM_PL_N ? PXM_CC_FSL : PXM_CC_FSR;
        const uint32_t d = j >= 2u * PXM_PL_N ? to[a] : e->slot == cur_preset && e->src == a ? e->dst : 0xFFu, s = d - PXM_CC_SCENE0;
        const int k = sw_blk(d);
        const uint32_t x = s < PX_SC_N ? PX_NBLK + s : d == PXM_CC_TAP ? LV_TAP : k >= 0 ? (uint32_t)k : 0xFFu;   /* (55: TAP) */
        if (x == 0xFFu) continue;
        for (i = 0; i < n && blk[i] != x; i++) { }
        if (i == n) { blk[n] = (uint8_t)x; cc[n] = (uint8_t)a; n++; }   /* (a block, a scene once) */
    }
    return n;
}
static int ui_fs_any(void)                             /* (beta 56) the scene playing has a job for a footswitch: else STOMP is
                                                        * EMPTY (beta 62: its own or the base's) */
{
    return px_sw_job(px_sc.cur, 0) != PX_J_NONE || px_sw_job(px_sc.cur, 1) != PX_J_NONE;
}
static int ui_fs_any_learned(void)                     /* (beta 54) this preset has a footswitch learned */
{
    for (uint32_t i = 0; i < PXM_PL_N; i++) if (mid_pl[i].slot == cur_preset && mid_pl[i].src >= PXM_CC_FSL) return 1;
    return 0;
}
static int ui_live(void)
{
    uint8_t b[LV_MAX], c[LV_MAX];
    if (lv_peek && ul.now - lv_peek_t >= LV_PEEK) lv_peek = 0;
    if (!px_live || lv_peek || ui_mode != M_CHAIN) return 0;
    (void)b; (void)c;
    return 1;                                          /* (beta 56: both views always: SWITCHES' six tiles say what each does) */
}
static int lv_tile(uint32_t i, uint32_t x, uint32_t y, uint32_t w, uint32_t k, uint16_t bg, uint16_t fg, const char *l, const char *r,
                   const char *u);
static UI_SMALL void draw_sw(int force)
{
    if (force || lv_n != 0x200u) {
        lcd_rect(0, T_Y0 - 2u, 240, F_Y - (T_Y0 - 2u), UI_BG);
        lv_n = 0x200u;
        memset(lv_key, 0xFF, sizeof lv_key);
    }
    for (uint32_t t = 0; t <= PX_SW_N; t++) {
        const uint32_t i = SW_TILE[t], top = t < 3u, w = top ? 74u : 56u, sel = t == sw_sel;
        const uint32_t x = top ? 5u + t * 78u : 5u + (t - 3u) * 58u, y = T_Y0 + 2u + (top ? 0u : 50u);
        char l[12] = "-", u[20] = "";
        uint16_t bg = C_OFF, fg = UI_DIM;
        if (i == PX_SW_N) {                            /* (the expression pedal: AUTO, or a block's setting, lit while it is on) */
            const uint8_t *const e = px_sw_exp_at(px_sc.cur);
            const uint32_t j = px_sw_exp_job_of(e), b = e[0] & 15u;
            if (j == PX_E_AUTO) { l[0] = 0; b_str(l, "AUTO"); b_str(u, "WAH VOL"); fg = UI_TXT; }
            else if (j == PX_E_SET) {
                const int on = PRESET.on[b] != 0;
                l[0] = 0; b_str(l, px_block_label((int)b)); b_str(u, px_param_name((int)b, PRESET.type[b], (int)(e[1] & 7u)));
                bg = on ? BLK_COL[b] : C_OFF; fg = on ? BLK : ft_mix(BLK_COL[b], C_OFF, 11);
            }
        } else {
            const uint8_t *const s = px_sw_at(px_sc.cur, i);
            const uint32_t j = px_sw_job_of(s), b = s[0] & 15u;
            if (j == PX_J_BOOST) {
                l[0] = 0; b_str(l, "+"); b_num(l, px_boost_db(cur_preset)); b_str(u, "BOOST");   /* ("+6", BOOST under: the key fits) */
                bg = px_boost ? RED : C_OFF; fg = px_boost ? BLK : UI_DIM;   /* (lit: bright on the boost's dark red screen) */
            } else if (j == PX_J_ON || j == PX_J_AB || j == PX_J_HOLD) {
                const int on = PRESET.on[b] != 0, ty = PRESET.type[b];
                char nm[12];
                const char *tn = px_type_name((int)b, ty);
                const int m = ui_list_n((int)b, ty, 0) ? ui_list_of((int)b, PRESET.p[b][0]) : -1;
                if (m >= 0 && ui_list_name((int)b, m, nm)) tn = nm;
                l[0] = 0; b_str(l, px_block_label((int)b));
                b_str(u, j == PX_J_HOLD ? "HOLD" : tn); u[11] = 0;   /* (beta 59: HOLD says so under its block) */
                bg = on ? BLK_COL[b] : C_OFF; fg = on ? BLK : ft_mix(BLK_COL[b], C_OFF, 11);
            } else if (j >= PX_J_PARAM) {               /* (beta 62: its setting under, with its value when it fits) */
                const uint32_t k = j - PX_J_PARAM, on = PRESET.p[b][k] == s[1];
                char v[16] = "";
                sw_val_text(v, b, k, PRESET.p[b][k]);
                l[0] = 0; b_str(l, px_block_label((int)b));
                b_str(u, px_param_name((int)b, PRESET.type[b], (int)k)); u[10] = 0;
                if (ft_width(&FT_SM, u) + ft_width(&FT_SM, v) + 4u <= w - 6u) { b_str(u, " "); b_str(u, v); }
                bg = on ? BLK_COL[b] : C_OFF; fg = on ? BLK : ft_mix(BLK_COL[b], C_OFF, 11);
            } else if (j == PX_J_SCENE) {
                const uint32_t n = s[1] & 3u, on = px_sc.cur == n;
                px_scene_label(l, n, 1);
                if (ft_width(&FT_MD, l) + 16u + ft_width(&FT_SM, SW_KEY[i]) > w) {   /* (beta 59: a long name under, SC 2 above) */
                    u[0] = 0; b_str(u, l);
                    l[0] = 'S'; l[1] = 'C'; l[2] = ' '; l[3] = (char)('1' + n); l[4] = 0;
                }
                bg = on ? UI_ACC : C_OFF; fg = on ? BLK : UI_TXT;
            } else if (j == PX_J_TAP) {
                l[0] = 0; b_str(l, "TAP"); b_num(u, pxt_bpm()); b_str(u, " BPM"); fg = UI_TXT;
            } else if (j == PX_J_NEXT || j == PX_J_PREV) {
                l[0] = 0; b_str(l, j == PX_J_NEXT ? "NEXT" : "PREV"); b_str(u, "PRESET"); fg = UI_TXT;
            }
        }
        const uint32_t k = (sv_hash(sv_hash(2166136261u ^ t, l), u) ^ ((uint32_t)bg << 16 | fg) * 0x9E3779B1u) << 1 | sel;
        if (lv_tile(t, x, y, w, k, bg, fg, l, SW_KEY[i], u)) {   /* (the knob's tile: a ring) */
            const uint16_t rc = sel ? WHT : UI_BG;
            lcd_rect(x, y - 2u, w, 1, rc); lcd_rect(x, y + 47u, w, 1, rc);
        }
    }
}
/* ettorebox beta 60: SCENES' view's top, for playing live: the preset's number and name in one row (EDITED, else the amp, at
 * the right), then, small, what a press of the Chocolate's A-D does in the scene playing, each in its colour (a block's while
 * it is on, the boost red while on, the scene playing amber), and the expression pedal's job. A long press is a tile's (LONG A) */
static UI_SMALL void sv_job(uint32_t i, char *t, uint16_t *col)   /* switch i's job in the scene playing, short; its colour */
{
    const uint8_t *const s = px_sw_at(px_sc.cur, i);
    const uint32_t j = px_sw_job_of(s), b = s[0] & 15u;
    t[0] = 0; *col = UI_TXT;
    if (j == PX_J_BOOST) { b_str(t, "BOOST +"); b_num(t, px_boost_db(cur_preset)); *col = px_boost ? RED : UI_DIM; }
    else if (j == PX_J_ON || j == PX_J_AB || j == PX_J_HOLD) {
        char nm[12];
        const int ty = PRESET.type[b], m = ui_list_n((int)b, ty, 0) ? ui_list_of((int)b, PRESET.p[b][0]) : -1;
        const char *tn = j == PX_J_HOLD ? "HOLD" : px_type_name((int)b, ty);
        if (j != PX_J_HOLD && m >= 0 && ui_list_name((int)b, m, nm)) tn = nm;
        b_str(t, px_block_label((int)b)); b_str(t, " "); b_str(t, tn);
        if (ft_width(&FT_SM, t) > 98u) { t[0] = 0; b_str(t, tn); }   /* (too long: the model alone, the colour says the block) */
        *col = PRESET.on[b] ? BLK_COL[b] : UI_DIM;
    }
    else if (j >= PX_J_PARAM) {                        /* (beta 62: "DRV GAIN 30", in the block's colour at its ON value) */
        const uint32_t k = j - PX_J_PARAM;
        b_str(t, px_block_label((int)b)); b_str(t, " "); b_str(t, px_param_name((int)b, PRESET.type[b], (int)k)); b_str(t, " ");
        sw_val_text(t, b, k, PRESET.p[b][k]);
        *col = PRESET.p[b][k] == s[1] ? BLK_COL[b] : UI_DIM;
    }
    else if (j == PX_J_SCENE) { px_scene_label(t, s[1] & 3u, 0); *col = px_sc.cur == (s[1] & 3u) ? UI_ACC : UI_TXT; }
    else if (j == PX_J_TAP) { b_str(t, "TAP "); b_num(t, pxt_bpm()); }
    else if (j == PX_J_NEXT || j == PX_J_PREV) b_str(t, j == PX_J_NEXT ? "NEXT PRESET" : "PREV PRESET");
    else { b_str(t, "-"); *col = UI_DIM; }
}
static UI_SMALL void sv_rows(void)
{
    char t[40], num[4];
    uint16_t col;
    uint32_t h, i;
    {   /* the number and the name; EDITED (beta 64: no amp, as on CHAIN's) */
        const uint32_t n = cur_preset + 1u;
        const int d = ui_dirty();
        const char *cr = d ? "EDITED" : "";
        num[0] = (char)('0' + n / 10u); num[1] = (char)('0' + n % 10u); num[2] = 0;
        memcpy(t, PRESET.name, 14); t[14] = 0;
        h = sv_hash(sv_hash(sv_hash(2166136261u, num), t), cr) ^ (uint32_t)d;
        if (h != sv_key[0]) {
            const uint32_t nw = ft_width(&FT_MD, num) + 8u, cw = cr[0] ? ft_width(&FT_SM, cr) + 6u : 0u;
            sv_key[0] = h;
            ft_box(4, P_NUM_Y + 2u, nw, num, &FT_MD, UI_ACC, UI_BG, 0);
            ft_box(4u + nw, P_NUM_Y + 2u, 232u - nw - cw, t, &FT_MD, UI_TXT, UI_BG, 0);
            if (cw) ft_box(236u - cw, P_NUM_Y + 6u, cw, cr, &FT_SM, d ? UI_ACC : UI_DIM, UI_BG, 2);
        }
    }
    for (i = 0; i < 4u; i++) {                         /* A-D: a press, in the scene playing (OFF: no number, its letter dark) */
        const uint32_t x = 4u + (i & 1u) * 118u, y = P_NUM_Y + 29u + (i >> 1) * 18u, has = px_g6.choc[i] <= 125u;
        sv_job(PX_SW_A + i, t, &col);
        h = sv_hash(2166136261u, t) ^ col ^ has << 16;
        if (h == sv_key[1u + i]) continue;
        sv_key[1u + i] = h;
        ft_box(x, y, 13, SW_KEY[PX_SW_A + i], &FT_SM, has ? UI_ACC : UI_DIM, UI_BG, 0);
        ft_box(x + 14u, y, 98, t, &FT_SM, col, UI_BG, 0);
    }
    {   /* the expression pedal: its job in the scene playing, or that it has no number (SETTINGS' EXP CC) */
        const uint32_t has = px_g6.exp_cc <= 125u;
        t[0] = 0;
        if (has) sw_exp_text(t, 196u); else b_str(t, "NO NUMBER (EXP CC)");
        h = sv_hash(2166136261u, t) ^ has << 16;
        if (h != sv_key[5]) {
            sv_key[5] = h;
            ft_box(4, P_NUM_Y + 65u, 34, "EXP", &FT_SM, has ? UI_ACC : UI_DIM, UI_BG, 0);
            ft_box(40, P_NUM_Y + 65u, 196, t, &FT_SM, has ? UI_TXT : UI_DIM, UI_BG, 0);
        }
    }
}
static int lv_tile(uint32_t i, uint32_t x, uint32_t y, uint32_t w, uint32_t k, uint16_t bg, uint16_t fg, const char *l, const char *r,
                   const char *u)                      /* (a tile: its label, a number at the right, a line under; 1: drawn) */
{
    const uint32_t wn = r[0] ? ft_width(&FT_SM, r) : 0u;
    if (k == lv_key[i]) return 0;
    lv_key[i] = k;
    ui_rbox(x, y, w, 46, 6, bg, UI_BG);
    if (ft_width(&FT_MD, l) <= w - 12u - wn) ft_box(x + 5u, y + 2u, w - 12u - wn, l, &FT_MD, fg, bg, 0);
    else ft_box(x + 5u, y + 6u, w - 12u - wn, l, &FT_SM, fg, bg, 0);   /* (beta 59: a name too wide, smaller) */
    if (wn) ft_box(x + w - 5u - wn, y + 6u, wn, r, &FT_SM, fg, bg, 2);
    ft_box(x + 3u, y + 27u, w - 6u, u, &FT_SM, fg, bg, 1);
    return 1;
}
static UI_SMALL void draw_live(int force)
{
    uint8_t b[LV_MAX], c[LV_MAX];
    if (px_live == 1u) { draw_sw(force); return; }     /* (beta 56: the scene's switches) */
    const uint32_t sv = 1u, n = PX_SC_N, cols = 2u, w = 113u;   /* (beta 56: SCENES' view; SWITCHES' is draw_sw) */
    (void)b; (void)c;
    if (force || (n | sv << 8) != lv_n) {              /* (another layout: the area cleared, every tile drawn) */
        lcd_rect(0, T_Y0 - 2u, 240, F_Y - (T_Y0 - 2u), UI_BG);
        lv_n = n | sv << 8;
        memset(lv_key, 0xFF, sizeof lv_key);
    }
    sv_rows();                                         /* (beta 60: its top, draw_play_top left it to this) */
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t x = 5u + (i % cols) * (w + 4u), y = T_Y0 + 2u + (i / cols) * 50u;
        char l[10] = "SCENE ", r[8] = "", u[12] = "";
        if (!sv && b[i] == LV_TAP) {                   /* beta 55: TAP, its switch, the tempo */
            const uint32_t bpm = pxt_bpm();
            if (cols == 2u) ui_src(r, c[i]); else if (c[i] >= PXM_CC_FSL) b_str(r, c[i] == PXM_CC_FSL ? "L" : "R"); else b_num(r, c[i]);
            b_num(u, bpm); b_str(u, " BPM");
            lv_tile(i, x, y, w, 0x40000000u | bpm << 8 | c[i], C_OFF, UI_TXT, "TAP", r, u);
            continue;
        }
        if (sv || b[i] >= PX_NBLK) {                   /* test build 49: a scene, lit while it plays; its switch's number */
            const uint32_t sn = sv ? i : b[i] - PX_NBLK, on = px_sc.cur == sn, sel = sv && sn == sc_sel;
            px_scene_label(l, sn, cols != 2u);          /* (its name; else "SCENE 2", "SC 2" three across) */
            if (px_g6.lng[sn & 3u] <= 125u) { b_str(u, "LONG "); b_str(u, SW_KEY[PX_SW_A + (sn & 3u)]); }   /* (beta 56: the
                                                        * Chocolate's button that recalls it; beta 60: by its long press) */
            lv_tile(i, x, y, w, 0x80000000u | sn << 24 | on << 23 | sel << 22 | ((ui_scn_hash(sn) ^ (px_g6.lng[sn & 3u] > 125u)) & 0x3FFFFFu),
                    on ? UI_ACC : C_OFF, on ? BLK : UI_TXT, l, r, u);
            if (sv) {                                  /* (the knob's: a ring) */
                const uint16_t rc = sel ? WHT : UI_BG;
                lcd_rect(x, y - 2u, w, 1, rc); lcd_rect(x, y + 47u, w, 1, rc);
            }
            continue;
        }
        const int bb = b[i], t = PRESET.type[bb], on = PRESET.on[bb] != 0;
        const uint16_t bg = on ? BLK_COL[bb] : C_OFF, fg = on ? BLK : ft_mix(BLK_COL[bb], C_OFF, 11);
        char nm[12];
        const char *tn = px_type_name(bb, t);
        const int m = ui_list_n(bb, t, 0) ? ui_list_of(bb, PRESET.p[bb][0]) : -1;
        if (m >= 0 && ui_list_name(bb, m, nm)) tn = nm;
        if (cols == 2u) ui_src(r, c[i]);               /* ("CC 25", "FOOT L"; three across: "25", "L") */
        else if (c[i] >= PXM_CC_FSL) b_str(r, c[i] == PXM_CC_FSL ? "L" : "R");
        else b_num(r, c[i]);
        lv_tile(i, x, y, w, (uint32_t)bb << 25 | (uint32_t)c[i] << 18 | (uint32_t)on << 17 | (uint32_t)(t & 255) << 9 | PRESET.p[bb][0],
                bg, fg, px_block_label(bb), r, tn);
    }
}
#endif
static void draw_tiles(int force)
{
    ui_order_fix();
    for (int i = 0; i < PX_NBLK; i++) {
        int b = PRESET.order[i], on = PRESET.on[b] != 0, sel = (b == (int)ui_blk), mv = sel && ui_mode == M_MOVE;
        if (force || uc.tile_blk[i] != b || uc.tile_on[i] != on || uc.tile_sel[i] != sel || uc.tile_mv[i] != mv) draw_tile(i);
    }
}
#if PX_OWN_FX
/* ettorebox beta 56: the chain as Helix draws it. Columns 1-6 and 7-12 of the preset's order are two rows, as Helix's two
 * paths in series, a line through them and from the first row's end down to the second's start. The parallel section
 * (px_midi.h px_path_*) is a third row under its half: a dot where it splits off the line, the blocks of path B on it, a
 * dot where it merges back; on path A's row their columns are an empty piece of line. A block lit in its colour while on,
 * dark while off, the selected one ringed in white, the one MOVE holds amber. The knob stops at the split and the merge too */
#define GR_BW 32u
#define GR_BH 24u                                      /* (beta 64: 20 before; the rows lower, where the selected block's row was) */
#define GR_X(k) (6u + (uint32_t)(k) * 39u)
#define GR_LN 0x4A69u
static uint32_t gr_key = ~0u;
static void gr_rows(uint32_t *ya, uint32_t *yb, uint32_t *yr)   /* the rows: path A's of each half, path B's, the line between */
{
    const int hs = px_path_on() ? (int)(px_sr.path[0] / 6u) : -1;
    if (hs < 0) { ya[0] = 138u; ya[1] = 182u; *yb = 0u; *yr = 171u; }
    else if (hs == 0) { ya[0] = 128u; *yb = 156u; ya[1] = 184u; *yr = 181u; }
    else { ya[0] = 128u; ya[1] = 156u; *yb = 184u; *yr = 153u; }
}
static uint32_t gr_split_x(uint32_t c) { return c % 6u ? GR_X(c % 6u) - 4u : 2u; }   /* (the split before column c) */
static uint32_t gr_merge_x(uint32_t c) { return c % 6u == 5u ? 236u : GR_X(c % 6u) + GR_BW + 3u; }   /* (the merge after c) */
static UI_SMALL void draw_grid(int force)
{
    uint32_t ya[2], yb, yr, key = 2166136261u;
    if (ui_pt && !px_path_on()) ui_pt = 0;
    ui_order_fix();
    for (int i = 0; i < PX_NBLK; i++) key = (key ^ (uint32_t)(PRESET.order[i] | PRESET.on[i] << 4)) * 16777619u;
    for (int i = 0; i < 6; i++) key = (key ^ px_sr.path[i]) * 16777619u;
    key = (key ^ (ui_blk | (uint32_t)ui_pt << 4 | (uint32_t)(ui_mode == M_MOVE) << 6 | (uint32_t)(ui_lv != 0u) << 7 |
                  (uint32_t)UI_BG << 8)) * 16777619u;
    if (!force && key == gr_key) return;
    gr_key = key;
    gr_rows(ya, &yb, &yr);
    lcd_rect(0, GR_Y0, 240, GR_Y1 - GR_Y0, UI_BG);
    const uint32_t ca0 = ya[0] + GR_BH / 2u - 1u, ca1 = ya[1] + GR_BH / 2u - 1u;
    lcd_rect(0, ca0, 239, 2, GR_LN);                   /* (the first row's line, to the right edge) */
    lcd_rect(237, ca0, 2, yr + 2u - ca0, GR_LN);       /* (down, back to the left, down to the second row) */
    lcd_rect(1, yr, 238, 2, GR_LN);
    lcd_rect(1, yr, 2, ca1 + 2u - yr, GR_LN);
    lcd_rect(1, ca1, 239, 2, GR_LN);
    const int on = px_path_on();
    const uint32_t sp = on ? px_sr.path[0] : 99u, mg = on ? px_sr.path[1] : 99u, bm = px_path_bm();
    if (on) {
        const uint32_t sx = gr_split_x(sp), mx = gr_merge_x(mg - 1u), cb = yb + GR_BH / 2u - 1u, ca = ya[sp / 6u] + GR_BH / 2u - 1u;
        lcd_rect(sx, ca, 2, cb + 2u - ca, GR_LN);
        lcd_rect(mx, ca, 2, cb + 2u - ca, GR_LN);
        lcd_rect(sx, cb, mx + 2u - sx, 2, GR_LN);
        for (uint32_t k = 0; k < 2u; k++) {             /* (the two dots: the split, the merge) */
            const uint32_t x = k ? mx : sx, sel = ui_pt == k + 1u;
            if (sel) ui_rbox(x - 5u, ca - 4u, 12, 12, 4, ui_mode == M_MOVE ? UI_ACC : WHT, UI_BG);
            ui_rbox(x - 3u, ca - 2u, 8, 8, 3, sel ? BLK : UI_TXT, sel ? (ui_mode == M_MOVE ? UI_ACC : WHT) : UI_BG);
        }
    }
    for (uint32_t c = 0; c < PX_NBLK; c++) {
        const uint32_t b = PRESET.order[c], onb = on && c >= sp && c < mg && (bm >> b & 1u);
        const uint32_t x = GR_X(c % 6u), y = onb ? yb : ya[c / 6u];
        const int lit = PRESET.on[b] != 0, sel = !ui_pt && !ui_lv && b == ui_blk, mv = sel && ui_mode == M_MOVE;
        const uint16_t bg = mv ? UI_ACC : lit ? BLK_COL[b] : C_OFF, fg = (lit || mv) ? BLK : ft_mix(BLK_COL[b], C_OFF, 11);
        if (sel) ui_rbox(x - 2u, y - 2u, GR_BW + 4u, GR_BH + 4u, 5, WHT, UI_BG);
        ui_rbox(x, y, GR_BW, GR_BH, 4, bg, sel ? WHT : UI_BG);
        ft_box(x + 1u, y + 5u, GR_BW - 2u, px_block_label((int)b), &FT_SM, fg, bg, 1);
    }
}
/* ettorebox beta 64: the LEVEL row under the chain (the user: the scene's volume on the main screen, at hand with the knob, the
 * setting most changed while looking for a sound). The scene playing's PRESET LVL (the GT's, each scene's own since beta 56; a
 * preset without scenes: its own): a bar with the 0 dB mark, the value. The knob's last stop, after the chain's end (from the
 * first block: one step back): LEVEL white; PUSH sets it, LEVEL, the bar and the value amber, the knob changing it as a block
 * page's value (or PUSH held and the knob, at once); PUSH or HOME done, or 5 s without a touch (ui_idle). Not drawn while the
 * strip under the chain says something (draw_hint: the overload, a USB note, a learn's line, MOVE), unless selected */
#define LV_Y 214u
static UI_SMALL void draw_level(int force)
{
    const uint32_t v = PRESET.p[PX_B_GATE][PX_PATCH_LEVEL], key = v | (uint32_t)ui_lv << 8;
    const int all = force || uc.lv == ~0u;
    if (!all && key == uc.lv) return;
    uc.lv = key;
    const uint32_t lw = ft_width(&FT_SM, "LEVEL") + 14u, vw = ft_width(&FT_MD, "+15.0 DB") + 2u, vx = 232u - vw;
    const uint32_t bx = 4u + lw + 10u, bw = vx - 10u - bx, fw = bw * (v > 100u ? 100u : v) / 100u;
    const uint16_t pc = ui_lv == 2u ? UI_ACC : ui_lv ? WHT : UI_BG, vc = ui_lv == 2u ? UI_ACC : UI_TXT;
    char t[12];
    if (all) {                                         /* (the gaps: above, under, between its parts; the EXP line: drawn again
                                                        * after, draw_exl) */
        lcd_rect(0, GR_Y1, 240, LV_Y - GR_Y1, UI_BG); lcd_rect(0, LV_Y + 23u, 240, 240u - LV_Y - 23u, UI_BG);
        lcd_rect(0, LV_Y, 4, 23, UI_BG); lcd_rect(232, LV_Y, 8, 23, UI_BG);
        lcd_rect(4u + lw, LV_Y, bx - 4u - lw, 23, UI_BG); lcd_rect(bx + bw, LV_Y, vx - bx - bw, 23, UI_BG);
        lcd_rect(bx, LV_Y, bw, 5, UI_BG); lcd_rect(bx, LV_Y + 18u, bw, 5, UI_BG);
        lcd_rect(bx, LV_Y + 5u, bw / 2u - 1u, 4, UI_BG); lcd_rect(bx + bw / 2u + 1u, LV_Y + 5u, bw - bw / 2u - 1u, 4, UI_BG);
        lcd_rect(bx, LV_Y + 14u, bw / 2u - 1u, 4, UI_BG); lcd_rect(bx + bw / 2u + 1u, LV_Y + 14u, bw - bw / 2u - 1u, 4, UI_BG);
    }
    ui_rbox(4, LV_Y, lw, 23, 5, pc, UI_BG);            /* LEVEL: a pill while selected */
    ft_box(11, LV_Y + 4u, lw - 14u, "LEVEL", &FT_SM, ui_lv ? BLK : UI_DIM, pc, 1);
    lcd_rect(bx, LV_Y + 9u, fw, 5, ui_lv == 2u ? UI_ACC : UI_TXT);
    lcd_rect(bx + fw, LV_Y + 9u, bw - fw, 5, C_BAR);
    lcd_rect(bx + bw / 2u - 1u, LV_Y + 5u, 2, 13, UI_DIM);   /* (0 dB) */
    t[0] = 0;
    px_param_text(PX_B_GATE, PRESET.type[PX_B_GATE], PX_PATCH_LEVEL, (int)v, t);
    ft_box(vx, LV_Y, vw, t, &FT_MD, vc, UI_BG, 2);
}
static void ui_lvl_text(char *t, uint32_t v)          /* a path's level: "OFF", "-3 DB", "0 DB", "+6 DB" */
{
    int d = (int)v - (int)PX_PL_DEF;
    if (!v) { b_str(t, "OFF"); return; }
    if (d > 0) b_str(t, "+");
    if (d < 0) { b_str(t, "-"); d = -d; }
    b_num(t, (uint32_t)d); b_str(t, " DB");
}
#endif
#if !PX_OWN_FX   /* (ettorebox beta 64: no row for the selected block under the chain: its page says it, the scene has the room) */
static void draw_info(int force)       /* the selected block: label, model (v42: a NAM amp's model, a user IR's name), on/off */
{
    int b = (int)ui_blk, t = PRESET.type[b], on = PRESET.on[b] != 0;
    int m = ui_list_n(b, t, 0) ? ui_list_of(b, PRESET.p[b][0]) : -1;
    if (!force && uc.info_b == b && uc.info_t == t && uc.info_on == on && uc.info_m == m) return;
    char nm[12];
    const char *tn = px_type_name(b, t);
    if (m >= 0) { ui_list_name(b, m, nm); tn = nm; }
    ft_box(0, P_INFO_Y, 8, "", &FT_MD, UI_TXT, UI_BG, 0);
    ft_box(8, P_INFO_Y, 54, px_block_label(b), &FT_MD, BLK_COL[b], UI_BG, 0);
    ft_box(62, P_INFO_Y, 132, tn, &FT_MD, on ? UI_TXT : UI_DIM, UI_BG, 0);
    lcd_rect(194, P_INFO_Y, 40, 4, UI_BG); lcd_rect(194, P_INFO_Y + 19u, 40, 4, UI_BG);
    ft_box(194, P_INFO_Y + 4u, 40, on ? "ON" : "OFF", &FT_SM, on ? BLK_COL[b] : UI_DIM, UI_BG, 2);
    lcd_rect(234, P_INFO_Y, 6, 23, UI_BG);
    uc.info_b = b; uc.info_t = t; uc.info_on = on; uc.info_m = m;
}
#endif

/* ===================================================== EDIT ======== */
static void draw_band(int force)       /* the block's name on its colour, ON / OFF pill (item 1) */
{
    int on = PRESET.on[ui_blk] != 0, sel = (UI_PAGE && ui_item == 1u);
    if (!(force || uc.blk != (int)ui_blk || uc.bnum != cur_preset || uc.on != on || (uc.item == 1) != sel)) return;
    uint16_t c = BLK_COL[ui_blk];
    if (force || uc.blk != (int)ui_blk || uc.bnum != cur_preset) {   /* (the preset number: a change over MIDI does not leave the page) */
        char n[4]; num3(n, cur_preset + 1u);
        lcd_rect(0, 0, 240, 4, c); lcd_rect(0, 27, 240, E_BAND - 27u, c); lcd_rect(0, 4, 8, 23, c);
        lcd_rect(8, 4, 24, 23, c); ui_rbox(8, 6, 24, 19, 5, BLK, c);
        ft_box(10, 8, 20, n, &FT_SM, c, BLK, 1);
        lcd_rect(32, 4, 4, 23, c);
#if PX_OWN_FX   /* test build 46: ON has a control in this preset: its number after the name, where it fits */
        const int lcc = ui_row_cc(1u);
        const char *bn = ui_block_name((int)ui_blk);
        char tg[8] = "CC";
        uint32_t w = ft_width(&FT_MD, bn) + 8u;
        if (lcc >= (int)PXM_CC_FSL) { tg[0] = 0; ui_src(tg, (uint32_t)lcc); }   /* (beta 54: FOOT L, FOOT R) */
        else if (lcc >= 0) b_num(tg, (uint32_t)lcc);
        if (lcc >= 0 && w + ft_width(&FT_SM, tg) <= 136u) {
            ft_box(36, 4, w, bn, &FT_MD, BLK, c, 0);
            ft_box(36u + w, 9, 136u - w, tg, &FT_SM, BLK, c, 0);
            lcd_rect(36u + w, 4, 136u - w, 5, c); lcd_rect(36u + w, 24, 136u - w, 3, c);
        } else
#endif
        ft_box(36, 4, 136, ui_block_name((int)ui_blk), &FT_MD, BLK, c, 0);
        lcd_rect(172, 4, 4, 23, c); lcd_rect(232, 4, 8, 23, c);
        uc.bnum = cur_preset;
    }
#if PX_OWN_FX   /* ettorebox beta 64: ON a green box with black letters, OFF a red one with white letters, whatever the block's colour;
                 * a black ring between it and the band (white: the knob is on it) */
    ui_rbox(176, 4, 56, 23, 6, sel ? WHT : BLK, c);
    ui_rbox(178, 6, 52, 19, 5, on ? GRN : RED, sel ? WHT : BLK);
    ft_box(182, 8, 44, on ? "ON" : "OFF", &FT_SM, on ? BLK : WHT, on ? GRN : RED, 1);
#else
    ui_rbox(176, 4, 56, 23, 6, sel ? WHT : c, c);
    ui_rbox(178, 6, 52, 19, 5, on ? BLK : ui_dark(c), sel ? WHT : c);
    ft_box(182, 8, 44, on ? "ON" : "OFF", &FT_SM, on ? c : UI_TXT, on ? BLK : ui_dark(c), 1);
#endif
}
static void draw_type(void)
{
    int sel = (UI_PAGE && ui_item == 0u), ed = sel && ui_mode == M_EDIT, many = px_ntypes((int)ui_blk) > 1;
    uint16_t bg = sel ? C_CARD : UI_BG, fg = ed ? UI_ACC : UI_TXT;
    ui_rbox(4, E_TYPE_Y - 2u, 232, 28, 5, bg, UI_BG);
    ft_box(8, E_TYPE_Y, 20, sel && many ? "<" : "", &FT_MD, UI_ACC, bg, 1);   /* (v42: no arrows on a block of one model) */
    ft_box(28, E_TYPE_Y, 184, px_type_name((int)ui_blk, PRESET.type[ui_blk]), &FT_MD, fg, bg, 1);
    ft_box(212, E_TYPE_Y, 20, sel && many ? ">" : "", &FT_MD, UI_ACC, bg, 1);
}
static int ui_loading_row(int k)       /* the NAM amp's MODEL row while its model loads */
{
    return uc.status_kind == UI_ST_LOADING && ui_blk == PX_B_AMP && PRESET.type[PX_B_AMP] == PX_AMP_NAM && k == 0;
}
static void ui_hz_text(char *b, int off)   /* v42: USER IR's cut frequencies with their unit: "89 HZ", "6.3 KHZ", "OFF" */
{
    uint32_t hz = 0;
    for (int i = 0; b[i]; i++) hz = hz * 10u + (uint32_t)(b[i] - '0');
    b[0] = 0;
    if (off) { b_str(b, "OFF"); return; }
    if (hz < 1000u) { b_num(b, hz); b_str(b, " HZ"); return; }
    hz = (hz + 50u) / 100u;
    b_num(b, hz / 10u); b_str(b, "."); b_num(b, hz % 10u); b_str(b, " KHZ");
}
#define E_LIST_X 96u                   /* a list setting: its place at the left, the item's name from here */
#if PX_OWN_FX
/* test build 53: the GT page's last three rows (ui_gt_row): an item each, SETTINGS first */
static uint32_t ui_gt_n(int r) { return r == (int)PX_GT_TONE ? PX_GT_NTONE : r == (int)PX_GT_TONE + 1 ? PX_GT_NPICK : PX_GT_NIN; }
static uint32_t ui_gt_get(int r)
{
    const uint32_t v = PRESET.p[PX_B_GATE][PX_GT_TONE];
    return r == (int)PX_GT_TONE ? px_gt_tone(v) : r == (int)PX_GT_TONE + 1 ? px_gt_pickup(v) : px_gt_input(PRESET.p[PX_B_GATE][PX_GT_INPUT]);
}
static void ui_gt_step(int r, int dd)                  /* one item a detent, stopping at the ends */
{
    const int i = (int)ui_gt_get(r) + (dd > 0 ? 1 : -1);
    uint8_t *const g = PRESET.p[PX_B_GATE];
    if (i < 0 || i >= (int)ui_gt_n(r)) return;
    if (r == (int)PX_GT_TONE) g[PX_GT_TONE] = (uint8_t)((uint32_t)i + 10u * px_gt_pickup(g[PX_GT_TONE]));
    else if (r == (int)PX_GT_TONE + 1) g[PX_GT_TONE] = (uint8_t)(px_gt_tone(g[PX_GT_TONE]) + 10u * (uint32_t)i);
    else g[PX_GT_INPUT] = (uint8_t)i;
}
static __attribute__((noinline)) void ui_gt_text(int r, uint32_t i, char *b)     /* "SETTINGS", "WARM", "HUMBUCK", "+3 DB" */
{
    static const char *const PU[3] = {"SINGLE", "HUMBUCK", "P90"};
    b[0] = 0;
    if (!i) b_str(b, "SETTINGS");
    else if (r == (int)PX_GT_TONE) b_str(b, PX_INZ_NAME[PX_INZ_ORDER[i - 1u]]);
    else if (r == (int)PX_GT_TONE + 1) b_str(b, PU[i - 1u]);
    else {
        const int db = (int)i - 1 + PX_IN_DB_MIN;
        if (db > 0) b_str(b, "+"); else if (db < 0) b_str(b, "-");
        b_num(b, (uint32_t)(db < 0 ? -db : db)); b_str(b, " DB");
    }
}
static const char *ui_row_name(int k)                  /* a row's label (the GT page's last three: their own) */
{
    static const char *const GT[3] = {"GTR TONE", "PICKUP", "INPUT"};
    return ui_gt_row(k) >= 0 ? GT[k - (int)PX_GT_TONE] : px_param_name((int)ui_blk, PRESET.type[ui_blk], k);
}
static uint32_t ui_row_v(int k) { return ui_gt_row(k) >= 0 ? ui_gt_get(k) : PRESET.p[ui_blk][k]; }
#define UI_ROW_NAME(k) ui_row_name(k)
#define UI_NP_ROWS ui_nrows()
#else
#define UI_ROW_NAME(k) px_param_name((int)ui_blk, PRESET.type[ui_blk], k)
#define UI_NP_ROWS ui_np()
#endif
#if PX_OWN_FX
/* ettorebox beta 55: TIME and RATE go on past 100 into note values (engine/px_dsp.h), one a detent at any speed. TIME's values
 * past its top (in this image all 1000 MS from 80 up) are passed by: up from the first of them, 1/16; down from 1/16, it.
 * A value past the top a model takes (another model's note value, kept) is 100's */
static UI_SMALL int ui_sync_step(int b, int t, int k, int was, int dd, int fast)
{
    const int top = px_sync_top(b, t, k), cap = b == PX_B_DELAY ? px_dly_value_for_ms(t, 1e6f) : 100;
    int v;
    if (top > 100 && was > 100) { v = was + dd; return v > top ? top : v <= 100 ? cap : v; }
    if (was > 100) was = 100;
    if (top > 100 && dd > 0 && was >= cap) return 101;
    v = was + dd * (fast ? 5 : 1);
    if (top > 100 && dd > 0 && v > cap) v = cap;
    return v < 0 ? 0 : v > 100 ? 100 : v;
}
/* the segments under a row: n, the one at `at` lit (GTR TONE, PICKUP, INPUT; a note value among them) */
static UI_SMALL void ui_segs(uint32_t y, uint32_t n, uint32_t at, uint16_t fc, uint16_t bg)
{
    const uint32_t sw = BAR_W / n;
    for (uint32_t i = 0; i < n; i++) {
        lcd_rect(BAR_X + i * sw, y + UI_BAR_DY, sw - 1u, 4, i == at ? fc : C_BAR);
        lcd_rect(BAR_X + i * sw + sw - 1u, y + UI_BAR_DY, 1, 4, bg);
    }
    if (sw * n < BAR_W) lcd_rect(BAR_X + sw * n, y + UI_BAR_DY, BAR_W - sw * n, 4, bg);
}
#endif
static void draw_bar(int k)            /* value + bar: the only thing that moves while adjusting */
{
    uint32_t y = E_P0 + (uint32_t)k * UI_RH;
    int sel = (UI_PAGE && (int)ui_item == k + 2), ed = sel && ui_mode == M_EDIT, t = PRESET.type[ui_blk];
    int ln = ui_list_n((int)ui_blk, t, k), ld = ui_loading_row(k);
    uint16_t bg = sel ? C_CARD : UI_BG, vc = ld ? UI_DIM : ed ? UI_ACC : UI_TXT;   /* (the new name stays grey until it plays) */
    uint16_t fc = ed ? UI_ACC : BLK_COL[ui_blk];
#if PX_OWN_FX
    if (ui_gt_row(k) >= 0) {                           /* test build 53: GTR TONE, PICKUP, INPUT: the item, a segment each */
        const uint32_t at = ui_gt_get(k);
        char g[16];
        ui_gt_text(k, at, g);
        uc.val[k] = (uint8_t)at;
        ft_box(E_LIST_X, y + 1u, 230u - E_LIST_X, g, &FT_MD, vc, bg, 2);
        ui_segs(y, ui_gt_n(k), at, fc, bg);
        return;
    }
    const uint32_t top = (uint32_t)px_sync_top((int)ui_blk, t, k);
    uint32_t v = PRESET.p[ui_blk][k]; if (v > top) v = 100u;
    if (v > 100u) {                                    /* (beta 55: a note value: its name, its place among them) */
        char g[8];
        uc.val[k] = (uint8_t)v;
        px_param_text((int)ui_blk, t, k, (int)v, g);
        ft_box(140, y + 1u, 90, g, &FT_MD, vc, bg, 2);
        ui_segs(y, top - 100u, v - 101u, fc, bg);
        return;
    }
#else
    uint32_t v = PRESET.p[ui_blk][k]; if (v > 100u) v = 100u;
#endif
    char b[16];
    uc.val[k] = (uint8_t)v;
    if (ln) {                          /* "MODEL 6/14", the name, one segment per filled item */
        int cur = ui_list_of((int)ui_blk, (int)v), n, at = ui_list_place((int)ui_blk, ln, cur, &n);
        char nm[12];
        b[0] = 0; b_str(b, px_param_name((int)ui_blk, t, k)); b_str(b, " ");
        if (at) b_num(b, (uint32_t)at); else b_str(b, "-");
        b_str(b, "/"); b_num(b, (uint32_t)n);
        ft_box(BAR_X, y + 5u, E_LIST_X - BAR_X, ld ? "LOADING" : b, &FT_SM, ld ? UI_ACC : sel ? WHT : UI_DIM, bg, 0);
        ui_list_name((int)ui_blk, cur, nm);
        ft_box(E_LIST_X, y + 1u, 230u - E_LIST_X, nm, &FT_MD, vc, bg, 2);
        uint32_t sw = n ? BAR_W / (uint32_t)n : BAR_W;
        for (int i = 0; i < n; i++) {
            lcd_rect(BAR_X + (uint32_t)i * sw, y + UI_BAR_DY, sw - 1u, 4, i + 1 == at ? fc : C_BAR);
            lcd_rect(BAR_X + (uint32_t)i * sw + sw - 1u, y + UI_BAR_DY, 1, 4, bg);
        }
        if (sw * (uint32_t)n < BAR_W) lcd_rect(BAR_X + sw * (uint32_t)n, y + UI_BAR_DY, BAR_W - sw * (uint32_t)n, 4, n ? bg : C_BAR);
        return;
    }
    if (!px_param_text((int)ui_blk, t, k, (int)v, b)) num3(b, v);   /* "+5TH", "440 MS"... */
#if PX_OWN_FX
    if (ui_blk == PX_B_PITCH && t == PX_PIT_SHARM && k == 1 && px_hm_auto(PRESET.p[PX_B_PITCH][0])) px_hm_key_text(b);   /* (beta
                                                        * 59: SMART HARM on AUTO: SCALE says the key it heard, "A MIN") */
#endif
#if !PX_OWN_FX
    else if (ui_blk == PX_B_CAB && t == PX_CAB_IR && k >= 1) ui_hz_text(b, k == 2 && v == 0u);
#endif
    ft_box(140, y + 1u, 90, b, &FT_MD, vc, bg, 2);
    uint32_t w = v * BAR_W / 100u;
    if (w) lcd_rect(BAR_X, y + UI_BAR_DY, w, 4, fc);
    if (w < BAR_W) lcd_rect(BAR_X + w, y + UI_BAR_DY, BAR_W - w, 4, C_BAR);
}
static void draw_row(int k)            /* one full setting row */
{
    uint32_t y = E_P0 + (uint32_t)k * UI_RH;
    if (k >= UI_NP_ROWS) { lcd_rect(0, y, 240, UI_RH, UI_BG); return; }
    int sel = (UI_PAGE && (int)ui_item == k + 2);
    uint16_t bg = sel ? C_CARD : UI_BG;
    ui_rbox(4, y, 232, UI_RH - 1u, 5, bg, UI_BG);
    lcd_rect(0, y + UI_RH - 1u, 240, 1, UI_BG);
    if (sel) lcd_rect(4, y + 6u, 3, 14, UI_ACC);                 /* accent marker */
    int ld = ui_loading_row(k);
#if PX_OWN_FX   /* test build 46: a setting that has a control in this preset says its number after its label */
    const int lcc = ld ? -1 : ui_row_cc((uint32_t)k + 2u);
    if (lcc >= 0 && !ui_list_n((int)ui_blk, PRESET.type[ui_blk], k)) {
        const char *nm = px_param_name((int)ui_blk, PRESET.type[ui_blk], k);
        char tg[8] = "";
        uint32_t w = ft_width(&FT_SM, nm) + 8u;
        if (w > 92u) w = 92u;
        ui_src(tg, (uint32_t)lcc);                     /* ("CC 25"; beta 55: "FOOT L", not CC126) */
        ft_box(BAR_X, y + 5u, w, nm, &FT_SM, sel ? WHT : UI_DIM, bg, 0);
        ft_box(BAR_X + w, y + 5u, 130u - w, tg, &FT_SM, UI_ACC, bg, 0);
    } else
#endif
    if (!ui_list_n((int)ui_blk, PRESET.type[ui_blk], k))         /* (a list setting draws its label with its place) */
        ft_box(BAR_X, y + 5u, 130, ld ? "LOADING" : UI_ROW_NAME(k), &FT_SM, ld ? UI_ACC : sel ? WHT : UI_DIM, bg, 0);
    if (k == 0) uc.row_ld = ld;
    draw_bar(k);
}
static void draw_item(int it)
{
    if (it == 0) draw_type();
    else if (it == 1) draw_band(1);
    else draw_row(it - 2);
}
static void draw_edit(int force)
{
    int type = PRESET.type[ui_blk], np = ui_np(), on = PRESET.on[ui_blk] != 0;
    if (force || uc.blk != (int)ui_blk || uc.type != type) {
        draw_band(1); draw_type();
        lcd_rect(0, E_TYPE_Y + 26u, 240, E_P0 - E_TYPE_Y - 26u, UI_BG);
        for (int k = 0; k < UI_NROWS; k++) draw_row(k);
        lcd_rect(0, E_P0 + UI_NROWS * UI_RH, 240, F_Y - (E_P0 + UI_NROWS * UI_RH), UI_BG);
        uc.blk = (int)ui_blk; uc.type = type; uc.np = np; uc.item = (int)ui_item; uc.mode = (int)ui_mode; uc.on = on;
        return;
    }
    if (uc.item != (int)ui_item || uc.mode != (int)ui_mode) {   /* highlight moved: 2 items only */
        int old = uc.item;
        uc.item = (int)ui_item; uc.mode = (int)ui_mode;
        if (old != (int)ui_item) draw_item(old);
        draw_item((int)ui_item);
    }
    if (uc.on != on || uc.bnum != cur_preset) { draw_band(1); uc.on = on; }
    if (np > 0 && ui_loading_row(0) != uc.row_ld) draw_row(0);
#if PX_OWN_FX
    for (int k = 0; k < ui_nrows(); k++) if (uc.val[k] != ui_row_v(k)) draw_bar(k);   /* (test build 53: the GT page's six) */
    if (ui_blk == PX_B_PITCH && type == PX_PIT_SHARM) {   /* (beta 59: SMART HARM's key heard, on AUTO) */
        const int hk = px_hm_auto(PRESET.p[PX_B_PITCH][0]) ? px_hm_key() : -2;
        if (hk != uc.hmk) { uc.hmk = (int8_t)hk; draw_bar(1); }
    }
#else
    for (int k = 0; k < np; k++) if (uc.val[k] != PRESET.p[ui_blk][k]) draw_bar(k);
#endif
}

/* ---- render: sends only what changed to the screen ---- */
#if PX_OWN_FX
/* test build 51: a two-job pedal's job (px_midi.h PXM_PL_DUAL), as a multi-effect's LED by its pedal: a line at the screen's right
 * edge on PLAY and the block pages, green while its block is off (the pedal is the volume), red while it is on (the block's
 * setting); none in a preset without one. Drawn again after anything drawn over it (lcd_gen: every drawing bumps it). The
 * engine is told the block here too, whatever changed it (a learn, a clear, the editor).
 * Ettorebox beta 64: for every job of the pedal, as the scene playing has it (its own or the base's, px_sw_exp_at), once
 * SETTINGS' EXP CC has a number: AUTO red while a WHAMMY or a WAH has the pedal (the engine's order: px_dsp.c), green while it
 * is the volume; a setting red while its block is on, none while it is off (a two-job pedal: green, the volume); NOTHING none */
#define EXL_X 236u
#define EXL_W 4u
static int ui_exp_job(void)
{
    const uint8_t *const e = px_sw_exp_at(px_sc.cur);
    const uint32_t j = px_sw_exp_job(px_sc.cur);
    if (px_g6.exp_cc > 125u || j == PX_E_NONE) return -1;
    if (j == PX_E_SET) return PRESET.on[e[0] & 15u] ? 1 : (e[1] & PX_E_DUAL) ? 0 : -1;
    const uint32_t pt = PRESET.type[PX_B_PITCH] % PX_PIT_COUNT, ft = PRESET.type[PX_B_SFX] % PX_SFX_COUNT;
    return (PRESET.on[PX_B_PITCH] && pt == PX_PIT_WHAMMY) || (PRESET.on[PX_B_SFX] && (ft == PX_SFX_WAH || ft == PX_SFX_LFOWAH));
}
static void draw_exl(int scr)
{
    static int was = -1, wscr = -1, wb = -2;
    static uint32_t gen;
    const int b = px_sw_dual(px_sc.cur), j = ui_exp_job();
    if (b != wb) { wb = b; px_midi_dual_sync(cur_preset); }
    if (j == was && scr == wscr && gen == lcd_gen) return;
    const uint32_t y0 = scr ? E_BAND + 4u : S_H + 4u, y1 = F_Y - 4u;
    if (j >= 0) lcd_rect(EXL_X, y0, EXL_W, y1 - y0, j ? RED : GRN);
    else if (was >= 0 && scr == wscr) lcd_rect(EXL_X, y0, EXL_W, y1 - y0, UI_BG);   /* (gone: the edge as the page has it) */
    was = j; wscr = scr; gen = lcd_gen;
}
#endif
static UI_SMALL void ui_render(void)   /* (beta 55: for size, as the pages it draws: the flash is full) */
{
    if (ui_mode == M_TUNER || ui_mode == M_DIAG) return;   /* (the main loop draws them every 100 ms: tuner_draw, diag_draw) */
    if (ui_mode == M_SAVE) { save_draw(); return; }
    if (ui_mode == M_MIDI) { midi_draw(); return; }
    if (ui_mode == M_LIST) { list_draw(); return; }
#if PX_OWN_FX
    if (ui_mode == M_GAIN) { ig_draw(); return; }     /* (test build 53) */
    if (ui_mode == M_SWED) { swe_draw(); return; }    /* (ettorebox beta 56) */
    if (ui_mode == M_PATH) { path_draw(); return; }
#endif
    int scr = UI_PAGE ? 1 : 0;
#if PX_OWN_FX
    {   /* ettorebox beta 56: the boost on, the background dark red: PLAY and the block pages drawn anew (a page of its own takes
         * it when it next opens) */
        const uint16_t bg = px_boost ? UI_BOOST_BG : UI_BG0;
        if (bg != ui_bg_now) { ui_bg_now = bg; uc.full = 1; }
    }
    {   /* (test build 47: PLAY VIEW SWITCHES on or off for this preset: PLAY drawn anew) */
        static int was_live = -1;
        const int lv = scr == 0 && ui_live() ? (int)px_live : 0;
        if (lv != was_live) { was_live = lv; uc.full = 1; }
    }
#endif
    if (scr != uc.screen) { uc.screen = scr; uc.full = 1; }
    int f = uc.full;
#if PX_OWN_FX
    const int bare = scr == 0 && !ui_live();           /* (beta 64: PLAY's chain: no footer, draw_hint paints its place) */
#endif
    if (f) {                                                     /* page change: background drawn once */
#if PX_OWN_FX   /* (beta 64: PLAY's views paint their own gaps: draw_play_top, draw_grid, draw_live, draw_hint) */
        if (scr == 0) lcd_rect(0, 0, 240, S_H, UI_PANEL);
#else
        if (scr == 0) {
            lcd_rect(0, 0, 240, S_H, UI_PANEL);
            lcd_rect(0, S_H, 240, P_NUM_Y - S_H, UI_BG);
            lcd_rect(0, P_NUM_Y, 6, 45, UI_BG); lcd_rect(90, P_NUM_Y, 4, 45, UI_BG);
            lcd_rect(94, P_NUM_Y, 142, 4, UI_BG); lcd_rect(94, P_NUM_Y + 27u, 142, 2, UI_BG); lcd_rect(94, P_NUM_Y + 44u, 142, 1, UI_BG);
            lcd_rect(236, P_NUM_Y, 4, 45, UI_BG);
            lcd_rect(0, P_NUM_Y + 45u, 240, P_NAME_Y - P_NUM_Y - 45u, UI_BG);
            lcd_rect(0, P_NAME_Y + 32u, 240, T_Y0 - 2u - P_NAME_Y - 32u, UI_BG);
            lcd_rect(16, P_NAME_Y + 36u, 208, 1, C_LINE);
            lcd_rect(0, T_Y0 - 2u, 2, 2u * T_DY + 2u, UI_BG); lcd_rect(236, T_Y0 - 2u, 4, 2u * T_DY + 2u, UI_BG);
            lcd_rect(0, T_Y0 + T_H + 2u, 240, T_DY - T_H - 4u, UI_BG);     /* between the two rows of tiles */
            lcd_rect(0, T_Y0 + T_DY + T_H + 2u, 240, P_INFO_Y - (T_Y0 + T_DY + T_H + 2u), UI_BG);
            lcd_rect(0, P_INFO_Y + 23u, 240, F_Y - P_INFO_Y - 23u, UI_BG);
        }
#endif
        else {
            lcd_rect(0, E_BAND, 240, 4, UI_BG);
            lcd_rect(0, E_BAND + 4u, 4, F_Y - E_BAND - 4u, UI_BG); lcd_rect(236, E_BAND + 4u, 4, F_Y - E_BAND - 4u, UI_BG);
        }
#if PX_OWN_FX
        if (!bare)
#endif
        { lcd_rect(0, F_Y, 240, 3, UI_PANEL); lcd_rect(0, F_Y + 18u, 240, 240u - F_Y - 18u, UI_PANEL); }
        if (scr) { lcd_rect(ST_X - 2u, F_Y + 3u, 2, 15, UI_PANEL); lcd_rect(ST_X + ST_W, F_Y + 3u, 240u - ST_X - ST_W, 15, UI_PANEL); }
        uc.full = 0;
    }
    if (scr == 0) {
        draw_status(f);
        draw_play_top(f);
#if PX_OWN_FX
        if (ui_live()) draw_live(f); else draw_grid(f);   /* (beta 56: the chain as Helix draws it; 64: nothing under it) */
#else
        { draw_tiles(f); draw_info(f); }
#endif
    } else draw_edit(f);
    draw_hint(f);
#if PX_OWN_FX
    if (scr == 0 && uc.lv_show) draw_level(f);        /* (beta 64: the scene's level under the chain, draw_hint) */
#endif
    if (f) { char s[12]; for (int i = 0; i < 12; i++) s[i] = uc.status[i]; uc.full = 1; ui_status(s, uc.status_kind); uc.full = 0; }
#if PX_OWN_FX
    draw_exl(scr);                                     /* (test build 51: last, over whatever was drawn) */
#endif
}

/* ---- actions ---- */
#if PX_OWN_FX
/* ettorebox beta 64: a page opened and left as it was goes back by itself (the user: some seconds without a touch, nothing
 * changed, back to the screen it came from). A block's page, the preset list, SETTINGS, the switches' page and path B's: UI_BACK
 * without a control touched, and nothing changed with the pedal's controls since PLAY was left (a model or a value turned, ON
 * pressed, a row of SETTINGS set or a controller's number taken, a switch's job, a path's level): back as HOME goes (SETTINGS
 * keeps what it holds, as always; BASE SWITCHES back to SETTINGS, then PLAY). SETTINGS also waits while a controller sends
 * (its LAST: line, a number to take). The tuner, SAVE, MOVE, the learns and the input check never go by themselves; the
 * editor's and the controllers' changes are not the pedal's controls (ui_idle, ui_buttons' every pass) */
#define UI_BACK 5000u
static struct { uint32_t t, n; uint8_t ed; } ui_id;   /* the last touch; SETTINGS' count of messages; something was changed */
#endif
static void ui_enter_block(uint32_t b)
{
#if PX_OWN_FX
    if (ui_blk == b && UI_PAGE) ui_id.ed = 1;          /* (beta 64: ON or OFF from its button: changed) */
#endif
    if (ui_blk == b && UI_PAGE) PRESET.on[b] ^= 1u;   /* 2nd press on the same button: on/off */
    ui_blk = b; ui_mode = M_BLOCK; ui_item = 0;
}
static uint8_t mv_orig[PX_NBLK];            /* the order before the move (HOME puts it back) */
#if PX_OWN_FX
static uint8_t mv_path[6];                  /* (beta 56: and the parallel section) */
#endif
static void ui_move_start(void)
{
    ui_order_fix();
    for (int i = 0; i < PX_NBLK; i++) mv_orig[i] = PRESET.order[i];
#if PX_OWN_FX
    memcpy(mv_path, px_sr.path, sizeof mv_path);
#endif
    ui_mode = M_MOVE;
}
static void ui_move_drop(void) { ui_mode = M_CHAIN; }
static void ui_move_cancel(void)
{
    for (int i = 0; i < PX_NBLK; i++) PRESET.order[i] = mv_orig[i];
#if PX_OWN_FX
    memcpy(px_sr.path, mv_path, sizeof mv_path);
#endif
    ui_mode = M_CHAIN;
}
#if PX_OWN_FX
/* ettorebox beta 56: path B in MOVE, as Helix's joystick up and down. The left footswitch puts the block held on path B (no
 * section yet: one around its column; one in the same half: it widens to hold it; in the other half: no, one path B), the
 * right one back on path A (the section stays: an empty path B is the dry sound beside path A; its page removes it). Never the
 * AMP. Moved along, a block on path B keeps in its section, which widens with it; moved to the other half, it goes back to A.
 * The split or the merge held: the knob moves it, within its half, never past path B's blocks */
static void ui_path_fix(void)
{
    if (!px_path_on()) return;
    uint32_t bm = px_path_bm(), sp = px_sr.path[0], mg = px_sr.path[1];
    const uint32_t h0 = sp / 6u * 6u;
    for (uint32_t c = 0; c < PX_NBLK; c++) {
        const uint32_t b = PRESET.order[c];
        if (!(bm >> b & 1u)) continue;
        if (c / 6u * 6u != h0) { bm &= ~(1u << b); continue; }
        if (c < sp) sp = c;
        if (c + 1u > mg) mg = c + 1u;
    }
    px_sr.path[0] = (uint8_t)sp; px_sr.path[1] = (uint8_t)mg; px_sr.path[2] = (uint8_t)bm; px_sr.path[3] = (uint8_t)(bm >> 8);
}
static void ui_move_path(int down)
{
    const uint32_t b = ui_blk, c = (uint32_t)ui_pos_of(b);
    uint32_t bm = px_path_bm();
    if (ui_pt || b == PX_B_AMP) return;
    if (down) {
        if (!px_path_on()) { px_path_clear(); px_sr.path[0] = (uint8_t)c; px_sr.path[1] = (uint8_t)(c + 1u); bm = 0; }
        else if (px_sr.path[0] / 6u != c / 6u) return;
        else { if (c < px_sr.path[0]) px_sr.path[0] = (uint8_t)c; if (c + 1u > px_sr.path[1]) px_sr.path[1] = (uint8_t)(c + 1u); }
        bm |= 1u << b;
    } else bm &= ~(1u << b);
    px_sr.path[2] = (uint8_t)bm; px_sr.path[3] = (uint8_t)(bm >> 8);
}
static void ui_path_point(int dd)
{
    const uint32_t sp = px_sr.path[0], mg = px_sr.path[1], h0 = sp / 6u * 6u, h1 = h0 + 6u, bm = px_path_bm();
    uint32_t lo = h1, hi = h0;
    for (uint32_t c = h0; c < h1; c++) if (bm >> PRESET.order[c] & 1u) { if (c < lo) lo = c; if (c + 1u > hi) hi = c + 1u; }
    const int d = dd > 0 ? 1 : -1;
    if (ui_pt == 1u) { const int v = (int)sp + d; if (v >= (int)h0 && v < (int)mg && v <= (int)lo) px_sr.path[0] = (uint8_t)v; }
    else { const int v = (int)mg + d; if (v > (int)sp && v <= (int)h1 && v >= (int)hi) px_sr.path[1] = (uint8_t)v; }
}
static uint32_t ui_stops(uint8_t *st)                  /* the knob's stops on PLAY, in the chain's order: a block, 12 the split, 13 the merge */
{
    uint32_t n = 0;
    const int on = px_path_on();
    for (uint32_t c = 0; c < PX_NBLK; c++) {
        if (on && c == px_sr.path[0]) st[n++] = 12u;
        st[n++] = PRESET.order[c];
        if (on && c + 1u == px_sr.path[1]) st[n++] = 13u;
    }
    st[n++] = 14u;                                     /* (beta 64: the LEVEL row, after the chain's end, draw_level) */
    return n;
}
#endif
static void ui_knob(int dd, int fast)
{
    if (ui_mode == M_CHAIN) {                          /* along the chain, in the preset's order */
        ui_order_fix();
#if PX_OWN_FX   /* (beta 56: the split and the merge are stops too) */
        uint8_t st[PX_NBLK + 3];
        const uint32_t n = ui_stops(st), cur = ui_lv ? 14u : ui_pt ? 11u + ui_pt : ui_blk;
        uint32_t i = 0;
        while (i < n && st[i] != cur) i++;
        if (i == n) i = 0;
        i = (i + n + (dd > 0 ? 1u : n - 1u)) % n;
        ui_lv = st[i] == 14u;
        if (ui_lv) ui_pt = 0;
        else if (st[i] >= 12u) ui_pt = (uint8_t)(st[i] - 11u); else { ui_pt = 0; ui_blk = st[i]; }
#else
        ui_blk = PRESET.order[(ui_pos_of(ui_blk) + PX_NBLK + dd) % PX_NBLK];
#endif
    } else if (ui_mode == M_MOVE) {                    /* the grabbed block swaps with its neighbour */
#if PX_OWN_FX
        if (ui_pt) { ui_path_point(dd); return; }      /* (beta 56: the split or the merge moves) */
#endif
        int i = ui_pos_of(ui_blk), j = i + (dd > 0 ? 1 : -1);
        if (j >= 0 && j < PX_NBLK) { uint8_t t = PRESET.order[i]; PRESET.order[i] = PRESET.order[j]; PRESET.order[j] = t; }
#if PX_OWN_FX
        ui_path_fix();
#endif
    } else if (ui_mode == M_BLOCK) {                   /* v42: in the order drawn: ON (item 1) at the top, MODEL, the settings */
        int n = ui_nitems(), p = ui_item < 2u ? 1 - (int)ui_item : (int)ui_item;
        p = (p + n + dd) % n;
        ui_item = (uint32_t)(p < 2 ? 1 - p : p);
    } else if (ui_mode == M_EDIT) {
        if (ui_item == 0u) {
            int nt = px_ntypes((int)ui_blk);
            PRESET.type[ui_blk] = (uint8_t)((PRESET.type[ui_blk] + nt + dd) % nt);
#if !PX_AMP_FIT || PX_OWN_FX
            while (!UI_LISTED((int)ui_blk, PRESET.type[ui_blk]))   /* (beta 57: the fitted amps, hidden, passed by; beta 59: and
                                                        * the models left out of the lists, px_type_listed) */
                PRESET.type[ui_blk] = (uint8_t)((PRESET.type[ui_blk] + nt + (dd > 0 ? 1 : -1)) % nt);
#endif
#if PX_OWN_FX
        } else if (ui_gt_row((int)ui_item - 2) >= 0) {
            ui_gt_step((int)ui_item - 2, dd);           /* test build 53: GTR TONE, PICKUP, INPUT */
#endif
        } else if (ui_item >= 2u) {
            int k = (int)ui_item - 2, t = PRESET.type[ui_blk], ln = ui_list_n((int)ui_blk, t, k);
            if (ln) {                                  /* one filled item a detent, at any speed; it stops at the ends */
                char nm[12];
                for (int i = ui_list_of((int)ui_blk, PRESET.p[ui_blk][k]) + dd; i >= 0 && i < ln; i += dd)
                    if (ui_list_name((int)ui_blk, i, nm)) { PRESET.p[ui_blk][k] = (uint8_t)ui_list_val((int)ui_blk, i); break; }
                return;
            }
#if PX_OWN_FX
            PRESET.p[ui_blk][k] = (uint8_t)ui_sync_step((int)ui_blk, t, k, PRESET.p[ui_blk][k], dd, fast);   /* (beta 55) */
#else
            int v = PRESET.p[ui_blk][k] + dd * (fast ? 5 : 1);
            if (v < 0) v = 0;
            if (v > 100) v = 100;
            PRESET.p[ui_blk][k] = (uint8_t)v;
#endif
        }
    }
}
static void ui_push(void)
{
    if (ui_mode == M_MOVE) { ui_move_drop(); return; }
#if PX_OWN_FX
    if (ui_mode == M_CHAIN && ui_lv) { ui_lv ^= 3u; return; }   /* (beta 64: the LEVEL row: set it, or done) */
    if (ui_mode == M_CHAIN && ui_pt) { path_open(); return; }   /* (beta 56: the split or the merge: path B's page) */
#endif
    if (ui_mode == M_CHAIN) { ui_mode = M_BLOCK; ui_item = 0; }
    else if (ui_mode == M_BLOCK) {
#if PX_OWN_FX
        if (ui_item == 1u) ui_id.ed = 1;               /* (beta 64: ON or OFF: changed) */
#endif
        if (ui_item == 1u) PRESET.on[ui_blk] ^= 1u;
        else ui_mode = M_EDIT;
    } else ui_mode = M_BLOCK;
}
static void ui_home(void) { if (ui_mode == M_MOVE) ui_move_cancel(); ui_mode = M_CHAIN; ui_item = 0; }

/* ===================================================== save page ======== */
/* hold PUSH: SAVE. KNOB picks the slot (01..52, then "FACTORY": this slot back to its factory preset), PUSH saves,
 * HOME cancels. Saving to another slot copies the sound there and moves to it. */
#define SV_FACTORY 52u
static uint32_t sv_dest, sv_shown = ~0u;
static void save_open(void)
{
    ui_mode = M_SAVE; sv_dest = cur_preset; sv_shown = ~0u;
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
    ft_box(8, 4, 232, "SAVE PRESET", &FT_MD, BLK, UI_ACC, 0);
    ft_box(0, 40, 240, PRESET.name, &FT_MD, UI_TXT, UI_BG, 1);
    lcd_rect(20, 70, 200, 1, C_LINE);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
}
static UI_SMALL void save_draw(void)
{
    if (sv_shown == sv_dest) return;
    sv_shown = sv_dest;
    char b[20];
    int restore = sv_dest == SV_FACTORY, can = !restore || st_saved(cur_preset);   /* (v42: nothing to restore: PUSH does nothing) */
    ft_box(0, F_Y + 3u, 240, !can ? "KNOB: SLOT   HOME: NO" : restore ? "PUSH: RESTORE   HOME: NO" : "KNOB: SLOT  PUSH: SAVE  HOME: NO", &FT_SM, UI_DIM, UI_PANEL, 1);
    /* v42: the pedal cannot rename: a copy keeps the name (the web editor renames) */
    ft_box(0, 186, 240, restore || sv_dest == cur_preset ? "" : "NAME STAYS: RENAME IN THE EDITOR", &FT_SM, UI_DIM, UI_BG, 1);
    if (restore) {
        ft_box(0, 82, 240, "", &FT_XL, UI_ACC, UI_BG, 1);
        ft_box(0, 132, 240, "RESTORE FACTORY", &FT_MD, UI_TXT, UI_BG, 1);
        b[0] = 'S'; b[1] = 'L'; b[2] = 'O'; b[3] = 'T'; b[4] = ' ';
        b[5] = (char)('0' + (cur_preset + 1u) / 10u); b[6] = (char)('0' + (cur_preset + 1u) % 10u); b[7] = 0;
        ft_box(0, 160, 240, can ? b : "ALREADY THE FACTORY SOUND", &FT_SM, UI_DIM, UI_BG, 1);
        return;
    }
    px_preset_t d;
    st_get(sv_dest, &d);
    b[0] = (char)('0' + (sv_dest + 1u) / 10u); b[1] = (char)('0' + (sv_dest + 1u) % 10u); b[2] = 0;
    ft_box(0, 82, 240, b, &FT_XL, UI_ACC, UI_BG, 1);
    ft_box(0, 132, 240, sv_dest == cur_preset ? "THIS SLOT" : "REPLACES", &FT_MD, sv_dest == cur_preset ? UI_TXT : UI_DIM, UI_BG, 1);
    ft_box(0, 160, 240, sv_dest == cur_preset ? "" : d.name, &FT_SM, UI_TXT, UI_BG, 1);
}
static void save_close(void)
{
    ui_mode = M_CHAIN; ui_item = 0;
    lcd_rect(0, 0, 240, 240, UI_BG);
    uc.screen = -1;
    ui_invalidate();
}
static void save_knob(int dd)
{
    sv_dest = (sv_dest + SV_FACTORY + 1u + (uint32_t)(dd > 0 ? 1 : SV_FACTORY)) % (SV_FACTORY + 1u);
}
static void save_confirm(void)
{
    int rc;
    if (sv_dest == SV_FACTORY && !st_saved(cur_preset)) return;
    ft_box(0, 186, 240, "SAVING...", &FT_MD, UI_ACC, UI_BG, 1);
    if (sv_dest == SV_FACTORY) { rc = st_reset(cur_preset); }
    else {
#if PX_OWN_FX
        sc_fold(); px_sc_tab[sv_dest] = px_sc;          /* (test build 49: its scenes, the one playing as it is) */
        px_si_put(sv_dest, px_si);                      /* (test build 53: and their INPUT steps) */
#endif
        rc = st_save(sv_dest, &PRESET); if (!rc) cur_preset = sv_dest;
    }
    st_gen++;
    if (!rc) load_preset(cur_preset);
    {
        char b[16] = "ERROR -";
        if (rc) { b[7] = (char)('0' + (uint32_t)(-rc) % 10u); b[8] = 0; }
        ft_box(0, 186, 240, rc ? b : "SAVED", &FT_MD, rc ? RED : GRN, UI_BG, 1);
    }
#ifdef UI_IDLE      /* test build 26, the Bluetooth audio image: the radio served while "SAVED" stays (openpocket.c: the music
                     * stopped for the whole 0.7 s, and its queue overflowed) */
    { const uint32_t t0 = UI_MS(); while (UI_MS() - t0 < 700u) { fm1_wdt_feed(); UI_IDLE(); } }
#else
    for (int i = 0; i < 7; i++) { fm1_wdt_feed(); fm1_delay_ms(100); }
#endif
    save_close();
}
/* ===================================================== MIDI page ======== */
/* hold FX: the MIDI settings (docs/MIDI.md). KNOB changes the selected row, PUSH moves to the next row and, after the
 * last one, leaves; HOME leaves. The settings are saved (a flash write, as SAVE) only if something changed.
 * v42: a fourth row, USB AUDIO (docs/USB-AUDIO.md): the row shows mi_ua, and the setting (px_ua_on) follows only on
 * leaving, because a change takes the pedal off USB for a second. */
/* test build 39 (PX_OWN_FX): the page is SETTINGS, with more rows: SWITCH, how CC 8..19 flip a block: MOMENT (a switch that
 * sends 127, then 0 when let go: the flip comes on the 0) or LATCH (a switch that alternates 127 and 0, one message a press:
 * every message flips); INPUT, the guitar's level into the chain, -10..+10 dB; and (test build 40) TAILS, the delay and the
 * reverb ring out when they go off and across a preset change, and BT POWER, the radio's transmit power (HIGH as before,
 * MID, LOW). Each is heard or applied at once and saved on leaving. The controls learned on the pedal are counted on the
 * USB line (the web editor's MIDI section learns them, px_midi.h).
 * Test build 41: the last row, USB PORT: COMPUTER (the USB device, as always) or FOOTSW (the USB-C port is the USB MIDI host of
 * a footswitch by cable, px_usbhost.h). Applied at once, so the USB line under the rows shows what the host sees while the
 * page is open (NOTHING ATTACHED, NO MIDI INTERFACE, LOW SPEED DEVICE, CONNECTED, LOST), and never saved: every power-on is
 * COMPUTER, and this row (or switching off) is the way back. */
/* Test build 43: USB audio in the Bluetooth audio image, its rows last: USB AUDIO (applied on leaving, as v42's), USB SEND,
 * USB RETURN and GUITAR (px_midi.h px_ua_route: heard at once, saved on leaving). 13 rows: the page shows 8 of 15 px and
 * scrolls with the selected one, a bar at the right edge saying where. USB RETURN's knob moves the return along this preset's
 * chain: INPUT, before each block after the first, OUTPUT */
#if PX_OWN_FX
enum { MI_CHAN, MI_SEND, MI_CLOCK, MI_EACH, MI_LIVE, MI_SCFEET, MI_VOLAT,   /* (beta 56: no SCENE+SWITCH, nothing is learned) */
       MI_CHOCBT, MI_TWP, MI_TWN,                /* (ettorebox beta 63: the Chocolate by Bluetooth or not; the buttons whose
                                                   * double tap steps the presets) */
       MI_CHOCA, MI_CHOCB, MI_CHOCC, MI_CHOCD, MI_LONGA, MI_LONGB, MI_LONGC, MI_LONGD,   /* (beta 56: the controller: the
                                                   * Chocolate's A-D; beta 60: their long presses' numbers, px_midi.h px_g6.lng) */
       MI_EXPCC, MI_EXPLO, MI_EXPHI,             /* (the expression pedal's number and travel, px_midi.h px_g6) */
       MI_WAHSPOT,                               /* (ettorebox beta 64: where the WAH moves fastest, px_midi.h px_wahspot) */
       MI_BASE, MI_BKEEP, MI_BDB,                /* (ettorebox beta 62: the base switches, a page; beta 56: the boost: whether
                                                   * it stays, this preset's) */
       MI_INPUT, MI_INZ, MI_PICKUP,
       MI_EQB, MI_EQM, MI_EQF, MI_EQW, MI_EQT,   /* (ettorebox beta 53: the EQ, px_midi.h px_eq's order) */
       MI_TAILS, MI_BTPWR, MI_OUT, MI_USB,
#if OP_UAUDIO
       MI_UAUDIO, MI_USEND, MI_URET, MI_UGTR,
#endif
       MI_ROWS };
#elif OP_UAUDIO
enum { MI_CHAN, MI_SEND, MI_CLOCK, MI_UAUDIO,
       MI_ROWS };
#else
enum { MI_CHAN, MI_SEND, MI_CLOCK,
       MI_ROWS };
#endif
#if PX_OWN_FX && !defined(PX_BT_POWER_APPLY)
#define PX_BT_POWER_APPLY() ((void)0)    /* (no Bluetooth here: the setting is only kept) */
#endif
#if PX_OWN_FX && !defined(PX_USB_MODE_APPLY)
#define PX_USB_MODE_APPLY() ((void)0)    /* (no USB host here: the row is only shown) */
#endif
#if PX_OWN_FX
#define MI_VW 12u                        /* a value's text: "BEFORE DLY" and its end */
#else
#define MI_VW 8u
#endif
static uint32_t mi_row, mi_shown_hash = ~0u;
static uint8_t mi_orig, mi_ua;
#if PX_OWN_FX
static uint8_t mi_set_orig, mi_out_orig, mi_route_orig, mi_inz_orig, mi_live_orig;
static uint32_t mi_eq_orig;                     /* (ettorebox beta 53: the EQ as SETTINGS found it) */
static uint32_t mi_g6_sum(void)                 /* (beta 56: the globals' bytes, hashed) */
{
    const uint8_t *b = (const uint8_t *)&px_g6;
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < sizeof px_g6; i++) h = (h ^ b[i]) * 16777619u;
    return (h ^ px_wahspot) * 16777619u;              /* (beta 64: WAH SWEET SPOT, with them in their record) */
}
static uint32_t mi_g6_orig;                     /* (ettorebox beta 56: the boost's rows as SETTINGS found them) */
#endif
#if PX_OWN_FX && OP_UAUDIO
static uint32_t ed_ua_stat(uint32_t k);         /* px_uaudio.h: the streams' state (the USB line) */
/* USB RETURN's knob: along this preset's chain, INPUT, before each block after the first, OUTPUT (px_midi.h PX_UA_RET). A
 * place before the first block (set where the order differed) moves on as INPUT would */
static uint32_t mi_ret_step(uint32_t ret, int dd)
{
    uint8_t ord[PX_NBLK];
    uint32_t pos[PX_UA_RET_N], np = 0, i, cur = 0;
    if (px_order_valid(PRESET.order)) for (i = 0; i < PX_NBLK; i++) ord[i] = PRESET.order[i];
    else px_order_default(ord);
    pos[np++] = 1u;
    for (i = 1; i < PX_NBLK; i++) pos[np++] = 2u + ord[i];
    pos[np++] = 0u;
    for (i = 0; i < np; i++) if (pos[i] == ret) cur = i;
    return pos[(cur + (dd > 0 ? 1u : np - 1u)) % np];
}
#endif
static void midi_persist(void);                 /* openpocket.c: writes the settings to the store */
static void midi_open(void)
{
    ui_mode = M_MIDI; mi_row = 0; mi_shown_hash = ~0u; mi_orig = px_midi_cfg_pack(&mid_cfg); mi_ua = px_ua_on;
#if PX_OWN_FX
    mi_set_orig = px_set_pack(); mi_out_orig = px_out_mode; mi_route_orig = px_ua_route; mi_inz_orig = px_inz_pack();
    mi_live_orig = (uint8_t)(px_live | px_sc_rule << 2 | px_sc_feet << 3 | px_vol_at << 4);   /* (51: VOL PEDAL) */
    mi_eq_orig = px_eq_pack();
    mi_g6_orig = mi_g6_sum();
#endif
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
#if PX_OWN_FX
    ft_box(8, 4, 232, "SETTINGS", &FT_MD, BLK, UI_ACC, 0);
#else
    ft_box(8, 4, 232, "MIDI", &FT_MD, BLK, UI_ACC, 0);
#endif
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    ft_box(0, F_Y + 3u, 240, "KNOB: SET   PUSH: NEXT   HOME: OK", &FT_SM, UI_DIM, UI_PANEL, 1);
}
static UI_SMALL void midi_draw(void)
{
    uint32_t h = mi_row | (uint32_t)px_midi_cfg_pack(&mid_cfg) << 4 | (uint32_t)mid_usb_up << 12 |
                 (uint32_t)mid_last[0] << 13 | (uint32_t)mid_last[1] << 16 | (uint32_t)mid_last[2] << 23 | (uint32_t)mi_ua << 31;
    h ^= (uint32_t)mid_c1_off * 0x27D4EB2Fu;
#if PX_OWN_FX
    h ^= (uint32_t)px_set_pack() * 0x85EBCA6Bu;
    h ^= ((uint32_t)px_usb_foot << 4 | px_uh.st) * 0xC2B2AE35u;   /* (test build 41: the row, and what the host sees) */
    h ^= (uint32_t)px_out_mode * 0x165667B1u;        /* (test build 42: OUTPUT) */
    h ^= (uint32_t)px_ua_route * 0xD3A2646Cu;        /* (test build 43: USB SEND, USB RETURN, GUITAR) */
    h ^= px_eq_pack() * 0x7FEB352Du;                 /* (ettorebox beta 53: the EQ) */
    h ^= (mi_g6_sum() ^ (uint32_t)cur_preset << 24) * 0x6C8E9CF5u;   /* (ettorebox beta 56: the boost's rows) */
    h ^= ((uint32_t)px_inz_pack() | (uint32_t)px_live << 8 | (uint32_t)px_sc_rule << 10 | (uint32_t)px_sc_feet << 11 |
          (uint32_t)px_vol_at << 12) * 0x2545F491u;   /* (test build 47: GUITAR TONE and PICKUP, which 46
                                                                                   * never redrew; PLAY VIEW) */
#if OP_UAUDIO
    const uint32_t ust = a_ua ? ed_ua_stat(0) & 5u : 0u;   /* (the computer records: 1, plays: 4) */
    h ^= (ust + 1u) * 0x9E3779B9u;
#endif
    if (mi_row == MI_INPUT) {                         /* (test build 53: the input check's line, as it changes) */
        char k[40]; uint16_t kc; uint32_t kh = 2166136261u;
        ic_text(k, &kc, 1, 236u);
        for (uint32_t i = 0; k[i]; i++) kh = (kh ^ (uint8_t)k[i]) * 16777619u;
        h ^= kh;
    }
#endif
    if (h == mi_shown_hash) return;
    mi_shown_hash = h;
#if PX_OWN_FX   /* (beta 55: the clock sets the tempo, which the note values follow) */
    static const char *const NAME[MI_ROWS] = {"CHANNEL", "SEND", "CLOCK > TEMPO",
                                              "SWITCH", "PLAY VIEW", "SCENE FOOTSW", "VOL PEDAL",
                                              "CHOC BLUETOOTH", "DOUBLE TAP PREV", "DOUBLE TAP NEXT",
                                              "CHOC A", "CHOC B", "CHOC C", "CHOC D", "LONG A", "LONG B", "LONG C", "LONG D",
                                              "EXP CC", "EXP HEEL", "EXP TOE", "WAH SWEET SPOT",
                                              "BASE SWITCHES", "BOOST STAYS", "BOOST HERE", "INPUT", "GUITAR TONE",
                                              "PICKUP", "EQ BASS", "EQ MID", "EQ MID FREQ", "EQ MID WIDTH", "EQ TREBLE",
                                              "TAILS", "BT POWER", "OUTPUT", "USB PORT",
#if OP_UAUDIO
                                              "USB AUDIO", "USB SEND", "USB RETURN", "GUITAR",
#endif
    };
#else
    static const char *const NAME[MI_ROWS] = {"CHANNEL", "SEND", "CLOCK > DELAY",
#if OP_UAUDIO
                                              "USB AUDIO",
#endif
    };
#endif
    char v[MI_ROWS][MI_VW];
    if (mid_cfg.chan) { v[0][0] = (char)(mid_cfg.chan >= 10 ? '0' + mid_cfg.chan / 10 : ' '); v[0][1] = (char)('0' + mid_cfg.chan % 10); v[0][2] = 0; }
    else { v[0][0] = 'O'; v[0][1] = 'M'; v[0][2] = 'N'; v[0][3] = 'I'; v[0][4] = 0; }
    v[1][0] = v[2][0] = 0;
    b_str(v[1], mid_cfg.send ? "ON" : "OFF");
    b_str(v[2], mid_cfg.clock ? "ON" : "OFF");
#if OP_UAUDIO
    v[MI_UAUDIO][0] = 0;
    b_str(v[MI_UAUDIO], mi_ua ? "ON" : "OFF");
#endif
#if PX_OWN_FX
    v[MI_EACH][0] = 0;
    b_str(v[MI_EACH], mid_cfg.each ? "LATCH" : "MOMENT");
    v[MI_INPUT][0] = 0;
    ig_db_text(v[MI_INPUT], px_in_db);
    for (uint32_t k = 0; k < PX_EQ_N; k++) {           /* (ettorebox beta 53: the EQ: "+3 DB", "800 HZ", "MEDIUM") */
        char *const t = v[MI_EQB + k];
        t[0] = 0;
        if (k == PX_EQ_FREQ) { b_num(t, PX_EQ_HZ[px_eq[k] & 15]); b_str(t, " HZ"); }
        else if (k == PX_EQ_WIDTH) b_str(t, PX_EQ_WNAME[px_eq[k] % 5]);
        else ig_db_text(t, px_eq[k]);
    }
    {   /* test build 46: GUITAR TONE, the pickup's load (px_audio.h a_inz_apply), by its sound (47), and the pickup it assumes */
        static const char *const PU[3] = {"SINGLE", "HUMBUCK", "P90"};
        static const char *const LV[3] = {"CHAIN", "SWITCHES", "SCENES"};
        v[MI_INZ][0] = v[MI_PICKUP][0] = v[MI_LIVE][0] = v[MI_SCFEET][0] = 0;
        b_str(v[MI_INZ], PX_INZ_NAME[px_inz < PX_INZ_N ? px_inz : 0]);
        b_str(v[MI_PICKUP], PU[px_pickup <= 2u ? px_pickup : 0]);
        b_str(v[MI_LIVE], LV[px_live < 3u ? px_live : 0]);   /* (test build 47; 49: SCENES) */
        b_str(v[MI_SCFEET], px_sc_feet ? "PRESETS" : "SCENES");
        v[MI_VOLAT][0] = 0;
        b_str(v[MI_VOLAT], px_vol_at ? "BEFORE DLY" : "AT INPUT");   /* (test build 51: the expression pedal's volume) */
    }
    for (uint32_t k = 0; k < 9u; k++) {                /* ettorebox beta 56: the controller's numbers, "CC 1" or OFF (beta 60: the
                                                        * long presses' after A-D) */
        const uint32_t c = k < 4u ? px_g6.choc[k] : k < 8u ? px_g6.lng[k - 4u] : px_g6.exp_cc;
        char *const t = v[MI_CHOCA + k];
        t[0] = 0;
        if (c <= 127u) { b_str(t, "CC "); b_num(t, c); } else b_str(t, "OFF");
    }
    v[MI_EXPLO][0] = v[MI_EXPHI][0] = 0;
    b_num(v[MI_EXPLO], px_g6.exp_lo); b_num(v[MI_EXPHI], px_g6.exp_hi);   /* (what it sends at the heel and at the toe) */
    v[MI_WAHSPOT][0] = 0;                              /* (ettorebox beta 64: EVEN, or where along the travel: "65%") */
    if (px_wahspot) { b_num(v[MI_WAHSPOT], px_wahspot); b_str(v[MI_WAHSPOT], "%"); } else b_str(v[MI_WAHSPOT], "EVEN");
    v[MI_CHOCBT][0] = 0;                               /* (ettorebox beta 63; DOUBLE TAP: OFF or the button, A-D) */
    b_str(v[MI_CHOCBT], (px_g6.flags & PX_G6_CHOCBT) ? "ON" : "OFF");
    for (uint32_t r = 0; r < 2u; r++) {
        const uint32_t b = px_twice_btn(r ? PX_G6_TWN : PX_G6_TWP);
        char *const t = v[r ? MI_TWN : MI_TWP];
        t[0] = 0;
        if (b) { t[0] = (char)('A' + b - 1u); t[1] = 0; } else b_str(t, "OFF");
    }
    {   /* ettorebox beta 56: the boost, whether it stays from one preset to the next, this preset's amount. Beta 62: BASE
         * SWITCHES, a page PUSH opens (the boost's switch is a job there) */
        v[MI_BASE][0] = v[MI_BKEEP][0] = v[MI_BDB][0] = 0;
        b_str(v[MI_BASE], "PUSH");
        b_str(v[MI_BKEEP], (px_g6.flags & PX_G6_KEEP) ? "ON" : "OFF");   /* (ON: across presets) */
        b_str(v[MI_BDB], "+"); b_num(v[MI_BDB], px_boost_db(cur_preset)); b_str(v[MI_BDB], " DB");
    }
    v[MI_TAILS][0] = 0;
    b_str(v[MI_TAILS], px_tails ? "ON" : "OFF");
    v[MI_BTPWR][0] = 0;
    b_str(v[MI_BTPWR], px_bt_pwr == 2u ? "LOW" : px_bt_pwr == 1u ? "MID" : "HIGH");
    v[MI_OUT][0] = 0;
    b_str(v[MI_OUT], px_out_mode == 1u ? "STEREO" : px_out_mode == 2u ? "GTR+BASS" : "MONO");   /* test build 42 */
    v[MI_USB][0] = 0;
    b_str(v[MI_USB], px_usb_foot ? "FOOTSW" : "COMPUTER");
#if OP_UAUDIO
    {   /* test build 43 */
        static const char *const SND[3] = {"OUTPUT", "DI", "DI + OUT"};
        const uint32_t ret = PX_UA_RET(px_ua_route);
        v[MI_USEND][0] = v[MI_URET][0] = v[MI_UGTR][0] = 0;
        b_str(v[MI_USEND], SND[PX_UA_SEND(px_ua_route) <= 2u ? PX_UA_SEND(px_ua_route) : 0u]);
        if (ret >= 2u) { b_str(v[MI_URET], "BEFORE "); b_str(v[MI_URET], px_block_label((int)ret - 2)); }
        else b_str(v[MI_URET], ret ? "INPUT" : "OUTPUT");
        b_str(v[MI_UGTR], PX_UA_CUT(px_ua_route) ? "CUT" : "MIX");
    }
#endif
#endif
#if PX_OWN_FX
    /* (the rows share 126 px, 30 at most each, so the USB line stays at 162; the values in the small font in rows under 25.
     * Test build 41: 8 rows of 15 px, the small font's height, in the image; 9 with USB AUDIO, where it builds, of 14.
     * Test build 43: 8 rows at most on the page (MI_VIS), from mi_top: the selected one always among them) */
#define MI_VIS (MI_ROWS < 8u ? MI_ROWS : 8u)
    const uint32_t rh = MI_VIS > 4u ? (126u / MI_VIS < 25u ? 126u / MI_VIS : 25u) : 30u;
    const uint32_t ry = rh > 15u ? (rh - 15u) / 2u : 0u;   /* (rows no taller than the text: no gap line, the rows touch) */
    const uint32_t top = mi_row >= MI_VIS ? mi_row + 1u - MI_VIS : 0u;
    for (uint32_t q = 0; q < MI_VIS; q++) {
        const uint32_t r = top + q, y = 36u + q * rh;
        uint16_t bg = r == mi_row ? C_CARD : UI_BG;
        lcd_rect(0, y, 240, rh > 15u ? rh - 1u : rh, bg);
        ft_box(8, y + (rh == 30u ? 6u : ry), 130, NAME[r], &FT_SM, r == mi_row ? UI_TXT : UI_DIM, bg, 0);
        ft_box(140, y + (rh == 30u ? 2u : rh >= 25u ? 0u : ry), 92, v[r], rh >= 25u ? &FT_MD : &FT_SM, r == mi_row ? UI_ACC : UI_TXT, bg, 2);
    }
    if (MI_ROWS > MI_VIS) {                          /* where the page is in the list: a bar at the right edge */
        const uint32_t th = MI_VIS * rh, bh = th * MI_VIS / MI_ROWS, by = 36u + th * top / MI_ROWS;
        lcd_rect(236, 36, 4, th, UI_BG);
        lcd_rect(237, by, 2, bh, UI_DIM);
    }
#else
    for (uint32_t r = 0; r < MI_ROWS; r++) {       /* (v42: four rows of 30 px; three of 36 before) */
        uint32_t y = 36u + r * 30u;
        uint16_t bg = r == mi_row ? C_CARD : UI_BG;
        lcd_rect(0, y, 240, 28, bg);
        ft_box(8, y + 6u, 130, NAME[r], &FT_SM, r == mi_row ? UI_TXT : UI_DIM, bg, 0);
        ft_box(140, y + 2u, 92, v[r], &FT_MD, r == mi_row ? UI_ACC : UI_TXT, bg, 2);
    }
#endif
#if PX_OWN_FX
    {
        char u[48]; u[0] = 0;
        uint16_t col = mid_usb_up ? GRN : UI_DIM;
        if (px_usb_foot) {               /* test build 41: the port is the footswitch's host: what it sees (STARTING: not yet) */
            static const char *const UST[PXU_LOST + 1] = {"STARTING", "NOTHING ATTACHED", "NO MIDI INTERFACE", "LOW SPEED DEVICE",
                                                          "CONNECTED", "LOST"};
            const uint32_t s = px_uh.st <= PXU_LOST ? px_uh.st : PXU_OFF;
            b_str(u, "FOOTSW: "); b_str(u, UST[s]);
            col = s == PXU_OK ? GRN : s <= PXU_WAIT ? UI_ACC : RED;
        } else {
            b_str(u, mid_usb_up ? "USB: HOST CONNECTED" : "USB: NO HOST");
#if OP_UAUDIO
            if (ust) b_str(u, ust == 5u ? "  REC + PLAY" : ust == 1u ? "  REC" : "  PLAY");   /* (test build 43: the streams open) */
#endif
        }
        ft_box(0, 162, 240, u, &FT_SM, col, UI_BG, 1);
    }
#else
    ft_box(0, 162, 240, mid_usb_up ? "USB: HOST CONNECTED" : "USB: NO HOST", &FT_SM, mid_usb_up ? GRN : UI_DIM, UI_BG, 1);
#endif
#if PX_OWN_FX
    char l[40]; l[0] = 0;                              /* (test build 53: the input check's line is longer) */
    uint16_t lc = UI_TXT;
    if (mi_row == MI_INPUT) ic_text(l, &lc, 1, 236u); /* (INPUT selected: the check, for the presets on SETTINGS) */
    else if (mi_row == MI_BASE) { lc = UI_ACC; b_str(l, "PUSH: SWITCHES FOR ALL PRESETS"); }   /* (beta 62) */
    else if (mi_row == MI_CHOCBT) {                    /* (beta 63: what it means; the phone and the music stay either way) */
        lc = UI_ACC; b_str(l, (px_g6.flags & PX_G6_CHOCBT) ? "THE PEDAL LINKS IT BY ITSELF" : "NOT LINKED: PHONE, MUSIC STAY");
    }
    else if (mi_row == MI_TWP || mi_row == MI_TWN) {   /* (beta 63: the button, or why its job here keeps each press) */
        const uint32_t b = px_twice_btn(mi_row == MI_TWP ? PX_G6_TWP : PX_G6_TWN);
        lc = UI_ACC;
        if (!b) b_str(l, "OFF: EACH BUTTON ITS OWN JOB");
        else {
            const uint32_t j = px_sw_job(px_sc.cur, PX_SW_A + b - 1u);
            const char k[2] = { (char)('A' + b - 1u), 0 };
            if (px_twice_ok(j)) { b_str(l, k); b_str(l, mi_row == MI_TWP ? " TWICE: THE PREVIOUS PRESET" : " TWICE: THE NEXT PRESET"); }
            else { b_str(l, "NOT WHILE "); b_str(l, k); b_str(l, j == PX_J_TAP ? " TAPS THE TEMPO" : j == PX_J_HOLD ? " HOLDS A BLOCK" : " STEPS PRESETS"); }
        }
    }
    else if (mi_row == MI_WAHSPOT) {                   /* (beta 64: where the WAH is most sensitive, in the user's words) */
        lc = UI_ACC;
        if (px_wahspot) { b_str(l, "MOST SENSITIVE AT "); b_num(l, px_wahspot); b_str(l, "%"); }
        else b_str(l, "EVEN ALL ALONG THE PEDAL");
    }
    else if (mi_row >= MI_CHOCA && mi_row <= MI_EXPHI) {   /* (beta 56: the controller's rows: what holding FX takes) */
        lc = UI_ACC;
        if (mid_last[0] != PXM_CC) b_str(l, "PRESS IT, THEN HOLD FX");
        else { b_str(l, "HOLD FX TAKES CC "); b_num(l, mid_last[1]); if (mi_row >= MI_EXPLO) { b_str(l, " = "); b_num(l, mid_last[2]); } }
    }
    else
#else
    char l[24]; l[0] = 0;
#endif
    if (mid_last[0] == PXM_PC) { b_str(l, "LAST: PC "); b_num(l, mid_last[1] + 1u); }
    else if (mid_last[0] == PXM_CC) { b_str(l, "LAST: CC "); b_num(l, mid_last[1]); b_str(l, " = "); b_num(l, mid_last[2]); }
    else b_str(l, "LAST: NONE");
#if PX_OWN_FX
    ft_box(0, 186, 240, l, &FT_SM, lc, UI_BG, 1);
#else
    ft_box(0, 186, 240, l, &FT_SM, UI_TXT, UI_BG, 1);
#endif
    /* v41: the second core retired (one core left until a power cycle: presets that need both go to BYP), and why */
    char c[32]; c[0] = 0;
    if (mid_c1_off) {
        static const char *const WHY[] = {"", "MISREAD", "LATE", "UNTIL POWER-OFF", "FAULT", "SILENT"};
        b_str(c, "CORE 2 OFF: "); b_str(c, mid_c1_off <= 5u ? WHY[mid_c1_off] : "?");
    }
    ft_box(0, 204, 240, c, &FT_SM, RED, UI_BG, 1);
}
#if PX_OWN_FX
static void midi_frame_back(void)                     /* (test build 53: back from the input check's page) */
{
    ui_mode = M_MIDI; mi_row = MI_INPUT; mi_shown_hash = ~0u;
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
    ft_box(8, 4, 232, "SETTINGS", &FT_MD, BLK, UI_ACC, 0);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    ft_box(0, F_Y + 3u, 240, "KNOB: SET   PUSH: NEXT   HOME: OK", &FT_SM, UI_DIM, UI_PANEL, 1);
}
#endif
#if PX_OWN_FX
static uint8_t mi_cc_step(uint8_t c, int dd)          /* (beta 56: a controller's number by the knob: OFF, 0..125; 126 and 127 are
                                                        * the footswitches') */
{
    const uint32_t i = c <= 125u ? c + 1u : 0u, n = (i + (dd > 0 ? 1u : 126u)) % 127u;
    return n ? (uint8_t)(n - 1u) : 0xFFu;
}
static uint8_t mi_travel_step(uint8_t x, uint8_t other, int dd)   /* (the pedal's heel or toe: 0..127, never the other's) */
{
    int v = (int)x + (dd > 0 ? 1 : -1);
    if (v == (int)other) v += dd > 0 ? 1 : -1;
    return v >= 0 && v <= 127 ? (uint8_t)v : x;
}
static void mi_take(void)                              /* (beta 56: hold FX on a controller's row: the last message's number, or
                                                        * the pedal's value) */
{
    const uint8_t c = mid_last[1], v = mid_last[2];
    if (mid_last[0] != PXM_CC || c > 125u) return;
    if (mi_row >= MI_CHOCA && mi_row <= MI_CHOCD) px_g6.choc[mi_row - MI_CHOCA] = c;
    else if (mi_row >= MI_LONGA && mi_row <= MI_LONGD) px_g6.lng[mi_row - MI_LONGA] = c;   /* (beta 60) */
    else if (mi_row == MI_EXPCC) px_g6.exp_cc = c;
    else if (mi_row == MI_EXPLO && c == px_g6.exp_cc && v != px_g6.exp_hi) px_g6.exp_lo = v;
    else if (mi_row == MI_EXPHI && c == px_g6.exp_cc && v != px_g6.exp_lo) px_g6.exp_hi = v;
}
#endif
static void midi_close(void)
{
    ui_mode = M_CHAIN; ui_item = 0;
#if PX_OWN_FX
    if (px_midi_cfg_pack(&mid_cfg) != mi_orig || mi_ua != px_ua_on || px_set_pack() != mi_set_orig || px_out_mode != mi_out_orig ||
        px_ua_route != mi_route_orig || px_inz_pack() != mi_inz_orig || (px_live | px_sc_rule << 2 | px_sc_feet << 3 | px_vol_at << 4) != mi_live_orig ||
        px_eq_pack() != mi_eq_orig || mi_g6_sum() != mi_g6_orig) {
        px_ua_on = mi_ua; midi_persist();
    }
#else
    if (px_midi_cfg_pack(&mid_cfg) != mi_orig || mi_ua != px_ua_on) { px_ua_on = mi_ua; midi_persist(); }
#endif
    lcd_rect(0, 0, 240, 240, UI_BG);
    uc.screen = -1;
    ui_invalidate();
}
static void midi_knob(int dd)
{
    if (mi_row == MI_CHAN) mid_cfg.chan = (uint8_t)((mid_cfg.chan + 17u + (uint32_t)(dd > 0 ? 1 : 16)) % 17u);
    else if (mi_row == MI_SEND) mid_cfg.send ^= 1u;
    else if (mi_row == MI_CLOCK) mid_cfg.clock ^= 1u;
#if PX_OWN_FX
    else if (mi_row == MI_EACH) mid_cfg.each ^= 1u;
    else if (mi_row == MI_INPUT) { px_in_db = (int8_t)px_in_db_clamp(px_in_db + (dd > 0 ? 1 : -1)); a_in_gain_apply(); }   /* heard at once */
    else if (mi_row == MI_INZ) { px_inz_step(dd); a_inz_apply(); }   /* heard at once */
    else if (mi_row == MI_LIVE) px_live = (uint8_t)((px_live + (dd > 0 ? 1u : 2u)) % 3u);   /* (47: PLAY VIEW, at once, saved on
                                                       * leaving; 49: of three) */
    else if (mi_row == MI_SCFEET) px_sc_feet ^= 1u;
    else if (mi_row == MI_VOLAT) { px_vol_at ^= 1u; PX_EXP_PLACE(px_vol_at); }   /* (test build 51: heard at once, saved on leaving) */
    else if (mi_row == MI_CHOCBT) px_g6.flags ^= PX_G6_CHOCBT;   /* (ettorebox beta 63: at once, the Bluetooth host's next pass,
                                                       * bt/bt_le_midi.c le_cen_poll; saved on leaving) */
    else if (mi_row == MI_TWP || mi_row == MI_TWN) {   /* (beta 63: OFF, A-D, the other row's button skipped; saved on leaving) */
        const uint32_t sh = mi_row == MI_TWP ? PX_G6_TWP : PX_G6_TWN, o = px_twice_btn(mi_row == MI_TWP ? PX_G6_TWN : PX_G6_TWP);
        uint32_t b = px_twice_btn(sh);
        do b = (b + (dd > 0 ? 1u : 4u)) % 5u; while (b && b == o);
        px_twice_set(sh, b);
    }
    else if (mi_row >= MI_CHOCA && mi_row <= MI_EXPCC) {   /* (beta 56: 0..125 or OFF; saved on leaving) */
        uint8_t *const c = mi_row == MI_EXPCC ? &px_g6.exp_cc : mi_row >= MI_LONGA ? &px_g6.lng[mi_row - MI_LONGA] :
                           &px_g6.choc[mi_row - MI_CHOCA];
        *c = mi_cc_step(*c, dd);
    }
    else if (mi_row == MI_EXPLO) px_g6.exp_lo = mi_travel_step(px_g6.exp_lo, px_g6.exp_hi, dd);
    else if (mi_row == MI_EXPHI) px_g6.exp_hi = mi_travel_step(px_g6.exp_hi, px_g6.exp_lo, dd);
    else if (mi_row == MI_WAHSPOT) {                   /* (ettorebox beta 64: EVEN, then 20..80 % by 5; heard at once, saved on
                                                        * leaving) */
        const int w = (px_wahspot ? (int)px_wahspot : 15) + (dd > 0 ? 5 : -5);
        px_wahspot = (uint8_t)(w < 20 ? 0 : w > 80 ? 80 : w);
        PX_WAH_SPOT(px_wahspot);
    }
    else if (mi_row == MI_BASE) {}                     /* (beta 62: BASE SWITCHES: PUSH opens its page, the knob nothing) */
    else if (mi_row == MI_BKEEP) px_g6.flags ^= PX_G6_KEEP;
    else if (mi_row == MI_BDB && cur_preset < 52u) {   /* (this preset's boost, heard at once if it is on) */
        const int db = (int)px_boost_db(cur_preset) + (dd > 0 ? 1 : -1);
        px_g6.boost[cur_preset] = (uint8_t)(1 + (db < 0 ? 0 : db > (int)PX_BOOST_MAX ? (int)PX_BOOST_MAX : db));
    }
    else if (mi_row == MI_PICKUP) { px_pickup = (uint8_t)((px_pickup + (dd > 0 ? 1u : 2u)) % 3u); a_inz_apply(); }
    else if (mi_row >= MI_EQB && mi_row <= MI_EQT) px_eq_step(mi_row - MI_EQB, dd);   /* (ettorebox beta 53: heard at once, the
                                                       * main loop's a_eq_sync; saved on leaving) */
    else if (mi_row == MI_TAILS) { px_tails ^= 1u; a_tails_apply(); }
    else if (mi_row == MI_BTPWR) { px_bt_pwr = (uint8_t)((px_bt_pwr + (dd > 0 ? 1u : 2u)) % 3u); PX_BT_POWER_APPLY(); }
    else if (mi_row == MI_OUT) px_out_mode = (uint8_t)((px_out_mode + (dd > 0 ? 1u : 2u)) % 3u);   /* test build 42: at once, saved on leaving */
    else if (mi_row == MI_USB) { px_usb_foot ^= 1u; PX_USB_MODE_APPLY(); }   /* test build 41: at once, never saved */
#if OP_UAUDIO   /* test build 43: heard at once (the audio reads px_ua_route each block), saved on leaving */
    else if (mi_row == MI_USEND) px_ua_route = (uint8_t)((px_ua_route & ~3u) | (PX_UA_SEND(px_ua_route) + (dd > 0 ? 1u : 2u)) % 3u);
    else if (mi_row == MI_URET) px_ua_route = (uint8_t)((px_ua_route & 7u) | mi_ret_step(PX_UA_RET(px_ua_route), dd) << 3);
    else if (mi_row == MI_UGTR) px_ua_route ^= 4u;
#endif
#endif
    else mi_ua ^= 1u;
}
#if PX_OWN_FX
static void midi_push(void) { if (mi_row == MI_BASE) swe_open_base(); else if (++mi_row >= MI_ROWS) midi_close(); }   /* (beta 62:
                                                       * BASE SWITCHES: its page) */
#else
static void midi_push(void) { if (++mi_row >= MI_ROWS) midi_close(); }
#endif

#if PX_OWN_FX
/* ===================================================== SWITCHES page (ettorebox beta 56) ======== */
/* PUSH in PLAY's SWITCHES view: what each switch does in the scene playing (px_midi.h px_sr.sw), and the expression pedal. KNOB
 * picks a row; PUSH sets it: the knob steps its job, PUSH goes on to its parts (the two models; the heel, the toe, the two jobs)
 * and back to the rows; HOME: back to the rows, then PLAY. The preset is EDITED: SAVE keeps them.
 * Ettorebox beta 62: PUSH on a tile opens that switch's job at once (swe_open_at), as Helix does. Its list: BASE (the base's
 * job, SETTINGS' BASE SWITCHES), NOTHING, BOOST, TAP, a block ON/OFF, a block's setting between two values (its parts: the
 * value at a press, ON, and at the next, OFF), a block HOLD, a block's two MODELS, SCENE 1-4, NEXT and PREV PRESET; the pedal:
 * BASE, nothing, a block's setting. Its last part: FOR THIS SCENE, or FOR THIS PRESET (the same in its four scenes); PUSH there
 * goes back to PLAY, HOME before it keeps it for this scene. SETTINGS' BASE SWITCHES opens the page on the base (px_g6.base,
 * swe_open_base): the same rows and lists without BASE (NOTHING first; the pedal's AUTO, its own), no last part, HOME back to
 * SETTINGS, which writes it */
#define SWE_ROWS (PX_SW_N + 1u)
static struct { uint8_t row, part, open, base, direct, all; } swe;   /* (base: the base's page; direct: from a tile; all: FOR
                                                        * THIS PRESET) */
static uint32_t swe_shown;
static uint8_t *swe_tab(void) { return swe.base ? px_g6.base : px_sr.sw[px_sc.cur & 3u]; }   /* (the table the page sets) */
/* the switches' list, an item a job << 4 and its block (SCENE's: the scene). want < 0x100: its place; else item x, in *it. The
 * list's length when neither is in it */
static uint32_t swj_walk(uint32_t x, uint32_t want, uint32_t *it)
{
    uint32_t n = 0, b, k;
#define SWJ_IT(v) do { const uint32_t v_ = (v); if (want < 0x100u ? v_ == want : n == x) { *it = v_; return n; } n++; } while (0)
    if (!swe.base) SWJ_IT(PX_J_NONE << 4);             /* (a scene: the base's job) */
    SWJ_IT((swe.base ? PX_J_NONE : PX_J_NOTHING) << 4);
    SWJ_IT(PX_J_BOOST << 4);
    SWJ_IT(PX_J_TAP << 4);
    for (b = 0; b < PX_NBLK; b++) SWJ_IT(PX_J_ON << 4 | b);
    for (b = 1; b < PX_NBLK; b++)                      /* (the GT's settings are the guitar's and the preset's level) */
        for (k = 0; k < (uint32_t)px_nparams((int)b, PRESET.type[b]) && k < PX_NPAR; k++) SWJ_IT((PX_J_PARAM + k) << 4 | b);
    for (b = 0; b < PX_NBLK; b++) SWJ_IT(PX_J_HOLD << 4 | b);   /* (beta 59) */
    for (b = 0; b < PX_NBLK; b++) {
#if !PX_AMP_FIT
        if (b == PX_B_AMP) continue;                   /* (beta 57: the AMP has one model) */
#endif
        SWJ_IT(PX_J_AB << 4 | b);
    }
    for (b = 0; b < PX_SC_N; b++) SWJ_IT(PX_J_SCENE << 4 | b);
    SWJ_IT(PX_J_NEXT << 4);
    SWJ_IT(PX_J_PREV << 4);
#undef SWJ_IT
    return n;
}
static uint32_t swj_of(const uint8_t *s)               /* an entry as an item (an unknown one: NONE's) */
{
    const uint32_t j = s[0] >> 4;
    if (j == PX_J_SCENE) return PX_J_SCENE << 4 | (s[1] & 3u);
    if (j == PX_J_ON || j == PX_J_AB || j == PX_J_HOLD || j >= PX_J_PARAM) return s[0];
    return j << 4;
}
static void swj_set(uint8_t *s, uint32_t it)           /* item it as an entry (two models: this one and the next listed; a
                                                        * setting: OFF its value now, ON 20 from it) */
{
    const uint32_t j = it >> 4, b = it & 15u;
    s[0] = (uint8_t)(j == PX_J_SCENE ? PX_J_SCENE << 4 : it); s[1] = s[2] = 0;
    if (j == PX_J_SCENE) s[1] = (uint8_t)b;
    else if (j == PX_J_AB) {
        const uint32_t n = (uint32_t)px_ntypes((int)b), t = PRESET.type[b] % n;
        uint32_t u = (t + 1u) % n;
        for (uint32_t i = 0; i < n && !UI_LISTED((int)b, (int)u); i++) u = (u + 1u) % n;   /* (beta 59: a listed one) */
        s[1] = (uint8_t)t; s[2] = (uint8_t)u;
    } else if (j >= PX_J_PARAM) {
        uint32_t v = PRESET.p[b][j - PX_J_PARAM];
        if (v > 100u) v = 100u;
        s[2] = (uint8_t)v; s[1] = (uint8_t)(v <= 80u ? v + 20u : v - 20u);
    }
}
static uint32_t swx_n(void)                            /* the pedal's list: AUTO, nothing, then each block's settings (not the GT's) */
{
    uint32_t n = 2u;
    for (int b = 1; b < PX_NBLK; b++) n += (uint32_t)px_nparams(b, PRESET.type[b]);
    return n;
}
static uint32_t swx_at(const uint8_t *e)
{
    const uint32_t j = px_sw_exp_job_of(e), b = e[0] & 15u, k = e[1] & 7u;
    uint32_t x = 2u;
    if (j != PX_E_SET) return j == PX_E_NONE ? 1u : 0u;
    for (uint32_t c = 1; c < b; c++) x += (uint32_t)px_nparams((int)c, PRESET.type[c]);
    return k < (uint32_t)px_nparams((int)b, PRESET.type[b]) ? x + k : 0u;
}
static void swx_set(uint8_t *e, uint32_t x)
{
    if (x < 2u) { e[0] = (uint8_t)((x ? PX_E_NONE : PX_E_AUTO) << 4); return; }
    x -= 2u;
    for (int b = 1; b < PX_NBLK; b++) {
        const uint32_t np = (uint32_t)px_nparams(b, PRESET.type[b]);
        if (x < np) {
            e[0] = (uint8_t)(PX_E_SET << 4 | (uint32_t)b); e[1] = (uint8_t)((e[1] & PX_E_DUAL) | x);
            if (e[2] > 100u) e[2] = 0;
            if (e[3] > 100u) e[3] = 100u;
            return;
        }
        x -= np;
    }
}
static uint32_t swe_jparts(void)                       /* the row's job: how many parts after it */
{
    const uint8_t *const tab = swe_tab();
    if (swe.row < PX_SW_N) {
        const uint32_t j = px_sw_job_of(tab + 3u * swe.row);
        return j == PX_J_AB || j >= PX_J_PARAM ? 2u : 0u;
    }
    return px_sw_exp_job_of(tab + PX_SW_EXP) == PX_E_SET ? 3u : 0u;
}
static uint32_t swe_parts(void) { return swe_jparts() + (swe.base ? 0u : 1u); }   /* (and a scene's: FOR THIS SCENE / PRESET) */
static void swe_text(uint32_t r, char *t)              /* row r's job (the part being set, while one is) */
{
    const uint8_t *const tab = swe_tab(), *const s = tab + 3u * r;
    const uint32_t part = swe.open && swe.row == r ? swe.part : 0u;
    t[0] = 0;
    if (part && !swe.base && part == swe_jparts() + 1u) { b_str(t, swe.all ? "FOR THIS PRESET" : "FOR THIS SCENE"); return; }
    if (r == PX_SW_N) {
        const uint8_t *const e = tab + PX_SW_EXP;
        if (part == 1u) { b_str(t, "HEEL "); b_num(t, e[2]); }
        else if (part == 2u) { b_str(t, "TOE "); b_num(t, e[3]); }
        else if (part == 3u) b_str(t, (e[1] & PX_E_DUAL) ? "OFF: VOLUME" : "OFF: NOTHING");
        else if (!swe.base && px_sw_exp_job_of(e) == PX_E_AUTO) { b_str(t, "BASE: "); sw_exp_text_of(t, px_g6.base + PX_SW_EXP, 162u); }
        else sw_exp_text_of(t, e, 162u);
        return;
    }
    if (!swe.base && (s[0] >> 4) == PX_J_NONE) { b_str(t, "BASE: "); sw_job_text(t, px_g6.base + 3u * r, 162u); return; }
    const uint32_t j = px_sw_job_of(s), b = s[0] & 15u;
    if (part && j == PX_J_AB) { b_str(t, px_block_label((int)b)); b_str(t, part == 1u ? " A " : " B "); b_str(t, px_type_name((int)b, s[part])); }
    else if (part && j >= PX_J_PARAM) {                /* ("GAIN ON 30"; "OFF DREADNOUGHT": no room for the setting's name) */
        b_str(t, px_param_name((int)b, PRESET.type[b], (int)(j - PX_J_PARAM))); b_str(t, part == 1u ? " ON " : " OFF ");
        sw_val_text(t, b, j - PX_J_PARAM, s[part]);
        if (ft_width(&FT_SM, t) > 162u) { t[0] = 0; b_str(t, part == 1u ? "ON " : "OFF "); sw_val_text(t, b, j - PX_J_PARAM, s[part]); }
    }
    else sw_job_text(t, s, 162u);
}
static void swe_frame(void)
{
    ui_mode = M_SWED; swe_shown = ~0u;
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
}
static void swe_open_at(uint32_t i)                    /* (beta 62: PLAY's SWITCHES view, its tile: switch i's job, open) */
{
    if (!px_sw_has(px_sc.cur)) px_sw_clear(px_sc.cur);   /* (the scene's own, from now on: each the base's until set) */
    swe.row = (uint8_t)(i < SWE_ROWS ? i : 0u); swe.part = 0; swe.open = 1; swe.base = 0; swe.direct = 1;
    swe.all = (uint8_t)!px_sc.set;                     /* (a preset without scenes: FOR THIS PRESET at first) */
    swe_frame();
}
static void swe_open_base(void)                        /* (beta 62: SETTINGS' BASE SWITCHES) */
{
    swe.row = 0; swe.part = 0; swe.open = 0; swe.base = 1; swe.direct = 0; swe.all = 0;
    swe_frame();
}
static void swe_close(void)
{
    swe.open = 0; swe.part = 0;
    if (swe.base) { midi_frame_back(); mi_row = MI_BASE + 1u; return; }   /* (beta 62: back to SETTINGS, on the next row, PUSH
                                                        * going on as everywhere there: SETTINGS writes the base on leaving) */
    ui_mode = M_CHAIN; ui_item = 0;
    lcd_rect(0, 0, 240, 240, UI_BG);
    uc.screen = -1;
    ui_invalidate();
}
static UI_SMALL void swe_draw(void)
{
    const uint8_t *const tab = swe_tab();
    uint32_t h = (uint32_t)swe.row | (uint32_t)swe.part << 4 | (uint32_t)swe.open << 7 | px_sc.cur << 8 | (uint32_t)swe.base << 10 |
                 (uint32_t)swe.all << 11;
    for (uint32_t i = 0; i < PX_SR_SW; i++) h = (h ^ tab[i] ^ (uint32_t)px_g6.base[i] << 8) * 16777619u;   /* (BASE rows: the base's) */
    for (int b = 0; b < PX_NBLK; b++) h = (h ^ PRESET.type[b]) * 16777619u;
    for (uint32_t n = 0; n < PX_SC_N; n++) h = (h ^ ui_scn_hash(n)) * 16777619u;   /* (beta 59: the scenes' names) */
    if (h == swe_shown) return;
    swe_shown = h;
    {
        char t[24] = "SWITCHES  ";
        if (swe.base) { t[0] = 0; b_str(t, "BASE SWITCHES"); }
        else px_scene_label(t + 10, px_sc.cur, 0);
        ft_box(8, 4, 232, t, &FT_MD, BLK, UI_ACC, 0);
    }
    for (uint32_t r = 0; r < SWE_ROWS; r++) {
        const uint32_t y = 36u + r * 22u, sel = r == swe.row;
        const uint16_t bg = sel ? (swe.open ? UI_ACC : C_CARD) : UI_BG, fg = sel && swe.open ? BLK : sel ? UI_TXT : UI_DIM;
        char t[64];
        swe_text(r, t);
        lcd_rect(0, y, 240, 21, bg);
        lcd_rect(0, y + 21u, 240, 1, UI_BG);
        ft_box(8, y + 3u, 64, SWE_NAME[r], &FT_SM, fg, bg, 0);
        ft_box(72, y + 3u, 162, t, &FT_SM, sel ? fg : UI_TXT, bg, 2);
    }
    lcd_rect(0, 36u + SWE_ROWS * 22u, 240, F_Y - (36u + SWE_ROWS * 22u), UI_BG);
    ft_box(0, F_Y + 3u, 240, !swe.open ? "KNOB: ROW   PUSH: SET   HOME: OK" :
                             swe.part == swe_parts() ? "KNOB: SET   PUSH: OK   HOME: BACK" : "KNOB: SET   PUSH: NEXT   HOME: BACK",
           &FT_SM, UI_DIM, UI_PANEL, 1);
}
static void swe_all(void)                              /* (FOR THIS PRESET: the row's entry as this scene has it, in the others) */
{
    const uint32_t off = swe.row < PX_SW_N ? 3u * swe.row : PX_SW_EXP, len = swe.row < PX_SW_N ? 3u : 4u;
    for (uint32_t n = 0; n < PX_SC_N; n++) {
        if (n == (px_sc.cur & 3u)) continue;
        if (!px_sw_has(n)) px_sw_clear(n);             /* (a scene without its own: each the base's, as it was) */
        memcpy(px_sr.sw[n] + off, px_sr.sw[px_sc.cur & 3u] + off, len);
    }
}
static void swe_knob(int dd, int fast)
{
    uint8_t *const tab = swe_tab();
    if (!swe.open) { swe.row = (uint8_t)((swe.row + (dd > 0 ? 1u : SWE_ROWS - 1u)) % SWE_ROWS); return; }
    if (!swe.base && swe.part && swe.part == swe_jparts() + 1u) { swe.all ^= 1u; return; }   /* (FOR THIS SCENE / PRESET) */
    if (swe.row < PX_SW_N) {
        uint8_t *const w = tab + 3u * swe.row;
        const uint32_t j = px_sw_job_of(w), b = w[0] & 15u;
        if (!swe.part) {                               /* (the job: the list's next item) */
            uint32_t it = 0;
            const uint32_t n = swj_walk(~0u, ~0u, &it), x = swj_walk(~0u, swj_of(w), &it);
            (void)swj_walk(((x < n ? x : 0u) + (dd > 0 ? 1u : n - 1u)) % n, ~0u, &it);
            swj_set(w, it);
        } else if (j == PX_J_AB) {                     /* (a model of the two: the block's in turn) */
            const uint32_t n = (uint32_t)px_ntypes((int)b);
            w[swe.part] = (uint8_t)((w[swe.part] + (dd > 0 ? 1u : n - 1u)) % n);
            for (uint32_t i = 0; i < n && !UI_LISTED((int)b, w[swe.part]); i++)   /* (beta 59: the models left out, passed by) */
                w[swe.part] = (uint8_t)((w[swe.part] + (dd > 0 ? 1u : n - 1u)) % n);
        } else if (j >= PX_J_PARAM) {                  /* (beta 62: ON's value, then OFF's: a list's next name, else 1 a detent,
                                                        * 5 turned fast) */
            const uint32_t k = j - PX_J_PARAM;
            const int ln = ui_list_n((int)b, PRESET.type[b], (int)k);
            if (ln) {
                char nm[12];
                for (int i = ui_list_of((int)b, w[swe.part]) + (dd > 0 ? 1 : -1); i >= 0 && i < ln; i += dd > 0 ? 1 : -1)
                    if (ui_list_name((int)b, i, nm)) { const int v = ui_list_val((int)b, i); if (v >= 0 && v <= 100) w[swe.part] = (uint8_t)v; break; }
            } else {
                const int v = (int)w[swe.part] + (dd > 0 ? 1 : -1) * (fast ? 5 : 1);
                w[swe.part] = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
            }
        }
        return;
    }
    {
        uint8_t *const e = tab + PX_SW_EXP;
        const uint32_t n = swx_n();
        if (!swe.part) swx_set(e, (swx_at(e) + (dd > 0 ? 1u : n - 1u)) % n);
        else if (swe.part == 3u) e[1] ^= PX_E_DUAL;
        else {
            const int v = (int)e[swe.part + 1u] + (dd > 0 ? 1 : -1) * (fast ? 5 : 1);
            e[swe.part + 1u] = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
        }
        px_midi_dual_sync(cur_preset);
    }
}
#endif
/* v42: one unsaved edit survives a preset change by foot or from the list: stepping away keeps it, coming back to its slot
 * gives it back (still EDITED). An edit elsewhere takes its place; it is dropped if its slot was saved over meanwhile. */
static px_preset_t ui_kept;
static uint32_t ui_kept_slot = ~0u, ui_kept_sum;     /* (the sum of what the slot held when the edit was kept) */
#if PX_OWN_FX
static uint8_t ui_kept_sc;                           /* (beta 56: the scene it was made in: the sound is that scene's) */
#endif
static uint32_t ui_sum(const px_preset_t *p)
{
    const uint8_t *b = (const uint8_t *)p;
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < sizeof *p; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}
static void ui_goto(uint32_t n)
{
    if (ui_dirty()) {
        ui_kept = PRESET; ui_kept_slot = cur_preset; ui_kept_sum = ui_sum(&ui_ref);
#if PX_OWN_FX
        ui_kept_sc = px_sc.cur;
#endif
    }
    cur_preset = n;
    load_preset(n);
    if (ui_kept_slot == n) {
        if (ui_sum(&PRESET) == ui_kept_sum) {
            PRESET = ui_kept;
#if PX_OWN_FX
            if (px_sc.set >> ui_kept_sc & 1u) { px_sc.cur = ui_kept_sc; px_midi_dual_sync(n); }
#endif
        }
        ui_kept_slot = ~0u;
    }
}
static int ui_stepped;                 /* the last footswitch's step (+1, -1; 0: none): both footswitches take it back */
#if PX_OWN_FX
/* SYN PAD (the Bluetooth audio image's own effects, PX_OWN_FX): with a PAD on in the preset the left footswitch is the
 * pad's, not the previous preset: a press catches the chord being played (it never changes the preset), held 0.7 s it
 * fades the pad out; both footswitches still open the tuner, the pad let go (ui_action, ui_press, ui_buttons). The
 * includer gives the engine's two calls (openpocket.c: px_pad_press / px_pad_stop on g_eng) */
#ifndef PX_PAD_PRESS
#define PX_PAD_PRESS() ((void)0)
#endif
#ifndef PX_PAD_STOP
#define PX_PAD_STOP() ((void)0)
#endif
static int ui_pad_on(void) { return PRESET.on[PX_B_SYN] && PRESET.type[PX_B_SYN] % PX_SYN_COUNT == PX_SYN_PAD; }
#endif
static void ui_preset_step(int dd)
{
    int n = px_preset_count();
    ui_goto((uint32_t)(((int)cur_preset + n + dd) % n));
    ui_stepped = dd;
    if (UI_PAGE || ui_mode == M_LIST) { ui_mode = M_CHAIN; ui_item = 0; }   /* a footswitch on a block page goes back to PLAY, where the preset shows */
}
/* the FX button's blocks (the FX light follows them: px_lights.h) */
static const uint8_t UI_FXB[7] = {PX_B_DRIVE, PX_B_SFX, PX_B_SYN, PX_B_PITCH, PX_B_COMP, PX_B_GATE, PX_B_EQ};
static int ui_is_fx(uint32_t b) { for (int i = 0; i < 7; i++) if (UI_FXB[i] == b) return 1; return 0; }
static void ui_fx_cycle(void)          /* FX: the next of its blocks along the preset's chain, as the tiles read (v42), else the first */
{
    ui_order_fix();
    int from = ui_is_fx(ui_blk) ? ui_pos_of(ui_blk) + 1 : 0;
    for (int i = 0; i < PX_NBLK; i++) {
        uint32_t b = PRESET.order[(from + i) % PX_NBLK];
        if (ui_is_fx(b)) { ui_blk = b; break; }
    }
    ui_mode = M_BLOCK; ui_item = 0;
}

/* ===================================================== preset list ======== */
/* v42: HOME on PLAY: the knob browses the presets by name without loading them, PUSH loads the one in the middle, HOME goes
 * back. The playing preset's number is amber. */
#define LS_Y0  38u
#define LS_ROW 36u
static uint32_t ls_at, ls_shown = ~0u;
static void list_open(void)
{
    ui_mode = M_LIST; ls_at = cur_preset; ls_shown = ~0u;
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
    ft_box(8, 4, 232, "PRESETS", &FT_MD, BLK, UI_ACC, 0);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    ft_box(0, F_Y + 3u, 240, "KNOB: PRESET   PUSH: LOAD", &FT_SM, UI_DIM, UI_PANEL, 1);
    uc.screen = -1;
}
static UI_SMALL void list_draw(void)
{
    uint32_t key = ls_at | cur_preset << 8 | st_gen << 16;
    if (key == ls_shown) return;
    ls_shown = key;
    int n = px_preset_count();
    for (uint32_t r = 0; r < 5u; r++) {
        uint32_t k = (uint32_t)(((int)ls_at + n + (int)r - 2) % n), y = LS_Y0 + r * LS_ROW;
        int sel = r == 2u;
        uint16_t bg = sel ? C_CARD : UI_BG;
        px_preset_t q;
        char b[4];
        st_get(k, &q);
        b[0] = (char)('0' + (k + 1u) / 10u); b[1] = (char)('0' + (k + 1u) % 10u); b[2] = 0;
        ui_rbox(4, y, 232, LS_ROW - 2u, 5, bg, UI_BG);
        if (sel) lcd_rect(4, y + 10u, 3, 14, UI_ACC);
        ft_box(12, y + 5u, 40, b, &FT_MD, k == cur_preset ? UI_ACC : sel ? UI_TXT : UI_DIM, bg, 0);
        ft_box(52, y + 5u, 180, q.name, &FT_MD, sel ? WHT : UI_DIM, bg, 0);
    }
}
static void list_knob(int dd) { int n = px_preset_count(); ls_at = (uint32_t)(((int)ls_at + n + dd) % n); }
static void list_close(void) { ui_mode = M_CHAIN; ui_item = 0; uc.screen = -1; ui_invalidate(); }
static void list_load(void) { if (ls_at != cur_preset) ui_goto(ls_at); list_close(); }
#if PX_OWN_FX
/* ===================================================== the preset's MIDI table ======== */
/* test build 46: hold FX on a block page's MODEL row. This preset's own learned controls (KNOB picks one, hold FX clears it), then
 * the web editor's, which work in every preset (grey: the editor changes them). HOME or PUSH: back to the page */
#define LT_Y0 36u
#define LT_ROW 22u
#define LT_VIS 8u
static uint32_t lt_at, lt_shown = ~0u, lt_mode, lt_blk, lt_item;
static uint8_t lt_note;                                /* 1 cleared, 2 the editor's (not here) */
static uint32_t lt_note_t;
static uint32_t lt_rows(int *idx)                      /* the table's rows: this preset's entries, then the editor's (+ 100) */
{
    uint32_t n = 0, i, a;
    for (a = 0; a < 128u; a++)                         /* (by the controller's number) */
        for (i = 0; i < PXM_PL_N; i++) if (mid_pl[i].slot == cur_preset && mid_pl[i].src == a) idx[n++] = (int)i;
    for (i = 0; i < PXM_MAP_N; i++) if (mid_map[i].src < 128u && px_midi_known(mid_map[i].dst)) idx[n++] = 100 + (int)i;
    return n;
}
static void lt_target(char *t, uint32_t dst)           /* what one of the pedal's numbers drives, in words */
{
    px_cc_t c;
    px_cc_build();
    c = px_cc_tab[dst & 127u];
    switch (c.kind) {
    case PXM_TOGGLE: b_str(t, px_block_label(c.blk)); b_str(t, " ON/OFF"); return;
    case PXM_ON: b_str(t, px_block_label(c.blk)); b_str(t, " ON (PEDAL)"); return;
    case PXM_TYPE: b_str(t, px_block_label(c.blk)); b_str(t, " MODEL"); return;
    case PXM_PARAM: b_str(t, px_block_label(c.blk)); b_str(t, " "); b_str(t, px_param_name(c.blk, PRESET.type[c.blk], c.k)); return;
    case PXM_MASTER: b_str(t, "MASTER"); return;
    }
    if (dst - PXM_CC_SCENE0 < PX_SC_N) { b_str(t, "SCENE "); b_num(t, dst - PXM_CC_SCENE0 + 1u); return; }   /* (test build 49) */
    b_str(t, dst == PXM_CC_PAD ? "PAD CATCH" : dst == 116u ? "TAP TEMPO" : dst == 117u ? "EXP PEDAL" : dst == PXM_CC_NEXT ? "NEXT PRESET"
             : dst == PXM_CC_PREV ? "PREV PRESET" : "?");
}
static void lt_open(void)
{
    lt_mode = ui_mode; lt_blk = ui_blk; lt_item = ui_item;
    ui_mode = M_LEARN; lt_at = 0; lt_shown = ~0u; lt_note = 0;
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
    {
        char b[24] = "MIDI  PRESET ";
        b_num(b, cur_preset + 1u);
        ft_box(8, 4, 232, b, &FT_MD, BLK, UI_ACC, 0);
    }
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    uc.screen = -1;
}
static void lt_close(void) { ui_mode = lt_mode; ui_blk = lt_blk; ui_item = lt_item; uc.screen = -1; ui_invalidate(); }
static void lt_knob(int dd)
{
    int idx[PXM_PL_N + PXM_MAP_N];
    const uint32_t n = lt_rows(idx);
    if (n) lt_at = (uint32_t)(((int)lt_at + (int)n + dd) % (int)n);
}
static void lt_clear(uint32_t now)                     /* hold FX: the selected row's control forgotten (this preset's own) */
{
    int idx[PXM_PL_N + PXM_MAP_N];
    const uint32_t n = lt_rows(idx);
    lt_note_t = now;
    if (lt_at >= n) return;
    if (idx[lt_at] >= 100) { lt_note = 2; return; }
    memset(&mid_pl[idx[lt_at]], 0xFF, sizeof mid_pl[0]);
    learn_persist();
    lt_note = 1;
    if (lt_at && lt_at + 1u >= n) lt_at--;
}
static UI_SMALL void lt_draw(uint32_t now)
{
    int idx[PXM_PL_N + PXM_MAP_N];
    const uint32_t n = lt_rows(idx);
    if (lt_note && now - lt_note_t >= 2500u) lt_note = 0;
    if (lt_at >= n) lt_at = n ? n - 1u : 0u;
    uint32_t key = lt_at | n << 8 | (uint32_t)lt_note << 16;
    for (uint32_t r = 0; r < n; r++)
        key = key * 31u + (uint32_t)idx[r] * 7u + (idx[r] < 100 ? mid_pl[idx[r]].src + mid_pl[idx[r]].lo * 3u + mid_pl[idx[r]].hi * 5u +
                                                       mid_pl[idx[r]].mode * 11u : 0u);
    if (key == lt_shown) return;
    lt_shown = key;
    const uint32_t top = lt_at >= LT_VIS ? lt_at + 1u - LT_VIS : 0u;
    char rg[32]; rg[0] = 0;                            /* (test build 47: the selected one's two ends, as its page shows them) */
    for (uint32_t q = 0; q < LT_VIS; q++) {
        const uint32_t r = top + q, y = LT_Y0 + q * LT_ROW;
        if (r >= n) {
            ui_rbox(4, y, 232, LT_ROW - 2u, 5, UI_BG, UI_BG);
            if (!n && q == 2u) ft_box(0, y + 3u, 240, "NOTHING LEARNED", &FT_SM, UI_DIM, UI_BG, 1);
            if (!n && q == 3u) ft_box(0, y + 3u, 240, "ON A BLOCK PAGE: HOLD FX", &FT_SM, UI_DIM, UI_BG, 1);
            continue;
        }
        const int sel = r == lt_at, mine = idx[r] < 100;
        const uint32_t src = mine ? mid_pl[idx[r]].src : mid_map[idx[r] - 100].src, dst = mine ? mid_pl[idx[r]].dst : mid_map[idx[r] - 100].dst;
        const uint16_t bg = sel ? C_CARD : UI_BG;
        char a[12], t[28];
        a[0] = 0; ui_src(a, src);
        t[0] = 0;
        if (!mine) b_str(t, "ALL: ");
        lt_target(t, dst);
        if (mine && (mid_pl[idx[r]].mode & PXM_PL_DUAL)) b_str(t, " +VOL");   /* (test build 51: a two-job pedal) */
        if (PXM_IS_HOLD(mine ? mid_pl[idx[r]].mode : mid_map[idx[r] - 100].mode)) b_str(t, " HOLD");   /* (beta 55: held) */
        if (sel && mine && PXM_PL_MODE(mid_pl[idx[r]].mode) == PXM_MAP_VALUE && (mid_pl[idx[r]].lo != 0u || mid_pl[idx[r]].hi != 100u) &&
            px_cc_tab[dst & 127u].kind == PXM_PARAM) {
            const px_cc_t c = px_cc_tab[dst & 127u];
            char v[12];
            b_str(rg, "RANGE ");
            for (int e = 0; e < 2; e++) {
                const int x = e ? mid_pl[idx[r]].hi : mid_pl[idx[r]].lo;
                v[0] = 0;
                if (!px_param_text(c.blk, PRESET.type[c.blk], c.k, x, v)) b_num(v, (uint32_t)x);
                b_str(rg, v);
                if (!e) b_str(rg, " TO ");
            }
        }
        ui_rbox(4, y, 232, LT_ROW - 2u, 5, bg, UI_BG);
        if (sel) lcd_rect(4, y + 4u, 3, 12, UI_ACC);
        ft_box(12, y + 3u, 60, a, &FT_SM, mine ? UI_ACC : UI_DIM, bg, 0);
        ft_box(72, y + 3u, 160, t, &FT_SM, mine ? (sel ? WHT : UI_TXT) : UI_DIM, bg, 0);
    }
    ft_box(0, F_Y + 3u, 240, lt_note == 1u ? "CLEARED" : lt_note == 2u ? "ALL PRESETS: IN THE EDITOR" : rg[0] ? rg : "HOLD FX: CLEAR   HOME: BACK",
           &FT_SM, lt_note == 1u || (!lt_note && rg[0]) ? UI_ACC : UI_DIM, UI_PANEL, 1);
}
#endif

/* ===================================================== tuner ======== */
/* v42: the tuner only; the readings for a photo are on the diagnostics page, HOME held on past the tuner */
static const char *NOTE_N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static int tn_last_note = -2, tn_last_x = -1, tn_last_c = 1000, tn_last_dir = 2;
#define TN_BAR_Y 172u
static void tuner_open(void)
{
    ui_mode = M_TUNER;
    a_tmute = 1;                                              /* v36: silent while tuning */
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 30, GRN);
    ft_box(8, 4, 140, "TUNER", &FT_MD, BLK, GRN, 0);
    ft_box(148, 8, 88, "A = 440", &FT_SM, BLK, GRN, 2);
    ui_rbox(18, TN_BAR_Y - 2u, 204, 14, 5, C_BAR, UI_BG);
    lcd_rect(110, TN_BAR_Y - 2u, 20, 14, ui_dark(GRN));
    lcd_rect(119, TN_BAR_Y - 10u, 2, 30, UI_TXT);
    ft_box(10, TN_BAR_Y + 18u, 40, "-50", &FT_SM, UI_DIM, UI_BG, 1);
    ft_box(100, TN_BAR_Y + 18u, 40, "0", &FT_SM, UI_DIM, UI_BG, 1);
    ft_box(190, TN_BAR_Y + 18u, 40, "+50", &FT_SM, UI_DIM, UI_BG, 1);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    ft_box(0, F_Y + 3u, 240, "ANY SWITCH: EXIT  HOLD HOME: DIAG", &FT_SM, UI_DIM, UI_PANEL, 1);
    tn_last_note = -2; tn_last_x = -1; tn_last_c = 1000; tn_last_dir = 2;
}
static void tuner_close(void) { a_tmute = 0; ui_mode = M_CHAIN; lcd_rect(0, 0, 240, 240, UI_BG); uc.screen = -1; ui_invalidate(); }
static void tuner_draw(float hz)       /* hz <= 0: no note */
{
    int note = -1, c = 0; float cents = 0.0f;
    if (hz > 20.0f) {
        float st = 12.0f * logf(hz / 440.0f) * 1.44269504f;   /* semitones from A4 = 440 Hz */
        int r = (int)(st + (st >= 0 ? 0.5f : -0.5f));
        cents = (st - (float)r) * 100.0f;
        note = ((r % 12) + 12 + 9) % 12;                      /* A = 9 */
        c = (int)(cents + (cents >= 0 ? 0.5f : -0.5f));
    }
    int ok = (note >= 0 && c > -5 && c < 5);
    if (note != tn_last_note || (note >= 0 && (ok != (tn_last_c > -5 && tn_last_c < 5)))) {
        ft_box(56, 60, 128, note < 0 ? "-" : NOTE_N[note], &FT_LG, note < 0 ? UI_DIM : (ok ? GRN : UI_TXT), UI_BG, 1);
        tn_last_note = note;
    }
    int dir = note < 0 || ok ? 0 : c < 0 ? -1 : 1;           /* which way to turn: an arrow toward in tune, on the side the note is */
    if (dir != tn_last_dir) {
        ft_box(10, 76, 46, dir < 0 ? ">>" : "", &FT_MD, UI_ACC, UI_BG, 1);
        ft_box(184, 76, 46, dir > 0 ? "<<" : "", &FT_MD, UI_ACC, UI_BG, 1);
        tn_last_dir = dir;
    }
    if (c != tn_last_c || note < 0) {
        char b[8] = "";
        if (note >= 0) { int a = c < 0 ? -c : c; b[0] = (char)(c < 0 ? '-' : '+'); num3(b + 1, (uint32_t)a); }
        int i = 0; while (b[i]) i++;
        if (note >= 0) { b[i++] = ' '; b[i++] = 'c'; b[i++] = 't'; b[i] = 0; }
        ft_box(60, 128, 120, b, &FT_MD, ok ? GRN : UI_TXT, UI_BG, 1);
        tn_last_c = note < 0 ? 1000 : c;
    }
    int x = -1;
    if (note >= 0) { x = 120 + c * 2; if (x < 22) x = 22; if (x > 216) x = 216; }
    if (x != tn_last_x) {                                     /* needle: erase the old one, draw the new one */
        if (tn_last_x >= 0) {
            uint16_t under = (tn_last_x >= 108 && tn_last_x <= 132) ? ui_dark(GRN) : C_BAR;
            lcd_rect((uint32_t)tn_last_x - 3u, TN_BAR_Y - 2u, 7, 14, under);
            if (tn_last_x >= 107 && tn_last_x <= 133) { lcd_rect(110, TN_BAR_Y - 2u, 20, 14, ui_dark(GRN)); }
            lcd_rect(119, TN_BAR_Y - 10u, 2, 30, UI_TXT);
        }
        if (x >= 0) lcd_rect((uint32_t)x - 3u, TN_BAR_Y - 2u, 7, 14, (x >= 110 && x <= 130) ? GRN : UI_ACC);
        tn_last_x = x;
    }
}

/* ===================================================== diagnostics ======== */
/* v42 (on the tuner page before): what a bug report needs a photo of, as pictures with every figure written beside them.
 * HOME held on past the tuner; the knob turns the page (1: the DSP, 2: input and power); any control leaves. The sound
 * plays. Colours: green, amber above UI_LOAD_HIGH, red when a block ran late or the effects are bypassed. */
#define DG_X   8u
#define DG_W   228u
#define DG_BLK 4                       /* the blocks shown in "CPU PER BLOCK": the costliest, the first one highlighted */
static uint32_t dg_page, dg_hash[4], dg_clip_seen, dg_clip_hold;
static uint16_t dg_col(uint32_t pct, int bad) { return bad ? RED : pct > UI_LOAD_HIGH ? UI_ACC : GRN; }
static uint32_t dg_w(uint32_t v, uint32_t full, uint32_t w) { return v >= full ? w : v * w / full; }
/* a bar of w px for v of full, and a white tick at tick (0: none) with 2 px above and below it */
static void dg_bar(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t v, uint32_t full, uint16_t col, uint32_t tick)
{
    uint32_t f = dg_w(v, full, w);
    lcd_rect(x, y - 2u, w, 2, UI_BG); lcd_rect(x, y + h, w, 2, UI_BG);
    if (f) lcd_rect(x, y, f, h, col);
    if (f < w) lcd_rect(x + f, y, w - f, h, C_BAR);
    if (tick) { uint32_t t = dg_w(tick, full, w); lcd_rect(x + (t ? t - 1u : 0u), y - 2u, 2, h + 4u, WHT); }
}
static void dg_chip(uint32_t x, uint32_t y, uint32_t w, const char *s, uint16_t col)   /* a counter: its text on a dark chip */
{
    ui_rbox(x, y, w, 18, 4, C_CARD, UI_BG);
    ft_box(x + 3u, y + 2u, w - 6u, s, &FT_SM, col, C_CARD, 1);
}
static int dg_top(uint8_t *idx, int n)  /* the costliest blocks (a_pf; PX_NBLK = the NAM network), most first: how many */
{
    uint8_t used[PX_NBLK + 1] = {0};
    int c = 0;
    for (; c < n; c++) {
        int best = -1;
        for (int k = 0; k <= PX_NBLK; k++) if (!used[k] && a_pf[k] && (best < 0 || a_pf[k] > a_pf[best])) best = k;
        if (best < 0) break;
        used[best] = 1; idx[c] = (uint8_t)best;
    }
    return c;
}
static void dg_pct(char *b, const char *label, uint32_t v) { b[0] = 0; b_str(b, label); b_num(b, v > 999u ? 999u : v); b_str(b, "%"); }
static int dg_changed(int k, uint32_t h) { if (h == dg_hash[k]) return 0; dg_hash[k] = h; return 1; }
static uint32_t dg_mix(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static UI_SMALL void diag_dsp(void)    /* page 1: the load against the guard, each core, the counters, the CPU per block */
{
    static const char *const CORES[3] = {"C0", "C1", "2C"};
    uint32_t late = (uint32_t)bat_raw[2], clip = (uint32_t)bat_raw[3], pk = (uint32_t)bat_raw[4];
    int bad = ui_dg.late || ui_dg.bypass;
    uint16_t c = dg_col(ui_dg.load, bad);
    char b[32];
    uint32_t h = 2166136261u;
    h = dg_mix(h, ui_dg.load); h = dg_mix(h, ui_dg.peak); h = dg_mix(h, ui_dg.cores); h = dg_mix(h, ui_dg.guard); h = dg_mix(h, (uint32_t)bad);
    if (dg_changed(0, h)) {
        dg_pct(b, "DSP ", ui_dg.load);
        ft_box(DG_X, 34, 120, b, &FT_MD, c, UI_BG, 0);
        dg_pct(b, "PEAK ", ui_dg.peak);
        ft_box(128, 38, 104, b, &FT_SM, UI_TXT, UI_BG, 2);
        dg_bar(10, 60, 220, 6, ui_dg.load, 100, c, ui_dg.guard);
        b[0] = 0; b_str(b, "CORES "); b_str(b, CORES[ui_dg.cores < 3u ? ui_dg.cores : 0u]);
        ft_box(DG_X, 70, 80, b, &FT_SM, UI_TXT, UI_BG, 0);
        dg_pct(b, "GUARD ", ui_dg.guard);
        ft_box(152, 70, 80, b, &FT_SM, UI_DIM, UI_BG, 2);
    }
    h = 2166136261u;
    for (int k = 0; k < 2; k++) h = dg_mix(h, ui_dg.cl[k]);
    h = dg_mix(h, ui_dg.split); h = dg_mix(h, ui_dg.guard);
    if (dg_changed(1, h)) {
        for (uint32_t k = 0; k < 2u; k++) {                  /* each core (with the layer split; else "--") */
            uint32_t y = 88u + k * 16u;
            b[0] = 0; b_str(b, k ? "CPU1 " : "CPU0 ");
            if (ui_dg.split) { b_num(b, ui_dg.cl[k]); b_str(b, "%"); } else b_str(b, "--");
            ft_box(DG_X, y, 78, b, &FT_SM, ui_dg.split ? UI_TXT : UI_DIM, UI_BG, 0);
            dg_bar(88, y + 5u, 144, 6, ui_dg.split ? ui_dg.cl[k] : 0u, 100, dg_col(ui_dg.cl[k], 0), ui_dg.guard);
        }
    }
    h = dg_mix(dg_mix(dg_mix(dg_mix(2166136261u, late), clip), pk), ui_dg.bypass);
    if (dg_changed(2, h)) {                                /* the counters since boot, red (or amber) once not zero */
        dg_pct(b, "PK ", pk);                              /* (the highest block load since boot) */
        ft_box(88, 70, 64, b, &FT_SM, dg_col(pk, pk >= 100u), UI_BG, 1);
        b[0] = 0; b_str(b, "LATE "); b_num(b, late > 9999u ? 9999u : late); dg_chip(2, 122, 76, b, late ? RED : GRN);
        b[0] = 0; b_str(b, "CLIP "); b_num(b, clip > 9999u ? 9999u : clip); dg_chip(79, 122, 76, b, clip ? UI_ACC : GRN);
        dg_chip(156, 122, 82, ui_dg.bypass ? "BYPASS ON" : "BYPASS OFF", ui_dg.bypass ? RED : GRN);
    }
    uint8_t top[DG_BLK];
    int n = dg_top(top, DG_BLK);
    h = dg_mix(2166136261u, a_wcut);
    for (int i = 0; i < n; i++) h = dg_mix(dg_mix(h, top[i]), a_pf[top[i]]);
    if (dg_changed(3, dg_mix(h, (uint32_t)n))) {
        ft_box(DG_X, 143, 140, "CPU PER BLOCK %", &FT_SM, UI_DIM, UI_BG, 0);
        b[0] = 0;
        if (a_wcut) { b_str(b, "CUT "); b_num(b, a_wcut > 9999u ? 9999u : a_wcut); }   /* v39: wet blocks cut short */
        ft_box(148, 143, 84, b, &FT_SM, RED, UI_BG, 2);
        for (int i = 0; i < DG_BLK; i++) {                   /* sorted, the heaviest in amber */
            uint32_t y = 160u + (uint32_t)i * 15u;
            if (i >= n) { lcd_rect(0, y, 240, 15, UI_BG); continue; }
            const char *l = top[i] == PX_NBLK ? "NAM" : px_block_label(top[i]);
            ft_box(DG_X, y, 42, l, &FT_SM, i ? UI_TXT : WHT, UI_BG, 0);
            dg_bar(52, y + 5u, 148, 5, a_pf[top[i]], 100, i ? UI_DIM : UI_ACC, 0);
            b[0] = 0; b_num(b, a_pf[top[i]]);
            ft_box(202, y, 34, b, &FT_SM, i ? UI_TXT : UI_ACC, UI_BG, 2);
        }
    }
}
#define DG_DB_MIN 90                    /* the input meters: -90 dB to full scale; the last 3 dB are the clip zone */
static int r_str(char *b, int32_t v) { if (v < 0) { b[0] = '-'; b[1] = '-'; return 2; } char t[8]; t[0] = 0; b_num(t, (uint32_t)v); int i = 0; while (t[i]) { b[i] = t[i]; i++; } return i; }
static UI_SMALL void diag_power(void)  /* page 2: the input levels, the output's soft clip, the battery, the raw readings */
{
    char b[40];
    int lv[2] = {a_level_db(0), a_level_db(1)};
    uint32_t clip = (uint32_t)bat_raw[3];
    if (clip != dg_clip_seen) { dg_clip_seen = clip; dg_clip_hold = 20u; }   /* lit for 20 draws (2 s) after a clip */
    else if (dg_clip_hold) dg_clip_hold--;
    uint32_t h = dg_mix(dg_mix(2166136261u, (uint32_t)lv[0]), (uint32_t)lv[1]);
    if (dg_changed(0, h)) {
        for (int ch = 0; ch < 2; ch++) {                     /* "L -62 DB" and a meter: green, amber above -18, red above -6 */
            uint32_t y = 54u + (uint32_t)ch * 18u;
            int v = lv[ch] < -DG_DB_MIN ? -DG_DB_MIN : lv[ch] > 0 ? 0 : lv[ch];
            b[0] = 0; b_str(b, ch ? "R " : "L ");
            if (lv[ch] <= -199) b_str(b, "---"); else { if (lv[ch] < 0) b_str(b, "-"); b_num(b, (uint32_t)(lv[ch] < 0 ? -lv[ch] : lv[ch])); }
            b_str(b, " DB");
            ft_box(DG_X, y, 74, b, &FT_SM, UI_TXT, UI_BG, 0);
            uint32_t w = 150u, zone = w * 3u / DG_DB_MIN, f = dg_w((uint32_t)(v + DG_DB_MIN), DG_DB_MIN, w);
            lcd_rect(82, y + 2u, w, 2, UI_BG); lcd_rect(82, y + 12u, w, 2, UI_BG);
            if (f) lcd_rect(82, y + 4u, f, 8, v > -6 ? RED : v > -18 ? UI_ACC : GRN);
            if (f < w - zone) lcd_rect(82 + f, y + 4u, w - zone - f, 8, C_BAR);
            if (f < w) { uint32_t s = f > w - zone ? f : w - zone; lcd_rect(82 + s, y + 4u, w - s, 8, ui_dark(RED)); }   /* the clip zone */
        }
    }
    h = dg_mix(dg_mix(2166136261u, clip), dg_clip_hold ? 1u : 0u);
    if (dg_changed(1, h)) {                                  /* the output: a marker lit while it reaches the soft clipper */
        lcd_rect(DG_X, 112, 14, 14, dg_clip_hold ? RED : C_BAR);
        b[0] = 0; b_str(b, "SOFT CLIP: "); b_num(b, clip); b_str(b, " BLOCKS");
        ft_box(28, 111, 204, b, &FT_SM, dg_clip_hold ? RED : UI_TXT, UI_BG, 0);
    }
    int usb = bat_usb_mv > 4300, pct = bat_pct >= 0 ? bat_pct : bat_mv ? bat_percent(bat_mv) : -1;
    h = dg_mix(dg_mix(dg_mix(2166136261u, (uint32_t)bat_mv), (uint32_t)usb), (uint32_t)pct);
    if (dg_changed(2, h)) {                                  /* the battery: a cell, its volts, its percent (or USB) */
        uint16_t c = usb ? GRN : pct <= 15 ? RED : pct <= 30 ? UI_ACC : GRN;
        uint32_t f = pct < 0 ? 0u : (uint32_t)pct * 40u / 100u;
        lcd_rect(DG_X, 156, 46, 22, UI_TXT); lcd_rect(DG_X + 2u, 158, 42, 18, UI_BG); lcd_rect(DG_X + 46u, 162, 3, 10, UI_TXT);
        if (f) lcd_rect(DG_X + 3u, 159, f, 16, c);
        if (f < 40u) lcd_rect(DG_X + 3u + f, 159, 40u - f, 16, UI_BG);
        b[0] = 0;
        if (bat_mv) { b_num(b, (uint32_t)bat_mv / 1000u); b_str(b, "."); b_num(b, (uint32_t)bat_mv / 100u % 10u); b_num(b, (uint32_t)bat_mv / 10u % 10u); b_str(b, " V"); }
        else b_str(b, "-- V");
        ft_box(62, 156, 96, b, &FT_MD, UI_TXT, UI_BG, 0);
        b[0] = 0;
        if (usb) b_str(b, "USB"); else if (pct >= 0) { b_num(b, (uint32_t)pct); b_str(b, "%"); } else b_str(b, "--");
        ft_box(158, 160, 74, b, &FT_SM, c, UI_BG, 2);
    }
    h = dg_mix(dg_mix(2166136261u, (uint32_t)bat_raw[0]), (uint32_t)bat_raw[1]);
    if (dg_changed(3, h)) {                                  /* the battery's raw reading (PC9) and the status bit beside it */
        int i = 0; b[0] = 0; b_str(b, "RAW  C9 "); while (b[i]) i++;
        i += r_str(b + i, bat_raw[0]); b[i] = 0; b_str(b, "  CH "); while (b[i]) i++; i += r_str(b + i, bat_raw[1]); b[i] = 0;
        ft_box(DG_X, 190, DG_W, b, &FT_SM, UI_DIM, UI_BG, 0);
    }
}
static UI_SMALL void diag_frame(void)  /* the page's fixed parts */
{
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 30, UI_DIM);
    ft_box(8, 4, 150, "DIAGNOSTICS", &FT_MD, BLK, UI_DIM, 0);
    {
        char b[16]; b[0] = 0;
        b_str(b, dg_page ? "2/2" : "1/2");
#ifdef OP_VERSION
        b_str(b, "  " OP_VERSION);
#endif
        ft_box(158, 8, 78, b, &FT_SM, BLK, UI_DIM, 2);
    }
    if (dg_page) {
        ft_box(DG_X, 36, DG_W, "INPUT (DB BELOW FULL SCALE)", &FT_SM, UI_DIM, UI_BG, 0);
        ft_box(DG_X, 94, DG_W, "OUTPUT", &FT_SM, UI_DIM, UI_BG, 0);
        ft_box(DG_X, 138, DG_W, "BATTERY", &FT_SM, UI_DIM, UI_BG, 0);
    }
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    ft_box(0, F_Y + 3u, 240, dg_page ? "KNOB: PAGE 1   PHOTO BOTH PAGES" : "KNOB: PAGE 2   PHOTO BOTH PAGES", &FT_SM, UI_DIM, UI_PANEL, 1);
    for (int k = 0; k < 4; k++) dg_hash[k] = ~0u;
}
static void diag_open(void)
{
    ui_mode = M_DIAG;
    a_tmute = 0;                                              /* (the sound plays: the figures are of it) */
    dg_page = 0;
    dg_clip_seen = (uint32_t)bat_raw[3]; dg_clip_hold = 0;   /* (the marker lights for a clip from now on) */
    diag_frame();
}
static void diag_turn(void) { dg_page ^= 1u; diag_frame(); }
static void diag_close(void) { ui_mode = M_CHAIN; ui_item = 0; lcd_rect(0, 0, 240, 240, UI_BG); uc.screen = -1; ui_invalidate(); }
static void diag_draw(void) { if (dg_page) diag_power(); else diag_dsp(); }

/* ===================================================== controls ======== */
/* What each control does on each page, in one place: the main loop (openpocket.c) and the simulator (tests/edsim.c) give
 * ui_buttons the debounced buttons and ui_turn the knob; the simulator's named gestures call ui_action. */
enum { UB_FSUP, UB_FSDN, UB_PUSH, UB_HOME, UB_FX, UB_MOD, UB_AMP, UB_CAB, UB_DLY, UB_REV, UB_N };   /* a button: bit 1 << UB_x */
enum { UA_SAVE = UB_N, UA_MOVE, UA_TUNER, UA_MIDI, UA_FEET, UA_VIEW };   /* the gestures (a button's plain press is its UB_x;
                                                                        * UA_VIEW, test build 49: CAB held) */
#define UI_HOLD_PUSH 800u              /* hold PUSH: SAVE */
#define UI_HOLD_HOME 700u              /* hold HOME: the tuner; held on as long again: the diagnostics */
#define UI_HOLD_FX   800u              /* hold FX: MIDI */
#define UI_CLICK2    350u              /* PUSH again within this, after a click opened a block from PLAY: MOVE that block */
#define UI_FEET      150u              /* the other footswitch within this: both, the tuner */
#if PX_OWN_FX
#define UI_HOLD_PAD  700u              /* hold the left footswitch, a SYN PAD on: the pad fades */
#endif
static struct {
    uint32_t held, t[UB_N], clk_t, fs_t, now;  /* (now: the last pass's time, for a gesture's learn) */
    uint8_t fired[UB_N], clk, clk_blk;
    int8_t fs, fs_dir;                 /* the last footswitch pressed (-1: none) and the step it made */
#if PX_OWN_FX
    uint8_t fs_pad;                    /* it caught a PAD's chord (ui_action): held on, it fades the pad; the other one: the tuner */
    uint8_t fs_sc;                     /* (test build 49: 1 + the scene it left, in SCENES' view: the other one takes it back) */
    uint8_t fs_tog, feet, sc_back;     /* (beta 54: it switched its STOMP blocks, fs_on as they were; both down, the mode or the
                                        * tuner to come; the scene a footswitch's scene goes back to) */
    uint8_t fs_bst;                    /* (beta 56: it is the boost's switch and switched the boost; beta 62: its job BOOST did) */
    uint8_t fs_tb, fs_tt;              /* (beta 56: the block whose model it turned, 0xFF none, and its model before) */
    uint8_t fs_pb, fs_pk, fs_pv;       /* (beta 62: the block whose setting it set, 0xFF none, the setting, its value before) */
    uint8_t fs_any;                    /* (beta 62: it went to its mode's job, even one that did nothing: both take the mode) */
    uint16_t fs_on;
#endif
} ug = {.fs = -1};
#if PX_OWN_FX
/* ettorebox beta 56: switch i's job in the scene playing (px_midi.h px_sr.sw): FOOT L and FOOT R in SWITCHES' view (ui_stomp),
 * the Chocolate's A-D at a tap (px_midi_io.h). A block on or off; a block's two models in turn; a scene; a tap of the tempo; the
 * next or the previous preset. Beta 62: the scene's own or the base's (px_midi.h px_sw_at); the boost on or off; a setting at its
 * ON value, or at its OFF one when it is there (a setting the block's model lacks: nothing) */
static void ui_sw_do(uint32_t i, uint32_t ms)
{
    if (i >= PX_SW_N) return;
    const uint8_t *const s = px_sw_at(px_sc.cur, i);
    const uint32_t b = s[0] & 15u, j = px_sw_job_of(s);
    switch (j) {
    case PX_J_ON: PRESET.on[b] = (uint8_t)!PRESET.on[b]; break;
    case PX_J_AB: PRESET.type[b] = PRESET.type[b] == s[1] ? s[2] : s[1]; break;
    case PX_J_SCENE: ui_scene_recall(s[1] & 3u); sc_sel = px_sc.cur; break;
    case PX_J_TAP: px_midi_tap(ms); break;
    case PX_J_NEXT: ui_preset_step(1); break;
    case PX_J_PREV: ui_preset_step(-1); break;
    case PX_J_BOOST: px_boost ^= 1u; break;
    default:                                           /* (beta 59: HOLD acts at the press and the release, ui_sw_hold) */
        if (j >= PX_J_PARAM && j - PX_J_PARAM < (uint32_t)px_nparams((int)b, PRESET.type[b]))
            PRESET.p[b][j - PX_J_PARAM] = PRESET.p[b][j - PX_J_PARAM] != s[1] ? s[1] : s[2];
        break;
    }
}
/* ettorebox beta 59: HOLD, switch i down (d 1): its block flipped (on if it was off), what it was kept; let go (d 0): the block
 * as it was. FOOT L and FOOT R in SWITCHES' view (ui_stomp, ui_buttons), the Chocolate's A-D at once (px_midi_io.h) */
static uint8_t ui_hold_b[PX_SW_N], ui_hold_was[PX_SW_N];   /* (its block; 1 + its state before, 0 none) */
static void ui_sw_hold(uint32_t i, int d)
{
    if (i >= PX_SW_N) return;
    if (d) {
        const uint32_t b = px_sw_at(px_sc.cur, i)[0] & 15u;   /* (beta 62: the scene's own or the base's) */
        if (b >= PX_NBLK) return;
        ui_hold_b[i] = (uint8_t)b; ui_hold_was[i] = (uint8_t)(1u + (PRESET.on[b] != 0));
        PRESET.on[b] = (uint8_t)!PRESET.on[b];
    } else if (ui_hold_was[i]) {
        PRESET.on[ui_hold_b[i]] = (uint8_t)(ui_hold_was[i] - 1u);
        ui_hold_was[i] = 0;
    }
}
/* ettorebox beta 63: a Chocolate button pressed twice, the previous or the next preset (SETTINGS' DOUBLE TAP PREV and NEXT;
 * px_midi_io.h, px_midi.h px_twice_press). Each button's job is done at its press, as always; what it is about to change is kept
 * first (ui_choc_keep), and the second press takes it back (ui_choc_back) before the preset steps: the blocks, the scene, a
 * model, a setting, the boost (a preset step and a HOLD too, though their buttons never double tap: their release then does
 * nothing). The footswitches' way (ui_press) */
static struct { uint16_t on; int8_t step; uint8_t i, sc, tb, tt, pb, pk, pv, bst; } ucp;
static void ui_choc_keep(uint32_t i)
{
    const uint8_t *const s = px_sw_at(px_sc.cur, i);
    const uint32_t j = px_sw_job(px_sc.cur, i), b = s[0] & 15u, k = j >= PX_J_PARAM ? j - PX_J_PARAM : 0u;
    ucp.i = (uint8_t)i; ucp.on = (uint16_t)sc_now(); ucp.sc = (uint8_t)px_sc.cur;
    ucp.step = (int8_t)(j == PX_J_NEXT ? 1 : j == PX_J_PREV ? -1 : 0);
    ucp.tb = (uint8_t)(j == PX_J_AB ? b : 0xFFu); ucp.tt = j == PX_J_AB ? PRESET.type[b] : 0u;
    ucp.pb = (uint8_t)(j >= PX_J_PARAM ? b : 0xFFu); ucp.pk = (uint8_t)k; ucp.pv = j >= PX_J_PARAM ? PRESET.p[b][k] : 0u;
    ucp.bst = (uint8_t)(j == PX_J_BOOST);
}
static void ui_choc_back(void)
{
    if (ucp.i < PX_SW_N) ui_hold_was[ucp.i] = 0;       /* (a HOLD: its release, after the pair, leaves the next preset alone) */
    if (ucp.step) { ui_preset_step(-ucp.step); return; }   /* (its preset step back: the preset as it was) */
    if (ucp.sc != px_sc.cur) { ui_scene_recall(ucp.sc); sc_sel = px_sc.cur; }
    for (int k = 0; k < PX_NBLK; k++) PRESET.on[k] = (uint8_t)(ucp.on >> k & 1u);
    if (ucp.tb < PX_NBLK) PRESET.type[ucp.tb] = ucp.tt;
    if (ucp.pb < PX_NBLK) PRESET.p[ucp.pb][ucp.pk & 7u] = ucp.pv;
    if (ucp.bst) px_boost ^= 1u;
}
/* ettorebox beta 54: STOMP, the footswitches in SWITCHES' view; beta 56: each does its job in the scene playing (i: FOOT L 0, FOOT
 * R 1). Beta 62: its own or the base's; none does nothing (never the presets: those are PRESETS'). What it did is kept, for both
 * footswitches to take it back */
static void ui_stomp(uint32_t i)
{
    const uint8_t *const s = px_sw_at(px_sc.cur, i);
    const uint32_t j = px_sw_job(px_sc.cur, i), b = s[0] & 15u, k = j >= PX_J_PARAM ? j - PX_J_PARAM : 0u;
    if (j == PX_J_NONE) return;
    ug.fs_on = (uint16_t)sc_now(); ug.fs_sc = (uint8_t)(1u + px_sc.cur);   /* (both footswitches take it all back) */
    ug.fs_tb = (uint8_t)(j == PX_J_AB ? b : 0xFFu); ug.fs_tt = j == PX_J_AB ? PRESET.type[b] : 0u;
    ug.fs_pb = (uint8_t)(j >= PX_J_PARAM ? b : 0xFFu); ug.fs_pk = (uint8_t)k; ug.fs_pv = j >= PX_J_PARAM ? PRESET.p[b][k] : 0u;
    ug.fs_bst = (uint8_t)(j == PX_J_BOOST);
    if (j == PX_J_HOLD) ui_sw_hold(i, 1);              /* (beta 59: HOLD, let go in ui_buttons) */
    else ui_sw_do(i, PXM_MS());                        /* (a tap of the tempo on MIDI's clock, px_midi.h PXM_MS) */
    ug.fs_tog = (uint8_t)(j != PX_J_NEXT && j != PX_J_PREV);   /* (a preset step is taken back as the footswitches' own) */
}
/* beta 54: both footswitches let go within 0.7 s (ui_buttons): their next mode, which is PLAY's next view, the three in turn in
 * every preset (the user's choice): CHAIN (the presets), SWITCHES (STOMP), SCENES. The footer says which; one this preset has
 * nothing for (no footswitch job, no scene yet) says (EMPTY) in amber (beta 62: there the footswitches do nothing; the presets
 * are PRESETS'). Held 0.7 s: the tuner */
static void ui_feet_mode(void)
{
    const uint32_t v = (px_live + 1u) % 3u;
    ul.note = UL_FEET; ul.note_t = ug.now;
    ul.cc = (uint8_t)(v | ((v == 1u ? !ui_fs_any() : v == 2u && !px_sc.set) ? 4u : 0u));
    px_live = (uint8_t)v; lv_peek = 0; sc_sel = px_sc.cur;
    ui_home();
}
/* ettorebox beta 56: path B's page (PUSH on the split or the merge): path A's and path B's levels at the merge, and REMOVE.
 * KNOB sets the row's value, PUSH goes to the next row (on REMOVE: the section gone), HOME back to PLAY */
static struct { uint8_t row; } pth;
static uint32_t pth_shown;
static void path_open(void)
{
    ui_mode = M_PATH; pth.row = 0; pth_shown = ~0u;
    lcd_rect(0, 0, 240, 240, UI_BG);
    lcd_rect(0, 0, 240, 4, UI_ACC); lcd_rect(0, 27, 240, 3, UI_ACC); lcd_rect(0, 4, 8, 23, UI_ACC);
    ft_box(8, 4, 232, "PATH B", &FT_MD, BLK, UI_ACC, 0);
    lcd_rect(0, F_Y, 240, 240u - F_Y, UI_PANEL);
    ft_box(0, F_Y + 3u, 240, "KNOB: SET   PUSH: NEXT   HOME: OK", &FT_SM, UI_DIM, UI_PANEL, 1);
}
static void path_close(void)
{
    ui_mode = M_CHAIN; ui_item = 0;
    lcd_rect(0, 0, 240, 240, UI_BG);
    uc.screen = -1;
    ui_invalidate();
}
static UI_SMALL void path_draw(void)
{
    static const char *const NM[3] = {"PATH A LEVEL", "PATH B LEVEL", "REMOVE PATH B"};
    const uint32_t h = pth.row | px_path_lvl(0) << 4 | px_path_lvl(1) << 12;
    if (h == pth_shown) return;
    pth_shown = h;
    for (uint32_t r = 0; r < 3u; r++) {
        const uint32_t y = 40u + r * 34u, sel = r == pth.row;
        const uint16_t bg = sel ? C_CARD : UI_BG;
        char t[16] = "";
        if (r < 2u) ui_lvl_text(t, px_path_lvl(r)); else b_str(t, sel ? "PUSH" : "");
        lcd_rect(0, y, 240, 30, bg);
        ft_box(8, y + 7u, 130, NM[r], &FT_SM, sel ? UI_TXT : UI_DIM, bg, 0);
        ft_box(140, y + 3u, 92, t, &FT_MD, sel ? UI_ACC : UI_TXT, bg, 2);
    }
    ft_box(0, 150, 240, "MOVE A DOT: PUSH IT TWICE", &FT_SM, UI_DIM, UI_BG, 1);   /* (how path B is made, on PLAY) */
    ft_box(0, 168, 240, "A BLOCK TO B: MOVE, LEFT FOOTSW", &FT_SM, UI_DIM, UI_BG, 1);
}
static void path_knob(int dd)
{
    if (pth.row >= 2u || !px_path_on()) return;
    const int v = (int)px_path_lvl(pth.row) + (dd > 0 ? 1 : -1);
    px_sr.path[4u + pth.row] = (uint8_t)(v < 0 ? 0 : v > (int)PX_PL_MAX ? (int)PX_PL_MAX : v);
}
static void path_action(int a)
{
    if (a == UB_HOME) { path_close(); return; }
    if (a != UB_PUSH) return;
    if (pth.row == 2u) { px_path_clear(); ui_pt = 0; path_close(); return; }
    pth.row++;
}
static void swe_action(int a)                          /* (ettorebox beta 56: the SWITCHES page) */
{
    if (a == UB_HOME) { if (swe.open && !swe.direct) { swe.open = 0; swe.part = 0; } else swe_close(); return; }   /* (what was set
                                                        * stays, a scene's for this scene) */
    if (a != UB_PUSH) return;
    if (!swe.open) { swe.open = 1; swe.part = 0; return; }
    if (swe.part < swe_parts()) { swe.part++; return; }
    if (!swe.base && swe.all) swe_all();               /* (beta 62: FOR THIS PRESET: the same in its four scenes) */
    if (swe.direct) swe_close();                       /* (beta 62: from a tile: back to PLAY) */
    else { swe.open = 0; swe.part = 0; }
}
static void ig_action(int a)                           /* (test build 53: the input check's page: HOME and PUSH) */
{
    if (a == UB_HOME) { ig_close(); return; }
    if (a != UB_PUSH && a != UA_SAVE) return;         /* (PUSH held a little long: PUSH all the same) */
    if (ig.step == IG_RESULT) { ig_apply(); ig_close(); }
}
static void lg_action(int a)                           /* (ui_action on this page: HOME and PUSH, nothing else) */
{
    if (a == UB_HOME) { lg_close(UL_CANCEL); return; }
    if ((a == UB_FSUP || a == UB_FSDN) && lg.step == LG_LISTEN && (!lg.knob || lg_tap())) {   /* beta 54: a footswitch is a
                                                       * switch too, on ON and on a scene (STOMP, ui_stomp); beta 55: as TAP */
        (void)px_learn_feed(a == UB_FSUP ? PXM_CC_FSR : PXM_CC_FSL, 127u);
        return;
    }
    if (a != UB_PUSH && a != UA_SAVE) return;          /* (PUSH held a little long: PUSH all the same) */
    if (lg.step == LG_TYPE) { lg_arm(); lg.step = LG_LISTEN; }
    else if (lg.step == LG_LO) {
        lg.lo = PRESET.p[lg.blk][lg.k]; lg.clo = mid_learn.last;
        PRESET.p[lg.blk][lg.k] = lg.orig;              /* (the toe from the preset's own value: PUSH alone keeps it) */
        lg.step = LG_HI;
    } else if (lg.step == LG_HI) {
        if (lg_two()) { lg.hi = PRESET.p[lg.blk][lg.k]; lg.chi = mid_learn.last; lg.step = LG_DUAL; }   /* (51: step 5) */
        else lg_finish(PRESET.p[lg.blk][lg.k], mid_learn.last);
    } else if (lg.step == LG_DUAL) lg_finish(lg.hi, lg.chi);
}
#endif
static UI_SMALL void ui_action(int a)   /* (beta 55: for size) */
{
    static const uint8_t BLK_OF[5] = {PX_B_MOD, PX_B_AMP, PX_B_CAB, PX_B_DELAY, PX_B_REVERB};
#if PX_OWN_FX
    ui_id.t = ug.now;                                  /* (beta 64: a touch; the simulator's gestures come here too) */
#endif
    switch (ui_mode) {
    case M_SAVE: if (a == UB_PUSH) save_confirm(); else if (a == UB_HOME) save_close(); return;
#if PX_OWN_FX   /* test build 47: the footswitches step through the rows, the right one down, the left one up, round */
    case M_MIDI:
        if (a == UB_PUSH) midi_push(); else if (a == UB_HOME) midi_close();
        else if (a == UB_FSUP || a == UB_FSDN) mi_row = (mi_row + (a == UB_FSUP ? 1u : MI_ROWS - 1u)) % MI_ROWS;
        else if (a == UA_MIDI && mi_row == MI_INPUT) ig_open(1);   /* (test build 53: the input check sets it) */
        else if (a == UA_MIDI) { mi_take(); ui_id.ed = 1; }   /* (beta 56: a controller's row takes the last message) */
        return;
#else
    case M_MIDI: if (a == UB_PUSH) midi_push(); else if (a == UB_HOME) midi_close(); return;
#endif
    case M_TUNER: if (a == UA_TUNER) diag_open(); else tuner_close(); return;   /* any control leaves; HOME held on: diagnostics */
    case M_DIAG: if (a != UA_TUNER) diag_close(); return;
#if PX_OWN_FX   /* (beta 56: the footswitches, path B and A) */
    case M_MOVE: if (a == UB_PUSH) ui_move_drop(); else if (a == UB_HOME) ui_move_cancel(); else if (a == UB_FSDN || a == UB_FSUP) ui_move_path(a == UB_FSDN); return;
#else
    case M_MOVE: if (a == UB_PUSH) ui_move_drop(); else if (a == UB_HOME) ui_move_cancel(); return;
#endif
#if PX_OWN_FX
    case M_PATH: path_action(a); return;               /* (ettorebox beta 56) */
    case M_GAIN: ig_action(a); return;                 /* (test build 53) */
    case M_SWED: swe_action(a); return;                /* (ettorebox beta 56) */
#endif
    }
#if PX_OWN_FX
    if (a == UB_FSUP || a == UB_FSDN) {                /* ettorebox beta 62: the footswitches by PLAY's view, its mode */
        const uint32_t fi = a == UB_FSUP ? 1u : 0u;
        ug.fs_any = 1;
        if (px_live == 1u) {                           /* STOMP: each its job here (54; 56: the scene's; 62: or the base's),
                                                        * none nothing. A SYN PAD on: the left one is the pad's */
            if (!fi && ui_pad_on()) { ug.fs_pad = 1; PX_PAD_PRESS(); } else ui_stomp(fi);
            return;
        }
        if (px_live == 2u && !px_sc_feet) {            /* SCENES: the scenes, round (test build 49); none stored yet, nothing
                                                        * but a SYN PAD's catch on the left */
            if (px_sc.set) {
                ug.fs_sc = (uint8_t)(1u + px_sc.cur);
                ui_scene_recall((px_sc.cur + (fi ? 1u : PX_SC_N - 1u)) % PX_SC_N);
                sc_sel = px_sc.cur;
            } else if (!fi && ui_pad_on()) { ug.fs_pad = 1; PX_PAD_PRESS(); }
            return;
        }
        if (px_live == 2u && !fi && ui_pad_on()) { ug.fs_pad = 1; PX_PAD_PRESS(); return; }   /* (SCENES' SCENE FOOTSW on
                                                        * PRESETS: the presets, the left one a SYN PAD's as before) */
        ui_preset_step(fi ? 1 : -1);                   /* PRESETS: the presets, nothing else */
        return;
    }
    if (ui_mode == M_CHAIN && px_live == 1u && ui_live() && a == UB_PUSH) {   /* (beta 56: the page that sets the scene's
                                                       * switches; beta 62: on the knob's tile, its job open) */
        swe_open_at(SW_TILE[sw_sel % (PX_SW_N + 1u)]);
        return;
    }
    if (ui_mode == M_CHAIN && px_live == 2u && ui_live()) {   /* (its tiles: the knob picks, PUSH recalls, hold FX learns) */
        if (a == UB_PUSH) { ui_scene_recall(sc_sel); return; }   /* (beta 56: hold FX, SETTINGS as everywhere: the Chocolate's
                                                       * A-D held recall the scenes, nothing is learned for one) */
    }
#endif
    switch (a) {
    case UB_FSUP: ui_preset_step(+1); break;
    case UB_FSDN: ui_preset_step(-1); break;           /* (ettorebox: the footswitches above, by PLAY's view) */
#if PX_OWN_FX
    case UA_VIEW:                                      /* test build 49: CAB held: PLAY's next view, CHAIN, SWITCHES, SCENES */
        px_live = (uint8_t)((px_live + 1u) % 3u); lv_peek = 0; sc_sel = px_sc.cur;
        ui_home();
        break;
#endif
    case UB_PUSH: if (ui_mode == M_LIST) list_load(); else ui_push(); break;
#if PX_OWN_FX
    case UB_HOME:
        if (ui_mode == M_CHAIN && ui_lv == 2u) ui_lv = 1;   /* (beta 64: the LEVEL row's setting done) */
        else if (ui_mode == M_CHAIN) list_open(); else if (ui_mode == M_LIST) list_close(); else ui_home();
        break;
#else
    case UB_HOME: if (ui_mode == M_CHAIN) list_open(); else if (ui_mode == M_LIST) list_close(); else ui_home(); break;
#endif
    case UB_FX: ui_fx_cycle(); break;
    case UA_SAVE: save_open(); break;
    case UA_MOVE: if (ui_mode == M_CHAIN) ui_move_start(); break;
    case UA_TUNER: case UA_FEET: tuner_open(); break;
#if PX_OWN_FX
    case UA_MIDI:                                      /* beta 56: SETTINGS from every page (nothing learned on a row); the GT's
                                                        * INPUT: the input check, as before */
        if (UI_PAGE && ui_gt_row((int)ui_item - 2) == UI_GT_ROWS - 1) ig_open(0); else midi_open();
        break;
#else
    case UA_MIDI: midi_open(); break;
#endif
    default: ui_enter_block(BLK_OF[a - UB_MOD]);
    }
}
static void ui_turn(int dd, int fast)  /* the PARA knob, one detent (fast: turned quickly) */
{
    ug.clk = 0;
#if PX_OWN_FX
    ui_id.t = ug.now;                                  /* (beta 64: a touch; on these pages the knob changes what they show) */
    if (ui_mode == M_EDIT || ui_mode == M_MIDI || ui_mode == M_PATH || (ui_mode == M_SWED && swe.open)) ui_id.ed = 1;
    if (ui_mode == M_CHAIN && ui_lv && !ui_live() && (ui_lv == 2u || (ug.held >> UB_PUSH & 1u))) {   /* (beta 64: the LEVEL row
                                                        * being set, or PUSH held on it: the level, as a block page's value) */
        const int v = (int)PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] + dd * (fast ? 5 : 1);
        PRESET.p[PX_B_GATE][PX_PATCH_LEVEL] = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
        if (ug.held >> UB_PUSH & 1u) ug.fired[UB_PUSH] = 1;   /* (held: nothing at its release, no SAVE) */
        return;
    }
    if (ui_mode == M_CHAIN && !ui_live() && !ui_pt && (ug.held >> UB_PUSH & 1u)) {   /* (beta 56, as Helix's joystick turned on a
                                                        * block: PUSH held and the knob, the selected block's model; no page, no
                                                        * SAVE at the release) */
        const int nt = px_ntypes((int)ui_blk);
        if (nt > 1) PRESET.type[ui_blk] = (uint8_t)((PRESET.type[ui_blk] + nt + (dd > 0 ? 1 : -1)) % nt);
#if !PX_AMP_FIT || PX_OWN_FX
        while (!UI_LISTED((int)ui_blk, PRESET.type[ui_blk]))   /* (beta 57: the fitted amps, hidden, passed by; beta 59: and the
                                                        * models left out of the lists) */
            PRESET.type[ui_blk] = (uint8_t)((PRESET.type[ui_blk] + nt + (dd > 0 ? 1 : -1)) % nt);
#endif
        ug.fired[UB_PUSH] = 1;
        return;
    }
    if (ui_mode == M_CHAIN && px_live == 2u && ui_live()) { sc_sel = (uint8_t)((sc_sel + (dd > 0 ? 1u : PX_SC_N - 1u)) % PX_SC_N); return; }
    if (ui_mode == M_CHAIN && px_live == 1u && ui_live()) {   /* (beta 62: SWITCHES' tiles: the knob picks one) */
        sw_sel = (uint8_t)((sw_sel + (dd > 0 ? 1u : PX_SW_N)) % (PX_SW_N + 1u));
        return;
    }
#endif
    if (ui_mode == M_SAVE) save_knob(dd);
    else if (ui_mode == M_MIDI) midi_knob(dd);
    else if (ui_mode == M_LIST) list_knob(dd);
#if PX_OWN_FX
    else if (ui_mode == M_GAIN) ig_knob(dd);
    else if (ui_mode == M_SWED) swe_knob(dd, fast);
    else if (ui_mode == M_PATH) path_knob(dd);
#endif
    else if (ui_mode == M_DIAG) diag_turn();
    else if (ui_mode != M_TUNER) ui_knob(dd, fast);
}
static void ui_press(int b, uint32_t now)   /* a button's plain press: at its press, PUSH HOME FX at a short release */
{
    if (b == UB_FSUP || b == UB_FSDN) {        /* v42: both footswitches = the tuner. The first acts at once, as always; the
                                                * other one soon after, while the first is still down, takes its step back
                                                * and opens the tuner */
        ug.clk = 0;
        if (ug.fs >= 0 && ug.fs != b && (ug.held >> ug.fs & 1u) && now - ug.fs_t < UI_FEET) {
            int d = ug.fs_dir;
            ug.fs = -1;
#if PX_OWN_FX   /* beta 54: the first one's act taken back, both decide at their release (ui_buttons): the mode, or the tuner */
            if (d) ui_preset_step(-d);
            else if (ug.fs_pad) { ug.fs_pad = 0; PX_PAD_STOP(); }   /* the first caught a chord: let go */
            else if (ug.fs_tog) {                      /* STOMP: its blocks as they were, its scene back */
                if (ug.fs_sc - 1u != px_sc.cur) { ui_scene_recall(ug.fs_sc - 1u); sc_sel = px_sc.cur; }
                for (int k = 0; k < PX_NBLK; k++) PRESET.on[k] = (uint8_t)(ug.fs_on >> k & 1u);
                if (ug.fs_tb < PX_NBLK) PRESET.type[ug.fs_tb] = ug.fs_tt;   /* (beta 56: its model back) */
                if (ug.fs_pb < PX_NBLK) PRESET.p[ug.fs_pb][ug.fs_pk & 7u] = ug.fs_pv;   /* (beta 62: its setting back) */
                if (ug.fs_bst) px_boost ^= 1u;         /* (the boost as it was) */
            }
            else if (ug.fs_sc) { ui_scene_recall(ug.fs_sc - 1u); sc_sel = px_sc.cur; }   /* (49) */
            else if (!ug.fs_any) return;               /* (beta 62: one that did nothing in its mode counts too) */
            ug.feet = 1;
#else
            if (d) { ui_preset_step(-d); ui_action(UA_FEET); }
#endif
            return;
        }
        ug.fs = (int8_t)b; ug.fs_t = now; ui_stepped = 0;
#if PX_OWN_FX
        ug.fs_pad = 0; ug.fs_sc = 0; ug.fs_tog = 0; ug.fs_bst = 0; ug.fs_any = 0; ug.fs_pb = 0xFFu;   /* (beta 62: the boost a
                                                        * job, STOMP's: no switch of its own before the modes) */
#endif
        ui_action(b);
        ug.fs_dir = (int8_t)ui_stepped;
        return;
    }
    if (b == UB_PUSH) {                        /* v42: a click on PLAY opens the block at once; a 2nd one soon after: MOVE it */
#if PX_OWN_FX
        if (ug.clk && ((ui_mode == M_BLOCK && ui_item == 0u && ui_blk == ug.clk_blk) || (ui_mode == M_PATH && ui_pt))) {
            ug.clk = 0;
            ui_mode = M_CHAIN;                         /* (beta 56: the split's or the merge's page: MOVE that point) */
            uc.screen = -1; ui_invalidate();
            ui_action(UA_MOVE);
            return;
        }
        int chain = ui_mode == M_CHAIN;
        ui_action(UB_PUSH);
        ug.clk = (uint8_t)(chain && (ui_mode == M_BLOCK || ui_mode == M_PATH)); ug.clk_t = now; ug.clk_blk = (uint8_t)ui_blk;
#else
        if (ug.clk && ui_mode == M_BLOCK && ui_item == 0u && ui_blk == ug.clk_blk) {
            ug.clk = 0;
            ui_mode = M_CHAIN;
            ui_action(UA_MOVE);
            return;
        }
        int chain = ui_mode == M_CHAIN;
        ui_action(UB_PUSH);
        ug.clk = (uint8_t)(chain && ui_mode == M_BLOCK); ug.clk_t = now; ug.clk_blk = (uint8_t)ui_blk;
#endif
        return;
    }
    ug.clk = 0;
    ui_action(b);
}
#if PX_OWN_FX
static void ui_idle(uint32_t now)                      /* (beta 64, above: every pass) */
{
    const uint32_t m = ui_mode;
    if (m == M_BLOCK || m == M_EDIT || m == M_PATH || m == M_MOVE) ui_lv = 0;   /* (a block's page, a dot's, MOVE: LEVEL let go) */
    else if (ui_lv == 2u && (m != M_CHAIN || ui_live() || now - ui_id.t >= UI_BACK)) ui_lv = 1;   /* (LEVEL's setting done: 5 s
                                                        * without a touch, another page, another view) */
    if (m == M_CHAIN) ui_id.ed = 0;                    /* (PLAY: the next page starts as it is) */
    if (m == M_CHAIN && ui_lv == 2u) return;           /* (the 5 s from the last touch, ui_id.t) */
    if (!(m == M_BLOCK || m == M_EDIT || m == M_LIST || m == M_MIDI || m == M_SWED || m == M_PATH)) { ui_id.t = now; return; }
    if (m == M_MIDI && ui_id.n != mid_in_n) { ui_id.n = mid_in_n; ui_id.t = now; }
    if (ui_id.ed || now - ui_id.t < UI_BACK) return;
    ui_id.t = now;
    if (m == M_LIST) list_close();
    else if (m == M_MIDI) midi_close();
    else if (m == M_SWED) swe_close();
    else if (m == M_PATH) path_close();
    else ui_home();
}
#endif
static void ui_buttons(uint32_t now, uint32_t held)   /* every pass: which buttons are down (debounced), bit 1 << UB_x */
{
    uint32_t dn = held & ~ug.held, up = ug.held & ~held;
    ug.held = held; ug.now = now;
#if PX_OWN_FX
    if (dn | up) ui_id.t = now;                        /* (beta 64: a touch, at the press and at the release) */
#endif
    if (ug.clk && now - ug.clk_t >= UI_CLICK2) ug.clk = 0;
    for (int b = 0; b < UB_N; b++) {
        int timed = b == UB_PUSH || b == UB_HOME || b == UB_FX;   /* (these have a hold: they act at the release) */
#if PX_OWN_FX
        timed |= b == UB_CAB;                          /* (test build 49: CAB held, PLAY's next view) */
#endif
        uint32_t hold = b == UB_PUSH ? UI_HOLD_PUSH : b == UB_HOME ? UI_HOLD_HOME : UI_HOLD_FX;
        if (dn >> b & 1u) { ug.t[b] = now; ug.fired[b] = 0; if (!timed) ui_press(b, now); }
        else if (timed && (held >> b & 1u) && (b == UB_HOME || !ug.fired[b]) && now - ug.t[b] >= hold) {
            ug.fired[b] = 1; ug.t[b] = now; ug.clk = 0;              /* (HOME: each further hold as long goes one page on) */
#if PX_OWN_FX
            ui_action(b == UB_PUSH ? UA_SAVE : b == UB_HOME ? UA_TUNER : b == UB_FX ? UA_MIDI : UA_VIEW);
#else
            ui_action(b == UB_PUSH ? UA_SAVE : b == UB_HOME ? UA_TUNER : UA_MIDI);
#endif
        }
        if ((up >> b & 1u) && timed && !ug.fired[b]) ui_press(b, now);
#if PX_OWN_FX
        if ((up >> b & 1u) && (b == UB_FSUP || b == UB_FSDN)) ui_sw_hold(b == UB_FSUP ? 1u : 0u, 0);   /* (beta 59: HOLD let go) */
#endif
    }
#if PX_OWN_FX
    if (ug.feet && ((held & 3u) != 3u || now - ug.fs_t >= UI_HOLD_HOME)) {   /* beta 54: both footswitches: let go soon, their next */
        ug.feet = 0;                                   /* mode; held 0.7 s (as HOME), the tuner */
        if ((held & 3u) == 3u) ui_action(UA_FEET); else ui_feet_mode();
    }
    if (ug.fs_pad && (held >> UB_FSDN & 1u) && now - ug.t[UB_FSDN] >= UI_HOLD_PAD) { ug.fs_pad = 0; PX_PAD_STOP(); }   /* held: fade */
    ui_learn_tick(now);                                /* (test build 46) */
    ui_idle(now);
#endif
}
