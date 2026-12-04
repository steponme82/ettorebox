/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — host test of the preset store (firmware/px_store.h) on a simulated NOR flash:
 * save / reload, alternate copies, a power cut at every step of a save, the bytes the update loader reads
 * (0xF00.. of each sector) kept erased, writes only inside the store.
 *   cc -O1 -Iengine tests/test_store.c engine/px_dsp.c -lm -o build/test_store && build/test_store */
#include <stdint.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "px_dsp.h"
#include "../firmware/px_midi.h"
#if PX_OWN_FX
/* ettorebox beta 53: one biquad's gain in dB at f Hz (44.1 kHz), c = b0 b1 b2 a1 a2 (the EQ's test) */
static double eq_db(const float *c, double f)
{
    const double w = 2.0 * 3.14159265358979 * f / 44100.0, c1 = cos(w), s1 = sin(w), c2 = cos(2.0 * w), s2 = sin(2.0 * w);
    const double nr = c[0] + c[1] * c1 + c[2] * c2, ni = -(c[1] * s1 + c[2] * s2);
    const double dr = 1.0 + c[3] * c1 + c[4] * c2, di = -(c[3] * s1 + c[4] * s2);
    return 10.0 * log10((nr * nr + ni * ni) / (dr * dr + di * di));
}
static int a_in_gain_n;                                  /* test build 39: INPUT applied (px_audio.h's, counted here) */
static void a_in_gain_apply(void) { a_in_gain_n++; }
static int a_tails_n;                                    /* test build 40: TAILS to the engine (px_audio.h's, counted here) */
static void a_tails_apply(void) { a_tails_n++; }
static int a_inz_n;
static void a_inz_apply(void) { a_inz_n++; }      /* (test build 46: IN-Z to the input, counted) */
#endif

static uint8_t nor[0x100000];
static int fails, ops, cut_at = -1, dead;          /* power cut: after cut_at flash operations nothing more happens */
#define CHECK(c, what) do { if (!(c)) { printf("FAIL %s\n", what); fails++; } } while (0)
static int in_store(uint32_t off, uint32_t n)
{
#if PX_OWN_FX
    if (off >= 0xE5000u && off + n <= 0xEE000u) return 1;   /* (ettorebox beta 56: the scene records' area, px_scstore.h) */
#endif
    return off >= 0xF0000u && off + n <= 0xF4000u;
}

/* ---- the firmware pieces px_store.h uses ---- */
static uint32_t ota_crc16(const uint8_t *p, uint32_t n, uint32_t c)
{
    while (n--) { c ^= (uint32_t)*p++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000u ? (c << 1) ^ 0x1021u : c << 1; c &= 0xFFFFu; }
    return c;
}
static int ota_fread(uint32_t off, void *p, uint32_t n) { memcpy(p, nor + off, n); return 0; }
static int fl_erase4k(uint32_t off, uint32_t *t)
{
    (void)t;
    if (!in_store(off, 0x1000) || (off & 0xFFF)) { printf("FAIL erase outside the store %x\n", off); fails++; return -1; }
    if (dead || (cut_at >= 0 && ops++ >= cut_at)) { dead = 1; return 0; }
    memset(nor + off, 0xFF, 0x1000);
    return 0;
}
static int fl_write(uint32_t off, const uint8_t *s, uint32_t n)
{
    if (!in_store(off, n)) { printf("FAIL write outside the store %x\n", off); fails++; return -1; }
    for (uint32_t i = 0; i < n; i++) {                 /* a cut can land in the middle of a write */
        if (dead || (cut_at >= 0 && ops++ >= cut_at)) { dead = 1; return 0; }
        nor[off + i] &= s[i];
    }
    return 0;
}
static volatile uint8_t a_mute;
static void fm1_wdt_feed(void) {}
static void fm1_delay_ms(int ms) { (void)ms; }
#define FM1_IRQ_ALNK0 11
static void fm1_irq_mask(int n) { (void)n; }
static void fm1_irq_unmask(int n) { (void)n; }
static void a_irq_gap_skip(void) { }                   /* (px_audio.h: the Bluetooth images time the audio interrupt) */
static void a_collect(void) {}
static uint8_t px_flash_ok = 1;
static uint32_t cur_preset;
static px_preset_t PRESET;
static void st_get(uint32_t k, px_preset_t *p);
static void load_preset(uint32_t i) { st_get(i, &PRESET); }
#define ST_IRQ_OFF() ((void)0)
#include "../firmware/px_store.h"

static void reboot(void) { memset(st_slot, 0, sizeof st_slot); st_cur = st_seq = 0; st_last = 0; st_midi = 0x55; mid_cfg.chan = 9; st_usb = 0xA5; px_ua_on = 7; px_store_boot(); }
static void loader_bytes_clear(void)
{
    for (uint32_t s = 0xF0000u; s < 0xF4000u; s += 0x1000u)
        for (uint32_t i = 0xF00; i < 0xF80; i++)
            if (nor[s + i] != 0xFF) { printf("FAIL byte %x not erased (update loader record zone)\n", s + i); fails++; return; }
}

