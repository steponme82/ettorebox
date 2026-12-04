/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — musical MIDI over USB: what a message means for the pedal, and what the pedal says back.
 * The map is documented in docs/MIDI.md. No hardware here (tests/midisim.c runs this file on a PC); the rings and
 * the pedal's state are in px_midi_io.h.
 *
 *   px_midi_decode   one 4-byte USB-MIDI event packet (from usb.c's input ring) -> a message, or "ignore"
 *   px_midi_cc_apply a Control Change -> the preset (and the MASTER volume)
 *   px_midi_tx_next  the next message the pedal sends so the host follows the pedal (Program Change, then CCs)
 *   px_midi_clock_*  MIDI clock -> a quarter-note time, for the delay TIME
 *
 * Needs px_dsp.h (px_preset_t, px_ntypes, px_dly_value_for_ms). SysEx never comes here: usb.c routes it to the
 * update / editor code, and only channel voice messages and clock reach the ring this file reads.
 */
#pragma once
#if PX_OWN_FX
#include <math.h>                                     /* (test build 46: IN-Z's filter, px_inz_coefs) */
#endif
/* ettorebox beta 55: the MIDI glue that runs at a message or a main-loop pass, compiled for size and kept out of line in the
 * Bluetooth image (its flash is full: px_midi_in was inlined twice, the USB ring's and Bluetooth's). The release: as it was */
#if PX_OWN_FX && defined(__clang__)
#define PXM_SMALL __attribute__((minsize, noinline))
#elif PX_OWN_FX
#define PXM_SMALL __attribute__((noinline))
#else
#define PXM_SMALL
#endif
/* ettorebox beta 55: one clock for the times MIDI keeps (a message's arrival, the taps, the tempo's beat, AUTO OFF, a switch
 * held): openpocket.c's pxm_ms, usb.c's fm1_ms, which counts on. Its ms_now wraps every 178.9 s (TIMER4 / 24000), and the USB
 * ring's stamps were fm1_ms: across the two, a time after the first three minutes came out wrong. The host tests: their own */
#if PX_OWN_FX && !defined(PXM_MS)
#define PXM_MS() ms_now()
#endif

/* ---- settings (one byte in the preset store's header, px_store.h): all-zero = the defaults ---- */
typedef struct {
    uint8_t chan;          /* 0 = omni (receive any channel; send on 1), 1..16 = that channel */
    uint8_t send;          /* 1 = the pedal sends Program Change / Control Change when its sound changes */
    uint8_t clock;         /* 1 = MIDI clock sets the delay TIME to a quarter note */
#if PX_OWN_FX
    uint8_t each;          /* test build 39: 1 = CC 8..19 flip on every message (a switch that alternates 127 and 0, one
                            * message a press); 0 = on value 0 only (a switch that sends 127, then 0 when let go) */
#endif
} px_midi_cfg_t;
#define PXM_CFG_NOSEND 0x20u
#define PXM_CFG_CLOCK  0x40u
#define PXM_CFG_EACH   0x80u   /* (the Bluetooth audio image's; other firmware leaves this bit 0 and ignores it) */
static uint8_t px_midi_cfg_pack(const px_midi_cfg_t *c)
{
#if PX_OWN_FX
    return (uint8_t)((c->chan & 31u) | (c->send ? 0u : PXM_CFG_NOSEND) | (c->clock ? PXM_CFG_CLOCK : 0u) | (c->each ? PXM_CFG_EACH : 0u));
#else
    return (uint8_t)((c->chan & 31u) | (c->send ? 0u : PXM_CFG_NOSEND) | (c->clock ? PXM_CFG_CLOCK : 0u));
#endif
}
static void px_midi_cfg_unpack(px_midi_cfg_t *c, uint8_t b)
{
    c->chan = (uint8_t)(b & 31u);
    if (c->chan > 16u) c->chan = 0;                    /* a byte this firmware never wrote: omni */
    c->send = (b & PXM_CFG_NOSEND) ? 0u : 1u;
    c->clock = (b & PXM_CFG_CLOCK) ? 1u : 0u;
#if PX_OWN_FX
    c->each = (b & PXM_CFG_EACH) ? 1u : 0u;
#endif
}
/* v42: USB AUDIO (docs/USB-AUDIO.md): 1 = the pedal is a USB sound card too. The MIDI page's fourth row and the editor
 * (USB_AUDIO) set it, the store keeps it (px_store.h, st_usb), px_usb.h presents the USB device with or without the
 * audio streams. Not in the BLE test image, whose RAM is full: OP_UAUDIO 0 leaves the row and the streams out. The
 * Bluetooth audio image has it since test build 43 (with USB SEND, USB RETURN and GUITAR below) */
#if OP_BLE_TEST && !OP_BT_AUDIO
#define OP_UAUDIO 0
#else
#define OP_UAUDIO 1
#endif
static uint8_t px_ua_on;
#if PX_OWN_FX
/* test build 40: three settings of the page FX opens (SETTINGS) and of the editor (MAP), kept together in the preset store's
 * header (pad[2]; 0 in every earlier save = 0 dB, TAILS off, BT POWER HIGH):
 *   bits 0-4  INPUT, the guitar's level into the chain, -10..+10 dB (5-bit two's complement), as the official firmware's
 *             Input Gain (a digital multiply there too): px_audio.h applies it to the input
 *   bits 5-6  BT POWER: 0 HIGH (the SDK's levels, as before), 1 MID, 2 LOW: the radio's transmit power (bt/bt_a2dp.c)
 *   bit 7     TAILS: the delay and the reverb ring out when they go off and across a preset change (engine/px_dsp.c) */
#define PX_IN_DB_MIN (-10)
#define PX_IN_DB_MAX 10
static int8_t px_in_db;
static uint8_t px_bt_pwr, px_tails;
static int px_in_db_clamp(int v) { return v < PX_IN_DB_MIN ? PX_IN_DB_MIN : v > PX_IN_DB_MAX ? PX_IN_DB_MAX : v; }
/* test build 46: GUITAR TONE (46's IN-Z) and PICKUP (SETTINGS), the guitar's pickup as the input would load it, for every preset
 * (px_audio.h a_inz_apply: the pedal's own input stays what it is, a filter does what the load would). GUITAR TONE (px_inz): 0
 * NATURAL (the input as it is, about 1 MOhm: nothing done), then lower loads, the pickup's resonant peak and then its top going:
 * 1 SMOOTH (230 kOhm), 2 WARM (136K), 3 WARMER (90K), 4 PUNCHY (70K), 5 DARK (32K), 6 DARKER (22K), 7 MUDDY (10K); test build 47:
 * 8 BRIGHT (a buffer at the guitar: the cable's capacitance taken off, 0.4 of it left), and the names (46 showed the loads in
 * ohms). PICKUP, the pickup the filter assumes: 0 SINGLE, 1 HUMBUCK, 2 P90. Kept in the store's "OPP2" record's last two bytes
 * (px_store.h: px_inz_pack, the same ^ 0x5A; 46's "OPPL" packed 3 bits of IN-Z and PICKUP at bit 3) */
#define PX_INZ_N 9u
static uint8_t px_inz, px_pickup;
static const uint8_t PX_INZ_ORDER[PX_INZ_N] = {8, 0, 1, 2, 3, 4, 5, 6, 7};   /* (the knob's order: BRIGHT, NATURAL, .., MUDDY) */
static const char *const PX_INZ_NAME[PX_INZ_N] = {"NATURAL", "SMOOTH", "WARM", "WARMER", "PUNCHY", "DARK", "DARKER", "MUDDY", "BRIGHT"};
static uint8_t px_inz_pack(void) { return (uint8_t)((px_inz & 15u) | (px_pickup & 3u) << 4); }
static void px_inz_unpack(uint8_t b)
{
    px_inz = (uint8_t)(b & 15u);
    px_pickup = (uint8_t)((b >> 4) & 3u);
    if (px_inz >= PX_INZ_N || px_pickup > 2u || (b & 0xC0u)) px_inz = px_pickup = 0;   /* (a byte no build writes: as it is) */
}
static void px_inz_step(int dd)                        /* GUITAR TONE's knob, along PX_INZ_ORDER, round */
{
    uint32_t i = 0;
    while (i < PX_INZ_N && PX_INZ_ORDER[i] != px_inz) i++;
    px_inz = PX_INZ_ORDER[(i + (dd > 0 ? 1u : PX_INZ_N - 1u)) % PX_INZ_N];
}
/* IN-Z's filter at sample rate sr: c = b0 b1 b2 a1 a2; 0 when it is off (1M). A passive pickup is a coil (L, its resistance R)
 * with the cable's and its own capacitance (C) across it, into the input's resistance RL: H = 1 / (LC s^2 + (RC + L/RL) s +
 * 1 + R/RL). The pedal's input is about 1 MOhm; a lower RL takes the pickup's resonant peak down (6 to 14 dB at 230K to 70K)
 * and, at 32K and below, the top. One biquad gives what RL would have given: H(RL) / H(1 M), bilinear, prewarped at the
 * pickup's resonance, its lows at the level they had (the load's tone, not its level: a real 10K would also take 5.6 dB off
 * a humbucker's lows, which a setting for every preset should not). The pickup assumed: SINGLE 2.6 H, 6 kOhm, 650 pF (3.9 kHz); HUMBUCK 4.5 H, 9 kOhm, 750 pF (2.7 kHz); P90
 * 6.5 H, 8 kOhm, 700 pF (2.4 kHz): one model for all was 11 dB off at another pickup's resonance (px_audio.h runs it) */
static const float PX_PU_L[3] = {2.6f, 4.5f, 6.5f}, PX_PU_R[3] = {6000.0f, 9000.0f, 8000.0f}, PX_PU_C[3] = {650e-12f, 750e-12f, 700e-12f};
static const float PX_INZ_RL[PX_INZ_N] = {1e6f, 230e3f, 136e3f, 90e3f, 70e3f, 32e3f, 22e3f, 10e3f, 1e6f};
static const float PX_INZ_CK[PX_INZ_N] = {1, 1, 1, 1, 1, 1, 1, 1, 0.4f};   /* (the capacitance left: BRIGHT's buffer) */
static int px_inz_coefs(float sr, uint32_t inz, uint32_t pickup, float *c)   /* (test build 53: the tone and the pickup given:
                                                                                * the preset's or a scene's, px_in_eff) */
{
    if (!inz || inz >= PX_INZ_N || pickup > 2u) return 0;
    const float L = PX_PU_L[pickup], R = PX_PU_R[pickup], C = PX_PU_C[pickup], RL = PX_INZ_RL[inz];
    const float Ct = C * PX_INZ_CK[inz];
    const float n2 = L * C, n1 = R * C + L / 1e6f, n0 = 1.0f + R / 1e6f;   /* (the input as it is: 1 MOhm) */
    const float d2 = L * Ct, d1 = R * Ct + L / RL, d0 = 1.0f + R / RL;
    /* (prewarped at the pickup's resonance. Test build 47: BRIGHT's own, higher, for the half it moves: the two halves of the
     * same order, the bilinear's (1 + z^-1)^2 cancels, and the lows stay exact) */
    const float wn = 1.0f / sqrtf(L * C), wd = 1.0f / sqrtf(L * Ct), hn = wn / (2.0f * sr), hd = wd / (2.0f * sr);
    const float Kn = wn * cosf(hn) / sinf(hn), Kd = wd * cosf(hd) / sinf(hd), Kn2 = Kn * Kn, Kd2 = Kd * Kd;
    const float ga = 1.0f / (d2 * Kd2 + d1 * Kd + d0), g = (d0 / n0) * ga;   /* (d0 / n0: the lows as they were) */
    c[0] = (n2 * Kn2 + n1 * Kn + n0) * g; c[1] = 2.0f * (n0 - n2 * Kn2) * g; c[2] = (n2 * Kn2 - n1 * Kn + n0) * g;
    c[3] = 2.0f * (d0 - d2 * Kd2) * ga; c[4] = (d2 * Kd2 - d1 * Kd + d0) * ga;
    return 1;
}
/* ettorebox beta 53: SETTINGS' EQ, one for every preset, to suit the room, the speaker, the headphones: BASS (a shelf at 100 Hz),
 * MID (a peak at MID FREQ, MID WIDTH wide), TREBLE (a shelf at 3.5 kHz), -12..+12 dB each. px_audio.h runs it over the whole
 * guitar at the output, after the chain and before the volume; the phone's music goes around it, and so does GTR+BASS's bass.
 * All three at 0 dB: off, the sound bit for bit as without it. px_eq: BASS, MID (dB), MID FREQ (PX_EQ_HZ's), MID WIDTH
 * (PX_EQ_QV's), TREBLE (dB); the store keeps them (px_store.h "OPEQ"), the editor sets them (px_editor.h MAP) */
enum { PX_EQ_BASS, PX_EQ_MID, PX_EQ_FREQ, PX_EQ_WIDTH, PX_EQ_TREB, PX_EQ_N };
static const int8_t PX_EQ_FLAT[PX_EQ_N] = {0, 0, 7, 2, 0};   /* (flat; the mid at 800 Hz, MEDIUM) */
static int8_t px_eq[PX_EQ_N] = {0, 0, 7, 2, 0};
static const int8_t PX_EQ_MAX[PX_EQ_N] = {12, 12, 15, 4, 12};
static const uint16_t PX_EQ_HZ[16] = {160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000};
static const float PX_EQ_QV[5] = {0.5f, 0.8f, 1.2f, 2.0f, 3.5f};
static const char *const PX_EQ_WNAME[5] = {"VERY WIDE", "WIDE", "MEDIUM", "NARROW", "VERY NARROW"};
static int px_eq_min(uint32_t k) { return k == PX_EQ_FREQ || k == PX_EQ_WIDTH ? 0 : -12; }
static void px_eq_step(uint32_t k, int dd)            /* (SETTINGS' knob: a step, no further than either end) */
{
    int v = px_eq[k] + (dd > 0 ? 1 : -1);
    if (v < px_eq_min(k)) v = px_eq_min(k);
    if (v > PX_EQ_MAX[k]) v = PX_EQ_MAX[k];
    px_eq[k] = (int8_t)v;
}
static int px_eq_set(uint32_t k, int v)               /* (the store's and the editor's: 0, and nothing set, out of range) */
{
    if (k >= PX_EQ_N || v < px_eq_min(k) || v > PX_EQ_MAX[k]) return 0;
    px_eq[k] = (int8_t)v;
    return 1;
}
static uint32_t px_eq_pack(void)                      /* (the five as one word: a change seen) */
{
    return (uint32_t)(px_eq[0] + 12) | (uint32_t)(px_eq[1] + 12) << 5 | (uint32_t)px_eq[2] << 10 | (uint32_t)px_eq[3] << 14 |
           (uint32_t)(px_eq[4] + 12) << 17;
}
/* one biquad, the cookbook's (RBJ, as engine/px_dsp.c's): kind 0 a low shelf, 1 a peak, 2 a high shelf; c = b0 b1 b2 a1 a2 */
static __attribute__((noinline)) void px_eq_bq(float *c, float sr, uint32_t kind, float f, float q, float db)
{
    const float A = powf(10.0f, db * 0.025f), w = 6.2831853f * f / sr, cw = cosf(w), al = sinf(w) / (2.0f * q);
    float b0, b1, b2, a0, a1, a2;
    if (kind == 1u) { b0 = 1.0f + al * A; b2 = 1.0f - al * A; a0 = 1.0f + al / A; a2 = 1.0f - al / A; b1 = a1 = -2.0f * cw; }
    else {                                             /* (the two shelves: one form, the high one's A - 1 turned round) */
        const float ap = A + 1.0f, am = kind ? 1.0f - A : A - 1.0f, t = 2.0f * sqrtf(A) * al;
        b0 = A * (ap - am * cw + t); b1 = 2.0f * A * (am - ap * cw); b2 = A * (ap - am * cw - t);
        a0 = ap + am * cw + t; a1 = -2.0f * (am + ap * cw); a2 = ap + am * cw - t;
    }
    c[0] = b0 / a0; c[1] = b1 / a0; c[2] = b2 / a0; c[3] = a1 / a0; c[4] = a2 / a0;
}
/* the three filters at sample rate sr into c (b0 b1 b2 a1 a2 each: BASS, MID, TREBLE); the bands not at 0 dB, a bit each (0: off) */
static uint32_t px_eq_coefs(float sr, float *c)
{
    px_eq_bq(c, sr, 0u, 100.0f, 0.70710678f, (float)px_eq[PX_EQ_BASS]);
    px_eq_bq(c + 5, sr, 1u, (float)PX_EQ_HZ[px_eq[PX_EQ_FREQ] & 15], PX_EQ_QV[px_eq[PX_EQ_WIDTH] % 5], (float)px_eq[PX_EQ_MID]);
    px_eq_bq(c + 10, sr, 2u, 3500.0f, 0.70710678f, (float)px_eq[PX_EQ_TREB]);
    return (px_eq[PX_EQ_BASS] ? 1u : 0u) | (px_eq[PX_EQ_MID] ? 2u : 0u) | (px_eq[PX_EQ_TREB] ? 4u : 0u);
}
static uint8_t px_set_pack(void)
{
    return (uint8_t)(((unsigned)px_in_db & 0x1Fu) | (unsigned)(px_bt_pwr & 3u) << 5 | (px_tails ? 0x80u : 0u));
}
static void px_set_unpack(uint8_t b)
{
    int v = b & 0x1F;
    if (v & 0x10) v -= 32;
    px_in_db = (int8_t)px_in_db_clamp(v);
    px_bt_pwr = (uint8_t)((b >> 5) & 3u);
    if (px_bt_pwr > 2u) px_bt_pwr = 0;
    px_tails = (uint8_t)(b >> 7);
}
/* test build 41: the USB-C port's role, SETTINGS' USB PORT row (ui.h): 0 COMPUTER, the USB device as always (the web installer,
 * the editor over USB, the rescue); 1 FOOTSW, the USB MIDI host of a footswitch by cable (px_usb.h, felucca-bsp's
 * chip/usb_host.c). Not saved, on purpose: every power-on is COMPUTER (docs/BT-AUDIO-TEST.md, "Test build 41"). px_uh: what
 * the host sees (px_usbhost.h), for the screen and for px_midi_io.h */
#include "px_usbhost.h"
static uint8_t px_usb_foot;
/* test build 42: OUTPUT, the two channels (engine/px_dsp.c px_engine_out): 0 MONO, the same sound on both, as every earlier
 * image; 1 STEREO, the mono sound in the middle and DELAY's, REVERB's (with their TAILS) and MOD's wet to the sides, the two summed
 * being the mono sound; 2 GTR+BASS, the guitar on the left channel and LOW OCTAVE's octave alone on the right (silent without
 * it), for two channels of a desk. Applied at once (px_audio.h), saved with the settings: bits 2-3 of the USB settings byte
 * (px_store.h st_usb, the header's pad[1]; bit 0 USB AUDIO, bit 1 left for test build 41's USB PORT) */
static uint8_t px_out_mode;
#define PX_ST_OUT_SH 2u
#define PX_ST_OUT_MASK 0x0Cu
/* test build 47: PLAY VIEW (SETTINGS): 0 CHAIN, PLAY as always; 1 SWITCHES, PLAY shows the blocks this preset's controller
 * switches drive, big, on or off (ui.h draw_live), where it has some. Bit 4 of the USB settings byte (px_store.h st_usb) */
static uint8_t px_live;
#define PX_ST_LIVE 0x10u
/* test build 49: PLAY VIEW has three, held CAB turns them round: 0 CHAIN, 1 SWITCHES (what each controller switch does in this
 * preset: a block or a scene), 2 SCENES (the preset's four, the footswitches on them): bits 4-5. And SETTINGS' two scene rows:
 * bit 6 SCENE+SWITCH (0 SWITCH WINS: a block with its own switch is the switch's; 1 SCENE WINS: scenes set it too), bit 7 SCENE
 * FOOTSW (0 the footswitches step the scenes in SCENES' view; 1 they stay on the presets) */
#define PX_ST_VIEW 0x30u
#define PX_ST_SCRULE 0x40u
#define PX_ST_SCFEET 0x80u
/* test build 49: scenes, as Helix's snapshots, for the blocks' on and off: PX_SC_N a preset, each which blocks are on (a bit
 * each). Recalled by the pedal's own numbers 65 to 68 (any value: a controller's switch learned on a scene, in a preset), by
 * the footswitches in SCENES' view, by PUSH on its tile. The scene playing keeps what is switched while it plays (the next
 * recall takes it along); SAVE writes them with the sound (px_store.h "OPSC"), and the preset opens in the scene it was saved
 * in. A scene never stored begins as things are when it is first recalled */
#define PX_SC_N 4u
#define PXM_CC_SCENE0 65u
typedef struct { uint16_t mask[PX_SC_N]; uint8_t cur, set; } px_sc_t;   /* set: the scenes stored, a bit each */
static px_sc_t px_sc_tab[52];                          /* every preset's, as saved (52: px_store.h ST_NSLOT, PXM_PL_SLOTS) */
static px_sc_t px_sc;                                  /* the playing preset's, as it plays */
static uint8_t px_sc_rule, px_sc_feet;                 /* (SETTINGS: 1 SCENE WINS; 1 the footswitches stay on the presets) */
/* test build 53: a scene's own GUITAR TONE, in the 4 bits of its mask past the blocks (12..15: older builds never read them, and
 * drop them where they store a scene again): 0 the preset's, 1..9 a tone in the knob's order (PX_INZ_ORDER). SAVE keeps them
 * with the scenes ("OPSC", as it was) */
#define PX_SC_BLOCKS 0x0FFFu
#define PX_SC_TONE_SH 12u
static uint32_t px_sc_tone(uint32_t m) { const uint32_t t = (m & 0xFFFFu) >> PX_SC_TONE_SH; return t <= PX_INZ_N ? t : 0u; }
static uint32_t px_scene_tone(void)                    /* the scene playing's own tone, 0: none (the preset's) */
{
    return (px_sc.set >> (px_sc.cur & 3u) & 1u) ? px_sc_tone(px_sc.mask[px_sc.cur & 3u]) : 0u;
}
/* test build 53: a scene's INPUT step over its patch's INPUT: 0 as the patch, 1..7 -6, -3, +3, +6, +9, +12, +15 dB (a hybrid
 * guitar's piezo scene, +9 over its magnetic pickup's). Every preset's as saved, packed 3 bits a scene, preset i's 12 bits at bit
 * 12 x i (px_store.h "OPSI"); the playing preset's as it plays, px_si (ui.h ui_dirty: EDITED; SAVE writes it) */
#define PX_SI_BYTES ((52u * PX_SC_N * 3u + 7u) / 8u)   /* 78 */
static uint8_t px_si_tab[PX_SI_BYTES];
static uint16_t px_si;
static const int8_t PX_SI_DB[8] = {0, -6, -3, 3, 6, 9, 12, 15};
static __attribute__((noinline)) uint32_t px_si_get(uint32_t slot)              /* a preset's four, as saved */
{
    if (slot >= 52u) return 0;
    const uint32_t b = slot * 12u, i = b >> 3;
    return ((uint32_t)px_si_tab[i] | (uint32_t)px_si_tab[i + 1u] << 8) >> (b & 7u) & 0xFFFu;
}
static __attribute__((noinline)) void px_si_put(uint32_t slot, uint32_t v)
{
    if (slot >= 52u) return;
    const uint32_t b = slot * 12u, i = b >> 3, sh = b & 7u;
    uint32_t w = (uint32_t)px_si_tab[i] | (uint32_t)px_si_tab[i + 1u] << 8;
    w = (w & ~(0xFFFu << sh)) | (v & 0xFFFu) << sh;
    px_si_tab[i] = (uint8_t)w; px_si_tab[i + 1u] = (uint8_t)(w >> 8);
}
static uint32_t px_si_step(uint32_t v, uint32_t n) { return v >> (3u * (n & 3u)) & 7u; }
static uint32_t px_si_with(uint32_t v, uint32_t n, uint32_t st) { return (v & ~(7u << (3u * (n & 3u)))) | (st & 7u) << (3u * (n & 3u)); }
static int px_scene_in_db(void)                       /* the scene playing's INPUT step in dB, 0: none */
{
    return (px_sc.set >> (px_sc.cur & 3u) & 1u) ? PX_SI_DB[px_si_step(px_si, px_sc.cur)] : 0;
}
/* test build 53: the input the pedal plays with (px_audio.h a_in_sync): the GT page's GTR TONE, PICKUP and INPUT (engine/px_dsp.c
 * PN_GATE: setting 4 holds the tone + 10 x the pickup, setting 5 INPUT; 0 in each: SETTINGS' own), a scene's tone over the
 * preset's, SETTINGS' rows where the preset has none */
#define PX_GT_TONE 3u
#define PX_GT_INPUT 4u
#define PX_GT_NTONE (PX_INZ_N + 1u)                    /* SETTINGS, then the 9 tones in the knob's order */
#define PX_GT_NPICK 4u                                 /* SETTINGS, SINGLE, HUMBUCK, P90 */
#define PX_GT_NIN ((uint32_t)(PX_IN_DB_MAX - PX_IN_DB_MIN + 2))   /* SETTINGS, then -10..+10 dB */
static uint32_t px_gt_tone(uint32_t v) { return v % 10u; }
static uint32_t px_gt_pickup(uint32_t v) { v /= 10u; return v < PX_GT_NPICK ? v : PX_GT_NPICK - 1u; }
static uint32_t px_gt_input(uint32_t v) { return v < PX_GT_NIN ? v : PX_GT_NIN - 1u; }
typedef struct { uint8_t inz, pickup; int8_t db; } px_in_t;
#define PX_IN_DB_LO (-16)                              /* (INPUT with a scene's step: -10 - 6 .. +10 + 15) */
#define PX_IN_DB_HI 25
static __attribute__((noinline)) px_in_t px_in_eff(const px_preset_t *p, uint32_t scene_tone, int scene_db)
{
    const uint32_t k3 = p->p[PX_B_GATE][PX_GT_TONE], t = scene_tone ? scene_tone : px_gt_tone(k3), u = px_gt_pickup(k3);
    const uint32_t i = px_gt_input(p->p[PX_B_GATE][PX_GT_INPUT]);
    px_in_t r;
    r.inz = t ? PX_INZ_ORDER[t - 1u] : px_inz;
    r.pickup = (uint8_t)(u ? u - 1u : px_pickup);
    {
        const int db = (i ? (int)i - 1 + PX_IN_DB_MIN : px_in_db) + scene_db;
        r.db = (int8_t)(db < PX_IN_DB_LO ? PX_IN_DB_LO : db > PX_IN_DB_HI ? PX_IN_DB_HI : db);
    }
    return r;
}
/* test build 51: SETTINGS' VOL PEDAL, where the expression pedal's volume acts, in every preset (engine px_exp_place): 0 right
 * after the input (the default: as the guitar's own volume knob, the drive cleans up with it), 1 before the delay and the
 * reverb (the tone kept). The tails ring on in both. Bit 1 of the USB settings byte (px_store.h st_usb) */
#define PX_ST_VOLAT 0x02u
static uint8_t px_vol_at;
#ifndef PX_EXP_PLACE
#define PX_EXP_PLACE(at) ((void)0)                     /* (the firmware's: the engine's px_exp_place) */
#endif
#ifndef PX_EXP_DUAL
#define PX_EXP_DUAL(b) ((void)0)                       /* (the firmware's: the engine's px_exp_dual, the two-job pedal's block) */
#endif
/* ettorebox beta 64: SETTINGS' WAH SWEET SPOT, every preset (engine px_wah_spot): where along the expression pedal's travel the
 * WAH moves fastest, 0 EVEN (as before), else 20..80 (%) by 5. Kept in the globals' record's spare byte (px_store.h st_g6_pack:
 * 0xFF there, as every build before wrote it, is EVEN), so an older build still reads the record */
static uint8_t px_wahspot;
#ifndef PX_WAH_SPOT
#define PX_WAH_SPOT(v) ((void)0)                       /* (the firmware's: the engine's px_wah_spot) */
#endif
static int px_wahspot_ok(uint32_t v) { return !v || (v >= 20u && v <= 80u && v % 5u == 0u); }
static void px_midi_dual_sync(uint32_t slot);         /* (below: the engine told the block of the preset's two-job pedal) */
/* test build 50: the scenes' names, typed in the web editor, every preset, shown on the pedal in place of SCENE 2. Only the
 * playing preset's are in RAM: px_scn as it plays (the editor changes them, SAVE writes them), px_scn_saved as its slot has them
 * (EDITED). A name ends at its first 0, and every byte after it is 0. ettorebox beta 59: up to 8 letters (they were 3): the
 * first 3 in px_store.h's "OPN1" and "OPN2", where builds 50 to 58 read them, the other 5 in the preset's scene-record sector
 * (px_scstore.h) */
#define PX_SCN_LEN 8u
#define PX_SCN_HEAD 3u
static char px_scn[PX_SC_N][PX_SCN_LEN], px_scn_saved[PX_SC_N][PX_SCN_LEN];
static void px_scn_load(uint32_t slot);                /* (px_store.h: the slot's, from the copy in use) */
/* ettorebox beta 56: the playing preset's scene record (px_scstore.h keeps one a preset, in a flash area of its own): each
 * scene's whole sound, the 12 blocks' models and settings (their on and off stay in px_sc's masks), each scene's switches'
 * jobs (PX_SR_SW bytes, ui.h). flags: bit s, scene s's sound stored; bit
 * 4 + s, scene s's switches set. Read at each preset load, written by SAVE (px_store.h st_commit) */
/* ettorebox beta 56: the globals of the switches' page and the boost (px_store.h "OPG6", in each store copy's last 128 bytes):
 * the Chocolate's buttons A-D and the expression pedal by their Control Change numbers, the expression pedal's own travel
 * (heel, toe: 0..127), the boost's switch (0 none, 1 FOOT L, 2 FOOT R, 3..6 A..D), flags, the web editor's starting points
 * (4 slots, 0xFF none), and each preset's boost (dB + 1, 0..13: 0 is the default, PX_BOOST_DEF) */
/* Ettorebox beta 60: lng, the Chocolate's A-D long presses, by their numbers: the Chocolate itself tells a long press from a
 * short one (its short and long messages, CC 1-4 and CC 51-54 by default), and a long one recalls scene 1-4 in every preset. The
 * expression pedal has no number until one is set (OFF): nothing but these is read from a controller (px_midi_io.h) */
/* Ettorebox beta 62: base, the base switches (SETTINGS' BASE SWITCHES): a table as a scene's switches (px_sr.sw, PX_SR_SW bytes:
 * FOOT L, FOOT R, A-D, 3 bytes each, then the expression pedal's 4), what each control does wherever the scene playing gives it
 * no job of its own (px_sw_at). At first FOOT L the boost and FOOT R the tempo's tap, A-D nothing, the pedal its own (AUTO).
 * boost_sw, the boost's switch up to beta 61, is read only to set the base once (px_store.h st_g6_load); flags' bits 1-6, never
 * released (beta 62's first builds), are cleared there too. Beta 63: flags' bits 1-7 (PX_G6_CHOCBT, the buttons of the double
 * tap), clear in a copy before it: the Chocolate not linked by Bluetooth, no button pressed twice */
typedef struct { uint8_t choc[4], exp_cc, exp_lo, exp_hi, boost_sw, flags, start[4], boost[52], lng[4], base[24]; } px_g6_t;
#define PX_G6_KEEP 0x01u                               /* flags: the boost stays as it is from one preset to the next */
#define PX_G6_CHOCBT 0x02u                             /* (ettorebox beta 63) the pedal links the Chocolate by Bluetooth (SETTINGS'
                                                        * CHOC BLUETOOTH; off at first: it never looks for it, bt/bt_le_midi.c
                                                        * le_cen_wanted; the phone, the editor and the music as before) */
