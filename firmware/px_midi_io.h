/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — musical MIDI over USB: the glue between usb.c's rings and the pedal (docs/MIDI.md).
 *
 * usb.c (felucca-bsp, unchanged) puts the channel voice messages and the clock / transport bytes of the host into
 * midi_in_q (4-byte USB-MIDI event packets, with the millisecond they arrived) and sends what is put in midi_out_q.
 * SysEx never takes this road: it goes to the update code (ota.c) and the editor (px_editor.h) only. Test build 41 (the
 * Bluetooth audio image): with SETTINGS' USB PORT on FOOTSW, felucca-bsp's host (chip/usb_host.c) puts a footswitch's channel
 * messages in the same ring, so a Chocolate by cable is read as a computer is; nothing is sent back to it then (px_usbhost.h).
 * The including file provides px_midi.h, usb.c's rings, PRESET, cur_preset, load_preset, master_vol, ui_mode / ui_item /
 * ui_nitems (ui.h), st_midi, st_usb and st_commit (px_store.h), and ms_now; in the Bluetooth audio image (PX_OWN_FX) also
 * ui_pad_on (ui.h) and PX_PAD_PRESS (openpocket.c), for CC 64; CC 116 is a tap of the tempo (px_midi.h); PX_EXP_SET (openpocket.c)
 * for CC 117, the expression pedal.
 *
 * The ring must be emptied: usb.c leaves the host's USB packet unread (NAK) while the ring is nearly full, and the
 * editor's and installer's SysEx come in the same packets. Nothing drained it before this file.
 */
#pragma once

#if PX_OWN_FX && !defined(PXM_STEP)
#define PXM_STEP(dd) ui_preset_step(dd)    /* test build 39: CC 118 / 119, as the footswitches (ui.h) */
#endif
#if PX_OWN_FX && !defined(PXM_SCENE)
#define PXM_SCENE(n) ui_scene_recall(n)    /* test build 49: CC 65 to 68, a scene (ui.h) */
#endif
#if PX_OWN_FX && !defined(PX_SW_DO)
#define PX_SW_DO(i, ms) ui_sw_do(i, ms)    /* ettorebox beta 56: a switch's job in the scene playing (ui.h) */
#endif
#if PX_OWN_FX && !defined(PX_SW_HOLD)
#define PX_SW_HOLD(i, d) ui_sw_hold(i, d)  /* ettorebox beta 59: HOLD, a switch down (d 1) or let go (0) (ui.h) */
#endif

static px_midi_tx_t mid_tx;
static px_midi_clock_t mid_clk;

static void midi_persist(void)                  /* the page's HOME: save the settings (the sound is not touched) */
{
    st_midi = px_midi_cfg_pack(&mid_cfg);
    st_usb = (uint8_t)((st_usb & ~1u) | (px_ua_on & 1u));   /* v42: USB AUDIO (px_usb.h then presents the device anew) */
#if PX_OWN_FX
    st_usb = (uint8_t)((st_usb & ~PX_ST_OUT_MASK) | (px_out_mode << PX_ST_OUT_SH));   /* test build 42: OUTPUT */
    st_usb = (uint8_t)((st_usb & 0x0Du) | (px_vol_at ? PX_ST_VOLAT : 0u) | (uint32_t)px_live << 4 |
                       (px_sc_rule ? PX_ST_SCRULE : 0u) | (px_sc_feet ? PX_ST_SCFEET : 0u));   /* test build 47: PLAY VIEW; 49:
                                                    * of three, the scenes' two rows; 51: VOL PEDAL */
#endif
    ft_box(0, 186, 240, "SAVING...", &FT_MD, UI_ACC, UI_BG, 1);
    if (st_ok) (void)st_commit();
}

#if PX_OWN_FX
static void learn_persist(void)                 /* test build 46: a control learned or cleared on a block page, to the store
                                                 * (as a save: the sound itself is not touched) */
{
    if (st_ok) (void)st_commit();
}
#endif

