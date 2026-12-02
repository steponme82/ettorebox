/* SPDX-License-Identifier: GPL-3.0-only
 * OpenPocket — the web editor's demo pedal: tests/edsim.c's simulated pedal built to WebAssembly with no libc, so the editor
 * runs whole in a page with no pedal connected (docs/eddemo.js, demo mode). The pedal's own code, as the hosted simulator runs
 * it natively: the editor protocol (firmware/px_editor.h), the preset store and the scene records (px_store.h, px_scstore.h),
 * the NAM model slots (px_models.h), the MIDI glue (px_midi.h, px_midi_io.h), the screen (ui.h) and the engine's catalogue
 * (engine/px_dsp.c). Built as the Bluetooth audio image, as the hosted simulator's --fx (tools/sim.mjs pedal_fx: PX_OWN_FX,
 * PX_AMP_FIT 0), with the delay's TIME up to 1 s as the pedal plays it (PX_DLY_SHORT): editor protocol 12, INFO "v42 FX15",
 * the identity "Demo_942". The factory presets and NAM models stay (the pedal's image has none): something to try. No sound,
 * no Bluetooth, no USB audio.
 *   node tools/op.mjs wasm -> docs/eddemo.wasm (engine/eddemo.sh), checked by tests/test_demo.mjs
 *
 * Its MIDI is the pedal's USB MIDI (felucca-bsp's chip/usb.c): ed_in() takes one message from the host, a SysEx as the frame the
 * editor reads (ota_frame_get), a channel message or a clock byte as an event packet in the input ring that px_midi_io.h drains;
 * ed_tick() is one pass of the main loop (firmware/openpocket.c, as edsim.c's): the editor (and, in the place of the update
 * code's ota_service, any other SysEx dropped), the MIDI ring and what the pedal sends back, the WAH's AUTO OFF, the buttons'
 * timers (none held), the screen. What the pedal sends, the editor's replies and pushes and its Program and Control Changes,
 * waits in ed_out until the host takes it. The flash is edsim.c's 1 MiB (ed_flash): the host restores it before ed_boot and
 * saves it when ed_flash_dirty says it changed.
 *   start:   ed_erase(); [write the saved flash at ed_flash()]; ed_boot(now)
 *   a message from the host: its bytes at ed_in_buf(), ed_in(n, now): 1 taken, 0 busy (ed_tick, then again), -1 not one
 *   every few ms, and after each message: ed_tick(now); then ed_out_len() bytes at ed_out_buf(), whole messages; ed_out_take()
 * now: the host's clock in ms (any start, it wraps as the pedal's). */
#define EDSIM_LIB 1
#define OP_VERSION "v42"                                /* (firmware/openpocket.c OP_VERSION_NUM: the Bluetooth image's INFO) */
#define EDSIM_ID "Demo_942"                             /* (the web editor shows "Demo" and keeps its catalogue and models apart) */
#include "edsim.c"

#define EXPORT(name) __attribute__((export_name(#name)))

/* ---- no libc: what the firmware's headers (firmware/inc/string.h) and the engine call ---- */
void *memcpy(void *d, const void *s, unsigned n) { char *a = d; const char *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, unsigned n) { char *a = d; while (n--) *a++ = (char)c; return d; }
int memcmp(const void *x, const void *y, unsigned n)
{
    const unsigned char *a = x, *b = y;
    for (; n; n--, a++, b++) if (*a != *b) return *a < *b ? -1 : 1;
    return 0;
}

/* ---- the clock: the host's, set by each call ---- */
static uint32_t now_ms;
static uint32_t ms_now(void) { return now_ms; }

/* ---- what the pedal sends: whole messages, in the order sent ---- */
#define ED_OUTQ 65536u
static uint8_t outq[ED_OUTQ];
static uint32_t outq_n, outq_lost;
static int out_put(const uint8_t *p, uint32_t n)
{
    if (n > ED_OUTQ - outq_n) { outq_lost++; return -1; }
    memcpy(outq + outq_n, p, n);
    outq_n += n;
    return 0;
}
static int ota_wire_send(const uint8_t *p, uint32_t n) { return out_put(p, n); }   /* (px_editor.h's replies and pushes) */

/* ---- usb.c's MIDI rings (same names, same meaning), for px_midi_io.h ---- */
#define MQ 64u
#define RING_PUBLISH() ((void)0)
static uint32_t midi_in_q[MQ], midi_in_ms[MQ];
static volatile uint32_t mi_w, mi_r;
static volatile uint8_t midi_in_overflow;
static int usb_midi_out_ready(void) { return 1; }      /* (the host, the page, is always there) */
static uint32_t midi_out_room(void) { return (ED_OUTQ - outq_n) / 3u; }
static int midi_out_try(uint32_t pkt)                  /* one USB-MIDI event packet, as its MIDI bytes */
{
    static const uint8_t LEN[16] = {0, 0, 2, 3, 3, 1, 2, 3, 3, 3, 3, 3, 2, 2, 3, 1};   /* (the bytes of each code index) */
    const uint8_t b[3] = {(uint8_t)(pkt >> 8), (uint8_t)(pkt >> 16), (uint8_t)(pkt >> 24)};
    return LEN[pkt & 15u] && out_put(b, LEN[pkt & 15u]) == 0;
}
#define PX_EXP_SET(v) ((void)(v))                       /* (CC 117, the expression pedal's position: the engine's; no sound) */
#include "../firmware/px_midi_io.h"