#define PX_G6_TWP 2u                                   /* (beta 63) flags' bits 2-4: the button pressed twice for the previous
                                                        * preset (SETTINGS' DOUBLE TAP PREV: 0 none, 1-4 A-D), bits 5-7 the next's
                                                        * (DOUBLE TAP NEXT); none at first (px_twice_press below) */
#define PX_G6_TWN 5u
#define PX_G6_BASE_INIT { 0x80u, 0u, 0u, 0x40u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u, 100u, 0u, 0u }
                                                        /* (FOOT L BOOST, FOOT R TAP: PX_J_BOOST << 4, PX_J_TAP << 4; the pedal
                                                         * AUTO, heel 0, toe 100; checked by px_g6_base_check below) */
#define PX_G6_INIT { {1u, 2u, 3u, 4u}, 0xFFu, 0u, 127u, 0u, 0u, {0xFFu, 0xFFu, 0xFFu, 0xFFu}, {0}, {51u, 52u, 53u, 54u}, PX_G6_BASE_INIT }
static const px_g6_t PX_G6_DEF = PX_G6_INIT;
static px_g6_t px_g6 = PX_G6_INIT;
static int px_g6_valid(const px_g6_t *g)
{
    for (uint32_t i = 0; i < 4u; i++) if ((g->choc[i] > 125u && g->choc[i] != 0xFFu) || (g->start[i] >= 52u && g->start[i] != 0xFFu) ||
                                          (g->lng[i] > 125u && g->lng[i] != 0xFFu)) return 0;
    for (uint32_t i = 0; i < 52u; i++) if (g->boost[i] > 13u) return 0;
    for (uint32_t i = 0; i < 6u; i++) if ((g->base[3u * i] >> 4) >= 15u) return 0;   /* (beta 62: a job no build writes) */
    if ((g->base[18] >> 4) >= 3u || g->base[20] > 100u || g->base[21] > 100u) return 0;
    return (g->exp_cc <= 125u || g->exp_cc == 0xFFu) && g->exp_lo != g->exp_hi && g->exp_lo <= 127u && g->exp_hi <= 127u &&
           g->boost_sw <= 6u;   /* (a number OFF: 0xFF; a pedal may send more at the heel than at the toe) */
}
/* ettorebox beta 56: the boost, the preset's last fader pushed up: on or off for every preset (PX_G6_KEEP: it stays as it is
 * from one preset to the next, else a preset loaded starts without it); its amount the preset's own, 0..12 dB (6 by default).
 * The engine gets the GT's PRESET LVL raised by it (px_audio.h ui_to_px): the level the chain's very end already has (engine
 * px_dsp.c patch_g, before the soft limiter), which glides (23 ms): no click */
#define PX_BOOST_DEF 6u
#define PX_BOOST_MAX 12u
static uint8_t px_boost;
static uint32_t px_boost_db(uint32_t slot) { const uint32_t b = slot < 52u ? px_g6.boost[slot] : 0u; return b ? b - 1u : PX_BOOST_DEF; }
static PXM_SMALL uint32_t px_boost_level(uint32_t v, uint32_t db)   /* GT's PRESET LVL v (1..127) raised db dB, as patch_gain
                                                        * steps: 1..19 2 dB a step from -47 dB, 20 and up 0.3 dB a step (50 = 0 dB) */
{
    if (!v || !db) return v;
    int t = v < 20u ? -90 - (int)(20u - v) * 20 : ((int)v - 50) * 3;   /* (the level in tenths of a dB) */
    t += (int)db * 10;
    const int w = t >= -90 ? 50 + (t >= 0 ? (t + 1) / 3 : -((-t + 1) / 3)) : 20 - (-90 - t + 10) / 20;
    return w > 127 ? 127u : w < 1 ? 1u : (uint32_t)w;
}
#define PX_BOOST_KEEP() ((px_g6.flags & PX_G6_KEEP) ? (void)0 : (void)(px_boost = 0))   /* (a preset loaded: PX_SC_LOAD) */
static void px_boost_apply(px_preset_t *pp, uint32_t slot)   /* (px_audio.h ui_to_px: the engine's copy of slot's preset) */
{
    if (px_boost) pp->p[PX_B_GATE][PX_PATCH_LEVEL] = (uint8_t)px_boost_level(pp->p[PX_B_GATE][PX_PATCH_LEVEL], px_boost_db(slot));
}
#define PX_SR_SW 24u
typedef struct {
    uint8_t slot, flags, res[2];                        /* (res: 0xFF) */
    uint8_t snap[PX_SC_N][PX_NBLK][1u + PX_NPAR];       /* (each block: its model, then its settings) */
    uint8_t sw[PX_SC_N][PX_SR_SW];
    uint8_t path[6];                                    /* (the parallel section, px_path_*: split column, merge column, path
                                                         * B's blocks a bit a block (2 bytes), path A's and B's levels) */
    uint8_t crc[2];
} px_sr_t;
static px_sr_t px_sr;
static void px_sr_load(uint32_t slot);                 /* (px_scstore.h: the slot's, from the flash) */
#define PX_SNAP_LEN (PX_NBLK * (1u + PX_NPAR))
static uint32_t sr_saved_h[PX_SC_N];                   /* (each scene's sound as its slot has it, hashed, and which are stored:
                                                        * EDITED, ui.h ui_dirty) */
static uint8_t sr_saved_flags;
static uint32_t sr_saved_sw;                           /* (the four scenes' switches as the slot has them, hashed) */
static uint32_t px_sw_hash(void)
{
    const uint8_t *b = &px_sr.sw[0][0];
    uint32_t h = 2166136261u ^ (uint32_t)(px_sr.flags >> 4);
    for (uint32_t i = 0; i < sizeof px_sr.sw; i++) h = (h ^ b[i]) * 16777619u;
    for (uint32_t i = 0; i < sizeof px_sr.path; i++) h = (h ^ px_sr.path[i]) * 16777619u;   /* (and the parallel section) */
    return h;
}
static void px_snap_of(const px_preset_t *p, uint8_t *s)   /* a sound's blocks' models and settings, as a scene keeps them: all
                                                        * but the GT's GTR TONE + PICKUP and INPUT, the guitar's, the preset's
                                                        * for every scene (a scene's own tone and step go over them: PX_SC_TONE,
                                                        * px_si) */
{
    for (uint32_t b = 0; b < PX_NBLK; b++, s += 1u + PX_NPAR) {
        s[0] = p->type[b]; memcpy(s + 1, p->p[b], PX_NPAR);
        if (b == PX_B_GATE) s[1u + PX_GT_TONE] = s[1u + PX_GT_INPUT] = 0;
    }
}
static uint32_t px_snap_hash(const uint8_t *s)
{
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < PX_SNAP_LEN; i++) h = (h ^ s[i]) * 16777619u;
    return h;
}
static void px_sr_loaded(void)                         /* (px_sr_load, after reading: what the slot has) */
{
    for (uint32_t i = 0; i < PX_SC_N; i++) sr_saved_h[i] = px_snap_hash(&px_sr.snap[i][0][0]);
    sr_saved_flags = px_sr.flags;
    sr_saved_sw = px_sw_hash();
}
#define PX_SC_LOAD(i) (px_sc = px_sc_tab[(i) < 52u ? (i) : 0u], px_si = (uint16_t)px_si_get(i), px_scn_load(i), \
                      px_sr_load(i), px_midi_dual_sync(i), pxt_slot(st_tempo(i)), PX_BOOST_KEEP())   /* (51: its pedal; 53:
                                                   * its scenes' INPUT steps; beta 55: its own tempo, if it has one; beta 56: its
                                                   * scene record, and the boost off unless it stays from one preset to the next) */