#if OP_BLE_TEST
/* what a Bluetooth write leaves here (px_midi_ble_write) goes through the same px_midi_in as USB. The writer is the Bluetooth
 * stack's task, which runs from the main loop (ble_poll), so nothing here races: a full ring only drops what does not fit.
 * With ED_BT (the Bluetooth audio image) the write's SysEx also goes to the web editor (px_editor.h ed_bt_write), which
 * the including file has included before this one, kept for the LE link it came on (px_midi_ble_write_link: two links at once
 * since test build 27). The musical messages of every link share one reader: a Chocolate's message starts with its timestamp
 * and status, so it reads the same whatever another link left half done; only SysEx is kept between writes. */
#include "px_ble_midi.h"
#define BLE_MQ 32u
static uint32_t ble_in_q[BLE_MQ], ble_in_w, ble_in_r;
static px_blem_t ble_parse;
#if ED_BT
static void px_midi_ble_write_link(uint32_t link, const uint8_t *p, uint32_t n)   /* (link: the LE link it came on) */
#else
static void px_midi_ble_write(const uint8_t *p, uint32_t n)
#endif
{
    uint32_t pkt[BLE_MQ], got = px_blem_parse(&ble_parse, p, n, pkt, BLE_MQ), i;
    for (i = 0; i < got && ble_in_w - ble_in_r < BLE_MQ; i++) ble_in_q[ble_in_w++ % BLE_MQ] = pkt[i];
#if ED_BT
    ed_bt_write(link, p, n);   /* the Bluetooth audio image: the same write's SysEx, for the web editor (px_editor.h), kept for
                                * its link: two links' writes may come in turns, the musical messages of both reach the pedal */
#endif
}
#if ED_BT
static void px_midi_ble_write(const uint8_t *p, uint32_t n) { px_midi_ble_write_link(0u, p, n); }   /* (the first link's) */
#endif
#endif

/* one received event packet, from either road; *touched: the sound changed */
#if PX_OWN_FX
/* ettorebox beta 56: the Chocolate's A-D (px_midi.h px_g6.choc): a press waits; let go within PXM_HOLD_MS, a tap: its job in
 * the scene playing (px_midi.h px_sr.sw), or the boost if it is the boost's switch; held that long, scene 1-4 once, in every
 * preset (px_midi_service), and the release is nothing. One button held at a time. They must be momentary (127 pressed, 0 let
 * go: the Chocolate's mode 4, Press-Release). Beta 59: a button whose job is HOLD acts at its press and again at its release,
 * no scene (mh_fired 2) */