int main(void)
{
    px_preset_t p, q, f;
    memset(nor, 0xFF, sizeof nor);
    nor[0xEFFFF] = 0x11; nor[0xF4000] = 0x22;          /* neighbours: must not move */
    reboot();
    CHECK(!st_saved(5) && cur_preset == 0, "empty flash: factory presets, start on slot 1");
    px_preset_factory(&f, 5);
    st_get(5, &q);
    CHECK(!memcmp(&q, &f, sizeof q), "empty flash: slot 6 is its factory preset");

    /* save, reboot, the sound is there and the pedal starts on it */
    px_preset_factory(&p, 5);
    p.p[PX_B_AMP][0] = 99; strcpy(p.name, "MY LEAD");
    CHECK(st_save(5, &p) == 0, "save slot 6");
    reboot();
    st_get(5, &q);
    CHECK(st_saved(5) && !memcmp(&q, &p, sizeof q), "after a reboot: slot 6 holds the saved sound");
    CHECK(cur_preset == 5 && !memcmp(&PRESET, &p, sizeof p), "the pedal starts on the slot saved last");
    st_get(4, &q); px_preset_factory(&f, 4);
    CHECK(!memcmp(&q, &f, sizeof q), "other slots stay factory");

    /* many saves: the copies alternate, the newest wins; the last slot (in sector 1) works too */
    for (int i = 0; i < 25; i++) {
        p.p[PX_B_DELAY][0] = (uint8_t)i;
        p.order[0] = (uint8_t)(i % 2 ? PX_B_SYN : PX_B_GATE); p.order[4] = (uint8_t)(i % 2 ? PX_B_GATE : PX_B_SYN);
        CHECK(st_save((uint32_t)(i % 2 ? ST_NSLOT - 1u : 0), &p) == 0, "repeated save");
    }
    reboot();
    st_get(0, &q); CHECK(q.p[PX_B_DELAY][0] == 24 && q.order[0] == PX_B_GATE, "slot 1: the newest of 25 saves");
    st_get(ST_NSLOT - 1u, &q);
    CHECK(q.p[PX_B_DELAY][0] == 23 && q.order[0] == PX_B_SYN && px_order_valid(q.order), "last slot (second sector): its newest save, with its block order");
    loader_bytes_clear();

    /* factory reset of a slot */
    CHECK(st_reset(ST_NSLOT - 1u) == 0, "restore the last slot to factory");
    reboot();
    st_get(ST_NSLOT - 1u, &q); px_preset_factory(&f, (int)ST_NSLOT - 1);
    CHECK(!st_saved(ST_NSLOT - 1u) && !memcmp(&q, &f, sizeof q), "the last slot is factory again after a reboot");

    /* a power cut at every step of a save: after it, the store is the old one or the new one, never broken */
    {
        static uint8_t snap[0x4000];
        px_preset_t before, newp;
        st_get(7, &before);
        newp = before; newp.p[PX_B_REVERB][2] = 77; strcpy(newp.name, "CUT TEST");
        memcpy(snap, nor + 0xF0000, sizeof snap);
        uint32_t seq0 = st_seq, cur0 = st_cur;
        int olds = 0, news = 0, bad = 0;
        for (int cut = 0; cut < 9000; cut += 7) {
            memcpy(nor + 0xF0000, snap, sizeof snap);
            st_seq = seq0; st_cur = cur0;
            reboot();
            ops = 0; cut_at = cut; dead = 0;
            st_save(7, &newp);
            cut_at = -1; dead = 0;
            reboot();
            st_get(7, &q);
            if (!memcmp(&q, &newp, sizeof q)) news++;
            else if (!memcmp(&q, &before, sizeof q)) olds++;
            else bad++;
            st_get(0, &q);
            if (q.p[PX_B_DELAY][0] != 24) bad++;           /* other slots intact */
        }
        printf("power cut at %d points of a save: old kept %d, new %d, broken %d\n", (9000 + 6) / 7, olds, news, bad);
        CHECK(bad == 0 && olds > 0 && news > 0, "a power cut never breaks the store");
    }
    CHECK(nor[0xEFFFF] == 0x11 && nor[0xF4000] == 0x22, "flash outside the store untouched");

    /* format 1 (v25..v28: 42 slots of 96 B, 11 blocks) written by an older OpenPocket: converted at boot */
    {
        memset(nor + 0xF0000, 0xFF, 0x4000);
        static uint8_t old[42][96];
        memset(old, 0xFF, sizeof old);
        const char *nm = "OLD LEAD";
        for (int k = 1; k < 42; k += 13) {                     /* slots 2, 15, 28, 41 saved */
            memset(old[k], 0, 91);
            memcpy(old[k], nm, 9);
            for (int b = 0; b < 11; b++) { old[k][14 + b] = (uint8_t)(b & 1); old[k][25 + b] = (uint8_t)b; }
            for (int i = 0; i < 55; i++) old[k][36 + i] = (uint8_t)(i + k);
            old[k][91] = ST_MARK;
        }
        uint32_t c = 0;
        for (int k = 0; k < 42; k++) c = ota_crc16(old[k], 96, c);
        st_hdr_t h; memset(&h, 0, sizeof h);
        h.magic = ST_MAGIC; h.seq = 7; h.crc = (uint16_t)c; h.ver = 1; h.nslot = 42; h.last = 27;
        for (int k = 0; k < 42; k++)
            memcpy(nor + 0xF2000 + (k < 38 ? 16 + k * 96 : 0x1000 + (k - 38) * 96), old[k], 96);
        memcpy(nor + 0xF2000, &h, sizeof h);
        reboot();
        st_get(27, &q);
        int ok = !strcmp(q.name, "OLD LEAD") && q.on[PX_B_SYN] == 0 && px_order_valid(q.order) && q.order[4] == PX_B_SYN;
        for (int b = 0; b < 11; b++) {                         /* amp / drive / cab: moved to the v34 set */
#if PX_OWN_FX   /* (ettorebox beta 56: the cab's place is the USB block, off, px_usb_fix) */
            if (b == PX_B_CAB) { ok &= !q.on[b] && q.type[b] == PX_USB_LOOP && q.p[b][4] == PX_USB_MARK; continue; }
#endif
#if !PX_AMP_FIT   /* (ettorebox beta 57: no fitted amp in the Bluetooth image: a NAM one, px_amp_fix) */
            if (b == PX_B_AMP) { ok &= q.on[b] == (b & 1) && q.type[b] == PX_AMP_NAM; continue; }
#endif
            ok &= q.on[b] == (b & 1) && q.type[b] == ((b == PX_B_AMP || b == PX_B_DRIVE || b == PX_B_CAB) ? px_type_v34(b, b) : b);
        }
        for (int i = 0; i < 55; i++) {                         /* delay TIME: moved to the v35 2 s scale */
            int want = (uint8_t)(i + 27);
#if PX_OWN_FX
            if (i / 5 == PX_B_CAB) continue;
#endif
#if !PX_AMP_FIT   /* (beta 57: the fitted amp's GAIN, BASS, MID, TREBLE one place on, MODEL the first user profile) */
            if (i == PX_B_AMP * 5) want = px_nam_knob(PX_NAM_NFACT);
            else if (i / 5 == PX_B_AMP) want = (uint8_t)(i - 1 + 27);
#endif
            if (i == PX_B_DELAY * 5) want = px_dly_time_v35(q.type[PX_B_DELAY], want);
            if (i == PX_B_GATE * 5 + PX_PATCH_LEVEL) want = 50;          /* v36: preset LEVEL, 0 dB */
            ok &= ((uint8_t *)q.p)[i] == (uint8_t)want;
        }
        CHECK(ok && st_saved(27) && cur_preset == 27, "format 1 store: saved sounds converted, the pedal starts on the last one");
        st_get(2, &q); px_preset_factory(&f, 2);
        CHECK(!st_saved(2) && !memcmp(&q, &f, sizeof q), "format 1 store: unsaved slots stay factory");
        st_get(45, &q); px_preset_factory(&f, 45);
        CHECK(!memcmp(&q, &f, sizeof q), "format 1 store: the new slots 43..52 are factory");
        q.p[PX_B_SYN][0] = 9;                                  /* next save: format 2 in the other copy */
        CHECK(st_save(27, &q) == 0, "save after conversion");
        reboot();
        st_get(27, &f);
        CHECK(!memcmp(&q, &f, sizeof q) && st_saved(40), "after the first save: format 5, everything still there");
        loader_bytes_clear();
    }
    /* format 2 (v29..v33): the same layout, the old amp / drive / cab numbers -> the v34 set at boot */
    {
        memset(nor + 0xF0000, 0xFF, 0x4000);
        reboot();
        px_preset_factory(&q, 5);
        strcpy(q.name, "MY RECTO");
        q.type[PX_B_AMP] = 17;                                 /* v33 RECTIFIED */
        q.type[PX_B_DRIVE] = 13;                               /* v33 MUFF PI */
        q.type[PX_B_CAB] = 9;                                  /* v33 4x12 H30 */
        q.type[PX_B_MOD] = 2;                                  /* other blocks: untouched */
        CHECK(st_save(5, &q) == 0, "format 2 test store written");
        st_hdr_t h;                                            /* turn the copy just written into a format 2 one */
        uint32_t base = st_cur;
        memcpy(&h, nor + base, sizeof h);
        h.ver = 2;
        memcpy(nor + base, &h, sizeof h);
        reboot();
        st_get(5, &f);
#if !PX_AMP_FIT   /* (ettorebox beta 57: no fitted amp in the Bluetooth image: 5150, then a NAM one) */
        CHECK(st_saved(5) && !strcmp(f.name, "MY RECTO") && f.type[PX_B_AMP] == PX_AMP_NAM && f.type[PX_B_DRIVE] == PX_DRV_M77 &&
              !f.on[PX_B_CAB] && f.type[PX_B_CAB] == PX_USB_LOOP && f.type[PX_B_MOD] == 2, "format 2 store: RECTIFIED -> NAM (no fitted amp), MUFF -> M77, the USB block");
#else
        CHECK(st_saved(5) && !strcmp(f.name, "MY RECTO") && f.type[PX_B_AMP] == PX_AMP_5150 && f.type[PX_B_DRIVE] == PX_DRV_M77 &&
#if PX_OWN_FX
              !f.on[PX_B_CAB] && f.type[PX_B_CAB] == PX_USB_LOOP && f.type[PX_B_MOD] == 2, "format 2 store: RECTIFIED -> 5150, MUFF -> M77, the cab's place the USB block, off");
#else
              f.type[PX_B_CAB] == PX_CAB_412V30 && f.type[PX_B_MOD] == 2, "format 2 store: RECTIFIED -> 5150, MUFF -> M77, H30 -> V30");
#endif
#endif
        CHECK(px_type_v34(PX_B_AMP, 99) == 0 && px_type_v34(PX_B_DRIVE, -1) == 0, "an unknown old type -> the first one");
        loader_bytes_clear();
    }
    /* format 3 (v34): types as today, delay TIME on the 1 s scale -> the 2 s scale (REVERSE keeps its own) */
    {
        memset(nor + 0xF0000, 0xFF, 0x4000);
        reboot();
        px_preset_factory(&q, 12);
        strcpy(q.name, "MY ECHO");
        q.type[PX_B_DELAY] = PX_DLY_TAPE; q.p[PX_B_DELAY][0] = 50; q.p[PX_B_DELAY][1] = 33;    /* 510 ms on v34 */
        CHECK(st_save(12, &q) == 0, "format 3 test store written");
        q.type[PX_B_DELAY] = PX_DLY_REVERSE; q.p[PX_B_DELAY][0] = 50;
        CHECK(st_save(13, &q) == 0, "format 3 test store written (reverse)");
        st_hdr_t h;
        uint32_t base = st_cur;
        memcpy(&h, nor + base, sizeof h);
        h.ver = 3;
        memcpy(nor + base, &h, sizeof h);
        reboot();
        st_get(12, &f);
        px_preset_t g;
        st_get(13, &g);
        CHECK(f.p[PX_B_GATE][PX_PATCH_LEVEL] == 50 && g.p[PX_B_GATE][PX_PATCH_LEVEL] == 50, "format 3 store: preset LEVEL set to 0 dB (50)");
        CHECK(f.p[PX_B_DELAY][0] == 40 && f.p[PX_B_DELAY][1] == 33 && f.type[PX_B_DELAY] == PX_DLY_TAPE && g.p[PX_B_DELAY][0] == 50,
              "format 3 store: TAPE 510 ms stays 510 ms (knob 50 -> 40), REVERSE untouched");
        CHECK(px_dly_time_v35(PX_DLY_DIGITAL, 100) == 80 && px_dly_time_v35(PX_DLY_DIGITAL, 0) == 0, "v34's 1000 ms -> 80, 20 ms -> 0");
        loader_bytes_clear();
    }
    loader_bytes_clear();

    /* the MIDI settings ride in the header of the copy: saved with it, back after a power cycle */
    {
        px_preset_t q;
        px_preset_factory(&q, 4);
        mid_cfg.chan = 7; mid_cfg.send = 0; mid_cfg.clock = 1;
        st_midi = px_midi_cfg_pack(&mid_cfg);
        CHECK(st_commit() == 0, "settings: a commit without a new sound");
        reboot();
        CHECK(mid_cfg.chan == 7 && !mid_cfg.send && mid_cfg.clock, "settings: channel 7, send off, clock on survive a power cycle");
        CHECK(st_save(4, &q) == 0, "settings: a preset save");
        reboot();
        CHECK(mid_cfg.chan == 7 && !mid_cfg.send && mid_cfg.clock, "settings: still there after a preset save (the header is rewritten with them)");
        {   /* a store written before the settings existed has zero there: the defaults, not the last boot's values */
            st_hdr_t h;
            uint32_t base = st_cur;
            memcpy(&h, nor + base, sizeof h);
            h.pad[0] = 0;
            memcpy(nor + base, &h, sizeof h);
            reboot();
            CHECK(mid_cfg.chan == 0 && mid_cfg.send && !mid_cfg.clock, "settings: a header with 0 there (every earlier OpenPocket) = omni, send on, clock off");
        }
        {   /* a power cut during the commit of settings: the old settings or the new, the presets intact */
            uint32_t olds = 0, news = 0, bad = 0;
            for (int cut = 0; cut < 9000; cut += 11) {
                uint8_t keep[0x100000];
                memcpy(keep, nor, sizeof nor);
                mid_cfg.chan = 12; mid_cfg.send = 1; mid_cfg.clock = 0;
                st_midi = px_midi_cfg_pack(&mid_cfg);
                ops = 0; dead = 0; cut_at = cut;
                st_commit();
                cut_at = -1; dead = 0;
                reboot();
                if (mid_cfg.chan == 12) news++; else if (mid_cfg.chan == 0) olds++; else bad++;
                st_get(4, &q);
                if (!st_saved(4)) bad++;
                memcpy(nor, keep, sizeof nor);
            }
            CHECK(bad == 0 && olds > 0 && news > 0, "settings: a power cut during a settings save leaves the old or the new, never a broken store");
        }
    }
    /* v42: the USB AUDIO setting rides in the header too (its second spare byte) */
    {
        px_preset_t q;
        px_preset_factory(&q, 5);
        reboot();
        CHECK(!px_ua_on && !st_usb, "USB audio: off in a store that never set it (every earlier OpenPocket wrote 0 there)");
        mid_cfg.chan = 3; st_midi = px_midi_cfg_pack(&mid_cfg);
        st_usb = 1;
        CHECK(st_commit() == 0, "USB audio: a commit of the setting");
        reboot();
        CHECK(px_ua_on == 1 && st_usb == 1, "USB audio: on survives a power cycle");
        CHECK(mid_cfg.chan == 3, "USB audio: the MIDI settings beside it are kept");
        CHECK(st_save(5, &q) == 0, "USB audio: a preset save");
        reboot();
        CHECK(px_ua_on == 1 && st_saved(5), "USB audio: still on after a preset save");
        {   /* only bit 0 is the setting */
            st_hdr_t h;
            memcpy(&h, nor + st_cur, sizeof h);
            h.pad[1] = 0xFE;
            memcpy(nor + st_cur, &h, sizeof h);
            reboot();
            CHECK(px_ua_on == 0, "USB audio: the byte's other bits do not switch it on");
        }
        st_usb = 0;
#if PX_OWN_FX
        px_live = 0; px_sc_rule = 0; px_sc_feet = 0;   /* (test build 49: 0xFE's bits 4 to 7 were the image's own settings; */
        px_vol_at = 0;                                 /* 51: bit 1 too) */
#endif
        CHECK(st_commit() == 0, "USB audio: a commit of off");
        reboot();
        CHECK(!px_ua_on && !st_usb, "USB audio: off survives a power cycle");
    }