static void px_scene_label(char *t, uint32_t n, int narrow)   /* scene n's name, else "SCENE 2" ("SC 2" where narrow) */
{
    uint32_t i = 0;
    for (; i < PX_SCN_LEN && px_scn[n][i]; i++) t[i] = px_scn[n][i];
    if (i) { t[i] = 0; return; }
    if (narrow) { t[0] = 'S'; t[1] = 'C'; t[2] = ' '; t[3] = (char)('1' + n); t[4] = 0; return; }
    t[0] = 'S'; t[1] = 'C'; t[2] = 'E'; t[3] = 'N'; t[4] = 'E'; t[5] = ' '; t[6] = (char)('1' + n); t[7] = 0;
}
static pxu_t px_uh;
/* test build 43: USB audio's routing (px_uaudio.h, docs/USB-AUDIO.md), SETTINGS' three rows after USB AUDIO, one byte (7 bits,
 * as the editor's MAP sends it):
 *   bits 0-1  USB SEND, what the computer records: 0 OUTPUT (the pedal's sound, as v42; both channels of STEREO and GTR+BASS),
 *             1 DI (the guitar as it enters the chain, on both channels), 2 DI + OUT (the DI left, the pedal's sound right)
 *   bit 2     GUITAR: 0 MIX, 1 CUT: from USB RETURN's place on, the guitar is cut while the computer plays into the pedal
 *             (its playback stream open), and comes back when it stops
 *   bits 3-6  USB RETURN, where the computer's sound comes in: 0 OUTPUT (added at the output, stereo, as v42), 1 INPUT (the
 *             chain's start: the whole chain), 2 + b right before block b (PX_B_*, wherever the preset's order puts it)
 * Kept in the store's map record (px_store.h st_map_pack); 0, the default, is v42's USB audio */