static uint8_t mh_src = 0xFFu, mh_dst, mh_fired;       /* the button held (its number, 0xFF none), its scene, done */
static uint32_t mh_t;                                  /* the press's time (PXM_MS) */
#endif
static PXM_SMALL void px_midi_in(uint32_t pkt, uint32_t ms, int free_ui, int *touched)   /* (beta 55: out of line, PXM_SMALL) */
{
    px_midi_msg_t m = px_midi_decode(&mid_cfg, pkt);
    if (m.type == PXM_IGNORE) return;
    if (m.type == PXM_CLOCK) {
        uint32_t q = mid_cfg.clock && free_ui ? px_midi_clock_tick(&mid_clk, ms) : 0u;
#if PX_OWN_FX
        if (q && (float)q != pxt.ms) pxt_set((float)q, 0, 0u);   /* (beta 55: CLOCK > TEMPO, the note values follow it) */
#else
        if (q) {
            int v = px_dly_value_for_ms(PRESET.type[PX_B_DELAY], (float)q);
            if (PRESET.p[PX_B_DELAY][0] != v) { PRESET.p[PX_B_DELAY][0] = (uint8_t)v; *touched = 1; }
        }
#endif
        return;
    }
#if PX_OWN_FX
    if (m.type == PXM_START || m.type == PXM_STOP) {   /* (beta 55: Start is the downbeat, bar 1's) */
        px_midi_clock_reset(&mid_clk);
        if (m.type == PXM_START && mid_cfg.clock && free_ui) pxt_set(pxt.ms, 1, ms);
        return;
    }
#else
    if (m.type == PXM_START || m.type == PXM_STOP) { px_midi_clock_reset(&mid_clk); return; }
#endif
#if !PX_OWN_FX
    mid_last[0] = m.type; mid_last[1] = m.d1; mid_last[2] = m.d2;
#else
    { mid_last[0] = m.type; mid_last[1] = m.d1; mid_last[2] = m.d2; mid_in_n++; }   /* (the controller's own number:
                                                        * the MIDI page and the editor show it; beta 55: once, not a replay) */
    if (m.type == PXM_CC) {                            /* test build 39: a control learned on the pedal, as the pedal's own */
        uint32_t c = m.d1, v = m.d2;
        if (c >= PXM_CC_FSL) return;                   /* (beta 54: 126 and 127 are the pedal's own footswitches, px_midi.h) */
        const int bt = px_choc(c);
        if (bt >= 0) {                                 /* ettorebox beta 56: the Chocolate's A-D. Held 0.6 s: scene 1-4, in every
                                                        * preset (px_midi_service); let go sooner, a tap: its job in the scene
                                                        * playing, or the boost if it is its switch. Both at the release */
            if (v >= 64u) {
                mh_src = (uint8_t)c; mh_dst = (uint8_t)bt; mh_t = ms; mh_fired = 0;
                if (free_ui && px_g6.boost_sw != 3u + (uint32_t)bt && px_sw_job(px_sc.cur, PX_SW_A + (uint32_t)bt) == PX_J_HOLD) {
                    PX_SW_HOLD(PX_SW_A + (uint32_t)bt, 1); mh_fired = 2u; *touched = 1;   /* (beta 59: HOLD, at once) */
                }
                return;
            }
            if (mh_src != c) return;                   /* (a release without its press) */
            mh_src = 0xFFu;
            if (mh_fired == 2u) { PX_SW_HOLD(PX_SW_A + (uint32_t)bt, 0); *touched = 1; return; }   /* (beta 59: HOLD let go) */
            if (mh_fired || !free_ui) return;          /* (held: the scene came at 0.6 s, the release is nothing) */
            if (px_g6.boost_sw == 3u + (uint32_t)bt) px_boost ^= 1u;
            else { PX_SW_DO(PX_SW_A + (uint32_t)bt, ms); *touched = 1; }
            return;
        }
        if (c == px_g6.exp_cc && !px_sw_exp_in(&c, &v, &PRESET)) return;   /* (beta 56: the expression pedal, as the scene playing
                                                        * has it; nothing learned any more: the rest are the pedal's own numbers) */
        px_aw_feed(c, m.d2, ms, cur_preset, &PRESET);  /* (beta 55: the WAH's AUTO OFF, by the pedal's own value) */
        m.d1 = (uint8_t)c; m.d2 = (uint8_t)v;
    }
#endif
    if (m.type == PXM_PC) {
        if (free_ui && m.d1 < px_preset_count()) {
            cur_preset = m.d1;
            load_preset(cur_preset);
            if (ui_mode == M_EDIT) ui_mode = M_BLOCK;
            if ((int)ui_item >= ui_nitems()) ui_item = 0;
            *touched = 1;
        }
#if PX_OWN_FX
    } else if (m.d1 == 64u) {                          /* CC 64 (a sustain pedal) at 64 and up: a SYN PAD catches the chord */
        if (m.d2 >= 64u && ui_pad_on()) PX_PAD_PRESS();
    } else if (m.d1 == PXM_CC_TAP) {                   /* CC 116 at 64 and up: a tap of the tempo (test build 24; beta 55) */
        if (m.d2 >= 64u && free_ui) px_midi_tap(ms);
    } else if (m.d1 == PXM_CC_BOOST) {                 /* CC 69 (beta 56): the boost, on at 64 and up, off below */
        px_boost = (uint8_t)(m.d2 >= 64u);
    } else if (m.d1 == PXM_CC_EXP) {                   /* CC 117: the expression pedal's position (test build 25). Not a
                                                        * preset change: nothing to save, nothing redrawn, on every page */
        PX_EXP_SET(m.d2);
    } else if (m.d1 == PXM_CC_NEXT || m.d1 == PXM_CC_PREV) {   /* CC 118 / 119 at 64 and up: the next / previous preset, as
                                                        * the footswitches (test build 39: a footswitch in its CC mode) */
        if (m.d2 >= 64u && free_ui) { PXM_STEP(m.d1 == PXM_CC_NEXT ? 1 : -1); *touched = 1; }
    } else if (m.d1 >= PXM_CC_SCENE0 && m.d1 < PXM_CC_SCENE0 + PX_SC_N) {   /* test build 49: CC 65 to 68, any value: a scene
                                                        * (a switch that alternates 127 and 0 recalls it at each press) */
        if (free_ui) { PXM_SCENE(m.d1 - PXM_CC_SCENE0); *touched = 1; }
#endif
    } else {
        uint32_t mv = master_vol;
        int mset = 0;
        if (free_ui && px_midi_cc_apply(&PRESET, m.d1, m.d2, &mv, &mset)) *touched = 1;
        else if (mset) master_vol = mv;
    }
}

