/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the glue between usb.c's MIDI rings and the pedal (firmware/px_midi_io.h) on a PC, with the rings, the
 * screen mode and the store stubbed: what a host's Program Change, Control Change and clock do to the sound, when the
 * pedal must ignore them, that the input ring is always emptied (usb.c stops reading the host's packets when it is
 * nearly full, and the editor's SysEx arrives in the same packets), and what the pedal sends back.
 *   cc -O1 -Wall -Wno-unused-function -Iengine -Ifirmware -o build/midiio tests/midiio.c engine/px_dsp.c firmware/px_math.c -lm && build/midiio
 * With -DPX_OWN_FX=1 (the Bluetooth audio image's): ettorebox beta 60, a controller's Control Change is read only as the
 * Chocolate's A-D (their jobs at the press, at once), their long presses (scenes 1-4) and the expression pedal (once its number
 * is set); the pedal's own numbers do nothing, they are only counted. With -DED_BT=1 (that image's too, test build 27): a
 * Bluetooth write's SysEx also goes to the web editor, and its musical messages to the pedal as before. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"
#if PX_OWN_FX
static int tap_notes;                                   /* (beta 55: the footer's TEMPO note, counted) */
#define PXM_TAP_NOTE() (tap_notes++)
#endif
#if PX_OWN_FX
static uint32_t fake_ms;                                /* (beta 55: MIDI's clock, px_midi.h PXM_MS, set by the tests) */
#define PXM_MS() fake_ms
#endif
#include "px_midi.h"

static int failed;
static void ok(int c, const char *what) { printf("%-76s %s\n", what, c ? "ok" : "FAIL"); if (!c) failed++; }

/* ---- usb.c's rings (same names, same meaning) ---- */
#define MQ 64u
#define RING_PUBLISH() ((void)0)
static uint32_t midi_in_q[MQ], midi_out_q[MQ], midi_in_ms[MQ];
static volatile uint32_t mi_w, mi_r, mo_w, mo_r;
static volatile uint8_t midi_in_overflow;
static int host_up = 1;
static int usb_midi_out_ready(void) { return host_up; }
static uint32_t midi_out_room(void) { return host_up ? MQ - (mo_w - mo_r) : 0u; }
static int midi_out_try(uint32_t pkt)
{
    if (!host_up || mo_w - mo_r >= MQ) return 0;
    midi_out_q[mo_w % MQ] = pkt;
    mo_w++;
    return 1;
}
static int midi_enqueue(uint32_t pkt, uint32_t ms)    /* as usb.c's midi_enqueue (+ the overflow rule) */
{
    if (midi_in_overflow) return 0;
    if (mi_w - mi_r >= MQ) { midi_in_overflow = 1; return 0; }
    midi_in_q[mi_w % MQ] = pkt;
    midi_in_ms[mi_w % MQ] = ms;
    mi_w++;
    return 1;
}
static uint32_t pop_out(void) { return mo_r != mo_w ? midi_out_q[mo_r++ % MQ] : 0; }

/* ---- the pedal ---- */
enum { M_CHAIN, M_BLOCK, M_EDIT, M_TUNER, M_SAVE, M_MOVE, M_MIDI };
static px_preset_t PRESET;
static uint32_t cur_preset, master_vol = 80, ui_mode = M_CHAIN, ui_item;
static uint8_t st_midi, st_usb, st_ok = 1;
static int commits;
static int ui_nitems(void) { return 2 + px_nparams(PX_B_AMP, PRESET.type[PX_B_AMP]); }
static void load_preset(uint32_t i) { px_preset_factory(&PRESET, (int)i); }
static int st_commit(void) { commits++; return 0; }
typedef struct { int dummy; } op_font;
static op_font FT_MD;
static uint32_t ft_box(uint32_t x, uint32_t y, uint32_t w, const char *s, const op_font *f, uint16_t fg, uint16_t bg, int a)
{ (void)x; (void)y; (void)w; (void)s; (void)f; (void)fg; (void)bg; (void)a; return 0; }
#define UI_ACC 0
#define UI_BG 0
#define OP_BLE_TEST 1
static uint32_t ms_now(void) { return 0; }
#if PX_OWN_FX                                            /* SYN PAD (the Bluetooth audio image): as ui.h, and a counter */
static int ui_pad_on(void) { return PRESET.on[PX_B_SYN] && PRESET.type[PX_B_SYN] % PX_SYN_COUNT == PX_SYN_PAD; }
static int pad_presses;
#define PX_PAD_PRESS() (pad_presses++)
static int exp_last = -1, exp_n;
#define PX_EXP_SET(v) (exp_last = (int)(v), exp_n++)
static int steps, step_n;                                /* test build 39: CC 118 / 119, the footswitches' preset step */
#define PXM_STEP(dd) (steps += (dd), step_n++)
static int scene_last = -1, scene_n;                     /* test build 49: CC 65 to 68, a scene; beta 60: the long presses */
#define PXM_SCENE(n) (scene_last = (int)(n), scene_n++)
#endif
#if ED_BT                                                /* the Bluetooth audio image (-DED_BT=1): the web editor's SysEx, kept
                                                        * across writes as px_editor.h keeps it (its ed_bt_write, one line) */
#include "px_ble_midi.h"
static px_blem_sx_t ed_bt_rx[2];                         /* (two LE links, test build 27) */
static void ed_bt_write(uint32_t link, const uint8_t *p, uint32_t n) { if (link < 2u) px_blem_sysex(&ed_bt_rx[link], p, n); }
#endif
#if PX_OWN_FX
static int sw_last = -1, sw_n;                           /* ettorebox beta 56: a Chocolate button's press, its job (ui.h ui_sw_do) */
#define PX_SW_DO(i, ms) (sw_last = (int)(i), sw_n++)
static int hold_last = -1, hold_d = -1, hold_n;        /* ettorebox beta 59: HOLD, a switch down or let go (ui.h ui_sw_hold) */
#define PX_SW_HOLD(i, d) (hold_last = (int)(i), hold_d = (d), hold_n++)
static int keep_last = -1, keep_n, back_n;             /* ettorebox beta 63: what a button's job changes, kept; taken back by its pair
                                                        * (ui.h ui_choc_keep, ui_choc_back) */
#define PX_CHOC_KEEP(i) (keep_last = (int)(i), keep_n++)
#define PX_CHOC_BACK() (back_n++)
#endif
#include "px_midi_io.h"
#if PX_OWN_FX
static void exp_set(uint32_t sc, uint32_t b, uint32_t k, int dual, uint32_t heel, uint32_t toe)   /* (beta 56: scene sc's expression
                                                        * pedal on block b's setting k) */
{
    uint8_t *const e = px_sr.sw[sc] + PX_SW_EXP;
    if (!px_sw_has(sc)) px_sw_clear(sc);
    e[0] = (uint8_t)(PX_E_SET << 4 | b); e[1] = (uint8_t)(k | (dual ? PX_E_DUAL : 0u)); e[2] = (uint8_t)heel; e[3] = (uint8_t)toe;
    px_midi_dual_sync(cur_preset);
}
#endif

static uint32_t cc(uint32_t ch, uint32_t n, uint32_t v) { return 0xBu | (0xB0u | ch) << 8 | n << 16 | v << 24; }
static uint32_t pc(uint32_t ch, uint32_t n) { return 0xCu | (0xC0u | ch) << 8 | n << 16; }
static void reset(void)
{
    mi_w = mi_r = mo_w = mo_r = 0; midi_in_overflow = 0; host_up = 1; ui_mode = M_CHAIN; ui_item = 0; master_vol = 80;
    memset(&mid_cfg, 0, sizeof mid_cfg); mid_cfg.send = 1;
    memset(&mid_tx, 0, sizeof mid_tx); px_midi_clock_reset(&mid_clk);
    cur_preset = 5; load_preset(5);
#if PX_OWN_FX
    memset(&px_sr, 0, sizeof px_sr); px_sc.cur = 0; px_g6 = PX_G6_DEF; px_boost = 0;   /* (beta 56; beta 60: EXP CC OFF, LONG 51-54) */
    sw_n = hold_n = scene_n = step_n = steps = exp_n = pad_presses = tap_notes = keep_n = back_n = 0;   /* (the stand-ins' counts) */
    sw_last = hold_last = hold_d = scene_last = exp_last = keep_last = -1;
    memset(&mid_pair, 0, sizeof mid_pair);           /* (beta 63: no pair's first press) */
    mid_in_n = 0; memset(mid_last, 0, sizeof mid_last);
#endif
    px_midi_service();                              /* first look: the pedal learns what it is playing */
}