static uint8_t px_ua_route;
#define PX_UA_SEND(r) ((r) & 3u)
#define PX_UA_CUT(r) (((r) >> 2) & 1u)
#define PX_UA_RET(r) (((r) >> 3) & 15u)
#define PX_UA_RET_N (2u + PX_NBLK)                     /* OUTPUT, INPUT, before each block */
static int px_ua_route_valid(uint32_t r) { return r < 128u && PX_UA_SEND(r) <= 2u && PX_UA_RET(r) < PX_UA_RET_N; }
#endif
/* the pedal's MIDI state, shared by the screen (ui.h) and the glue (px_midi_io.h) */
static px_midi_cfg_t mid_cfg;           /* all-zero until the store is read: omni, send on, clock off */
static uint8_t mid_usb_up;              /* a USB host is connected */
static uint8_t mid_last[3];
static uint8_t mid_c1_off;              /* v41: the second core stopped: 1 misread, 2 late, 3 barred, 4 fault, 5 silent, 0xFF other; 0 runs */             /* the last message received: type (PXM_*), data 1, data 2 */
static uint32_t px_midi_tx_chan(const px_midi_cfg_t *c) { return c->chan ? (uint32_t)c->chan - 1u : 0u; }

/* ---- the Control Change map (docs/MIDI.md) ---- */
enum { PXM_NONE, PXM_ON, PXM_TOGGLE, PXM_TYPE, PXM_PARAM, PXM_MASTER };
typedef struct { uint8_t kind, blk, k; } px_cc_t;
#define PXM_CC_MASTER 7u
#define PXM_CC_TOGGLE0 8u                              /* 8..19: block b flips on value 0, in the block order of 20..31 */
#define PXM_CC_ON0    20u                              /* 20..31: block b on/off */
#define PXM_CC_TYPE0  52u                              /* 52..63: block b model */
static uint32_t px_cc_param(uint32_t b, uint32_t k)    /* 60 settings over three runs of free numbers (38, Data Entry LSB, skipped) */
{
    uint32_t i = b * PX_NPAR + k;
    return i < 5u ? 33u + i : i < 18u ? 34u + i : i < 46u ? 70u + (i - 18u) : 102u + (i - 46u);
}
static uint32_t px_cc_of(const px_cc_t *t)
{
    switch (t->kind) {
    case PXM_ON:     return PXM_CC_ON0 + t->blk;
    case PXM_TOGGLE: return PXM_CC_TOGGLE0 + t->blk;
    case PXM_TYPE:   return PXM_CC_TYPE0 + t->blk;
    case PXM_PARAM:  return px_cc_param(t->blk, t->k);
    case PXM_MASTER: return PXM_CC_MASTER;
    }
    return 0;
}
static px_cc_t px_cc_tab[128];                         /* the inverse of px_cc_of, built once */
static uint8_t px_cc_tab_ok;
static void px_cc_build(void)
{
    px_cc_t t;
    uint32_t b, k;
    if (px_cc_tab_ok) return;
    for (b = 0; b < PX_NBLK; b++) {
        t.blk = (uint8_t)b; t.k = 0;
        t.kind = PXM_ON;   px_cc_tab[px_cc_of(&t)] = t;
        t.kind = PXM_TOGGLE; px_cc_tab[px_cc_of(&t)] = t;
        t.kind = PXM_TYPE; px_cc_tab[px_cc_of(&t)] = t;
        for (k = 0; k < PX_NPAR; k++) {
#if PX_OWN_FX   /* test build 53: GT's GTR TONE + PICKUP and INPUT are no Control Change (36, 37): a preset's set-up, not played; and
                 * 36 is a 14-bit pedal's second half (CC 4's) */
            if (b == PX_B_GATE && k >= PX_GT_TONE) continue;
#endif
            t.kind = PXM_PARAM; t.k = (uint8_t)k; px_cc_tab[px_cc_of(&t)] = t;
        }
    }
    t.kind = PXM_MASTER; t.blk = t.k = 0;
    px_cc_tab[px_cc_of(&t)] = t;
    px_cc_tab_ok = 1;
}

#if PX_OWN_FX
/* ---- test build 39: controls learned on the pedal (docs/MIDI.md, "Learned on the pedal") ----
 * A Control Change number from a controller (the footswitch over Bluetooth, or one over USB) is read as one of the pedal's
 * own numbers before anything else: a switch becomes a block's flip, the next or the previous preset, a tap of the delay's
 * tempo or the pad's catch; a knob or a pedal becomes a setting or the expression pedal. So a footswitch whose numbers
 * cannot be changed still drives the pedal, and it does without the editor open. Up to PXM_MAP_N, kept with the presets
 * (px_store.h). How a switch's messages count:
 *   PXM_MAP_PRESS  a value of 64 and up is a press, a value below it the release (a switch that sends 127, then 0)
 *   PXM_MAP_EACH   every message is a press (a switch that alternates 127 and 0, one message a press)
 *   PXM_MAP_VALUE  the value passes as it is (a knob, an expression pedal, or a number the pedal reads by its value) */
#define PXM_MAP_N 8u
enum { PXM_MAP_PRESS, PXM_MAP_EACH, PXM_MAP_VALUE };
/* ettorebox beta 55: HOLD, a learned control's fourth kind (MAP's mode, PL's low bits): a momentary switch held PXM_HOLD_MS acts on
 * its row once, as a press (px_midi_io.h px_mh_*). The same switch may have one other entry, PRESS or EACH: its short press, which
 * then acts when it is let go in time. A switch without a HOLD entry acts at once, as before */