/* every main-loop pass */
static void px_midi_service(void)
{
    /* the sound may be changed from the host only while the pedal is on a normal page */
    int free_ui = ui_mode != M_SAVE && ui_mode != M_TUNER && ui_mode != M_MOVE && ui_mode != M_MIDI;
    int touched = 0;
#if PX_OWN_FX
    mid_usb_up = (uint8_t)(!px_usb_foot && usb_midi_out_ready());   /* (test build 41: a computer, not the footswitch) */
#else
    mid_usb_up = (uint8_t)usb_midi_out_ready();
#endif
    while (mi_r != mi_w) {                      /* usb.c's timer interrupt is the only writer */
        uint32_t at = mi_r % MQ, pkt = midi_in_q[at], ms = midi_in_ms[at];
        RING_PUBLISH();
        mi_r++;
        px_midi_in(pkt, ms, free_ui, &touched);
    }
#if OP_BLE_TEST
#if PX_OWN_FX
    if (px_uh.st == PXU_OK) ble_in_r = ble_in_w;   /* test build 41: while the footswitch on the cable is connected, Bluetooth's
                                                * notes and controls are not read: a Chocolate linked both ways would act twice
                                                * (a block flipped and flipped back, two presets for one). The editor's SysEx
                                                * is not in this ring. Cable lost: Bluetooth is read again, the spare */
#endif
#if PX_OWN_FX
    while (ble_in_r != ble_in_w) px_midi_in(ble_in_q[ble_in_r++ % BLE_MQ], PXM_MS(), free_ui, &touched);   /* (beta 55: the
                                                * USB ring's clock, px_midi.h PXM_MS) */
#else
    while (ble_in_r != ble_in_w) px_midi_in(ble_in_q[ble_in_r++ % BLE_MQ], ms_now(), free_ui, &touched);
#endif
#endif
#if PX_OWN_FX
    if (mh_src != 0xFFu && !mh_fired && PXM_MS() - mh_t >= PXM_HOLD_MS) {   /* (beta 56: the Chocolate's A-D held long enough:
                                                        * its scene, once) */
        mh_fired = 1;
        if (free_ui) { PXM_SCENE(mh_dst); touched = 1; }
    }
#endif
    if (midi_in_overflow && mi_r == mi_w) midi_in_overflow = 0;   /* usb.c stopped queueing on overflow: start over */
    if (touched) px_midi_tx_sync(&mid_tx, &PRESET, cur_preset);   /* what the host sent is not sent back */
#if PX_OWN_FX
    if (px_usb_foot) { px_midi_tx_sync(&mid_tx, &PRESET, cur_preset); return; }   /* test build 41: the port is the footswitch's
                                                * host: nothing is sent to it (a footswitch that never takes its OUT endpoint's
                                                * packets would be dropped as lost, chip/usb_host.c uh_tx_poll) */
#endif
    if (!usb_midi_out_ready()) { px_midi_tx_sync(&mid_tx, &PRESET, cur_preset); return; }
    while (midi_out_room()) {
        uint32_t pkt = px_midi_tx_next(&mid_tx, &mid_cfg, &PRESET, cur_preset);
        if (!pkt) break;
        midi_out_try(pkt);
    }
}