int main(void)
{
    reset();
    midi_enqueue(pc(0, 12), 1);
    px_midi_service();
    ok(cur_preset == 12, "Program Change 12 selects slot 13");
    {
        px_preset_t f; px_preset_factory(&f, 12);
        ok(!memcmp(&f, &PRESET, sizeof f), "the sound is slot 13's factory preset");
    }
    ok(pop_out() == 0, "a Program Change from the host is not sent back");

    reset();
    midi_enqueue(pc(0, 60), 1);
    px_midi_service();
    ok(cur_preset == 5, "Program Change 60 (there are 52 slots) is ignored");

    reset();
    midi_enqueue(cc(0, 20 + PX_B_AMP, 0), 1);
    midi_enqueue(cc(0, 7, 127), 2);
    px_midi_service();
#if PX_OWN_FX   /* ettorebox beta 60: from a controller only the Chocolate's A-D, their long presses and the expression pedal are read */
    ok(PRESET.on[PX_B_AMP] == 1 && master_vol == 80 && mid_in_n == 2 && mid_last[0] == PXM_CC && mid_last[1] == 7 && mid_last[2] == 127,
       "beta 60: CC 25 = 0 and CC 7 = 127 (the pedal's own numbers) do nothing; counted, the last shown");
#else
    ok(PRESET.on[PX_B_AMP] == 0 && master_vol == 100, "CC 25 = 0 switches the amp off; CC 7 = 127 sets MASTER to 100");
#endif
    ok(pop_out() == 0, "the host's changes are not echoed");

    reset();
    PRESET.p[PX_B_DELAY][0] ^= 1;                    /* a knob turned on the pedal */
    px_midi_service();
    {
        uint32_t o = pop_out();
        ok((o & 15u) == 0xB && ((o >> 16) & 0xFF) == px_cc_param(PX_B_DELAY, 0), "a knob turned on the pedal is sent as a Control Change");
        ok(pop_out() == 0, "...once");
    }
    cur_preset = 9; load_preset(9);                  /* a footswitch */
    px_midi_service();
    ok(pop_out() == pc(0, 9) && pop_out() == 0, "a preset change on the pedal is one Program Change");

    reset();
    host_up = 0;
    PRESET.on[PX_B_DELAY] ^= 1;
    px_midi_service();
    host_up = 1;
    px_midi_service();
    ok(pop_out() == 0, "with no host connected nothing is queued, and nothing old is sent when one connects");

    reset();
    ui_mode = M_SAVE;
    midi_enqueue(pc(0, 20), 1);
    midi_enqueue(cc(0, 20 + PX_B_AMP, 0), 2);
    px_midi_service();
    ok(cur_preset == 5 && PRESET.on[PX_B_AMP] == 1, "the SAVE page is open: Program and Control Change are ignored");
    ok(mi_r == mi_w, "...but the ring is emptied");
    ui_mode = M_TUNER;
    midi_enqueue(pc(0, 20), 1);
    px_midi_service();
    ok(cur_preset == 5, "the tuner is open: ignored");
    ui_mode = M_MIDI;
    midi_enqueue(pc(0, 20), 1);
    px_midi_service();
    ok(cur_preset == 5, "the MIDI page is open: ignored");
    ui_mode = M_EDIT; ui_item = 7;
    midi_enqueue(pc(0, 20), 1);
    px_midi_service();
    ok(cur_preset == 20 && ui_mode == M_BLOCK && (int)ui_item < ui_nitems(), "a Program Change while editing goes back to the block page, the selection kept in range");

    reset();
    mid_cfg.chan = 4;
    midi_enqueue(pc(0, 11), 1);
    midi_enqueue(pc(3, 12), 2);
    px_midi_service();
    ok(cur_preset == 12, "channel 4: channel 1's Program Change is ignored, channel 4's is taken");

    reset();
    {   /* a flood (a DAW sending notes, clock and CCs the map does not use) is drained and never wedges the ring */
        uint32_t i;
        for (i = 0; i < 1000; i++) {
            midi_enqueue(0x9u | 0x90u << 8 | (i & 127u) << 16 | 100u << 24, i);
            midi_enqueue(0xFu | 0xF8u << 8, i);
            if (i % 40 == 0) { px_midi_service(); }
        }
        px_midi_service();
        ok(mi_r == mi_w && !midi_in_overflow, "after a flood the ring is empty and usb.c may queue again");
        ok(midi_enqueue(pc(0, 3), 3000) == 1, "and it accepts the next message");
        px_midi_service();
        ok(cur_preset == 3, "which is then taken");
    }
    reset();
    {   /* the flood fills the ring while the main loop is busy (a flash write): the overflow flag is cleared afterwards */
        uint32_t i;
        for (i = 0; i < 100; i++) midi_enqueue(cc(0, 1, i & 127u), i);
        ok(midi_in_overflow == 1, "(setup) the ring overflowed");
        px_midi_service();
        ok(!midi_in_overflow && mi_r == mi_w, "the overflow flag is cleared once the ring is empty");
    }

    reset();
    mid_cfg.clock = 1;
    {
        uint32_t i, ms = 1000;
#if PX_OWN_FX
        const uint8_t time0 = PRESET.p[PX_B_DELAY][0];
        const uint32_t seq0 = pxt.seq;
#endif
        for (i = 0; i < 24 * 5; i++) { midi_enqueue(0xFu | 0xF8u << 8, ms); ms += 21; px_midi_service(); }   /* ~ 504 ms a quarter */
#if PX_OWN_FX   /* ettorebox beta 55: CLOCK > TEMPO, the note values follow it; a TIME in ms stays */
        ok(pxt.ms == 504.0f && PRESET.p[PX_B_DELAY][0] == time0 && pxt.down_seq != pxt.seq,
           "clock sync on: the tempo follows a 504 ms quarter note, TIME in ms as it was, no downbeat");
        const uint32_t seq1 = pxt.seq;
        for (i = 0; i < 24 * 3; i++) { midi_enqueue(0xFu | 0xF8u << 8, ms); ms += 21; px_midi_service(); }
        ok(pxt.seq == seq1 && seq1 > seq0, "the same quarter note again changes nothing (no hand-over each beat)");
        midi_enqueue(0xFu | 0xFAu << 8, ms + 5u); px_midi_service();
        ok(pxt.down_seq == pxt.seq && pxt.down == ms + 5u && pxt.ms == 504.0f, "Start: the downbeat, the tempo kept");
#else
        {
            int want = px_dly_value_for_ms(PRESET.type[PX_B_DELAY], 504.0f);
            ok(PRESET.p[PX_B_DELAY][0] == want, "clock sync on: the delay TIME follows a 504 ms quarter note");
        }
#endif
        ok(pop_out() == 0, "the tempo-derived change is not sent to the host");
    }
    reset();
    for (uint32_t i = 0, ms = 1000; i < 24 * 5; i++, ms += 21) { midi_enqueue(0xFu | 0xF8u << 8, ms); px_midi_service(); }
    {
        px_preset_t f; px_preset_factory(&f, 5);
        ok(PRESET.p[PX_B_DELAY][0] == f.p[PX_B_DELAY][0], "clock sync off (the default): the clock does nothing");
    }

    reset();
    {
        uint32_t c0 = (uint32_t)commits;
        mid_cfg.chan = 6; mid_cfg.send = 0;
        midi_persist();
        ok(commits == (int)c0 + 1 && st_midi == px_midi_cfg_pack(&mid_cfg), "leaving the MIDI page writes the settings byte to the store, once");
        ok(st_usb == 0, "USB AUDIO off: the USB settings byte stays 0");
#if PX_OWN_FX
        const uint8_t OB = PX_ST_VOLAT;                /* (test build 49: bits 2 to 7 are the Bluetooth image's settings; 51: bit
                                                        * 1 too, VOL PEDAL: set as its own, kept beside USB AUDIO's) */
        px_vol_at = 1;
#else
        const uint8_t OB = 0x80;
#endif
        px_ua_on = 1; st_usb = OB;
        midi_persist();
        ok(commits == (int)c0 + 2 && st_usb == (OB | 1u), "USB AUDIO on: bit 0 of the USB settings byte, the other bits kept");
        px_ua_on = 0;
        midi_persist();
        ok(st_usb == OB, "USB AUDIO off again: bit 0 cleared");
        st_usb = 0;
#if PX_OWN_FX
        px_vol_at = 0;
#endif
    }
    reset();
#if PX_OWN_FX
    {   /* ettorebox beta 60: over Bluetooth as by USB, the Chocolate's A (CC 1) does its job at its press, and the page shows it;
         * the pedal's own numbers (CC 12, DRIVE's flip number, as a Chocolate sent before beta 60) do nothing; B's long press
         * (CC 52) recalls scene 2 */
        uint8_t on[] = {0x80, 0x80, 0xB0, 1, 127}, off[] = {0x80, 0x80, 0xB0, 1, 0}, pc[] = {0x80, 0x80, 0xC0, 7};
        px_midi_ble_write(on, sizeof on);
        px_midi_service();
        ok(sw_n == 1 && sw_last == (int)PX_SW_A && hold_n == 0 && mid_last[0] == PXM_CC && mid_last[1] == 1 && mid_last[2] == 127,
           "a Bluetooth write: the Chocolate's A does its job at its press, as by USB, and the page shows it");
        ok(pop_out() == 0, "what came over Bluetooth is not sent back");
        px_midi_ble_write(off, sizeof off);
        px_midi_service();
        ui_mode = M_SAVE;
        px_midi_ble_write(on, sizeof on);
        px_midi_service();
        ok(sw_n == 1 && hold_n == 1 && ble_in_r == ble_in_w, "the SAVE page ignores Bluetooth's press too, and the ring is emptied");
        ui_mode = M_CHAIN;
        px_midi_ble_write(pc, sizeof pc);
        px_midi_service();
        ok(cur_preset == 7, "a Bluetooth Program Change loads the preset");
        uint8_t tap[] = {0x80, 0x8E, 0xB1, 12, 0x7F}, tap0[] = {0x80, 0x8E, 0xB1, 12, 0x00};
        const px_preset_t before = PRESET;
        const uint32_t n0 = mid_in_n;
        px_midi_ble_write(tap, sizeof tap); px_midi_ble_write(tap0, sizeof tap0);
        px_midi_service();
        ok(!memcmp(&before, &PRESET, sizeof before) && mid_in_n == n0 + 2u && sw_n == 1,
           "CC 12 over Bluetooth (DRIVE's flip number): nothing any more, only counted");
        uint8_t lb[] = {0x80, 0x8E, 0xB1, 52, 0x7F}, lb0[] = {0x80, 0x8E, 0xB1, 52, 0x00};
        px_midi_ble_write(lb, sizeof lb); px_midi_ble_write(lb0, sizeof lb0);
        px_midi_service();
        ok(scene_n == 1 && scene_last == 1 && sw_n == 1, "B's long press (CC 52) over Bluetooth: scene 2; its release nothing");
    }
#else
    {
        uint8_t on[] = {0x80, 0x80, 0xB0, 24, 127}, off[] = {0x80, 0x80, 0xB0, 24, 0}, pc[] = {0x80, 0x80, 0xC0, 7};
        PRESET.on[PX_B_DRIVE] = 0;
        px_midi_ble_write(on, sizeof on);
        px_midi_service();
        ok(PRESET.on[PX_B_DRIVE] == 1 && mid_last[0] == PXM_CC && mid_last[1] == 24 && mid_last[2] == 127, "a Bluetooth write switches a block as USB does, and the page shows it");
        ok(pop_out() == 0, "what came over Bluetooth is not sent back");
        ui_mode = M_SAVE;
        px_midi_ble_write(off, sizeof off);
        px_midi_service();
        ok(PRESET.on[PX_B_DRIVE] == 1 && ble_in_r == ble_in_w, "the SAVE page ignores Bluetooth too, and the ring is emptied");
        ui_mode = M_CHAIN;
        px_midi_ble_write(pc, sizeof pc);
        px_midi_service();
        ok(cur_preset == 7, "a Bluetooth Program Change loads the preset");
        uint8_t tap[] = {0x80, 0x8E, 0xB1, 12, 0x7F}, tap0[] = {0x80, 0x8E, 0xB1, 12, 0x00};
        uint32_t was = PRESET.on[PX_B_DRIVE];
        px_midi_ble_write(tap, sizeof tap); px_midi_ble_write(tap0, sizeof tap0);
        px_midi_service();
        ok(PRESET.on[PX_B_DRIVE] == !was, "a Chocolate tap on CC 12 over Bluetooth flips DRIVE once");
        load_preset(cur_preset);
        was = PRESET.on[PX_B_DRIVE];
        px_midi_ble_write(tap0, sizeof tap0);
        px_midi_service();
        ok(PRESET.on[PX_B_DRIVE] == !was, "after a preset change the toggle flips what the new preset has");
    }
#endif
#if ED_BT
    {   /* the web editor over Bluetooth (test build 27): every write also gives its SysEx to the editor, kept across writes,
         * and the musical messages of the same writes reach the pedal as before */
        reset();
        uint8_t w1[] = {0x80, 0x81, 0xF0, 0x7D, 0x4F, 0x50, 0x12}, w2[] = {0x80, 0x82, 0xF7, 0x83, 0xC0, 9};
#if PX_OWN_FX   /* (ettorebox beta 60: the Chocolate's A, CC 1, at its press; on link 0 below, B's long press, CC 52) */
        uint8_t on[] = {0x80, 0x80, 0xB0, 1, 127};
#else
        uint8_t on[] = {0x80, 0x80, 0xB0, 24, 127};
#endif
        px_midi_ble_write(w1, sizeof w1);
        px_midi_service();
        ok(!ed_bt_rx[0].ready && cur_preset == 5, "a write that starts an editor SysEx: kept, nothing for the pedal yet");
        px_midi_ble_write(w2, sizeof w2);
        px_midi_service();
        ok(ed_bt_rx[0].ready && ed_bt_rx[0].n == 4 && ed_bt_rx[0].buf[3] == 0x12 && cur_preset == 9,
           "the next write ends it (the editor's PING, whole) and its Program Change still loads preset 10");
        ed_bt_rx[0].ready = 0;
        PRESET.on[PX_B_DRIVE] = 0;
        px_midi_ble_write(on, sizeof on);
        px_midi_service();
#if PX_OWN_FX
        ok(sw_n == 1 && sw_last == (int)PX_SW_A && !ed_bt_rx[0].ready && !ed_bt_rx[0].in, "the Chocolate's Control Change (A's press): its job, nothing for the editor");
#else
        ok(PRESET.on[PX_B_DRIVE] == 1 && !ed_bt_rx[0].ready && !ed_bt_rx[0].in, "the Chocolate's Control Change: as before, nothing for the editor");
#endif
        ok(pop_out() == 0, "and nothing is sent back over USB");
        /* two LE links at once (test build 27): the editor on link 1 sends a SysEx over three writes while the Chocolate on
         * link 0 presses in between; both are understood, neither spoils the other */
        uint8_t e1[] = {0x80, 0x81, 0xF0, 0x7D, 0x4F, 0x50}, e2[] = {0x80, 0x12, 0x01}, e3[] = {0x80, 0x82, 0xF7};
#if PX_OWN_FX
        uint8_t ch0[] = {0x80, 0x8E, 0xB0, 52, 127}, pc3[] = {0x80, 0x8E, 0xC0, 3};
#else
        uint8_t ch0[] = {0x80, 0x8E, 0xB0, 24, 0}, pc3[] = {0x80, 0x8E, 0xC0, 3};
#endif
        px_midi_ble_write_link(1, e1, sizeof e1);
        px_midi_ble_write_link(0, ch0, sizeof ch0);
        px_midi_service();
#if PX_OWN_FX
        int mid = scene_n == 1 && scene_last == 1 && ed_bt_rx[1].in && !ed_bt_rx[1].ready;
#else
        int mid = PRESET.on[PX_B_DRIVE] == 0 && ed_bt_rx[1].in && !ed_bt_rx[1].ready;
#endif
        px_midi_ble_write_link(1, e2, sizeof e2);
        px_midi_ble_write_link(0, pc3, sizeof pc3);
        px_midi_ble_write_link(1, e3, sizeof e3);
        px_midi_service();
        ok(mid && cur_preset == 3 && ed_bt_rx[1].ready && ed_bt_rx[1].n == 5 && ed_bt_rx[1].buf[4] == 0x01 && !ed_bt_rx[0].ready,
           "two links in turns: the Chocolate's press and preset act, the editor's SysEx on the other link comes whole");
        ed_bt_rx[1].ready = 0;
    }
#endif
#if PX_OWN_FX
    {   /* ettorebox beta 60: from a controller the pedal reads only the Chocolate's A-D (SETTINGS' CHOC A-D, CC 1-4 at first),
         * their long presses (LONG A-D, CC 51-54) and the expression pedal (EXP CC, OFF at first). Every other number does
         * nothing, at 127 nor at 0: the pedal's own numbers before beta 60 (CC 7 MASTER, 8-19 the flips, 20-31 on, 33-115 the
         * settings, 52-63 the models, 64 PAD, 65-68 the scenes, 69 the boost, 116 TAP, 117 the pedal, 118 / 119 the presets) and
         * 126 / 127 (the footswitches'). Each is counted for the MIDI page and the editor (mid_in_n, mid_last) */
        reset();
        PRESET.type[PX_B_SYN] = PX_SYN_PAD; PRESET.on[PX_B_SYN] = 1;   /* (a PAD on: CC 64 caught its chord before) */
        PRESET.type[PX_B_DELAY] = PX_DLY_DIGITAL;
        px_midi_service(); while (pop_out()) { }
        const px_preset_t before = PRESET;
        const uint32_t seq0 = pxt.seq;
        const float ms0 = pxt.ms;
        uint32_t k, sent = 0;
        for (k = 0; k < 128u; k++) {
            if (px_choc(k) >= 0 || px_choc_long(k) >= 0) continue;
            fake_ms = 1000u + k * 700u;
            midi_enqueue(cc(0, k, 127), fake_ms); midi_enqueue(cc(0, k, 0), fake_ms + 100u);
            px_midi_service(); sent += 2u;
        }
        ok(sent == 240u && !memcmp(&before, &PRESET, sizeof before) && master_vol == 80 && cur_preset == 5 && !px_boost && pxt.seq == seq0 &&
           pxt.ms == ms0 && !sw_n && !hold_n && !scene_n && !step_n && !exp_n && !pad_presses && !tap_notes && pop_out() == 0,
           "beta 60: every number but A-D's and their long ones', at 127 and at 0: nothing");
        ok(mid_in_n == sent && mid_last[0] == PXM_CC && mid_last[1] == 127 && mid_last[2] == 0,
           "...each one counted for the MIDI page and the editor, the last one shown");
        fake_ms = 0;
    }
    {   /* CC 64 (a sustain pedal): it caught a SYN PAD's chord before beta 60; now nothing, a PAD on or not. Set as the expression
         * pedal's number (EXP CC 64), it is the pedal: still no chord */
        reset();
        px_preset_t before;
        PRESET.type[PX_B_SYN] = PX_SYN_PAD; PRESET.on[PX_B_SYN] = 1; before = PRESET;
        midi_enqueue(cc(0, 64, 127), 1); midi_enqueue(cc(0, 64, 0), 2); midi_enqueue(cc(0, 64, 64), 3); midi_enqueue(cc(0, 64, 63), 4);
        px_midi_service();
        const int none = pad_presses == 0 && exp_n == 0 && !memcmp(&before, &PRESET, sizeof before);
        px_g6.exp_cc = 64u;
        midi_enqueue(cc(0, 64, 127), 5); px_midi_service();
        ok(none && pad_presses == 0 && exp_n == 1 && exp_last == 127 && !memcmp(&before, &PRESET, sizeof before),
           "CC 64: no PAD chord caught any more, the sound unchanged; as EXP CC, the expression pedal");
    }
    {   /* CC 116: a tap of the tempo before beta 60; now nothing (a switch whose job is TAP taps it: ui.h ui_sw_do -> px_midi_tap,
         * below). The pedal's MIDI OUT is as before: a note value goes out as 127 */
        reset();
        PRESET.type[PX_B_DELAY] = PX_DLY_DIGITAL;
        px_midi_service(); while (pop_out()) { }        /* (the type change goes out first) */
        const uint8_t time0 = PRESET.p[PX_B_DELAY][0];
        const uint32_t seq0 = pxt.seq;
        const float ms0 = pxt.ms;
        midi_enqueue(cc(0, 116, 127), 1000); midi_enqueue(cc(0, 116, 0), 1100); midi_enqueue(cc(0, 116, 127), 1500);
        midi_enqueue(cc(0, 116, 127), 1900); px_midi_service();
        ok(pxt.seq == seq0 && pxt.ms == ms0 && tap_notes == 0 && PRESET.p[PX_B_DELAY][0] == time0 && pop_out() == 0,
           "CC 116: no tap of the tempo any more (the tempo and TIME as they were, no TEMPO note)");
        /* the taps themselves (px_midi_tap, as a switch's TAP job does them; ettorebox beta 55: the tempo, px_midi.h pxt, no longer
         * TIME): two set it to their interval, the downbeat on the second, a bounce under 200 ms is ignored, the last three
         * intervals are averaged, a pause of more than 2 s starts over; TIME in ms is left as it is, the footer says the tempo */
        tap_n = 0;
        px_midi_tap(1000); px_midi_tap(1500);
        int two = pxt.ms == 500.0f && pxt.down_seq == pxt.seq && pxt.down == 1500u && tap_notes == 1;
        px_midi_tap(1550);
        int bounce = pxt.ms == 500.0f && tap_notes == 1;
        px_midi_tap(1900); px_midi_tap(2350);
        int avg = pxt.ms == 450.0f && pxt_bpm() == 133u;   /* (500 + 400 + 450) / 3 */
        px_midi_tap(5000);
        int pause = pxt.ms == 450.0f;
        px_midi_tap(5600);
        int restart = pxt.ms == 600.0f && pxt.down == 5600u;
        px_midi_service();
        ok(two && bounce && avg && pause && restart && PRESET.p[PX_B_DELAY][0] == time0 && pop_out() == 0,
           "a TAP job's taps (px_midi_tap): bounce ignored, three intervals averaged, a pause starts over, TIME as it was");
        px_midi_tap(9000); px_midi_tap(10000);
        ok(pxt.ms == 1000.0f && pxt_bpm() == 60u, "a tap at 60 BPM is 60 BPM: the tempo is not the delay's 780 ms (that halves itself)");
        /* a note value goes out as 127: never a data byte past 127 */
        reset();
        PRESET.p[PX_B_DELAY][0] = 105; px_midi_service();
        const uint32_t o = pop_out();
        ok(o != 0u && (o >> 24) == 127u && (o >> 16 & 0xFFu) < 128u, "TIME at 1/8. goes out as CC 127, a valid message");
    }
    {   /* CC 118 / 119: the next / previous preset before beta 60 (test build 39); now nothing (a switch whose job is NEXT or PREV
         * steps them) */
        reset();
        midi_enqueue(cc(0, 118, 127), 1); midi_enqueue(cc(0, 118, 0), 2); midi_enqueue(cc(0, 119, 127), 3); midi_enqueue(cc(0, 119, 127), 4);
        px_midi_service();
        ok(step_n == 0 && steps == 0 && cur_preset == 5 && mid_in_n == 4, "CC 118 / 119: no preset step any more (counted)");
    }
    {   /* SETTINGS' SWITCH on LATCH (mid_cfg.each: a button that alternates 127 and 0, one message a press). Beta 60: every message
         * of A-D is a press (its job, no release), every message of a long number recalls its scene, a HOLD job does nothing (a
         * button that latches cannot be held); CC 15 (the EQ's flip number before beta 60) does nothing either way */
        reset();
        const int was = PRESET.on[PX_B_EQ];
        midi_enqueue(cc(0, 8 + PX_B_EQ, 127), 1); px_midi_service();
        int moment = PRESET.on[PX_B_EQ] == was;
        mid_cfg.each = 1;
        midi_enqueue(cc(0, 1, 127), 2); midi_enqueue(cc(0, 1, 0), 600); px_midi_service();   /* (beta 63: 500 ms apart, not twice) */
        const int a = sw_n == 2 && sw_last == (int)PX_SW_A && hold_n == 0;
        midi_enqueue(cc(0, 53, 0), 700); px_midi_service();
        const int l = scene_n == 1 && scene_last == 2;
        px_sw_clear(px_sc.cur);
        px_sr.sw[px_sc.cur & 3u][3u * (PX_SW_A + 1u)] = (uint8_t)(PX_J_HOLD << 4 | PX_B_DELAY);
        midi_enqueue(cc(0, 2, 127), 1300); midi_enqueue(cc(0, 2, 0), 1301); px_midi_service();   /* (beta 63: apart from A's, no pair) */
        const int h = hold_n == 0 && sw_n == 2 && back_n == 0;
        midi_enqueue(cc(0, 8 + PX_B_EQ, 127), 1400); midi_enqueue(cc(0, 8 + PX_B_EQ, 0), 1401); px_midi_service();
        mid_cfg.each = 0;
        ok(moment && a && l && h && PRESET.on[PX_B_EQ] == was,
           "SWITCH LATCH: A's 127 and its 0 two presses, LONG C's 0 scene 3, a HOLD job nothing; CC 15 nothing either way");
        ok(px_midi_cfg_pack(&(px_midi_cfg_t){ .send = 1, .each = 1 }) == PXM_CFG_EACH, "LATCH is bit 7 of the settings byte");
    }
    {   /* CC 65 to 68: SCENE 1 to 4 at any value before beta 60 (test build 49); now nothing (the long presses recall them, below).
         * px_midi.h still knows them as the pedal's numbers */
        reset();
        midi_enqueue(cc(0, 66, 127), 1); midi_enqueue(cc(0, 68, 0), 2); midi_enqueue(cc(0, 65, 127), 3); px_midi_service();
        ok(scene_n == 0 && mid_in_n == 3 && px_midi_known(65) && px_midi_known(68) && !px_midi_known(69),
           "CC 65 to 68: no scene any more (counted)");
    }
    {   /* ettorebox beta 54: 126 and 127 are the pedal's own footswitches (ui.h): a controller's CC 126 or 127 is dropped */
        reset();
        px_preset_t before = PRESET;
        midi_enqueue(cc(0, 126, 127), 1); midi_enqueue(cc(0, 126, 0), 2); midi_enqueue(cc(0, 127, 127), 3); px_midi_service();
        ok(!memcmp(&before, &PRESET, sizeof before) && !sw_n && !hold_n && mid_in_n == 3,
           "CC 126 / 127: the footswitches' own numbers, a controller's dropped (counted)");
    }
    {   /* the expression pedal (test build 25). Beta 60: it has no number until SETTINGS' EXP CC is set (OFF at first): CC 117 does
         * nothing then. On 117, as every build before: every value goes to the engine, on any page, and the preset stays. On
         * another number, that one is the pedal and 117 nothing */
        reset();
        px_preset_t before = PRESET;
        midi_enqueue(cc(0, 117, 0), 1); midi_enqueue(cc(0, 117, 64), 2); midi_enqueue(cc(0, 117, 127), 3);
        px_midi_service();
        ok(px_g6.exp_cc == 0xFFu && exp_n == 0 && !memcmp(&before, &PRESET, sizeof before) && mid_in_n == 3,
           "EXP CC OFF at first (beta 60): CC 117 does nothing (counted)");
        px_g6.exp_cc = 117u;
        midi_enqueue(cc(0, 117, 0), 4); midi_enqueue(cc(0, 117, 64), 5); midi_enqueue(cc(0, 117, 127), 6);
        px_midi_service();
        int all = exp_n == 3 && exp_last == 127 && !memcmp(&before, &PRESET, sizeof before);
        ui_mode = M_TUNER;
        midi_enqueue(cc(0, 117, 30), 7); px_midi_service();
        ui_mode = M_BLOCK;
        ok(all && exp_n == 4 && exp_last == 30, "EXP CC 117: every position to the expression pedal (the tuner too), the preset unchanged");
        px_g6.exp_cc = 11u; exp_n = 0;
        midi_enqueue(cc(0, 11, 90), 8); midi_enqueue(cc(0, 117, 20), 9); px_midi_service();
        ok(exp_n == 1 && exp_last == 90 && !memcmp(&before, &PRESET, sizeof before), "EXP CC 11: CC 11 is the pedal (not SFX's flip), CC 117 nothing");
    }
    {   /* test build 51, beta 56: a two-job pedal, the scene's (px_midi.h px_sr.sw, PX_E_DUAL): its block off, the volume (CC 117,
         * along the pedal's own travel: SETTINGS' EXP HEEL and EXP TOE); on, a WAH's sweep as the expression pedal (from the
         * setting's heel and toe), another setting as itself. (Beta 60: EXP CC set to 117) */
        reset();
        px_g6.exp_cc = 117u;
        cur_preset = 3; load_preset(3);
        PRESET.type[PX_B_SFX] = PX_SFX_WAH; PRESET.on[PX_B_SFX] = 0;
        exp_set(0, PX_B_SFX, 0, 1, 20, 80);
        px_g6.exp_lo = 3; px_g6.exp_hi = 120;          /* (a pedal that sends 3 to 120) */
        px_preset_t before = PRESET; exp_n = 0; exp_last = -1;
        midi_enqueue(cc(0, 117, 3), 1); px_midi_service();
        const int heel = exp_last;
        midi_enqueue(cc(0, 117, 120), 2); px_midi_service();
        ok(exp_n == 2 && heel == 0 && exp_last == 127 && !memcmp(&before, &PRESET, sizeof before),
           "a two-job pedal, its block off: the volume (CC 117 to the engine), its heel silence, its toe full, the preset unchanged");
        PRESET.on[PX_B_SFX] = 1; before = PRESET;
        midi_enqueue(cc(0, 117, 3), 3); px_midi_service();
        const int w0 = exp_last;
        midi_enqueue(cc(0, 117, 120), 4); px_midi_service();
        ok(exp_n == 4 && w0 == pxm_to_cc(20) && exp_last == pxm_to_cc(80) && !memcmp(&before, &PRESET, sizeof before),
           "its block on (a WAH): the wah's sweep as the expression pedal, from the heel's 20 to the toe's 80, the preset unchanged");
        exp_set(0, PX_B_MOD, 0, 1, 0, 100);
        PRESET.on[PX_B_MOD] = 1; exp_n = 0;
        midi_enqueue(cc(0, 117, 120), 5); px_midi_service();
        const int set = PRESET.p[PX_B_MOD][0] == 100 && exp_n == 0;
        PRESET.on[PX_B_MOD] = 0;
        midi_enqueue(cc(0, 117, 3), 6); px_midi_service();
        ok(set && exp_n == 1 && exp_last == 0 && PRESET.p[PX_B_MOD][0] == 100 && px_sw_dual(0) == PX_B_MOD,
           "on another setting (MOD's): on, the setting itself; off, the volume");
        exp_set(0, PX_B_DELAY, 2, 0, 30, 70);          /* (one job: DELAY's third setting, 30 at the heel, 70 at the toe) */
        PRESET.on[PX_B_DELAY] = 0; exp_n = 0;
        midi_enqueue(cc(0, 117, 3), 7); px_midi_service();
        const int lo = PRESET.p[PX_B_DELAY][2] == 30;
        midi_enqueue(cc(0, 117, 120), 8); px_midi_service();
        ok(lo && PRESET.p[PX_B_DELAY][2] == 70 && exp_n == 0 && px_sw_dual(0) < 0,
           "a setting, one job: 30 at the heel, 70 at the toe, its block off or not, never the volume");
        ui_mode = M_MIDI;                              /* (a setting is the sound: not while SETTINGS' page is open) */
        midi_enqueue(cc(0, 117, 3), 9); px_midi_service();
        ui_mode = M_CHAIN;
        ok(PRESET.p[PX_B_DELAY][2] == 70, "a setting, one job: not changed while SETTINGS' page is open");
        px_sr.sw[1][PX_SW_EXP] = (uint8_t)(PX_E_NONE << 4); px_sr.flags |= 0x20u;   /* (scene 2: the pedal does nothing) */
        px_sc.cur = 1; before = PRESET;
        midi_enqueue(cc(0, 117, 60), 10); px_midi_service();
        const int none = exp_n == 0 && !memcmp(&before, &PRESET, sizeof before);
        px_sc.cur = 2;                                 /* (scene 3, none of its own: the pedal's own, the volume here) */
        midi_enqueue(cc(0, 117, 60), 11); px_midi_service();
        ok(none && exp_n == 1 && exp_last == px_midi_travel(60, 3, 120), "scene 2's pedal: nothing; scene 3 without its own: the pedal's own");
        px_sc.cur = 0;
    }
    {   /* ettorebox beta 55: the WAH's AUTO OFF (px_midi.h px_aw_*). Switched on with AUTO OFF set, a move of the pedal (3 or more of
         * its own value) brings the wah in at once; still for the time, it rests (the main loop's px_aw_tick); a jitter of 1 or 2
         * does not hold it; a pedal learned on PEDAL, plain or two-job, acts as CC 117. Switched off, or on OFF, nothing; a WHAMMY
         * that is on, or a two-job pedal that is another block's, keeps the pedal. Never a change to the preset itself. (Beta 60:
         * EXP CC set to 117) */
        reset();
        px_g6.exp_cc = 117u;
        cur_preset = 3; load_preset(3);
        PRESET.type[PX_B_SFX] = PX_SFX_WAH; PRESET.on[PX_B_SFX] = 1; PRESET.p[PX_B_SFX][4] = 10;   /* (1.0 S) */
        PRESET.on[PX_B_PITCH] = 0;
        aw_live = aw_kick = 0; aw_ref = 0xFFu;
        px_midi_service(); while (pop_out()) { }
        px_preset_t before = PRESET;
        midi_enqueue(cc(0, 117, 40), 1000); px_midi_service();
        const int in1 = aw_live && aw_kick && aw_t == 1000u;
        aw_kick = 0;
        midi_enqueue(cc(0, 117, 41), 1500); midi_enqueue(cc(0, 117, 42), 1600); midi_enqueue(cc(0, 117, 38), 1700); px_midi_service();
        px_aw_tick(1999u, cur_preset, &PRESET);
        const int held = aw_live && aw_t == 1000u && !aw_kick;
        px_aw_tick(2000u, cur_preset, &PRESET);
        ok(in1 && held && !aw_live && !memcmp(&before, &PRESET, sizeof before) && pop_out() == 0,
           "AUTO OFF: a move brings the wah in at once, a jitter of 2 does not hold it, still for 1.0 S it rests; the preset as it was");
        midi_enqueue(cc(0, 117, 45), 3000); px_midi_service();
        const int again = aw_live && aw_kick && aw_t == 3000u;
        aw_kick = 0;
        midi_enqueue(cc(0, 117, 47), 3500); midi_enqueue(cc(0, 117, 48), 3900); px_midi_service();
        px_aw_tick(4899u, cur_preset, &PRESET);
        const int slow = aw_live && aw_t == 3900u && !aw_kick;
        px_aw_tick(4900u, cur_preset, &PRESET);
        ok(again && slow && !aw_live, "AUTO OFF: the next move brings it back; a slow sweep counts (3 from the last counted), and holds it");
        PRESET.on[PX_B_SFX] = 0; exp_n = 0;
        midi_enqueue(cc(0, 117, 10), 6000); px_midi_service();
        const int off = !aw_live && exp_n == 1 && exp_last == 10;
        PRESET.on[PX_B_SFX] = 1; PRESET.p[PX_B_SFX][4] = 0;
        midi_enqueue(cc(0, 117, 90), 6100); px_midi_service();
        const int noauto = !aw_live;
        PRESET.p[PX_B_SFX][4] = 10; PRESET.on[PX_B_PITCH] = 1; PRESET.type[PX_B_PITCH] = PX_PIT_WHAMMY;
        midi_enqueue(cc(0, 117, 30), 6200); px_midi_service();
        const int wham = !aw_live;
        PRESET.on[PX_B_PITCH] = 0;
        ok(off && noauto && wham, "AUTO OFF: the wah switched off, nothing (the pedal is the volume); on OFF, nothing; a WHAMMY on keeps the pedal");
        exp_set(0, PX_B_SFX, 0, 0, 0, 100);            /* (the scene's pedal on the WAH's PEDAL) */
        midi_enqueue(cc(0, 117, 20), 8000); px_midi_service();
        const int plain = aw_live && aw_t == 8000u;
        aw_live = 0;
        exp_set(0, PX_B_SFX, 0, 1, 20, 80);
        before = PRESET; exp_n = 0;
        midi_enqueue(cc(0, 117, 60), 8100); px_midi_service();
        const int dual = aw_live && aw_t == 8100u && exp_n == 1 && !memcmp(&before, &PRESET, sizeof before);
        aw_live = 0;
        exp_set(0, PX_B_MOD, 0, 1, 0, 100);
        midi_enqueue(cc(0, 117, 100), 8200); px_midi_service();
        const int other = !aw_live && px_sw_dual(0) == PX_B_MOD;
        ok(plain && dual && other, "AUTO OFF: the scene's pedal on PEDAL acts so, plain or two-job; a two-job pedal on another block keeps it");
        memset(&px_sr, 0, sizeof px_sr); px_midi_dual_sync(cur_preset);
        midi_enqueue(cc(0, 117, 20), 9000); px_midi_service();
        const int live9 = aw_live;
        cur_preset = 4;
        px_aw_tick(9001u, cur_preset, &PRESET);
        const int other_slot = !aw_live;
        cur_preset = 3;
        midi_enqueue(cc(0, 117, 60), 9100); px_midi_service();
        PRESET.type[PX_B_SFX] = PX_SFX_AUTOWAH;
        px_aw_tick(9101u, cur_preset, &PRESET);
        ok(live9 && other_slot && !aw_live, "AUTO OFF: another preset starts at rest; a preset without that WAH rests it at the next pass");
        px_g6.exp_cc = 0xFFu; exp_n = 0; aw_live = aw_kick = 0;
        midi_enqueue(cc(0, 117, 90), 9200); px_midi_service();
        ok(!aw_live && exp_n == 0, "AUTO OFF: EXP CC OFF, CC 117 brings no wah in (beta 60)");
        aw_live = aw_kick = 0; aw_ref = 0xFFu;
    }
    {   /* ettorebox beta 60: the Chocolate's A-D (SETTINGS' CHOC A-D, CC 1-4 at first; px_midi_io.h). A press (64 and up) does its
         * job in the scene playing at once (ui.h ui_sw_do): no wait, and no scene however long it is held (the pedal times
         * nothing). Its release (below 64) is only HOLD's let-go (ui.h ui_sw_hold gives back only what a HOLD press took). The long
         * presses, as the Chocolate itself sends them (LONG A-D, CC 51-54 at first): scene 1-4 at the press, the release nothing.
         * On SAVE, the tuner, MOVE and SETTINGS' page a press and a long press do nothing, a release still lets go. A on another
         * number: that one is A's, CC 1 nothing; LONG A on another, LONG D OFF */
        reset();
        const px_preset_t before = PRESET;
        fake_ms = 1000; midi_enqueue(cc(0, 1, 127), 1000); px_midi_service();
        const int at_once = sw_n == 1 && sw_last == (int)PX_SW_A && hold_n == 0 && scene_n == 0;
        fake_ms = 1200; midi_enqueue(cc(0, 1, 0), 1200); px_midi_service();
        ok(at_once && sw_n == 1 && hold_n == 1 && hold_last == (int)PX_SW_A && hold_d == 0 && scene_n == 0 &&
           !memcmp(&before, &PRESET, sizeof before) && mid_in_n == 2 && mid_last[1] == 1 && mid_last[2] == 0,
           "CHOC A: its job at the press, at once; the release only a HOLD's let-go; no scene; both counted");
        fake_ms = 2000; midi_enqueue(cc(0, 4, 127), 2000); px_midi_service();
        fake_ms = 2600; px_midi_service(); fake_ms = 3500; px_midi_service();
        const int held = sw_n == 2 && sw_last == (int)PX_SW_A + 3 && scene_n == 0;
        fake_ms = 3600; midi_enqueue(cc(0, 4, 0), 3600); px_midi_service();
        ok(held && sw_n == 2 && scene_n == 0 && hold_n == 2 && hold_last == (int)PX_SW_A + 3 && hold_d == 0,
           "CHOC D held 1.6 s: its job once, at the press; no scene (nothing timed on the pedal); its release a let-go");
        midi_enqueue(cc(0, 51, 127), 3700); px_midi_service();
        const int la = scene_n == 1 && scene_last == 0;
        midi_enqueue(cc(0, 51, 0), 3800); midi_enqueue(cc(0, 54, 127), 3900); midi_enqueue(cc(0, 54, 0), 4000); px_midi_service();
        ok(la && scene_n == 2 && scene_last == 3 && sw_n == 2 && hold_n == 2 && !memcmp(&before, &PRESET, sizeof before),
           "LONG A (CC 51): scene 1, LONG D (CC 54): scene 4, at the press; their releases nothing (no job, no let-go)");
        {
            static const uint32_t BUSY[4] = {M_SAVE, M_TUNER, M_MOVE, M_MIDI};
            int busy = 1;
            for (uint32_t i = 0; i < 4u; i++) {
                const int s0 = sw_n, c0 = scene_n, h0 = hold_n;
                ui_mode = BUSY[i];
                midi_enqueue(cc(0, 2, 127), 4100); midi_enqueue(cc(0, 52, 127), 4200); px_midi_service();
                midi_enqueue(cc(0, 2, 0), 4300); px_midi_service();
                busy &= sw_n == s0 && scene_n == c0 && hold_n == h0 + 1 && hold_last == (int)PX_SW_A + 1 && hold_d == 0;
            }
            ui_mode = M_CHAIN;
            ok(busy, "on SAVE, the tuner, MOVE and SETTINGS' page: a press and a long press nothing; a release still lets go");
        }
        px_g6.choc[0] = 20u + PX_B_EQ;                 /* (A on the EQ's ON number: A's, not the EQ's) */
        const uint8_t eq = PRESET.on[PX_B_EQ];
        const int s1 = sw_n;
        midi_enqueue(cc(0, 20 + PX_B_EQ, 127), 6000); midi_enqueue(cc(0, 20 + PX_B_EQ, 0), 6100); px_midi_service();
        const int took = sw_n == s1 + 1 && sw_last == (int)PX_SW_A && PRESET.on[PX_B_EQ] == eq;
        midi_enqueue(cc(0, 1, 127), 6200); midi_enqueue(cc(0, 1, 0), 6300); px_midi_service();
        ok(took && sw_n == s1 + 1 && PRESET.on[PX_B_EQ] == eq, "CHOC A on another number (the EQ's ON): that number is A's, the EQ untouched; CC 1 nothing");
        px_g6.choc[0] = 1u;
        px_g6.lng[0] = 90u; px_g6.lng[3] = 0xFFu;      /* (LONG A on CC 90, LONG D OFF) */
        const int c1 = scene_n;
        midi_enqueue(cc(0, 90, 127), 6400); px_midi_service();
        const int l90 = scene_n == c1 + 1 && scene_last == 0;
        midi_enqueue(cc(0, 51, 127), 6500); midi_enqueue(cc(0, 54, 127), 6600); px_midi_service();
        ok(l90 && scene_n == c1 + 1 && sw_n == s1 + 1, "LONG A on CC 90: CC 90 recalls scene 1, CC 51 nothing; LONG D OFF: CC 54 nothing");
        px_g6.lng[0] = 51u; px_g6.lng[3] = 54u;
        {   /* ettorebox beta 59: B's job HOLD (the DELAY): down at its press, at once; let go at its release; held long, no scene.
             * Let go on SETTINGS' page: still let go; a press there: nothing */
            px_sw_clear(px_sc.cur);
            px_sr.sw[px_sc.cur & 3u][3u * (PX_SW_A + 1u)] = (uint8_t)(PX_J_HOLD << 4 | PX_B_DELAY);
            hold_n = 0; const int sn0 = scene_n, sw0 = sw_n;
            fake_ms = 7000; midi_enqueue(cc(0, 2, 127), 7000); px_midi_service();
            const int down = hold_n == 1 && hold_d == 1 && hold_last == (int)PX_SW_A + 1;
            fake_ms = 7800; px_midi_service();
            const int no_scene = scene_n == sn0;
            fake_ms = 8000; midi_enqueue(cc(0, 2, 0), 8000); px_midi_service();
            ok(down && no_scene && hold_n == 2 && hold_d == 0 && hold_last == (int)PX_SW_A + 1 && sw_n == sw0,
               "CHOC B's job HOLD: down at its press, let go at its release; held 1 s, no scene and no other job");
            midi_enqueue(cc(0, 2, 127), 8100); px_midi_service();
            ui_mode = M_MIDI;
            midi_enqueue(cc(0, 2, 0), 8200); midi_enqueue(cc(0, 2, 127), 8300); px_midi_service();
            ui_mode = M_CHAIN;
            ok(hold_n == 4 && hold_d == 0 && sw_n == sw0, "HOLD let go on SETTINGS' page: let go all the same; a press there: nothing");
            midi_enqueue(cc(0, 2, 0), 8400); px_midi_service();
            px_sr.flags = 0;
        }
        fake_ms = 0;
    }
    {   /* ettorebox beta 63: a double tap (SETTINGS' DOUBLE TAP PREV and DOUBLE TAP NEXT: which button, none at first; px_midi.h
         * px_twice_press). The Chocolate keeps A+B and C+D for its banks and sends nothing for them, so the button chosen for the
         * previous preset pressed twice less than 500 ms apart steps back, the next's forward. The first press does its job at
         * once, kept (ui_choc_keep); the second takes it back (ui_choc_back), no job of its own. Releases between them change
         * nothing. 500 ms or more apart, another button between, a button not chosen (the user's D, the tempo's tap), or a job
         * that wants each press (TAP, a preset step, HOLD): each press its own job. On SETTINGS' page: nothing */
        reset();
        midi_enqueue(cc(0, 1, 127), 10000); midi_enqueue(cc(0, 1, 0), 10100); midi_enqueue(cc(0, 1, 127), 10300);
        midi_enqueue(cc(0, 1, 0), 10400); px_midi_service();
        ok(px_twice_btn(PX_G6_TWP) == 0u && px_twice_btn(PX_G6_TWN) == 0u && sw_n == 2 && back_n == 0 && step_n == 0 && hold_n == 2,
           "no button at first: A twice, each its own job");
        px_twice_set(PX_G6_TWP, 1u); px_twice_set(PX_G6_TWN, 3u);
        ok(px_g6.flags == (1u << PX_G6_TWP | 3u << PX_G6_TWN), "A for the previous preset, C for the next: flags' bits 2-4 and 5-7");
        int s0 = sw_n, h0 = hold_n;
        midi_enqueue(cc(0, 1, 127), 11000); midi_enqueue(cc(0, 1, 0), 11100); midi_enqueue(cc(0, 1, 127), 11300); px_midi_service();
        ok(sw_n == s0 + 1 && sw_last == (int)PX_SW_A && keep_last == (int)PX_SW_A && back_n == 1 && step_n == 1 && steps == -1,
           "A twice 300 ms apart: A's job, taken back; the previous preset, no second job");
        midi_enqueue(cc(0, 1, 0), 11400); px_midi_service();
        ok(sw_n == s0 + 1 && step_n == 1 && hold_n == h0 + 2, "A twice: its releases only a HOLD's let-go");
        midi_enqueue(cc(0, 3, 127), 12000); midi_enqueue(cc(0, 3, 0), 12150); midi_enqueue(cc(0, 3, 127), 12490); px_midi_service();
        ok(sw_n == s0 + 2 && sw_last == (int)PX_SW_A + 2 && back_n == 2 && step_n == 2 && steps == 0,
           "C twice 490 ms apart: C's job taken back, the next preset");
        s0 = sw_n;
        midi_enqueue(cc(0, 4, 127), 13000); midi_enqueue(cc(0, 4, 127), 13200); midi_enqueue(cc(0, 2, 127), 13500);
        midi_enqueue(cc(0, 2, 127), 13600); px_midi_service();
        ok(sw_n == s0 + 4 && back_n == 2 && step_n == 2, "D and B, chosen for neither, twice: each press its own job");
        midi_enqueue(cc(0, 1, 127), 14000); midi_enqueue(cc(0, 1, 127), 14500); px_midi_service();
        ok(sw_n == s0 + 6 && back_n == 2 && step_n == 2, "A twice 500 ms apart: each its own job");
        midi_enqueue(cc(0, 3, 127), 15000); midi_enqueue(cc(0, 3, 127), 15100); midi_enqueue(cc(0, 3, 127), 15200); px_midi_service();
        ok(sw_n == s0 + 8 && back_n == 3 && step_n == 3 && steps == 1, "C three times: the first two the next preset, the third a press of its own");
        midi_enqueue(cc(0, 1, 127), 16000); midi_enqueue(cc(0, 3, 127), 16010); midi_enqueue(cc(0, 1, 127), 16300); px_midi_service();
        ok(sw_n == s0 + 11 && back_n == 3 && step_n == 3, "A, C, A: no double tap, each its own job");
        midi_enqueue(cc(0, 4, 127), 16400); midi_enqueue(cc(0, 1, 127), 16500); px_midi_service();
        ok(sw_n == s0 + 13 && back_n == 3 && step_n == 3, "A, then D, then A 200 ms after the first: D between, no double tap");
        {   /* (a job that wants each press: twice is its own, no double tap) */
            px_g6.base[3u * (PX_SW_A + 2u)] = (uint8_t)(PX_J_TAP << 4);
            px_g6.base[3u * PX_SW_A] = (uint8_t)(PX_J_HOLD << 4 | PX_B_DELAY);
            s0 = sw_n; h0 = hold_n;
            midi_enqueue(cc(0, 3, 127), 17000); midi_enqueue(cc(0, 3, 0), 17050); midi_enqueue(cc(0, 3, 127), 17200); px_midi_service();
            const int tap = sw_n == s0 + 2 && back_n == 3 && step_n == 3;
            midi_enqueue(cc(0, 1, 127), 18000); midi_enqueue(cc(0, 1, 0), 18100); midi_enqueue(cc(0, 1, 127), 18200); px_midi_service();
            const int hold = sw_n == s0 + 2 && hold_n == h0 + 4 && hold_last == (int)PX_SW_A && hold_d == 1 && back_n == 3 && step_n == 3;
            midi_enqueue(cc(0, 1, 0), 18300); px_midi_service();
            ok(tap && hold && !px_twice_ok(PX_J_NEXT) && !px_twice_ok(PX_J_PREV) && px_twice_ok(PX_J_SCENE) && px_twice_ok(PX_J_BOOST),
               "C on TAP, A on HOLD pressed twice: each press its own job; a preset step's button the same");
            memset(px_g6.base + 3u * PX_SW_A, 0, 12u);
        }
        px_twice_set(PX_G6_TWN, 1u);
        ok(px_twice_btn(PX_G6_TWP) == 0u && px_twice_btn(PX_G6_TWN) == 1u, "A chosen for the next preset too: the previous's row OFF");
        s0 = sw_n;
        midi_enqueue(cc(0, 1, 127), 19000); midi_enqueue(cc(0, 1, 127), 19200); midi_enqueue(cc(0, 3, 127), 19300);
        midi_enqueue(cc(0, 3, 127), 19400); px_midi_service();
        ok(sw_n == s0 + 3 && back_n == 4 && step_n == 4 && steps == 2, "A twice now the next preset; C, chosen for neither, its own job");
        px_g6.flags = (uint8_t)(7u << PX_G6_TWP | 5u << PX_G6_TWN);
        ok(px_twice_btn(PX_G6_TWP) == 0u && px_twice_btn(PX_G6_TWN) == 0u, "a value past D in the flags: no button");
        px_g6.flags = 0; px_twice_set(PX_G6_TWP, 1u); px_twice_set(PX_G6_TWN, 3u);
        ui_mode = M_MIDI;
        midi_enqueue(cc(0, 1, 127), 20000); midi_enqueue(cc(0, 1, 127), 20100); px_midi_service();
        ui_mode = M_CHAIN;
        ok(sw_n == s0 + 3 && back_n == 4 && step_n == 4, "on SETTINGS' page: no job, no double tap");
        mid_cfg.each = 1;                                /* (SWITCH LATCH: every message a press, twice the same) */
        midi_enqueue(cc(0, 3, 127), 21000); midi_enqueue(cc(0, 3, 0), 21250); px_midi_service();
        mid_cfg.each = 0;
        ok(sw_n == s0 + 4 && back_n == 5 && step_n == 5 && steps == 3, "SWITCH LATCH: C's 127 and its 0 250 ms apart, the next preset");
    }
    {   /* test build 41: the Chocolate by cable (SETTINGS' USB PORT on FOOTSW). chip/usb_host.c puts its packets in usb.c's ring
         * (source 1), so they act as a computer's; nothing is sent to it; while it is connected Bluetooth's musical messages are
         * not read (a Chocolate linked both ways would act twice); lost, Bluetooth is read again; back on COMPUTER the pedal's
         * changes go out as before. (Beta 60: A at its press, B's long press scene 2) */
        reset();
        px_usb_foot = 1; px_uh.st = PXU_OK;
        midi_enqueue(pc(0, 11), 1); px_midi_service();
        int pcok = cur_preset == 11;
        midi_enqueue(cc(0, 1, 127), 2); px_midi_service();
        int pressed = sw_n == 1 && sw_last == (int)PX_SW_A;
        midi_enqueue(cc(0, 1, 0), 3); midi_enqueue(cc(0, 52, 127), 4); midi_enqueue(cc(0, 52, 0), 5); px_midi_service();
        ok(pcok && pressed && sw_n == 1 && scene_n == 1 && scene_last == 1,
           "FOOTSW: the cable's Program Change, A at its press and B's long press (scene 2) act as a computer's");
        cur_preset = 9; load_preset(9); PRESET.on[PX_B_DELAY] ^= 1;   /* the pedal's own changes, SEND on */
        px_midi_service();
        ok(pop_out() == 0 && mid_usb_up == 0, "FOOTSW: nothing is sent to the footswitch, and no computer is shown on SETTINGS");
        uint8_t ble_a[] = {0x80, 0x80, 0xB0, 1, 127};
        px_midi_ble_write(ble_a, sizeof ble_a); px_midi_service();
        ok(sw_n == 1 && ble_in_r == ble_in_w, "connected by cable: Bluetooth's Control Change (A's press) is not read, its ring emptied");
        px_uh.st = PXU_LOST;
        px_midi_ble_write(ble_a, sizeof ble_a); px_midi_service();
        ok(sw_n == 2 && sw_last == (int)PX_SW_A, "the cable's footswitch lost: Bluetooth's is read again (the spare)");
        px_usb_foot = 0; px_uh.st = PXU_OFF;
        px_midi_service(); (void)pop_out();
        cur_preset = 12; load_preset(12);
        px_midi_service();
        ok(pop_out() == pc(0, 12) && pop_out() == 0, "COMPUTER again: a preset change on the pedal is sent, as before");
    }
    {   /* ettorebox beta 56, beta 60: the boost from a controller. CC 69 does nothing any more. Beta 62: the boost is a switch's
         * job (the base's or a scene's, ui.h ui_sw_do; up to beta 61 SETTINGS' BOOST SWITCH): the Chocolate's A on the base's
         * BOOST is its press, at once, as any job; its release nothing but a HOLD's; its long press (CC 51) scene 1; on SETTINGS'
         * page a press does nothing; SWITCH LATCH: every message its job */
        reset();
        midi_enqueue(cc(0, PXM_CC_BOOST, 127), 1); px_midi_service();
        const int on69 = px_boost;
        px_boost = 1;
        midi_enqueue(cc(0, PXM_CC_BOOST, 0), 2); px_midi_service();
        ok(!on69 && px_boost, "boost: CC 69 does nothing any more (127 not on, 0 not off)");
        px_boost = 0;
        px_g6.base[3u * PX_SW_A] = (uint8_t)(PX_J_BOOST << 4);   /* (CHOC A, on CC 1: the base's BOOST) */
        fake_ms = 3; midi_enqueue(cc(0, 1, 127), 3); px_midi_service();
        const int at_press = sw_n == 1 && sw_last == (int)PX_SW_A && px_sw_job(px_sc.cur, PX_SW_A) == PX_J_BOOST;
        fake_ms = 4; midi_enqueue(cc(0, 1, 0), 4); px_midi_service();
        ok(at_press && sw_n == 1 && scene_n == 0, "boost: CHOC A on the base's BOOST: its job at the press, at once; the release nothing");
        fake_ms = 1000; midi_enqueue(cc(0, 51, 127), 1000); fake_ms = 1700; midi_enqueue(cc(0, 51, 0), 1700); px_midi_service();
        ok(sw_n == 1 && scene_n == 1 && scene_last == 0, "boost: A's long press (CC 51): scene 1, no job");
        ui_mode = M_MIDI;
        midi_enqueue(cc(0, 1, 127), 2000); px_midi_service();
        ui_mode = M_CHAIN;
        midi_enqueue(cc(0, 1, 0), 2100); px_midi_service();
        const int page = sw_n == 1;
        mid_cfg.each = 1;
        midi_enqueue(cc(0, 1, 127), 2200); midi_enqueue(cc(0, 1, 0), 2800); px_midi_service();   /* (beta 63: 500 ms apart, not twice) */
        mid_cfg.each = 0;
        ok(page && sw_n == 3, "boost: on SETTINGS' page A's press nothing; SWITCH LATCH: 127 its job, 0 its job again (on, off)");
        px_boost = 1; px_g6.flags = 0; PX_BOOST_KEEP();
        const int gone = !px_boost;
        px_boost = 1; px_g6.flags = PX_G6_KEEP; PX_BOOST_KEEP();
        ok(gone && px_boost, "boost: a preset loaded switches it off, unless BOOST STAYS is on");
        px_boost = 0; px_g6 = PX_G6_DEF; fake_ms = 0;
    }
#endif
    printf("\n%s\n", failed ? "MIDI glue tests FAILED" : "all MIDI glue tests passed");
    return failed ? 1 : 0;
}