#define PXM_MAP_HOLD 3u
#define PXM_HOLD_MS 600u
#define PXM_IS_HOLD(m) (((m) & 0x3Fu) == PXM_MAP_HOLD)
typedef struct { uint8_t src, dst, mode; } px_map_t;     /* src 0xFF: an empty entry */
static px_map_t mid_map[PXM_MAP_N];
static uint32_t mid_in_n;                              /* the musical messages received since boot (the editor's monitor) */
#define PXM_CC_TAP 116u                                /* (beta 55: here, for ui.h's TAP rows and tiles) */
#define PXM_CC_PAD  64u                                /* (px_midi_io.h: 64 catches a SYN PAD's chord, 116 taps the tempo, */
#define PXM_CC_NEXT 118u                               /* 117 is the expression pedal) 118 / 119 at 64 and up: the next / */
#define PXM_CC_PREV 119u                               /* the previous preset, as the footswitches */
#define PXM_CC_EXP 117u   /* test build 25: the expression pedal, 0..127 (engine/px_dsp.c px_exp: WHAMMY, AUTO WAH or volume) */
#define PXM_CC_BOOST 69u  /* ettorebox beta 56: the boost, on at 64 and up (a number no setting uses: docs/MIDI.md) */
static void px_midi_map_clear(void) { memset(mid_map, 0xFF, sizeof mid_map); }
/* a number the pedal reads: its map, or one of the image's own (64, 116, 117, 118, 119) */
static int px_midi_known(uint32_t cc)
{
    px_cc_build();
    return cc < 128u && (px_cc_tab[cc].kind != PXM_NONE || cc == PXM_CC_PAD || cc == 116u || cc == 117u ||
                         cc == PXM_CC_NEXT || cc == PXM_CC_PREV || (cc >= PXM_CC_SCENE0 && cc < PXM_CC_SCENE0 + PX_SC_N));
}
static uint32_t px_midi_map_count(void)                /* the entries in use */
{
    uint32_t i, n = 0;
    for (i = 0; i < PXM_MAP_N; i++) n += mid_map[i].src < 128u && px_midi_known(mid_map[i].dst);
    return n;
}
static int px_midi_map_valid(const px_map_t *e)        /* an entry as stored: empty, or a usable one */
{
    if (e->src == 0xFFu) return 1;
    return e->src < 128u && e->mode <= PXM_MAP_HOLD && px_midi_known(e->dst);
}
/* ---- test build 46: controls learned live, each a preset's own (docs/MIDI.md, "Learned live, one preset's") ----
 * On a block page, hold FX on its ON row or on a setting, then press a controller's switch or move its pedal: from then on
 * that control drives that row in this preset only (the slot's: kept with the presets, px_store.h). A preset's own control
 * wins over the ones learned in the editor (mid_map), which work in every preset. ON: a switch flips the block (PRESS or EACH,
 * told apart as the editor does: a release within the learn's 1.2 s is a momentary switch's), a pedal switches it (on at
 * 64 and up); a setting: the value, 0..127 to 0..100. Up to PXM_PL_N for all the presets together. A preset saved into another
 * slot takes its own with it (px_midi_pl_copy) */
#define PXM_PL_N 64u
#define PXM_PL_SLOTS 52u                               /* (px_store.h ST_NSLOT) */
/* ettorebox beta 54: the pedal's own footswitches, learned as a controller's switch is (on a block page's ON row, on a scene in
 * SCENES' view), with these two numbers; in SWITCHES' view they switch what they have (ui.h ui_stomp). One may have several rows
 * in a preset (px_midi_pl_put). No controller's: px_midi_io.h drops a received CC 126 or 127 */
#define PXM_CC_FSL 126u                                /* the left footswitch */
#define PXM_CC_FSR 127u                                /* the right one */
typedef struct { uint8_t slot, src, dst, mode, lo, hi, clo, chi; } px_pl_t;   /* slot 0xFF: an empty entry. lo / hi (test
                                       * build 47): a pedal's setting at the heel and the toe, 0..100; clo / chi (48): the values
                                       * the pedal sends there, 0..127 (the same twice: 0 and 127) */
static px_pl_t mid_pl[PXM_PL_N];
/* test build 51: a two-job pedal, in its mode (PXM_MAP_VALUE | PXM_PL_DUAL), on a setting of a block that has an on/off (not
 * the GATE's: PRESET LVL is the preset's own level). While that block is on, the pedal is that setting (a WAH's or AUTO WAH's
 * sweep and a WHAMMY's PEDAL go as the expression pedal, CC 117: the engine's own, smoothed, the heel and toe kept); while it
 * is off, the pedal is the volume (CC 117 again, along the pedal's own travel), wherever SETTINGS' VOL PEDAL puts it. So the
 * switch, scene or button that turns the effect on is the one that changes the pedal's job, as a multi-effect's toe switch.
 * One a preset (another one learned so takes its place). Bit 6, not 7: the editor's protocol carries 7 bits a byte, and the
 * counting kinds are 0 to 2 */
#define PXM_PL_DUAL 0x40u
#define PXM_PL_MODE(m) ((m) & 0x3Fu)
static void px_midi_pl_clear(void) { memset(mid_pl, 0xFF, sizeof mid_pl); }
static int px_midi_pl_dual_ok(uint32_t dst)           /* a setting a two-job pedal may have: a block's, not the GATE's */
{
    px_cc_build();
    return dst < 128u && px_cc_tab[dst].kind == PXM_PARAM && px_cc_tab[dst].blk != PX_B_GATE;
}
static int px_midi_pl_valid(const px_pl_t *e)          /* an entry as stored: empty, or a usable one */
{
    if (e->slot == 0xFFu) return 1;
    if ((e->mode & PXM_PL_DUAL) && (PXM_PL_MODE(e->mode) != PXM_MAP_VALUE || !px_midi_pl_dual_ok(e->dst))) return 0;
    return e->slot < PXM_PL_SLOTS && e->src < 128u && PXM_PL_MODE(e->mode) <= PXM_MAP_HOLD && px_midi_known(e->dst) &&
           e->lo <= 100u && e->hi <= 100u && e->clo < 128u && e->chi < 128u;
}
static int px_midi_pl_dual(uint32_t slot)              /* test build 51: the block of this preset's two-job pedal, or -1 */
{
    for (uint32_t i = 0; i < PXM_PL_N; i++)
        if (mid_pl[i].slot == slot && (mid_pl[i].mode & PXM_PL_DUAL) && px_midi_pl_dual_ok(mid_pl[i].dst))
            return px_cc_tab[mid_pl[i].dst].blk;
    return -1;
}
static int px_sw_dual(uint32_t sc);
static void px_midi_dual_sync(uint32_t slot) { (void)slot; PX_EXP_DUAL(px_sw_dual(px_sc.cur)); }   /* (beta 56: the scene's) */
static int px_midi_pl_row(uint32_t slot, uint32_t d1, uint32_t d2)   /* this preset's entry driving a row (either of its two
                                                                      * numbers: ON's flip and its on/off), or -1 */
{
    for (uint32_t i = 0; i < PXM_PL_N; i++)
        if (mid_pl[i].slot == slot && (mid_pl[i].dst == d1 || mid_pl[i].dst == d2)) return (int)i;
    return -1;
}
static uint32_t px_midi_pl_count(uint32_t slot)        /* this preset's entries (PXM_PL_SLOTS: all of them) */
{
    uint32_t i, n = 0;
    for (i = 0; i < PXM_PL_N; i++) n += mid_pl[i].slot != 0xFFu && (slot >= PXM_PL_SLOTS || mid_pl[i].slot == slot);
    return n;
}
static void px_midi_pl_drop_slot(uint32_t slot)        /* a preset's own controls gone (its slot back to the factory sound) */
{
    for (uint32_t i = 0; i < PXM_PL_N; i++) if (mid_pl[i].slot == slot) memset(&mid_pl[i], 0xFF, sizeof mid_pl[i]);
}
/* a preset's sound saved into another slot: its own controls go with it, in place of what that slot had (its old sound's).
 * The ones there is no room for are dropped: their count */
static uint32_t px_midi_pl_copy(uint32_t from, uint32_t to)
{
    uint32_t i, j, lost = 0;
    if (from == to || from >= PXM_PL_SLOTS || to >= PXM_PL_SLOTS) return 0;
    px_midi_pl_drop_slot(to);
    for (i = 0; i < PXM_PL_N; i++) {
        if (mid_pl[i].slot != from) continue;
        for (j = 0; j < PXM_PL_N && mid_pl[j].slot != 0xFFu; j++) { }
        if (j == PXM_PL_N) { lost++; continue; }
        mid_pl[j] = mid_pl[i]; mid_pl[j].slot = (uint8_t)to;
    }
    return lost;
}
/* one control a meaning, one row a control, in a preset: this one replaces what the preset had for either (beta 54: a footswitch
 * keeps its other rows, all switched together). 0, or -1: full */
static int px_midi_pl_put(uint32_t slot, uint32_t src, uint32_t dst, uint32_t mode, uint32_t d_other, uint32_t lo, uint32_t hi)
{
    int free_i = -1;
    for (uint32_t i = 0; i < PXM_PL_N; i++) {
        px_pl_t *e = &mid_pl[i];
        if (e->slot == slot && ((e->src == src && src < PXM_CC_FSL && PXM_IS_HOLD(e->mode) == PXM_IS_HOLD(mode)) || e->dst == dst ||
                                e->dst == d_other)) memset(e, 0xFF, sizeof *e);   /* (beta 55: a switch's HOLD beside its press) */
        if (e->slot == slot && (mode & PXM_PL_DUAL)) e->mode &= (uint8_t)~PXM_PL_DUAL;   /* (51: one two-job pedal a preset) */
        if (e->slot == 0xFFu && free_i < 0) free_i = (int)i;
    }
    if (free_i < 0) return -1;
    mid_pl[free_i] = (px_pl_t){ (uint8_t)slot, (uint8_t)src, (uint8_t)dst, (uint8_t)mode, (uint8_t)lo, (uint8_t)hi, 0u, 127u };
    return 0;
}
/* the learn, armed by the screen (ui.h) for one row of one preset: the next controller Control Change is taken, not played,
 * and so is that control's every message for 1.2 s, which tell what it is: values between 0 and 127, a pedal; a press and
 * its release, a momentary switch; else a switch that alternates (EACH). Nothing heard in 10 s: given up */