#if PX_OWN_FX
    /* test build 39: the controls learned on the pedal rode in each copy (sector 1, after its slots, own mark and CRC). Ettorebox
     * beta 56: nothing is learned any more (each scene's switches instead, px_scstore.h): the two records that held them ("OPMP",
     * "OPP3") are still written, their entries empty, for what else they carry (the USB route; GUITAR TONE and PICKUP); a copy
     * written by beta 55 with entries in them: the entries are not read, the rest is; LATCH (the settings byte) as before */
    {
        px_preset_t q;
        px_preset_factory(&q, 6);
        reboot();
        mid_cfg.each = 1; st_midi = px_midi_cfg_pack(&mid_cfg);
        CHECK(st_commit() == 0, "learned: a commit");
        reboot();
        {
            int empty = 1;
            for (uint32_t i = 4; i < 4u + PXM_MAP_N * 3u; i++) if (nor[st_cur + ST_MAP_OFF + i] != 0xFFu) empty = 0;
            for (uint32_t i = 4; i < 4u + PXM_PL_N * 8u; i++) if (nor[st_cur + ST_PL_OFF + i] != 0xFFu) empty = 0;
            CHECK(mid_cfg.each && !memcmp(nor + st_cur + ST_MAP_OFF, "OPMP", 4) && !memcmp(nor + st_cur + ST_PL_OFF, "OPP3", 4) && empty,
                  "learned: LATCH survives a power cycle; both records written, their entries empty");
        }
        CHECK(st_save(6, &q) == 0, "learned: a preset save");
        reboot();
        CHECK(st_saved(6) && mid_cfg.each, "learned: the presets and LATCH after a preset save");
        mid_cfg.each = 0; st_midi = px_midi_cfg_pack(&mid_cfg);
        CHECK(st_commit() == 0, "learned: LATCH off");
        {   /* test build 46: IN-Z and PICKUP, in the "OPPL" record's last two bytes (the value, the value ^ 0x5A), applied at boot;
             * the filter (px_inz_coefs) against the circuit it stands for: H(RL) / H(1 M), the lows' level kept, within 0.6 dB up to 5 kHz (the pickups'
             * resonances; test build 47's BRIGHT, a peak of its own at 3.7 to 6.1 kHz, 0.53 dB off at most there, the others 0.40),
             * 1.2 dB up to 8 kHz (the bilinear's warping, where the circuit's ratio heads back to 0 dB) */
            double worst = 0, worst5 = 0;
            for (uint32_t pu = 0; pu < 3u; pu++) for (uint32_t z = 1; z < PX_INZ_N; z++) {
                float c[5];
                px_pickup = (uint8_t)pu; px_inz = (uint8_t)z;
                if (!px_inz_coefs(44117.6f, px_inz, px_pickup, c)) { worst = 99; continue; }
                for (double f = 100; f <= 8000; f *= 1.25) {
                    const double w = 2 * M_PI * f / 44117.6, L = PX_PU_L[pu], R = PX_PU_R[pu], C = PX_PU_C[pu], RL = PX_INZ_RL[z];
                    const double Ct = C * PX_INZ_CK[z];   /* (test build 47: BRIGHT, the cable's capacitance mostly gone) */
                    double nr = c[0] + c[1] * cos(-w) + c[2] * cos(-2 * w), ni = c[1] * sin(-w) + c[2] * sin(-2 * w);
                    double dr = 1 + c[3] * cos(-w) + c[4] * cos(-2 * w), di = c[3] * sin(-w) + c[4] * sin(-2 * w);
                    const double got = 10 * log10((nr * nr + ni * ni) / (dr * dr + di * di));
                    const double s = 2 * M_PI * f;   /* |D(1M)| / |D(RL)| at j s */
                    const double ar = 1 + R / 1e6 - L * C * s * s, ai = (R * C + L / 1e6) * s, br = 1 + R / RL - L * Ct * s * s, bi = (R * Ct + L / RL) * s;
                    const double want = 10 * log10((ar * ar + ai * ai) / (br * br + bi * bi)) + 20 * log10((1 + R / RL) / (1 + R / 1e6));
                    if (fabs(got - want) > worst) worst = fabs(got - want);
                    if (f <= 5000 && fabs(got - want) > worst5) worst5 = fabs(got - want);
                }
            }
            printf("GUITAR TONE: the filter against the loaded pickup: %.2f dB at most up to 5 kHz, %.2f dB up to 8 kHz\n", worst5, worst);
            CHECK(worst5 < 0.6 && worst < 1.2, "GUITAR TONE: the filter is the loaded pickup's response (0.6 dB to 5 kHz, 1.2 dB to 8 kHz), every PICKUP and GUITAR TONE");
            px_inz = 0; px_pickup = 1;
            { float c[5]; CHECK(!px_inz_coefs(44117.6f, px_inz, px_pickup, c), "IN-Z: 1M is no filter at all (the input as it is)"); }
            px_inz = 3; px_pickup = 1;
            const int n0 = a_inz_n;
            CHECK(st_commit() == 0, "IN-Z: 90K, HUMBUCK, a commit");
            px_inz = 0; px_pickup = 0;
            reboot();
            CHECK(px_inz == 3 && px_pickup == 1 && a_inz_n == n0 + 1, "IN-Z: 90K and HUMBUCK survive a power cycle, applied at boot");
            nor[st_cur + ST_PL_OFF + ST_PL_LEN - 1u] ^= 0x01;   /* the pair no longer matches */
            reboot();
            CHECK(px_inz == 0 && px_pickup == 0, "IN-Z: a pair that does not match = the input as it is");
            nor[st_cur + ST_PL_OFF + ST_PL_LEN - 1u] ^= 0x01;
            reboot();
            CHECK(px_inz == 3 && px_pickup == 1, "IN-Z: read again once whole");
            px_inz_unpack(0x1Fu); CHECK(px_inz == 0 && px_pickup == 0, "IN-Z: PICKUP 3 (no build writes it) = the input as it is");
            px_inz = 0; px_pickup = 0;
            CHECK(st_commit() == 0, "IN-Z: back to 1M");
        }
        {   /* test build 48: 47's record ("OPP2": 6 bytes an entry), its GUITAR TONE and PICKUP kept; beta 56: its entries not read,
             * and written again as "OPP3" with none */
            uint8_t r[4u + PXM_PL_N * 6u + 4u];
            const uint32_t T = 4u + PXM_PL_N * 6u, dl = px_cc_param(PX_B_DELAY, 1);
            memset(r, 0xFF, sizeof r);
            r[0] = 'O'; r[1] = 'P'; r[2] = 'P'; r[3] = '2';
            r[4] = 3; r[5] = 80; r[6] = 8 + PX_B_EQ; r[7] = PXM_MAP_PRESS; r[8] = 0; r[9] = 100;
            r[10] = 3; r[11] = 4; r[12] = (uint8_t)dl; r[13] = PXM_MAP_VALUE; r[14] = 20; r[15] = 70;
            const uint32_t c = ota_crc16(r + 4, PXM_PL_N * 6u, 0);
            r[T] = (uint8_t)c; r[T + 1u] = (uint8_t)(c >> 8);
            r[T + 2u] = 5u | 2u << 4; r[T + 3u] = r[T + 2u] ^ 0x5Au;   /* (DARK, P90) */
            memset(nor + st_cur + ST_PL_OFF, 0xFF, ST_PL_LEN);
            memcpy(nor + st_cur + ST_PL_OFF, r, sizeof r);
            reboot();
            CHECK(px_inz == 5 && px_pickup == 2, "47's record: its GUITAR TONE (DARK) and PICKUP (P90)");
            CHECK(st_commit() == 0, "47's record: a commit");
            reboot();
            int empty = 1;
            for (uint32_t i = 4; i < 4u + PXM_PL_N * 8u; i++) if (nor[st_cur + ST_PL_OFF + i] != 0xFFu) empty = 0;
            CHECK(!memcmp(nor + st_cur + ST_PL_OFF, "OPP3", 4) && empty && px_inz == 5 && px_pickup == 2,
                  "47's record: written again as 48's, its entries gone, GUITAR TONE and PICKUP kept");
            px_inz_unpack(0);
        }
        {   /* test build 51: SETTINGS' VOL PEDAL in the USB settings byte's bit 1 (beta 56: a two-job pedal is a scene's, px_scstore.h) */
            px_vol_at = 1;
            CHECK(st_commit() == 0, "VOL PEDAL: a commit");
            px_vol_at = 0;
            reboot();
            CHECK(px_vol_at == 1u && (st_usb & PX_ST_VOLAT), "VOL PEDAL: BEFORE DLY kept (bit 1)");
            px_vol_at = 0;
            CHECK(st_commit() == 0, "VOL PEDAL: back to AT INPUT");
            reboot();
            CHECK(px_vol_at == 0u && !(st_usb & PX_ST_VOLAT), "VOL PEDAL: AT INPUT kept");
        }
        {   /* test build 49: the presets' scenes ("OPSC", after the learned controls): kept through a power cycle, a slot reset
             * to its factory sound loses its own, a record whose CRC fails is none, an entry that does not read right is
             * dropped alone; a copy without the record (builds before 49): none. PLAY VIEW's three and the two scene rows
             * in the USB settings byte's bits 4 to 7 */
            memset(px_sc_tab, 0, sizeof px_sc_tab);
            px_sc_tab[5] = (px_sc_t){ {0x123u, 0x456u, 0x789u, 0xABCu}, 2u, 0x0Fu };
            px_sc_tab[9] = (px_sc_t){ {0x001u, 0x003u, 0u, 0u}, 1u, 0x03u };
            px_live = 2; px_sc_rule = 1; px_sc_feet = 1;
            CHECK(st_commit() == 0, "scenes: a commit");
            memset(px_sc_tab, 0, sizeof px_sc_tab); px_live = 0; px_sc_rule = 0; px_sc_feet = 0;
            reboot();
            CHECK(px_sc_tab[5].mask[3] == 0xABCu && px_sc_tab[5].cur == 2u && px_sc_tab[5].set == 0x0Fu && px_sc_tab[9].mask[1] == 0x003u &&
                  px_sc_tab[9].cur == 1u && px_sc_tab[0].set == 0u, "scenes: they survive a power cycle");
            CHECK(px_live == 2u && px_sc_rule == 1u && px_sc_feet == 1u, "scenes: PLAY VIEW SCENES, SCENE WINS, the footswitches on presets: kept");
            CHECK(st_reset(5) == 0, "scenes: slot 5 back to its factory sound");
            reboot();
            CHECK(px_sc_tab[5].set == 0u && px_sc_tab[9].set == 0x03u, "scenes: its slot reset, its scenes go; slot 9's stay");
            nor[st_cur + ST_SC_OFF + 4u + 9u * 10u] ^= 0x01;   /* (a bit flipped: the CRC fails) */
            reboot();
            CHECK(px_sc_tab[9].set == 0u, "scenes: a record whose CRC fails: none");
            nor[st_cur + ST_SC_OFF + 4u + 9u * 10u] ^= 0x01;
            px_sc_tab[3].cur = 7u;                     /* (a scene that is not one: dropped alone) */
            px_sc_tab[9] = (px_sc_t){ {0x001u, 0x003u, 0u, 0u}, 1u, 0x03u };
            CHECK(st_commit() == 0, "scenes: a commit with a bad entry");
            reboot();
            CHECK(px_sc_tab[3].set == 0u && px_sc_tab[3].cur == 0u && px_sc_tab[9].set == 0x03u, "scenes: a bad entry is dropped alone");
            memset(nor + st_cur + ST_SC_OFF, 0xFF, ST_SC_LEN);
            reboot();
            CHECK(px_sc_tab[9].set == 0u, "scenes: a copy without the record (builds before 49): none");
            memset(px_sc_tab, 0, sizeof px_sc_tab); px_live = 0; px_sc_rule = 0; px_sc_feet = 0;
            CHECK(st_commit() == 0, "scenes: cleared again");
        }
        {   /* test build 53: the scenes' INPUT steps ("OPSI", after the names), 3 bits a scene: kept through a power cycle,
             * a slot reset to its factory sound loses its own, a record whose CRC fails is none, a copy without it (builds
             * before 53) none; the bits of one preset never touch its neighbours' */
            memset(px_si_tab, 0, sizeof px_si_tab);
            px_si_put(0, 0xFFFu); px_si_put(1, 0x123u); px_si_put(51, 0xABCu);
            CHECK(px_si_get(0) == 0xFFFu && px_si_get(1) == 0x123u && px_si_get(2) == 0u && px_si_get(50) == 0u && px_si_get(51) == 0xABCu,
                  "scene steps: 12 bits a preset, side by side, none touching another");
            CHECK(px_si_step(0x123u, 0) == 3u && px_si_step(0x123u, 1) == 4u && px_si_step(0x123u, 2) == 4u && px_si_step(0x123u, 3) == 0u && px_si_step(px_si_with(0, 3, 7), 3) == 7u,
                  "scene steps: 3 bits a scene");
            CHECK(st_commit() == 0, "scene steps: a commit");
            memset(px_si_tab, 0, sizeof px_si_tab);
            reboot();
            CHECK(px_si_get(0) == 0xFFFu && px_si_get(1) == 0x123u && px_si_get(51) == 0xABCu, "scene steps: they survive a power cycle");
            CHECK(st_reset(1) == 0, "scene steps: slot 1 back to its factory sound");
            reboot();
            CHECK(px_si_get(1) == 0u && px_si_get(0) == 0xFFFu && px_si_get(51) == 0xABCu, "scene steps: its slot reset, its steps go; the others stay");
            nor[st_cur + ST_SI_OFF + 4u] ^= 0x01;
            reboot();
            CHECK(px_si_get(0) == 0u && px_si_get(51) == 0u , "scene steps: a record whose CRC fails: none");
            nor[st_cur + ST_SI_OFF + 4u] ^= 0x01;
            memset(nor + st_cur + ST_SI_OFF, 0xFF, ST_SI_LEN);
            reboot();
            CHECK(px_si_get(51) == 0u, "scene steps: a copy without the record (builds before 53): none");
            CHECK(ST_SI_OFF + ST_SI_LEN <= 0xF00u + 0x1000u, "scene steps: the record ends under the loader's area (0x1F00)");
            memset(px_si_tab, 0, sizeof px_si_tab);
            CHECK(st_commit() == 0, "scene steps: cleared again");
        }
        {   /* ettorebox beta 53: SETTINGS' EQ. Its filters: BASS a shelf at 100 Hz, MID a peak at MID FREQ, TREBLE a shelf at
             * 3.5 kHz, each the dB asked where it acts and 0 dB far from it; the bands at 0 dB off. Its record ("OPEQ", after the
             * scenes' INPUT steps): kept through a power cycle; a CRC that fails, a value out of range, a copy without it
             * (the builds before): flat; it ends under the loader's area */
            float c[15];
            memcpy(px_eq, PX_EQ_FLAT, sizeof px_eq);
            CHECK(px_eq_coefs(44100.0f, c) == 0u, "EQ: flat, no band on");
            px_eq[PX_EQ_BASS] = 6; px_eq[PX_EQ_MID] = -6; px_eq[PX_EQ_FREQ] = 7; px_eq[PX_EQ_WIDTH] = 2; px_eq[PX_EQ_TREB] = 4;
            CHECK(px_eq_coefs(44100.0f, c) == 7u, "EQ: BASS, MID and TREBLE on");
            CHECK(fabs(eq_db(c, 20.0) - 6.0) < 0.3 && fabs(eq_db(c, 100.0) - 3.0) < 0.3 && fabs(eq_db(c, 5000.0)) < 0.3,
                  "EQ: BASS +6 DB below 100 Hz, +3 at it, nothing at 5 kHz");
            CHECK(fabs(eq_db(c + 5, 800.0) + 6.0) < 0.05 && fabs(eq_db(c + 5, 80.0)) < 0.5 && fabs(eq_db(c + 5, 8000.0)) < 0.5,
                  "EQ: MID -6 DB at 800 Hz, nothing a few octaves away");
            CHECK(fabs(eq_db(c + 10, 16000.0) - 4.0) < 0.3 && fabs(eq_db(c + 10, 3500.0) - 2.0) < 0.3 && fabs(eq_db(c + 10, 200.0)) < 0.1,
                  "EQ: TREBLE +4 DB at the top, +2 at 3.5 kHz, nothing at 200 Hz");
            px_eq[PX_EQ_WIDTH] = 4;
            (void)px_eq_coefs(44100.0f, c);
            const double narrow = eq_db(c + 5, 1100.0);
            px_eq[PX_EQ_WIDTH] = 0;
            (void)px_eq_coefs(44100.0f, c);
            CHECK(narrow > -2.0 && eq_db(c + 5, 1100.0) < -4.5, "EQ: MID WIDTH, VERY NARROW to VERY WIDE, around 800 Hz");
            CHECK(!px_eq_set(PX_EQ_BASS, 13) && !px_eq_set(PX_EQ_FREQ, 16) && !px_eq_set(PX_EQ_WIDTH, -1) && px_eq_set(PX_EQ_TREB, -12),
                  "EQ: a value out of range is refused");
            px_eq[PX_EQ_WIDTH] = 3; px_eq[PX_EQ_TREB] = 4;
            CHECK(st_commit() == 0, "EQ: a commit");
            memcpy(px_eq, PX_EQ_FLAT, sizeof px_eq);
            reboot();
            CHECK(px_eq[PX_EQ_BASS] == 6 && px_eq[PX_EQ_MID] == -6 && px_eq[PX_EQ_FREQ] == 7 && px_eq[PX_EQ_WIDTH] == 3 && px_eq[PX_EQ_TREB] == 4,
                  "EQ: it survives a power cycle");
            nor[st_cur + ST_EQ_OFF + 4u] ^= 0x01;
            reboot();
            CHECK(!memcmp(px_eq, PX_EQ_FLAT, sizeof px_eq), "EQ: a record whose CRC fails: flat");
            nor[st_cur + ST_EQ_OFF + 4u] ^= 0x01;
            reboot();
            CHECK(px_eq[PX_EQ_BASS] == 6, "EQ: the record read again");
            {
                uint8_t *const r = nor + st_cur + ST_EQ_OFF;
                r[4] = 25;                             /* (BASS +13 DB, with its CRC) */
                const uint32_t k = ota_crc16(r + 4, PX_EQ_N, 0);
                r[4u + PX_EQ_N] = (uint8_t)k; r[5u + PX_EQ_N] = (uint8_t)(k >> 8);
                reboot();
                CHECK(!memcmp(px_eq, PX_EQ_FLAT, sizeof px_eq), "EQ: a value no build writes: flat");
            }
            memset(nor + st_cur + ST_EQ_OFF, 0xFF, ST_EQ_LEN);
            reboot();
            CHECK(!memcmp(px_eq, PX_EQ_FLAT, sizeof px_eq), "EQ: a copy without the record (the builds before): flat");
            CHECK(ST_EQ_OFF == ST_SI_OFF + ST_SI_LEN + 2u && ST_EQ_OFF + ST_EQ_LEN <= 0xF00u + 0x1000u,
                  "EQ: the record after the scene steps, ending under the loader's area (0x1F00)");
            CHECK(st_commit() == 0, "EQ: flat again");
        }
        {   /* test build 50: the scenes' names ("OPN1" presets 1-26, "OPN2" 27-52): a save writes the playing preset's, the
             * others go over untouched, a commit that is no save changes none, a FACTORY reset drops its own; a record whose
             * CRC fails: none in its half, the other kept; a copy without them (builds before 50): none; what is no letter: 0 */
            memset(px_scn, 0, sizeof px_scn);
            memcpy(px_scn[0], "VRS", 3); memcpy(px_scn[1], "CH", 2); memcpy(px_scn[3], "SOL", 3);
            px_preset_t q; px_preset_factory(&q, 9);
            CHECK(st_save(9, &q) == 0, "names: preset 10 saved with its names");
            memset(px_scn, 0, sizeof px_scn); memcpy(px_scn[2], "OUT", 3);
            px_preset_factory(&q, 40);
            CHECK(st_save(40, &q) == 0, "names: preset 41 saved with its (the other record)");
            memset(px_scn, 0, sizeof px_scn);
            CHECK(st_commit() == 0, "names: a commit that is no save");
            reboot();
            px_scn_load(9);
            const int a = !memcmp(px_scn[0], "VRS", 3) && !memcmp(px_scn[1], "CH\0", 3) && px_scn[2][0] == 0 && !memcmp(px_scn[3], "SOL", 3) &&
                          !memcmp(px_scn_saved, px_scn, sizeof px_scn);
            px_scn_load(40);
            CHECK(a && !memcmp(px_scn[2], "OUT", 3) && px_scn[0][0] == 0, "names: both kept through a power cycle, each its preset's");
            CHECK(st_reset(9) == 0, "names: preset 10 back to its factory sound");
            reboot(); px_scn_load(9);
            const int b = px_scn[0][0] == 0 && px_scn[3][0] == 0;
            px_scn_load(40);
            CHECK(b && !memcmp(px_scn[2], "OUT", 3), "names: its reset drops its own, preset 41's stay");
            nor[st_cur + ST_SN_OFF + ST_SN_LEN + 4u + 14u * 12u + 6u] ^= 0x01;   /* (a bit flipped in OPN2: its CRC fails) */
            reboot(); px_scn_load(40);
            CHECK(px_scn[2][0] == 0 && st_sn_ok == 1u, "names: a record whose CRC fails: none in its half, the other read");
            nor[st_cur + ST_SN_OFF + ST_SN_LEN + 4u + 14u * 12u + 6u] ^= 0x01;
            memset(px_scn, 0, sizeof px_scn); px_scn[1][0] = 'A'; px_scn[1][1] = 0x07; px_scn[1][2] = 'B';
            px_preset_factory(&q, 5);
            CHECK(st_save(5, &q) == 0, "names: a name with a byte that is no letter");
            reboot(); px_scn_load(5);
            CHECK(px_scn[1][0] == 'A' && px_scn[1][1] == 0 && px_scn[1][2] == 0, "names: what is no letter reads as 0, and the name ends there");
            memset(nor + st_cur + ST_SN_OFF, 0xFF, 2u * ST_SN_LEN);
            reboot(); px_scn_load(40);
            CHECK(px_scn[2][0] == 0 && st_sn_ok == 0u, "names: a copy without them (builds before 50): none");
            memset(px_scn, 0, sizeof px_scn);
            CHECK(st_commit() == 0, "names: cleared again");
        }
        mid_cfg.each = 0; st_midi = px_midi_cfg_pack(&mid_cfg);
        CHECK(st_commit() == 0, "learned: cleared again");
        /* INPUT (test build 39): the header's third spare byte, signed dB; applied at boot */
        reboot();
        CHECK(px_in_db == 0, "INPUT: 0 dB in a store that never set it (every earlier save wrote 0 there)");
        px_in_db = -7;
        CHECK(st_commit() == 0, "INPUT: a commit of -7 dB");
        a_in_gain_n = 0;
        reboot();
        CHECK(px_in_db == -7 && a_in_gain_n >= 1, "INPUT: -7 dB survives a power cycle and is applied at boot");
        CHECK(st_save(6, &q) == 0, "INPUT: a preset save");
        reboot();
        CHECK(px_in_db == -7, "INPUT: still there after a preset save");
        {   /* a value out of range in the byte: INPUT 15 is clamped to +10 dB, BT POWER 3 (none) is HIGH */
            st_hdr_t hh;
            memcpy(&hh, nor + st_cur, sizeof hh);
            hh.pad[2] = 0x0F | 0x60;
            memcpy(nor + st_cur, &hh, sizeof hh);
            reboot();
            CHECK(px_in_db == PX_IN_DB_MAX && px_bt_pwr == 0 && !px_tails, "INPUT: out of range clamped to +10 dB; BT POWER 3 read as HIGH");
        }
        /* test build 40: TAILS and BT POWER beside INPUT in the same byte, applied at boot */
        px_in_db = -3; px_tails = 1; px_bt_pwr = 2;
        CHECK(st_commit() == 0, "TAILS, BT POWER: a commit");
        a_tails_n = 0;
        reboot();
        CHECK(px_in_db == -3 && px_tails == 1 && px_bt_pwr == 2 && a_tails_n >= 1, "TAILS on, BT POWER LOW and INPUT -3 dB survive a power cycle (TAILS applied at boot)");
        px_in_db = 0; px_tails = 0; px_bt_pwr = 0;
        CHECK(st_commit() == 0, "INPUT, TAILS, BT POWER: back to the defaults");
        /* test build 42: OUTPUT, bits 2-3 of the USB settings byte (header pad[1]), USB AUDIO's bit 0 beside it untouched */
        for (uint8_t m = 1; m <= 2; m++) {
            st_usb = (uint8_t)((st_usb & ~PX_ST_OUT_MASK) | (m << PX_ST_OUT_SH) | 1u);
            CHECK(st_commit() == 0, "OUTPUT: a commit");
            px_out_mode = 0; px_ua_on = 0;
            reboot();
            CHECK(px_out_mode == m && px_ua_on == 1, m == 1 ? "OUTPUT STEREO survives a power cycle, USB AUDIO's bit 0 beside it" : "OUTPUT GTR+BASS survives a power cycle");
        }
        st_usb = (uint8_t)(3u << PX_ST_OUT_SH);
        CHECK(st_commit() == 0, "OUTPUT: a value no build writes (3)");
        reboot();
        CHECK(px_out_mode == 0, "OUTPUT: 3 read as MONO");
        st_usb = 0; px_out_mode = 0; px_ua_on = 0;
        CHECK(st_commit() == 0, "OUTPUT: back to MONO");
        /* test build 43: USB audio's routing in the map record's last two bytes (the value, the value ^ 0x5A) */
        {
            const uint32_t at = ST_MAP_OFF + ST_MAP_LEN - 2u;
            px_ua_route = 0;
            CHECK(st_commit() == 0, "USB routing: a commit with the default");
            nor[st_cur + at] = 0; nor[st_cur + at + 1u] = 0;        /* (as builds 39 to 42 wrote them) */
            px_ua_route = 0x55;
            reboot();
            CHECK(px_ua_route == 0, "USB routing: a copy of builds 39 to 42 (0, 0) reads as the default");
            px_ua_route = (uint8_t)(2u | 4u | (2u + PX_B_DELAY) << 3);   /* DI + OUT, GUITAR CUT, before DELAY */
            CHECK(st_commit() == 0, "USB routing: a commit");
            px_ua_route = 0;
            reboot();
            CHECK(px_ua_route == (2u | 4u | (2u + PX_B_DELAY) << 3), "USB routing: DI + OUT, CUT, before DELAY survive a power cycle");
            {
                px_preset_t q;
                px_preset_factory(&q, 9);
                CHECK(st_save(9, &q) == 0, "USB routing: a preset save");
                reboot();
                CHECK(PX_UA_RET(px_ua_route) == 2u + PX_B_DELAY && st_saved(9), "USB routing: still there after a preset save");
            }
            nor[st_cur + at + 1u] ^= 0x10;                  /* the pair no longer matches */
            reboot();
            CHECK(px_ua_route == 0, "USB routing: a pair that does not match = the default");
            nor[st_cur + at] = (uint8_t)(15u << 3); nor[st_cur + at + 1u] = (uint8_t)((15u << 3) ^ 0x5Au);   /* RETURN 15: no such place */
            reboot();
            CHECK(px_ua_route == 0, "USB routing: a value no build writes (RETURN 15) = the default");
            nor[st_cur + at] = 3u; nor[st_cur + at + 1u] = (uint8_t)(3u ^ 0x5Au);   /* SEND 3: none */
            reboot();
            CHECK(px_ua_route == 0, "USB routing: SEND 3 = the default");
            px_ua_route = 0;
            CHECK(st_commit() == 0, "USB routing: back to the default");
        }
        {   /* ettorebox beta 56: the switches' page's and the boost's globals (sector 1's last 128 bytes): the defaults with none;
             * kept through a power cycle; a CRC that fails, a value no build writes, a copy without it: the defaults; past the
             * update loaders' window. Beta 60: the long presses' numbers (px_g6.lng); the defaults A-D on CC 1-4, their long
             * presses on CC 51-54, the expression pedal OFF (no number until set). Beta 62: "OPG8", 93 bytes, the base switches
             * last (px_g6.base: FOOT L BOOST, FOOT R TAP, A-D none, the pedal AUTO at first). An "OPG7" record (beta 60 and 61, 69
             * bytes) is still read: the base's defaults with its boost's switch put there (on FOOT R: the tap on FOOT L), the
             * flags' bits 1-6 cleared; an "OPG6" one (beta 56 to 59, 65 bytes) too, its long presses the defaults, its expression
             * pedal on CC 117 (every build's default before) OFF, another number kept; a commit then writes "OPG8" */
            static const uint8_t L0[4] = {51u, 52u, 53u, 54u};
            px_g6.choc[0] = 9;
            memset(nor + st_cur + ST_G6_OFF, 0xFF, ST_G6_LEN);
            reboot();
            CHECK(!memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6) && px_g6.choc[0] == 1u && px_g6.choc[3] == 4u && px_g6.exp_cc == 0xFFu &&
                  !memcmp(px_g6.lng, L0, 4) && px_g6.boost_sw == 0u && px_g6.base[0] == (uint8_t)(PX_J_BOOST << 4) &&
                  px_g6.base[3] == (uint8_t)(PX_J_TAP << 4) && !px_g6.base[3u * PX_SW_A] && !px_g6.base[PX_SW_EXP] && px_g6.base[PX_SW_EXP + 3u] == 100u,
                  "globals: a copy without them (the builds before): A-D on CC 1-4, their long presses on CC 51-54, the pedal OFF; the "
                  "base FOOT L BOOST, FOOT R TAP, A-D none, the pedal AUTO");
            px_g6_t g = { {20u, 21u, 22u, 23u}, 11u, 5u, 120u, 0u, (uint8_t)(PX_G6_KEEP | PX_G6_CHOCBT | 2u << PX_G6_TWP | 4u << PX_G6_TWN),
                          {0u, 13u, 0xFFu, 0xFFu}, {0}, {60u, 0xFFu, 0u, 125u},
                          {(uint8_t)(PX_J_TAP << 4), 0u, 0u, (uint8_t)(PX_J_NOTHING << 4), 0u, 0u, (uint8_t)(PX_J_PARAM << 4 | PX_B_DRIVE), 30u, 20u,
                           (uint8_t)(PX_J_BOOST << 4), 0u, 0u, 0u, 0u, 0u, 0u, 0u, 0u,
                           (uint8_t)(PX_E_SET << 4 | PX_B_DELAY), (uint8_t)(2u | PX_E_DUAL), 30u, 70u, 0u, 0u} };
            g.boost[0] = 1u; g.boost[51] = 13u;        /* (preset 1's boost 0 dB, preset 52's 12 dB; LONG A on CC 60, B OFF, C on 0,
                                                        * D on 125; the base: FOOT L TAP, FOOT R NOTHING, A DRIVE's first setting 30/20,
                                                        * B BOOST, the pedal DELAY's third setting with two jobs) */
            px_g6 = g;
            CHECK(st_commit() == 0, "globals: a commit");
            {
                const uint8_t *const r = nor + st_cur + ST_G6_OFF;
                const uint32_t c = ota_crc16(r + 4, 93u, 0);
                CHECK(sizeof(px_g6_t) == 93u && ST_G6_LEN == 4u + 93u + 3u && !memcmp(r, "OPG8", 4) && !memcmp(r + 4u + 65u, g.lng, 4) &&
                      !memcmp(r + 4u + 69u, g.base, 24u) && r[4u + 93u] == (uint8_t)c && r[5u + 93u] == (uint8_t)(c >> 8) && r[6u + 93u] == 0xFFu,
                      "globals (beta 62): written as \"OPG8\", 93 bytes, the long presses' numbers, then the base switches, the CRC over the 93");
            }
            px_g6 = PX_G6_DEF;
            reboot();
            CHECK(!memcmp(&px_g6, &g, sizeof g), "globals: they survive a power cycle (beta 62: the base switches with them; beta 63: "
                                                 "CHOC BLUETOOTH ON, DOUBLE TAP PREV B and NEXT D, the flags' bits 1-7)");
            nor[st_cur + ST_G6_OFF + 5u] ^= 0x01;
            reboot();
            CHECK(!memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6), "globals: a record whose CRC fails: the defaults");
            nor[st_cur + ST_G6_OFF + 5u] ^= 0x01;
            reboot();
            CHECK(!memcmp(&px_g6, &g, sizeof g), "globals: read again");
            nor[st_cur + ST_G6_OFF + 4u + 67u] ^= 0x01;   /* (a long press's byte: the CRC covers them) */
            reboot();
            CHECK(!memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6), "globals (beta 60): a long press's byte changed, the CRC fails: the defaults");
            nor[st_cur + ST_G6_OFF + 4u + 67u] ^= 0x01;
            nor[st_cur + ST_G6_OFF + 4u + 69u + 7u] ^= 0x01;   /* (a base switch's byte: the CRC covers them) */
            reboot();
            CHECK(!memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6), "globals (beta 62): a base switch's byte changed, the CRC fails: the defaults");
            nor[st_cur + ST_G6_OFF + 4u + 69u + 7u] ^= 0x01;
            reboot();
            CHECK(!memcmp(&px_g6, &g, sizeof g), "globals: read again");
            {   /* ettorebox beta 64: WAH SWEET SPOT in the spare byte after the CRC: 0xFF (EVEN) as every build wrote it; 65 % kept
                 * through a power cycle, the 93 bytes and their CRC as before (a build before still reads the record); a value no
                 * build writes: EVEN, the globals kept; a record whose CRC fails: EVEN with the defaults; EVEN written as 0xFF */
                const uint8_t *r = nor + st_cur + ST_G6_OFF;
                CHECK(r[6u + 93u] == 0xFFu && px_wahspot == 0u, "globals (beta 64): WAH SWEET SPOT EVEN, the spare byte 0xFF as before");
                px_wahspot = 65u;
                CHECK(st_commit() == 0, "globals (beta 64): a commit with WAH SWEET SPOT 65%");
                r = nor + st_cur + ST_G6_OFF;
                CHECK(r[6u + 93u] == 65u && r[4u + 93u] == (uint8_t)ota_crc16(r + 4, 93u, 0) && !memcmp(r, "OPG8", 4),
                      "globals (beta 64): 65% in the spare byte, \"OPG8\" and the CRC over the 93 bytes as before");
                px_wahspot = 0;
                reboot();
                CHECK(px_wahspot == 65u && !memcmp(&px_g6, &g, sizeof g), "globals (beta 64): WAH SWEET SPOT survives a power cycle");
                nor[st_cur + ST_G6_OFF + 6u + 93u] = 66u;  /* (not a step of 5) */
                reboot();
                CHECK(px_wahspot == 0u && !memcmp(&px_g6, &g, sizeof g), "globals (beta 64): a spot no build writes: EVEN, the globals kept");
                nor[st_cur + ST_G6_OFF + 6u + 93u] = 65u; nor[st_cur + ST_G6_OFF + 5u] ^= 0x01;
                reboot();
                CHECK(px_wahspot == 0u && !memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6), "globals (beta 64): a record whose CRC fails: EVEN too");
                nor[st_cur + ST_G6_OFF + 5u] ^= 0x01;
                reboot();
                CHECK(px_wahspot == 65u && !memcmp(&px_g6, &g, sizeof g), "globals (beta 64): read again, 65%");
                px_wahspot = 0;
                CHECK(st_commit() == 0 && nor[st_cur + ST_G6_OFF + 6u + 93u] == 0xFFu, "globals (beta 64): EVEN written as 0xFF again");
                reboot();
                CHECK(px_wahspot == 0u && !memcmp(&px_g6, &g, sizeof g), "globals (beta 64): EVEN after a power cycle");
            }
            px_g6.boost_sw = 7;                        /* (no such switch) */
            CHECK(st_commit() == 0, "globals: a commit with a value no build writes");
            reboot();
            CHECK(!memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6), "globals: a value no build writes: the defaults");
            px_g6 = g; px_g6.lng[2] = 126u;            /* (beta 60: a long press on 126, the left footswitch's, nor OFF) */
            CHECK(st_commit() == 0, "globals: a commit with a long press no build writes");
            reboot();
            CHECK(!memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6), "globals (beta 60): a long press on CC 126: the defaults");
            px_g6 = g; px_g6.base[3] = (uint8_t)(15u << 4);   /* (beta 62: a base job no build writes) */
            CHECK(st_commit() == 0, "globals: a commit with a base job no build writes");
            reboot();
            CHECK(!memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6), "globals (beta 62): a base job no build writes: the defaults");
            px_g6 = g; px_g6.base[PX_SW_EXP + 2u] = 101u;  /* (the pedal's heel past 100) */
            CHECK(st_commit() == 0, "globals: a commit with a heel no build writes");
            reboot();
            CHECK(!memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6), "globals (beta 62): the base pedal's heel past 100: the defaults");
            CHECK(ST_G6_OFF >= 0x1F80u && ST_G6_OFF + ST_G6_LEN <= 0x2000u, "globals: past the update loaders' window, in sector 1");
            {   /* an "OPG7" record, as beta 60 and 61 wrote it: the 69 bytes before the base, their CRC, a spare byte */
                px_g6_t o = g, want = g;
                uint8_t *r = nor + st_cur + ST_G6_OFF;
                uint32_t c;
                o.boost_sw = 5u; o.flags = (uint8_t)(PX_G6_KEEP | 0x7Eu);   /* (its boost on CHOC C; beta 62's first builds' bits) */
                memset(r, 0xFF, ST_G6_LEN);
                memcpy(r, "OPG7", 4); memcpy(r + 4, &o, 69u);
                c = ota_crc16(r + 4, 69u, 0); r[4u + 69u] = (uint8_t)c; r[5u + 69u] = (uint8_t)(c >> 8);
                reboot();
                memcpy(want.base, PX_G6_DEF.base, sizeof want.base); want.base[3u * 4u] = (uint8_t)(PX_J_BOOST << 4);
                want.boost_sw = 0; want.flags = PX_G6_KEEP;
                CHECK(!memcmp(&px_g6, &want, sizeof want),
                      "globals (beta 62): an \"OPG7\" record read: all of it; the base's defaults, CHOC C BOOST (its boost's switch); the "
                      "flags' bits 1-6 cleared (beta 63: the Chocolate not linked by Bluetooth, no double tap)");
                o.boost_sw = 2u;                       /* (its boost on FOOT R) */
                r = nor + st_cur + ST_G6_OFF;
                memset(r, 0xFF, ST_G6_LEN);
                memcpy(r, "OPG7", 4); memcpy(r + 4, &o, 69u);
                c = ota_crc16(r + 4, 69u, 0); r[4u + 69u] = (uint8_t)c; r[5u + 69u] = (uint8_t)(c >> 8);
                reboot();
                memcpy(want.base, PX_G6_DEF.base, sizeof want.base);
                want.base[0] = (uint8_t)(PX_J_TAP << 4); want.base[3] = (uint8_t)(PX_J_BOOST << 4);
                CHECK(!memcmp(&px_g6, &want, sizeof want), "globals (beta 62): an \"OPG7\" record with its boost on FOOT R: BOOST there, TAP on FOOT L");
                CHECK(st_commit() == 0, "globals: a commit after it");
                r = nor + st_cur + ST_G6_OFF;
                const int eight = !memcmp(r, "OPG8", 4) && !memcmp(r + 4u + 69u, want.base, 24u);
                px_g6 = PX_G6_DEF;
                reboot();
                CHECK(eight && !memcmp(&px_g6, &want, sizeof want), "globals (beta 62): written again as \"OPG8\", read back the same");
            }
            {   /* an "OPG6" record, as beta 56 to 59 wrote it: the 65 bytes before the long presses, their CRC, a spare byte */
                px_g6_t o = g, want;
                uint8_t *r = nor + st_cur + ST_G6_OFF;
                uint32_t c;
                o.exp_cc = 117u; o.exp_lo = 9u; o.exp_hi = 110u; o.choc[1] = 0xFFu; o.boost_sw = 1u;
                memset(r, 0xFF, ST_G6_LEN);
                memcpy(r, "OPG6", 4); memcpy(r + 4, &o, 65u);
                c = ota_crc16(r + 4, 65u, 0); r[4u + 65u] = (uint8_t)c; r[5u + 65u] = (uint8_t)(c >> 8);
                reboot();
                want = o; want.exp_cc = 0xFFu; memcpy(want.lng, L0, 4); memcpy(want.base, PX_G6_DEF.base, sizeof want.base); want.boost_sw = 0;
                want.flags = PX_G6_KEEP;                  /* (beta 63: bits 1 and 2 cleared, as every copy before OPG8) */
                CHECK(!memcmp(&px_g6, &want, sizeof want),
                      "globals (beta 60): an \"OPG6\" record read: its A-D, travel, boost; the long presses on CC 51-54, its pedal on CC 117 "
                      "OFF; beta 62: the base's defaults (its boost's switch FOOT L, as they have it); beta 63: the flags' bits 1 and 2 clear");
                r = nor + st_cur + ST_G6_OFF;
                o.exp_cc = 11u;
                memset(r, 0xFF, ST_G6_LEN);
                memcpy(r, "OPG6", 4); memcpy(r + 4, &o, 65u);
                c = ota_crc16(r + 4, 65u, 0); r[4u + 65u] = (uint8_t)c; r[5u + 65u] = (uint8_t)(c >> 8);
                reboot();
                want.exp_cc = 11u;
                CHECK(!memcmp(&px_g6, &want, sizeof want), "globals (beta 60): an \"OPG6\" record with its pedal on CC 11: kept on CC 11");
                CHECK(st_commit() == 0, "globals: a commit after it");
                r = nor + st_cur + ST_G6_OFF;
                const int eight = !memcmp(r, "OPG8", 4) && !memcmp(r + 4u + 65u, L0, 4);
                px_g6 = PX_G6_DEF;
                reboot();
                CHECK(eight && !memcmp(&px_g6, &want, sizeof want), "globals (beta 62): written again as \"OPG8\", read back the same");
                r = nor + st_cur + ST_G6_OFF;
                memset(r, 0xFF, ST_G6_LEN);
                memcpy(r, "OPG6", 4); memcpy(r + 4, &o, 65u);
                c = ota_crc16(r + 4, 65u, 0); r[4u + 65u] = (uint8_t)(c ^ 0x01u); r[5u + 65u] = (uint8_t)(c >> 8);
                reboot();
                CHECK(!memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6), "globals (beta 60): an \"OPG6\" record whose CRC fails: the defaults");
                r = nor + st_cur + ST_G6_OFF;
                memcpy(r, "OPG5", 4);
                reboot();
                CHECK(!memcmp(&px_g6, &PX_G6_DEF, sizeof px_g6), "globals: another magic (\"OPG5\"): the defaults");
            }
            px_g6 = PX_G6_DEF;
            CHECK(st_commit() == 0, "globals: the defaults again");
        }
        {   /* ettorebox beta 56: the scene records (px_scstore.h), [0xE5000, 0xEE000): none in an erased area or among the
             * stock firmware's leftovers; a save writes the playing preset's into a spare (erased first), its neighbours
             * copied, the header last; the newest sector of an index wins; a power cut at any step leaves the old record or
             * the new, never another; a reset leaves it blank; a copy takes another slot's; bytes 0xF00..0xFFF of every sector
             * never written */
            px_sr_t want3, want12, old3, r;
            px_preset_t q3, q12;
            for (uint32_t i = 0; i < 0x9000u; i++) nor[0xE5000u + i] = (uint8_t)(i * 2654435761u >> 24);   /* (leftovers) */
            memcpy(nor + 0xE5000u + 0x3000u, "OPS6", 4);   /* (a header that looks like ours, its CRC wrong) */
            reboot();
            int none = 1;
            for (uint32_t i = 0; i < SR_NIDX; i++) if (sr_sec[i] != 0xFFu) none = 0;
            sr_read(3, &r);
            CHECK(none && r.slot == 3u && r.flags == 0u && r.res[0] == 0xFFu && r.snap[2][5][0] == 0xFFu,
                  "scene records: none among the stock firmware's leftovers, a slot's blank");
            px_preset_factory(&q3, 3); px_preset_factory(&q12, 12);
            sr_blank(&px_sr, 3); px_sr.flags = 0x11u; px_sr.res[0] = 9u; px_sr.snap[1][5][0] = 7u; px_sr.snap[3][11][5] = 44u;
            px_sr.sw[2][3] = 0x42u;
            want3 = px_sr;
            CHECK(st_save(3, &q3) == 0, "scene records: preset 4 saved with its record");
            sr_blank(&px_sr, 12); px_sr.flags = 0x80u; px_sr.res[0] = 0u; px_sr.sw[3][23] = 0x5Au;
            want12 = px_sr;
            CHECK(st_save(12, &q12) == 0, "scene records: preset 13 saved with its (another index)");
            reboot();
            sr_read(3, &r);
            int ok3 = r.flags == want3.flags && r.res[0] == 9u && !memcmp(r.snap, want3.snap, sizeof r.snap) && !memcmp(r.sw, want3.sw, sizeof r.sw);
            sr_read(12, &r);
            int ok12 = r.flags == want12.flags && r.res[0] == 0u && !memcmp(r.sw, want12.sw, sizeof r.sw);
            sr_read(4, &r);
            CHECK(ok3 && ok12 && r.flags == 0u && r.res[0] == 0xFFu, "scene records: both kept through a power cycle, a neighbour blank");
            px_sr_load(3);
            CHECK(px_sr.res[0] == 9u && px_sr.snap[1][5][0] == 7u, "scene records: PX_SC_LOAD's px_sr_load reads the playing preset's");
#if !PX_AMP_FIT   /* (ettorebox beta 57: a scene kept with a fitted amp, before 57: a NAM one as it loads, so not EDITED) */
            {
                const px_sr_t keep = px_sr;
                static const uint8_t fit[6] = { 5, 70, 40, 60, 55, 30 };
                px_sr.flags |= 0x02u; memcpy(px_sr.snap[1][PX_B_AMP], fit, sizeof fit);
                CHECK(st_save(3, &q3) == 0, "scene records (no fitted amps): a scene with a fitted amp kept, as 56 kept it");
                px_sr_load(3);
                const uint8_t *const a = px_sr.snap[1][PX_B_AMP];
                CHECK(a[0] == PX_AMP_NAM && a[1] == (uint8_t)px_nam_knob(PX_NAM_NFACT) && a[2] == 70u && a[3] == 40u && a[4] == 60u &&
                      a[5] == 55u && sr_saved_h[1] == px_snap_hash(&px_sr.snap[1][0][0]) && sr_saved_flags == px_sr.flags,
                      "scene records (no fitted amps): it loads as a NAM amp, the same GAIN, BASS, MID, TREBLE, not EDITED");
                px_sr = keep;
                CHECK(st_save(3, &q3) == 0, "scene records (no fitted amps): the record as it was");
            }
#endif
            old3 = want3;
            px_sr = want3; px_sr.res[0] = 3u; px_sr.snap[0][0][0] = 1u;
            want3 = px_sr;
            const uint32_t s_old = sr_sec[0];
            CHECK(st_save(3, &q3) == 0 && sr_sec[0] != s_old, "scene records: saved again, into another sector");
            reboot();
            sr_read(3, &r);
            CHECK(r.res[0] == 3u && r.snap[0][0][0] == 1u, "scene records: the newest sector of the index wins over the old one");
            {   /* a power cut at every step of a save (the store's copy and the scene record in one commit) */
                static uint8_t area[0x9000], store[0x4000];
                memcpy(area, nor + 0xE5000u, sizeof area); memcpy(store, nor + 0xF0000u, sizeof store);
                const uint32_t seq0 = st_seq, cur0 = st_cur;
                px_sr_t neu = want3; neu.res[0] = 11u; neu.snap[2][2][2] = 22u;
                int olds = 0, news = 0, bad = 0;
                for (int cut = 0; cut < 16000; cut += 13) {
                    memcpy(nor + 0xE5000u, area, sizeof area); memcpy(nor + 0xF0000u, store, sizeof store);
                    st_seq = seq0; st_cur = cur0;
                    reboot();
                    px_sr = neu;
                    ops = 0; cut_at = cut; dead = 0;
                    st_save(3, &q3);
                    cut_at = -1; dead = 0;
                    reboot();
                    sr_read(3, &r);
                    if (r.res[0] == 11u && r.snap[2][2][2] == 22u) news++;
                    else if (r.res[0] == 3u && r.snap[0][0][0] == 1u) olds++;
                    else bad++;
                    sr_read(12, &r);
                    if (r.sw[3][23] != 0x5Au) bad++;  /* (another index's record intact) */
                }
                CHECK(!bad && olds && news, "scene records: a power cut at any step of a save leaves the old record or the new");
                memcpy(nor + 0xE5000u, area, sizeof area); memcpy(nor + 0xF0000u, store, sizeof store);
                st_seq = seq0; st_cur = cur0;
                reboot();
            }
            sr_put = 20; sr_put_from = 3;
            CHECK(st_commit() == 0, "scene records: a copy from preset 4 to 21");
            reboot();
            sr_read(20, &r);
            CHECK(r.slot == 20u && r.res[0] == 3u && r.snap[1][5][0] == 7u, "scene records: the copy is preset 4's, under its own slot");
            CHECK(st_reset(3) == 0, "scene records: preset 4 back to its factory sound");
            reboot();
            sr_read(3, &r);
            int blank = r.flags == 0u && r.res[0] == 0xFFu;
            sr_read(20, &r);
            CHECK(blank && r.res[0] == 3u, "scene records: its reset leaves it blank, the copy stays");
            (void)old3;
            int window = 1;
            for (uint32_t sct = 0; sct < SR_NSEC; sct++) {
                sr_hdr_t h;
                if (!sr_hdr_get(sct, &h)) continue;
                for (uint32_t i = 0xF00; i < 0x1000; i++) if (nor[0xE5000u + sct * 0x1000u + i] != 0xFF) window = 0;
            }
            CHECK(window, "scene records: bytes 0xF00..0xFFF of every sector written are erased (the update loaders' window)");
            CHECK(SR_HDR + SR_PER * SR_LEN <= 0xF00u && SR_LEN == 396u, "scene records: 9 records of 396 bytes (the parallel section in each) and the header under 0xF00");
        }
        {   /* ettorebox beta 59: names of up to 8 letters, the first 3 in "OPN1" and "OPN2" as before, letters 4 to 8 after the
             * records of the preset's scene-record sector, with a check of the first 3: through a power cycle; a neighbour's kept
             * when another preset of the sector is saved; a name renamed by a build before 59 (its first 3 alone): those 3; a
             * sector of a build before 59 (no names after the records), one whose names' CRC fails: the first 3; a reset: none;
             * a power cut at any step of a save: the old name, the new, or the first 3 of either, never a mix */
            static const char *const N8[PX_SC_N] = {"RITORNEL", "SOLO", "AB", "XYZ"};
            px_preset_t q;
            memset(px_scn, 0, sizeof px_scn);
            for (uint32_t n = 0; n < PX_SC_N; n++) memcpy(px_scn[n], N8[n], strlen(N8[n]));
            px_preset_factory(&q, 11);
            CHECK(st_save(11, &q) == 0, "names (beta 59): preset 12 saved with names of 8, 4, 2 and 3 letters");
            memset(px_scn, 0, sizeof px_scn); memcpy(px_scn[0], "BRIDGE 2", 8);
            px_preset_factory(&q, 12);
            CHECK(st_save(12, &q) == 0, "names (beta 59): preset 13, in the same sector, saved with its own");
            reboot(); px_scn_load(11);
            int a = 1;
            for (uint32_t n = 0; n < PX_SC_N; n++) {
                char w[PX_SCN_LEN] = {0};
                memcpy(w, N8[n], strlen(N8[n]));
                if (memcmp(px_scn[n], w, PX_SCN_LEN)) a = 0;
            }
            a = a && !memcmp(px_scn_saved, px_scn, sizeof px_scn);
            px_scn_load(12);
            CHECK(a && !memcmp(px_scn[0], "BRIDGE 2", 8) && px_scn[1][0] == 0,
                  "names (beta 59): all 8 letters through a power cycle, each preset its own, the neighbour's kept");
            const uint32_t sec = sr_sec[11u / SR_PER], nt = SR_BASE + sec * 0x1000u + SR_NT_OFF;
            CHECK(sec != 0xFFu && (sr_nt_has >> sec & 1u) && nor[nt] == 'N' && nor[nt + 1u] == '8' && SR_NT_OFF + SR_NT_LEN <= 0xF00u,
                  "names (beta 59): letters 4 to 8 after the records, \"N8\", under the update loaders' window");
            {   /* a build before 59 renames scene 1 of preset 12: its "OPN1" alone, CRC and all */
                uint8_t *const r = nor + st_cur + ST_SN_OFF;
                const uint32_t T = 4u + ST_SN_HALF * 12u;
                memcpy(r + 4u + 11u * 12u, "VER", 3);
                const uint32_t c = ota_crc16(r + 4, ST_SN_HALF * 12u, 0);
                r[T] = (uint8_t)c; r[T + 1u] = (uint8_t)(c >> 8);
                reboot(); px_scn_load(11);
                CHECK(!memcmp(px_scn[0], "VER\0\0\0\0\0", 8) && !memcmp(px_scn[1], "SOLO\0\0\0\0", 8),
                      "names (beta 59): a name renamed by a build before 59: its 3 letters alone, the others whole");
                memcpy(r + 4u + 11u * 12u, "RIT", 3);
                const uint32_t c2 = ota_crc16(r + 4, ST_SN_HALF * 12u, 0);
                r[T] = (uint8_t)c2; r[T + 1u] = (uint8_t)(c2 >> 8);
            }
            {   /* the names' CRC fails; then a sector of a build before 59 (nothing after the records) */
                nor[nt + 2u + 11u % SR_PER * 24u + 3u] ^= 0x01;
                reboot(); px_scn_load(11);
                const int crc = !memcmp(px_scn[0], "RIT\0\0\0\0\0", 8) && !(sr_nt_has >> sec & 1u);
                nor[nt + 2u + 11u % SR_PER * 24u + 3u] ^= 0x01;
                reboot(); px_scn_load(11);
                const int back = !memcmp(px_scn[0], "RITORNEL", 8);
                static uint8_t keep[SR_NT_LEN];
                memcpy(keep, nor + nt, SR_NT_LEN); memset(nor + nt, 0xFF, SR_NT_LEN);
                reboot(); px_scn_load(11);
                CHECK(crc && back && !memcmp(px_scn[0], "RIT\0\0\0\0\0", 8) && !memcmp(px_scn[1], "SOL\0\0\0\0\0", 8) &&
                      !memcmp(px_scn[2], "AB\0\0\0\0\0\0", 8),
                      "names (beta 59): names whose CRC fails, a sector of a build before 59: their first 3 letters");
                memcpy(nor + nt, keep, SR_NT_LEN);
                reboot();
            }
            {   /* a power cut at every step of a save, from VERSE123 to CHORUS45 */
                static uint8_t area[0x9000], store[0x4000];
                memset(px_scn, 0, sizeof px_scn); memcpy(px_scn[2], "VERSE123", 8);
                px_preset_factory(&q, 11);
                CHECK(st_save(11, &q) == 0, "names (beta 59): VERSE123 saved");
                memcpy(area, nor + 0xE5000u, sizeof area); memcpy(store, nor + 0xF0000u, sizeof store);
                const uint32_t seq0 = st_seq, cur0 = st_cur;
                int olds = 0, news = 0, heads = 0, bad = 0;
                for (int cut = 0; cut < 16000; cut += 11) {
                    memcpy(nor + 0xE5000u, area, sizeof area); memcpy(nor + 0xF0000u, store, sizeof store);
                    st_seq = seq0; st_cur = cur0;
                    reboot();
                    memset(px_scn, 0, sizeof px_scn); memcpy(px_scn[2], "CHORUS45", 8);
                    ops = 0; cut_at = cut; dead = 0;
                    st_save(11, &q);
                    cut_at = -1; dead = 0;
                    reboot(); px_scn_load(11);
                    if (!memcmp(px_scn[2], "CHORUS45", 8)) news++;
                    else if (!memcmp(px_scn[2], "VERSE123", 8)) olds++;
                    else if (!memcmp(px_scn[2], "CHO\0\0\0\0\0", 8) || !memcmp(px_scn[2], "VER\0\0\0\0\0", 8)) heads++;
                    else bad++;
                }
                printf("    (power cuts: %d old, %d new, %d the first 3 letters)\n", olds, news, heads);
                CHECK(!bad && olds && news, "names (beta 59): a power cut at any step of a save: the old name, the new, or the first 3 letters of either");
                memcpy(nor + 0xE5000u, area, sizeof area); memcpy(nor + 0xF0000u, store, sizeof store);
                st_seq = seq0; st_cur = cur0;
                reboot();
            }
            CHECK(st_reset(11) == 0, "names (beta 59): preset 12 back to its factory sound");
            reboot(); px_scn_load(11);
            const int none = px_scn[0][0] == 0 && px_scn[1][0] == 0 && px_scn[2][0] == 0 && px_scn[3][0] == 0;
            px_scn_load(12);
            CHECK(none && !memcmp(px_scn[0], "BRIDGE 2", 8), "names (beta 59): a reset drops them all, the neighbour's stay");
            memset(px_scn, 0, sizeof px_scn);
        }
    }
#endif
    loader_bytes_clear();
    printf(fails ? "%d FAILED\n" : "store tests passed\n", fails);
    return fails != 0;
}