/* ---- the host's side ---- */
static uint8_t inb[4096];

EXPORT(ed_flash) uint8_t *ed_flash(void) { return nor; }
EXPORT(ed_flash_size) uint32_t ed_flash_size(void) { return sizeof nor; }
EXPORT(ed_flash_dirty) int ed_flash_dirty(void) { const int d = flash_dirty; flash_dirty = 0; return d; }   /* (written since
                                                        * the last call) */
EXPORT(ed_erase) void ed_erase(void) { memset(nor, 0xFF, sizeof nor); }   /* a blank flash: the factory presets at ed_boot */
EXPORT(ed_boot) void ed_boot(uint32_t now)             /* as edsim.c's main: the store read, the slot last saved */
{
    now_ms = now;
    px_store_boot();
    nm_scan();
    ir_scan();
    uc.screen = -1;
    ui_invalidate();
}
EXPORT(ed_in_buf) uint8_t *ed_in_buf(void) { return inb; }
EXPORT(ed_in_max) uint32_t ed_in_max(void) { return sizeof inb; }
/* one MIDI message from the host, n bytes at ed_in_buf(), as usb.c takes it (midi_in_event): a SysEx is the frame the editor
 * reads (the pedal takes no other while one waits: 0, busy), the clock's and transport's bytes and the channel messages go into
 * the input ring with their time (full: 0, busy; usb.c holds the host back instead), anything else is not read (1) */
EXPORT(ed_in) int ed_in(uint32_t n, uint32_t now)
{
    const uint32_t st = n ? inb[0] : 0u;
    now_ms = now;
    if (!n || n > sizeof inb || st < 0x80u) return -1;
    if (st == 0xF0u) {
        if (n < 2u || inb[n - 1u] != 0xF7u || n - 2u > sizeof frame) return -1;
        if (frame_full) return 0;
        memcpy(frame, inb + 1, n - 2u);                /* (usb.c: the bytes between F0 and F7) */
        frame_len = n - 2u;
        frame_full = 1;
        return 1;
    }
    uint32_t pkt;
    if (st >= 0xF8u) {
        if (n != 1u) return -1;
        if (st != 0xF8u && st != 0xFAu && st != 0xFBu && st != 0xFCu) return 1;
        pkt = 0xFu | st << 8;
    } else if (st < 0xF0u) {
        const uint32_t len = (st >> 4) == 0xCu || (st >> 4) == 0xDu ? 2u : 3u;
        if (n != len || (inb[1] & 0x80u) || (len == 3u && (inb[2] & 0x80u))) return -1;
        pkt = st >> 4 | st << 8 | (uint32_t)inb[1] << 16 | (len == 3u ? (uint32_t)inb[2] << 24 : 0u);
    } else return 1;                                   /* (system common: not read) */
    if (midi_in_overflow || mi_w - mi_r >= MQ) return 0;
    midi_in_q[mi_w % MQ] = pkt;
    midi_in_ms[mi_w % MQ] = now;
    mi_w++;
    return 1;
}
/* one pass of the main loop (openpocket.c, the parts this pedal has, in their order) */
EXPORT(ed_tick) void ed_tick(uint32_t now)
{
    now_ms = now;
    ed_service(now);                                   /* (px_usb_service: the editor's frame, its pushes) */
    if (frame_full) ota_frame_done();                  /* (then ota_service, the installer's: any other SysEx, not here) */
    px_midi_service();                                 /* the MIDI ring, what the pedal sends back */
    px_aw_tick(PXM_MS(), cur_preset, &PRESET);         /* the WAH's AUTO OFF */
    ui_buttons(now, 0u);                               /* (no button held: the gestures' timers, the footer's notes) */
    frame_draw();                                      /* the screen */
}
EXPORT(ed_out_buf) uint8_t *ed_out_buf(void) { return outq; }
EXPORT(ed_out_len) uint32_t ed_out_len(void) { return outq_n; }
EXPORT(ed_out_take) void ed_out_take(void) { outq_n = 0; }   /* (the host has the bytes) */
EXPORT(ed_out_lost) uint32_t ed_out_lost(void) { return outq_lost; }   /* (messages that found no room: none while the host takes them) */
/* the screen, 240 x 240 RGB565 (tests/simlcd.h), and a count that changes when it is drawn */
EXPORT(ed_screen) uint16_t *ed_screen(void) { return fb; }
EXPORT(ed_screen_gen) uint32_t ed_screen_gen(void) { return fb_gen; }