static struct {
    uint8_t on, got, seen, slot, knob, mid, press, rel, src, dsw, dval;   /* dsw / dval: the row's number for a switch / a pedal */
    uint8_t hold, last;                                             /* (test build 47: a control held off while its range is set;
                                                                     * 48: the value it sent last) */
    uint8_t pedal, keep, rdst, rmode;                               /* (test build 48, the guided learn: a pedal taken at its first
                                                                     * message; keep: the entry left to the screen, rdst / rmode) */
    uint32_t t_arm, t0, trel;                                       /* (the screen's clock; beta 55: when the release came, after
                                                                     * the press, +1: a HOLD from PXM_HOLD_MS) */
} mid_learn = {.hold = 0xFFu};
enum { PXL_NONE, PXL_WAIT, PXL_DONE, PXL_FULL, PXL_SILENT };
static void px_learn_arm(uint32_t slot, uint32_t dsw, uint32_t dval, int knob, uint32_t now)
{
    memset(&mid_learn, 0, sizeof mid_learn);
    mid_learn.hold = 0xFFu;
    mid_learn.on = 1; mid_learn.slot = (uint8_t)slot; mid_learn.dsw = (uint8_t)dsw; mid_learn.dval = (uint8_t)dval;
    mid_learn.knob = (uint8_t)(knob != 0); mid_learn.t_arm = now;
}
static void px_learn_cancel(void) { mid_learn.on = 0; }
static int px_learn_feed(uint32_t cc, uint32_t val)   /* a controller's Control Change: 1 = the learn took it (not played) */
{
    if (mid_learn.hold == cc) { mid_learn.last = (uint8_t)val; return 1; }   /* (its heel and toe being set: the pedal does not
                                                       * move the setting; where it is, for the screen) */
    if (!mid_learn.on) return 0;
    if (!mid_learn.got) { mid_learn.got = 1; mid_learn.src = (uint8_t)cc; }
    else if (cc != mid_learn.src) return 1;           /* (another control meanwhile: not played either) */
    mid_learn.last = (uint8_t)val;
    if (val > 0u && val < 127u) mid_learn.mid = 1;
    if (val >= 64u) mid_learn.press = 1; else if (mid_learn.press) mid_learn.rel = 1;
    return 1;
}
/* every pass of the screen while armed: PXL_WAIT, else how it ended (PXL_DONE: the entry is in, *src the control's number) */
static int px_learn_poll(uint32_t now, uint32_t *src)
{
    uint32_t dst, mode;
    if (!mid_learn.on) return PXL_NONE;
    if (!mid_learn.got) {
        if (now - mid_learn.t_arm < 10000u) return PXL_WAIT;
        mid_learn.on = 0;
        return PXL_SILENT;
    }
    if (!mid_learn.seen) { mid_learn.seen = 1; mid_learn.t0 = now; }   /* (the window opens on the pass that sees the first) */
    if (mid_learn.rel && !mid_learn.trel) mid_learn.trel = now - mid_learn.t0 + 1u;   /* (beta 55: how long it was held) */
    if (!mid_learn.pedal && (now - mid_learn.t0 < 1200u ||   /* (48: a pedal said to be one: no window; beta 55: a switch held */
                             (mid_learn.press && !mid_learn.rel && !mid_learn.mid && mid_learn.src < PXM_CC_FSL &&
                              now - mid_learn.t0 < 3000u)))   /* down: its release waited for, up to 3 s; not the pedal's own) */
        return PXL_WAIT;
    mid_learn.on = 0;
    *src = mid_learn.src;
    if (mid_learn.knob || mid_learn.mid || mid_learn.pedal) { dst = mid_learn.dval; mode = PXM_MAP_VALUE; }
    else { dst = mid_learn.dsw; mode = !mid_learn.rel ? PXM_MAP_EACH : mid_learn.trel > PXM_HOLD_MS ? PXM_MAP_HOLD : PXM_MAP_PRESS; }
    mid_learn.rdst = (uint8_t)dst; mid_learn.rmode = (uint8_t)mode;
    if (mid_learn.keep) return PXL_DONE;               /* (the screen puts it, once its heel and toe are set) */
    return px_midi_pl_put(mid_learn.slot, mid_learn.src, dst, mode, dst == mid_learn.dsw ? mid_learn.dval : mid_learn.dsw, 0u, 100u)
               ? PXL_FULL : PXL_DONE;
}
/* a learned control's message, read as the pedal's own: 1 = go on with *cc / *val (rewritten when learned), 0 = nothing to
 * do (a switch's release). Test build 46: the preset's own controls (slot: the preset playing) before the editor's */
static int px_midi_map_dst(uint32_t dst, uint32_t mode, uint32_t lo, uint32_t hi, uint32_t clo, uint32_t chi, uint32_t *cc,
                           uint32_t *val)
{
    *cc = dst;
    if (mode == PXM_MAP_VALUE) {                       /* test build 47: a setting's heel and toe (0..100), the value between */
        if ((lo != 0u || hi != 100u || (clo != chi && (clo != 0u || chi != 127u))) && px_cc_tab[dst & 127u].kind == PXM_PARAM) {
            int a = (int)clo, b = (int)chi, t;         /* (48: along the pedal's own travel, heel to toe; the same: 0 to 127) */
            if (a == b) { a = 0; b = 127; }
            t = ((int)*val - a) * 1000 / (b - a);
            t = t < 0 ? 0 : t > 1000 ? 1000 : t;
            const int k = (int)lo + (((int)hi - (int)lo) * t + ((int)hi >= (int)lo ? 500 : -500)) / 1000;
            *val = ((uint32_t)k * 127u + 50u) / 100u;  /* (pxm_to_cc: the map reads it back as k) */
        }
        return 1;
    }
    if (mode == PXM_MAP_PRESS && *val < 64u) return 0;
    /* a press: what the pedal's own number does for one (a flip happens on 0, everything else on 64 and up) */
    *val = dst >= PXM_CC_TOGGLE0 && dst < PXM_CC_TOGGLE0 + PX_NBLK ? 0u : 127u;
    return 1;
}
/* test build 51: a value along a pedal's own travel (clo heel, chi toe; the same twice: 0 and 127), as 0..127 */
static uint32_t px_midi_travel(uint32_t v, uint32_t clo, uint32_t chi)
{
    int a = (int)clo, b = (int)chi, t;
    if (a == b) { a = 0; b = 127; }
    t = ((int)v - a) * 127 / (b - a);
    return (uint32_t)(t < 0 ? 0 : t > 127 ? 127 : t);
}
/* test build 51: a two-job pedal's setting that is the expression pedal's own job in the engine: a WAH's or an AUTO WAH's sweep
 * (PEDAL, CENTER), a WHAMMY's PEDAL */
static int px_midi_dual_engine(const px_preset_t *pr, uint32_t b, uint32_t k)
{
    if (b == PX_B_SFX) { const uint32_t t = pr->type[b] % PX_SFX_COUNT; return (t == PX_SFX_WAH && k == 0u) || (t == PX_SFX_LFOWAH && k == 3u); }
    return b == PX_B_PITCH && pr->type[b] % PX_PIT_COUNT == PX_PIT_WHAMMY && k == 3u;
}
static int px_midi_map_in(uint32_t *cc, uint32_t *val, uint32_t slot, const px_preset_t *pr)   /* pr: the sound playing */
{
    uint32_t i;
    for (i = 0; i < PXM_PL_N; i++) {
        const px_pl_t *e = &mid_pl[i];
        if (e->slot != slot || e->src != *cc || PXM_IS_HOLD(e->mode) || !px_midi_known(e->dst)) continue;   /* (HOLD: px_midi_io.h) */
        if ((e->mode & PXM_PL_DUAL) && pr && px_midi_pl_dual_ok(e->dst)) {   /* test build 51: a two-job pedal */
            const px_cc_t t = px_cc_tab[e->dst];
            if (!pr->on[t.blk]) { *val = px_midi_travel(*val, e->clo, e->chi); *cc = PXM_CC_EXP; return 1; }   /* the volume */
            if (px_midi_dual_engine(pr, t.blk, t.k)) {     /* the engine's wah or whammy, from the setting's heel and toe */
                (void)px_midi_map_dst(e->dst, PXM_MAP_VALUE, e->lo, e->hi, e->clo, e->chi, cc, val);
                *cc = PXM_CC_EXP;
                return 1;
            }
        }
        return px_midi_map_dst(e->dst, PXM_PL_MODE(e->mode), e->lo, e->hi, e->clo, e->chi, cc, val);
    }
    for (i = 0; i < PXM_MAP_N; i++) {
        const px_map_t *e = &mid_map[i];
        if (e->src == *cc && !PXM_IS_HOLD(e->mode) && px_midi_known(e->dst)) return px_midi_map_dst(e->dst, e->mode, 0u, 100u, 0u, 127u, cc, val);
    }
    return 1;
}
/* ettorebox beta 56: the preset's parallel section, Helix's path B (engine/px_dsp.h px_path_t; ui.h draws and sets it): in
 * px_sr.path, the split's column (0xFF: none) and the merge's (one past the section's last), path B's blocks (a bit a block,
 * never the AMP), path A's and path B's levels (0 OFF, then -30 dB at 1 up to +6 dB at 37, a dB a step; anything else 0 dB).
 * The section stays in one half of the chain (columns 1-6 or 7-12), as one of Helix's paths */
#define PX_PL_DEF 31u
#define PX_PL_MAX 37u
static int px_path_on(void)
{
    const uint32_t sp = px_sr.path[0], mg = px_sr.path[1];
    return sp < PX_NBLK && mg > sp && mg <= PX_NBLK && sp / 6u == (mg - 1u) / 6u;
}
static uint32_t px_path_bm(void) { return px_path_on() ? (px_sr.path[2] | (uint32_t)px_sr.path[3] << 8) & 0xFFFu & ~(1u << PX_B_AMP) : 0u; }
static uint32_t px_path_lvl(uint32_t k) { const uint32_t v = px_sr.path[4u + (k & 1u)]; return v > PX_PL_MAX ? PX_PL_DEF : v; }
static float px_path_gain(uint32_t v) { return v ? powf(10.0f, ((float)v - (float)PX_PL_DEF) * 0.05f) : 0.0f; }
static void px_path_get(px_path_t *pt)                 /* (the engine's, px_audio.h ui_to_px) */
{
    pt->sp = pt->mg = 0xFFu; pt->bm = 0; pt->ga = pt->gb = 1.0f;
    if (!px_path_on()) return;
    pt->sp = px_sr.path[0]; pt->mg = px_sr.path[1]; pt->bm = (uint16_t)px_path_bm();
    pt->ga = px_path_gain(px_path_lvl(0)); pt->gb = px_path_gain(px_path_lvl(1));
}
static void px_path_clear(void) { memset(px_sr.path, 0xFF, sizeof px_sr.path); }   /* (as a blank record: none, the levels 0 dB) */
/* ettorebox beta 56: each scene's switches, in place of the controls learned (px_sr.sw[scene], PX_SR_SW bytes; px_sr.flags bit
 * 4 + s: scene s has its own). Six switches, 3 bytes each: the pedal's FOOT L and FOOT R (in PLAY's SWITCHES view) and the
 * Chocolate's A-D (px_g6.choc; their long presses, px_g6.lng, recall scenes 1-4 in every preset, px_midi_io.h). Byte 0: the job (its
 * high 4 bits) and its block (low 4); bytes 1 and 2: A/B's two models, SCENE's scene. Then the expression pedal (px_g6.exp_cc),
 * 4 bytes: its job and block; the setting (bits 0-2; bit 7: two jobs, the volume while the block is off); the setting at the
 * heel and at the toe (0..100). A scene without its own: no switch does anything (beta 62: each the base's, px_sw_at below), the
 * expression pedal is the pedal's own (AUTO, as CC 117: a WHAMMY when on, else a WAH or AUTO WAH when on, else the volume).
 * Ettorebox beta 59: HOLD, a block flipped only while the switch is held (on while held if it was off: the FEEDBACKER, a boost,
 * a delay's throw; ui.h ui_sw_hold) */
#define PX_SW_N 6u                                     /* FOOT L, FOOT R, A, B, C, D */
#define PX_SW_A 2u
#define PX_SW_EXP (PX_SW_N * 3u)
/* Ettorebox beta 62: BOOST (the boost on and off), NOTHING (a scene's switch that does nothing, the base's job not taken) and
 * PARAM + k (setting k of the block between two values: byte 1 its ON value, byte 2 its OFF one, 0..100; a press sets the ON value,
 * or the OFF one when it is already there). The job is 4 bits on the pedal; GLOBALS and SCENE send its fourth bit in the table's
 * byte 22 (px_editor.h ed_sw_byte: SysEx bytes are 7 bits) */
enum { PX_J_NONE, PX_J_ON, PX_J_AB, PX_J_SCENE, PX_J_TAP, PX_J_NEXT, PX_J_PREV, PX_J_HOLD, PX_J_BOOST, PX_J_NOTHING, PX_J_PARAM,
       PX_J_N = PX_J_PARAM + 5 };
enum { PX_E_AUTO, PX_E_NONE, PX_E_SET, PX_E_N };
#define PX_E_DUAL 0x80u
#define PX_SW_EXT 22u                                  /* (the table's byte with each switch's job's fourth bit, on the wire) */
typedef char px_g6_base_check[(PX_J_BOOST == 8 && PX_J_TAP == 4 && PX_J_N == 15 && PX_SW_EXP == 18u && PX_SR_SW == 24u &&
                               sizeof ((px_g6_t *)0)->base == PX_SR_SW) ? 1 : -1];
static int px_sw_has(uint32_t sc) { return (px_sr.flags >> (4u + (sc & 3u)) & 1u) != 0u; }
static int px_choc_of(const uint8_t *n, uint32_t cc)   /* which of the four numbers n is cc (0..3), -1 none */
{
    for (uint32_t i = 0; i < 4u; i++) if (n[i] == cc) return (int)i;
    return -1;
}
#define px_choc(cc) px_choc_of(px_g6.choc, (cc))       /* which of the Chocolate's A-D sends cc as its press (0..3), -1 none */
#define px_choc_long(cc) px_choc_of(px_g6.lng, (cc))   /* (beta 60) and as its long press */
/* ettorebox beta 62: the entry switch i follows in scene sc: the scene's own when it gives it a job, else the base's (px_g6.base);
 * the expression pedal's likewise, the scene's own unless it leaves it AUTO */
static const uint8_t *px_sw_at(uint32_t sc, uint32_t i)
{
    const uint8_t *const s = px_sr.sw[sc & 3u] + 3u * i;
    return px_sw_has(sc) && (s[0] >> 4) != PX_J_NONE ? s : px_g6.base + 3u * i;
}
static uint32_t px_sw_exp_job_of(const uint8_t *e)    /* an expression pedal's entry's job (PX_E_AUTO: the pedal's own) */
{
    const uint32_t j = e[0] >> 4, b = e[0] & 15u;
    if (j >= PX_E_N) return PX_E_AUTO;
    if (j == PX_E_SET && (b >= PX_NBLK || b == PX_B_GATE || (e[1] & 7u) >= PX_NPAR || e[2] > 100u || e[3] > 100u)) return PX_E_AUTO;
    return j;
}
static const uint8_t *px_sw_exp_at(uint32_t sc)
{
    const uint8_t *const e = px_sr.sw[sc & 3u] + PX_SW_EXP;
    return px_sw_has(sc) && px_sw_exp_job_of(e) != PX_E_AUTO ? e : px_g6.base + PX_SW_EXP;
}
static uint32_t px_sw_job_of(const uint8_t *s)        /* an entry's job (PX_J_NONE: none, or one no build writes) */
{
    const uint32_t j = s[0] >> 4, b = s[0] & 15u;
    if (j >= PX_J_N || j == PX_J_NOTHING) return PX_J_NONE;
    if ((j == PX_J_ON || j == PX_J_AB || j == PX_J_HOLD || j >= PX_J_PARAM) && b >= PX_NBLK) return PX_J_NONE;
    if (j == PX_J_AB && (s[1] >= (uint32_t)px_ntypes((int)b) || s[2] >= (uint32_t)px_ntypes((int)b))) return PX_J_NONE;
#if !PX_AMP_FIT
    if (j == PX_J_AB && b == PX_B_AMP) return PX_J_NONE;   /* (beta 57: the AMP has one model) */
#endif
    if (j == PX_J_SCENE && s[1] >= PX_SC_N) return PX_J_NONE;
    if (j >= PX_J_PARAM && (b == PX_B_GATE || s[1] > 100u || s[2] > 100u)) return PX_J_NONE;   /* (beta 62; the setting's
                                                        * place against the block's model: at the press, ui.h ui_sw_do) */
    return j;
}
static uint32_t px_sw_job(uint32_t sc, uint32_t i)    /* switch i's job in scene sc, its own or the base's */
{
    return i < PX_SW_N ? px_sw_job_of(px_sw_at(sc, i)) : (uint32_t)PX_J_NONE;
}
static int sw_is_boost(uint32_t i) { return px_sw_job(px_sc.cur, i) == PX_J_BOOST; }   /* (beta 62: a job; up to 61 SETTINGS'
                                                        * BOOST SWITCH, px_g6.boost_sw) */
/* ettorebox beta 63: the previous and the next preset from the Chocolate, a button pressed twice (SETTINGS' DOUBLE TAP PREV
 * and DOUBLE TAP NEXT: which button, or none; px_g6.flags bits 2-4 and 5-7). Its A+B and C+D are its own E and F, kept for its
 * banks: it sends nothing for them (on the pedal, LAST: did not change). The press of k (0..3: A..D) at ms, less than
 * PX_TWICE_MS after the press of the same button that armed it, is a double tap: -1 the previous preset, 1 the next (neither
 * press kept); else 0, a press of its own, which arms a double tap if k is one of the two buttons and its job (job, in the
 * scene playing) wants one press only (px_twice_ok: not a tap of the tempo, a preset step, HOLD). px_midi_io.h: the first
 * press's job done at once, taken back by the second */
#define PX_TWICE_MS 500u
typedef struct { uint32_t t; uint8_t k, n; } px_pair_t;
static uint32_t px_twice_btn(uint32_t sh)              /* (sh PX_G6_TWP or PX_G6_TWN: 1-4 A-D, 0 none) */
{
    const uint32_t b = (uint32_t)(px_g6.flags >> sh) & 7u;
    return b <= 4u ? b : 0u;
}
static void px_twice_set(uint32_t sh, uint32_t b)      /* (b 0-4; the other step's, if the same button, none) */
{
    const uint32_t o = sh == PX_G6_TWP ? PX_G6_TWN : PX_G6_TWP;
    uint32_t f = px_g6.flags & ~(7u << sh);
    if (b > 4u) b = 0;
    if (b && ((f >> o) & 7u) == b) f &= ~(7u << o);
    px_g6.flags = (uint8_t)(f | b << sh);
}
static int px_twice_ok(uint32_t job)                   /* (a job that wants each press of its own keeps it) */
{
    return job != PX_J_TAP && job != PX_J_NEXT && job != PX_J_PREV && job != PX_J_HOLD;
}
static int px_twice_press(px_pair_t *p, uint32_t k, uint32_t ms, uint32_t job)
{
    const int dir = px_twice_btn(PX_G6_TWP) == k + 1u ? -1 : px_twice_btn(PX_G6_TWN) == k + 1u ? 1 : 0;
    if (dir && p->n && p->k == k && ms - p->t < PX_TWICE_MS) { p->n = 0; return dir; }
    p->n = (uint8_t)(dir && px_twice_ok(job)); p->t = ms; p->k = (uint8_t)k;
    return 0;
}
static uint32_t px_sw_exp_job(uint32_t sc) { return px_sw_exp_job_of(px_sw_exp_at(sc)); }   /* (in scene sc, its own or the base's) */
static void px_sw_clear(uint32_t sc)                  /* scene sc's own switches: none (the base's), the pedal the base's */
{
    uint8_t *const s = px_sr.sw[sc & 3u];
    memset(s, 0, PX_SR_SW);
    s[PX_SW_EXP + 3u] = 100u;
    px_sr.flags |= (uint8_t)(0x10u << (sc & 3u));
}
static int px_sw_dual(uint32_t sc)                    /* scene sc's two-job pedal's block, or -1 */
{
    const uint8_t *const e = px_sw_exp_at(sc);
    return px_sw_exp_job(sc) == PX_E_SET && (e[1] & PX_E_DUAL) ? (int)(e[0] & 15u) : -1;
}
/* the expression pedal's message, as the scene playing has it: 1 = go on with *cc / *val (the pedal's own numbers), 0 = none */
static int px_sw_exp_in(uint32_t *cc, uint32_t *val, const px_preset_t *pr)
{
    const uint8_t *const e = px_sw_exp_at(px_sc.cur);
    const uint32_t j = px_sw_exp_job(px_sc.cur), b = e[0] & 15u, k = e[1] & 7u;
    if (j == PX_E_NONE) return 0;
    if (j == PX_E_AUTO || ((e[1] & PX_E_DUAL) && !pr->on[b])) {   /* (its own; a two-job pedal's block off: the volume) */
        *val = px_midi_travel(*val, px_g6.exp_lo, px_g6.exp_hi); *cc = PXM_CC_EXP;
        return 1;
    }
    px_cc_build();
    (void)px_midi_map_dst(px_cc_param(b, k), PXM_MAP_VALUE, e[2], e[3], px_g6.exp_lo, px_g6.exp_hi, cc, val);
    if ((e[1] & PX_E_DUAL) && px_midi_dual_engine(pr, b, k)) *cc = PXM_CC_EXP;   /* (the engine's wah or whammy, from the heel
                                                        * and the toe) */
    return 1;
}
/* ettorebox beta 55: the WAH's AUTO OFF (its fifth setting, tenths of a second; 0 OFF). Switched on, the WAH is heard only while
 * the pedal moves: still for that long, it rests, and the next move brings it back. The preset keeps it on as switched (no
 * EDITED, SAVE as it is): px_audio.h ui_to_px hands the engine the WAH off while it rests, and the engine keeps the pedal the
 * wah's (px_exp_auto), never the volume. Switched off, the pedal is the volume as before. A move: 3 or more from the pedal's
 * value last counted (its own value, before the map), so a pot's jitter does not hold the wah on. It waits while a WHAMMY that
 * is on has the pedal, and while a two-job pedal is another block's */
static uint8_t aw_live, aw_ref = 0xFFu, aw_kick;      /* heard now; the pedal's value last counted; a move just brought it in */
static uint32_t aw_t, aw_slot;                         /* that move's time (ms); the preset it was in */
static PXM_SMALL uint32_t px_aw_ms(uint32_t slot, const px_preset_t *p)   /* how long still before it rests (ms); 0: out */
{
    if (!p->on[PX_B_SFX] || p->type[PX_B_SFX] % PX_SFX_COUNT != PX_SFX_WAH) return 0u;
    const int d = px_sw_dual(px_sc.cur);               /* (who has the pedal, in the engine's order: a two-job pedal's block, */
    if (d >= 0 ? d != PX_B_SFX : p->on[PX_B_PITCH] && p->type[PX_B_PITCH] % PX_PIT_COUNT == PX_PIT_WHAMMY) return 0u;   /* else a
                                                        * WHAMMY that is on) */
    return p->p[PX_B_SFX][4] * 100u;
}
static PXM_SMALL void px_aw_feed(uint32_t cc, uint32_t raw, uint32_t ms, uint32_t slot, const px_preset_t *p)   /* mapped */
{
    px_cc_build();
    if (cc != PXM_CC_EXP && (cc > 127u || px_cc_tab[cc].kind != PXM_PARAM || px_cc_tab[cc].blk != PX_B_SFX || px_cc_tab[cc].k))
        return;                                        /* (117, or the SFX's first setting: the WAH's PEDAL) */
    if (raw + 2u - aw_ref <= 4u) return;               /* (within 2 of the last counted: still) */
    aw_ref = (uint8_t)raw;
    if (!px_aw_ms(slot, p)) return;
    aw_t = ms; aw_slot = slot;
    if (!aw_live) aw_kick = 1;
    aw_live = 1;
}
static PXM_SMALL void px_aw_tick(uint32_t now, uint32_t slot, const px_preset_t *p)   /* every main-loop pass */
{
    if (aw_live) { const uint32_t t = px_aw_ms(slot, p); if (!t || slot != aw_slot || now - aw_t >= t) aw_live = 0; }
}
#endif

/* 0..100 <-> 0..127; a model number <-> the middle of its slice of 0..127 */
static uint32_t pxm_to_cc(uint32_t v) { return (v * 127u + 50u) / 100u; }
static uint32_t pxm_from_cc(uint32_t c) { return (c * 100u + 63u) / 127u; }
static uint32_t pxm_type_to_cc(uint32_t t, uint32_t n) { return (t * 128u + 64u) / n; }
static uint32_t pxm_type_from_cc(uint32_t c, uint32_t n) { return c * n / 128u; }

/* ---- a received message ---- */
enum { PXM_IGNORE, PXM_PC, PXM_CC, PXM_CLOCK, PXM_START, PXM_STOP };
typedef struct { uint8_t type, d1, d2; } px_midi_msg_t;

/* One USB-MIDI event packet: byte 0 = cable number << 4 | code index, bytes 1..3 = the MIDI message. Only the
 * channel voice messages the map uses and the realtime clock / transport bytes pass; everything else is ignored.
 * A message on another channel than the setting is ignored (omni: any). */
static px_midi_msg_t px_midi_decode(const px_midi_cfg_t *cfg, uint32_t pkt)
{
    px_midi_msg_t m = {PXM_IGNORE, 0, 0};
    uint32_t cin = pkt & 15u, st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0xFFu, d2 = (pkt >> 24) & 0xFFu;
    if (cin == 0xFu) {                                 /* a single byte: realtime */
        if (st == 0xF8u) m.type = PXM_CLOCK;
        else if (st == 0xFAu || st == 0xFBu) m.type = PXM_START;
        else if (st == 0xFCu) m.type = PXM_STOP;
        return m;
    }
    if (cin != 0xBu && cin != 0xCu) return m;          /* not a Control Change or a Program Change */
    if ((st >> 4) != cin || (d1 & 0x80u)) return m;    /* the status does not match the code index, or bad data */
    if (cin == 0xBu && (d2 & 0x80u)) return m;
    if (cfg->chan && (st & 15u) != (uint32_t)cfg->chan - 1u) return m;
    m.type = cin == 0xCu ? PXM_PC : PXM_CC;
    m.d1 = (uint8_t)d1;
    m.d2 = (uint8_t)(cin == 0xBu ? d2 : 0);
    return m;
}

/* A Control Change on the preset. Returns 1 when the sound changed. `master` (0..100) is set for CC 7 (a change
 * is reported through *master_set). Numbers outside the map change nothing (modulation wheel, sustain, "all notes
 * off"...). */
static int px_midi_cc_apply(px_preset_t *p, uint32_t cc, uint32_t val, uint32_t *master, int *master_set)
{
    px_cc_t t;
    uint32_t v;
    px_cc_build();
    if (cc > 127u || val > 127u) return 0;
    t = px_cc_tab[cc];
    switch (t.kind) {
    case PXM_ON:
        v = val >= 64u;
        if (p->on[t.blk] == v) return 0;
        p->on[t.blk] = (uint8_t)v;
        return 1;
    case PXM_TOGGLE:                                   /* the pedal holds the state, so a preset change cannot put a footswitch out of step */
#if PX_OWN_FX
        if (val && !mid_cfg.each) return 0;            /* (test build 39: EACH PRESS, every message flips) */
#else
        if (val) return 0;
#endif
        p->on[t.blk] = !p->on[t.blk];
        return 1;
    case PXM_TYPE:
        v = pxm_type_from_cc(val, (uint32_t)px_ntypes(t.blk));
#if !PX_AMP_FIT
        if (t.blk == PX_B_AMP) v = PX_AMP_NAM;         /* (beta 57: NAM alone) */
#endif
#if PX_OWN_FX
        if (!px_type_listed(t.blk, (int)v)) return 0;  /* (beta 59: a model left out of the lists: not by a controller either) */
#endif
        if (p->type[t.blk] == v) return 0;
        p->type[t.blk] = (uint8_t)v;
        return 1;
    case PXM_PARAM:
        v = pxm_from_cc(val);
        if (p->p[t.blk][t.k] == v) return 0;
        p->p[t.blk][t.k] = (uint8_t)v;
        return 1;
    case PXM_MASTER:
        *master = pxm_from_cc(val);
        *master_set = 1;
        return 0;
    }
    return 0;
}

/* ---- what the pedal sends: it follows the preset it plays ---- */
typedef struct {
    px_preset_t seen;          /* the sound the host was last told about */
    uint8_t slot;              /* the slot it was last told about (Program Change) */
    uint8_t valid;             /* 0 until the first sync after boot: nothing is sent for the sound we start with */
} px_midi_tx_t;

/* Take the pedal's present state as already known to the host (after a message received from it, at boot). */
static void px_midi_tx_sync(px_midi_tx_t *t, const px_preset_t *cur, uint32_t slot)
{
    t->seen = *cur;
    t->slot = (uint8_t)slot;
    t->valid = 1;
}

/* The next message to send as a USB-MIDI event packet (cable 0), 0 = nothing to say. A slot change is a Program
 * Change and tells the host the whole new sound at once (no CC burst); after that, each changed setting is one
 * Control Change, in the order on / model / settings of the blocks. Call again while the ring has room. */
static uint32_t px_midi_tx_next(px_midi_tx_t *t, const px_midi_cfg_t *cfg, const px_preset_t *cur, uint32_t slot)
{
    uint32_t ch = px_midi_tx_chan(cfg), b, k;
    px_cc_t c;
    if (!t->valid) { px_midi_tx_sync(t, cur, slot); return 0; }
    if (!cfg->send) { px_midi_tx_sync(t, cur, slot); return 0; }
    if (t->slot != slot) {
        px_midi_tx_sync(t, cur, slot);
        return 0xCu | ((0xC0u | ch) << 8) | (slot << 16);
    }
    px_cc_build();
    for (b = 0; b < PX_NBLK; b++) {
        if (cur->on[b] != t->seen.on[b]) {
            t->seen.on[b] = cur->on[b];
            c.kind = PXM_ON; c.blk = (uint8_t)b; c.k = 0;
            return 0xBu | ((0xB0u | ch) << 8) | (px_cc_of(&c) << 16) | ((cur->on[b] ? 127u : 0u) << 24);
        }
        if (cur->type[b] != t->seen.type[b]) {
            t->seen.type[b] = cur->type[b];
            c.kind = PXM_TYPE; c.blk = (uint8_t)b; c.k = 0;
            return 0xBu | ((0xB0u | ch) << 8) | (px_cc_of(&c) << 16) |
                   (pxm_type_to_cc(cur->type[b], (uint32_t)px_ntypes((int)b)) << 24);
        }
        for (k = 0; k < PX_NPAR; k++) {
#if PX_OWN_FX
            if (b == PX_B_GATE && k >= PX_GT_TONE) continue;   /* (test build 53: not sent either, as not read) */
#endif
            if (cur->p[b][k] != t->seen.p[b][k]) {
                t->seen.p[b][k] = cur->p[b][k];
                c.kind = PXM_PARAM; c.blk = (uint8_t)b; c.k = (uint8_t)k;
#if PX_OWN_FX
                return 0xBu | ((0xB0u | ch) << 8) | (px_cc_of(&c) << 16) |   /* (beta 55: a note value, past 100: 127) */
                       (pxm_to_cc(cur->p[b][k] > 100u ? 100u : cur->p[b][k]) << 24);
#else
                return 0xBu | ((0xB0u | ch) << 8) | (px_cc_of(&c) << 16) | (pxm_to_cc(cur->p[b][k]) << 24);
#endif
            }
        }
    }
    return 0;
}

/* ---- MIDI clock -> a quarter note ----
 * 24 clocks per quarter note. The time of 24 clocks is measured from the first of a run to the 25th (one run is
 * one quarter note), so a timestamp's jitter of a millisecond or two is spread over the whole note. A run that is
 * broken (a gap of more than 100 ms between two clocks, or a Stop) starts over. A time is reported once two runs in
 * a row agree within 3 ms, so a drifting host does not make the delay time jump. */
typedef struct { uint32_t first_ms, last_ms, n, prev_q; } px_midi_clock_t;
static void px_midi_clock_reset(px_midi_clock_t *c) { c->n = 0; c->prev_q = 0; }
/* feed one clock at time `ms`; returns the quarter note in ms (200..2000), or 0 */
static uint32_t px_midi_clock_tick(px_midi_clock_t *c, uint32_t ms)
{
    uint32_t q;
    if (c->n && ms - c->last_ms > 100u) c->n = 0;
    c->last_ms = ms;
    if (c->n == 0) { c->first_ms = ms; c->n = 1; return 0; }
    if (++c->n < 25u) return 0;
    q = ms - c->first_ms;
    c->first_ms = ms;
    c->n = 1;
    if (q < 200u || q > 2000u) { c->prev_q = 0; return 0; }
    if (c->prev_q && (q > c->prev_q ? q - c->prev_q : c->prev_q - q) <= 3u) { c->prev_q = q; return q; }
    c->prev_q = q;
    return 0;
}
#if PX_OWN_FX
/* ---- ettorebox beta 55: the tempo (docs/MIDI.md "Tempo") ----
 * One beat (a quarter note) in ms, as the last of these set it: a tap (px_midi_tap, below: CC 116, a switch learned on
 * TIME or RATE, a footswitch in STOMP), MIDI clock (CLOCK > TEMPO), a preset with its own (PX_SC_LOAD: its slot's, px_store.h
 * st_tempo) or the web editor. A note value (TIME, RATE past 100: engine/px_dsp.h) follows it; px_audio.h hands each change to
 * the engine (a_tp_sync). It is not part of the preset: a tap never makes it EDITED, and SAVE keeps it in the slot when the
 * preset has a note value */
static struct {
    float ms;                                          /* one beat, 200..2000 ms (300..30 BPM) */
    uint32_t seq;                                      /* bumped at each change */
    uint32_t down, down_seq;                           /* a downbeat's ms (a tap, MIDI Start), for the change numbered down_seq */
} pxt = {500.0f, 0u, 0u, ~0u};
static void pxt_set(float ms, int down, uint32_t at)
{
    pxt.ms = ms < 200.0f ? 200.0f : ms > 2000.0f ? 2000.0f : ms;
    pxt.seq++;
    if (down) { pxt.down = at; pxt.down_seq = pxt.seq; }
}
static uint32_t pxt_bpm(void) { return (uint32_t)(60000.0f / pxt.ms + 0.5f); }
static uint32_t st_tempo(uint32_t k);                  /* (px_store.h: slot k's tempo in BPM, 0: none) */
static void pxt_slot(uint32_t bpm) { if (bpm) pxt_set(60000.0f / (float)bpm, 0, 0u); }   /* (PX_SC_LOAD) */
/* test build 24: tap tempo, from a controller's footswitch (the M-VAVE Chocolate over Bluetooth, or USB). CC 116 at 64 and up
 * is a tap (a footswitch's release, value 0, is not). Two taps 200 ms to 2 s apart set the tempo to their interval; from the
 * third tap on, to the mean of the last three intervals. A pause of more than 2 s starts over. Ettorebox beta 55: the tempo
 * (px_midi.h pxt), which the note values follow (TIME, RATE past 100), the downbeat on this tap; a TIME in ms is left as it is
 * (it was set to the interval). Also a switch learned on TIME or RATE (px_midi_map_dst), a footswitch in STOMP (ui.h ui_stomp) */
#ifndef PXM_TAP_NOTE
#define PXM_TAP_NOTE() ui_tap_note()                   /* (ui.h: TEMPO 120 BPM, a moment, in the footer) */
static void ui_tap_note(void);
#endif
static uint32_t tap_ms, tap_n, tap_iv[3];
static void px_midi_tap(uint32_t ms)
{
    const uint32_t d = ms - tap_ms;
    uint32_t k, s = 0u, i;
    if (!tap_n || d > 2000u) { tap_n = 1u; tap_ms = ms; return; }
    if (d < 200u) return;                                       /* (a bounce, or a second message of one press) */
    tap_ms = ms;
    tap_iv[(tap_n - 1u) % 3u] = d;
    tap_n++;
    k = tap_n - 1u < 3u ? tap_n - 1u : 3u;
    for (i = 0; i < k; i++) s += tap_iv[i];
    pxt_set((float)s / (float)k, 1, ms);
    PXM_TAP_NOTE();
}
#endif

