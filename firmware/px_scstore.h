/* SPDX-License-Identifier: GPL-3.0-only
 * ettorebox beta 56: each preset's scene record (px_midi.h px_sr_t: its scenes' whole sounds, the blocks' models and
 * settings, its switches' jobs scene by scene, its boost) in a flash area of its own, [0xE5000, 0xEE000): the 9 sectors of
 * 4 KiB between the update loader's staging and the Bluetooth pairings, which no OpenPocket build wrote (the stock firmware
 * left bytes there: a sector is erased before it is first written).
 *
 * Six sectors hold 9 presets' records each (index 0..5: presets 1-9, 10-18, ..., 46-52), the other three are spares. A
 * record changes by writing its whole sector anew into a spare (erased first): the 9 records, the one that changed from
 * RAM, the others copied over from the old sector, then the header last, with a sequence one more than the old sector's
 * and a CRC16 of the records. At boot each index's newest whole sector wins; a power cut during a write leaves the old one.
 * Bytes 0xF00..0xFFF of every sector are never written: the update loaders (ours and the stock ones) look for an update
 * record there, and an erased window is never one (as the pairings' sectors, bt/bt_ps.h).
 *
 * Writes happen inside px_store.h's st_commit (the audio held, as for a save): one sector erased and 3.5 KB programmed more.
 * The playing preset's record is read at each preset load (PX_SC_LOAD) with ota_fread, which the Bluetooth image may call
 * with the audio running (px_usb.h). */
#pragma once

#define SR_BASE  0xE5000u
#define SR_NSEC  9u
#define SR_PER   9u                                    /* records a sector */
#define SR_NIDX  ((ST_NSLOT + SR_PER - 1u) / SR_PER)   /* 6 */
#define SR_HDR   16u
#define SR_MAGIC 0x3653504Fu                           /* "OPS6" */
#define SR_VER   2u                                    /* (2: the parallel section, px_sr.path) */
#define SR_LEN   ((uint32_t)sizeof(px_sr_t))
typedef struct { uint32_t magic; uint8_t idx, ver, per, len_lo; uint32_t seq; uint16_t crc; uint8_t len_hi, pad; } sr_hdr_t;
typedef char sr_check[(sizeof(sr_hdr_t) == SR_HDR && SR_HDR + SR_PER * sizeof(px_sr_t) <= 0xF00u &&
                       SR_NIDX + 2u <= SR_NSEC && sizeof(px_sr_t) <= sizeof st_pl_buf) ? 1 : -1];

static uint8_t sr_sec[SR_NIDX] = {0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu, 0xFFu};   /* the sector (0..8) holding each index, 0xFF
                                                        * none (none until sr_boot: a store that cannot be used has none) */
typedef char sr_nidx_check[SR_NIDX == 6u ? 1 : -1];
static uint8_t sr_next;                                /* (the next spare tried: the writes go round the sectors) */
static uint8_t sr_put = 0xFFu;                         /* the next commit's record to write: its slot, 0xFF none (sr_commit) */

static uint32_t sr_at(uint32_t sec) { return SR_BASE + sec * 0x1000u; }
static uint32_t sr_crc_of(uint32_t sec)                /* the CRC16 of a sector's records, as they are on the flash */
{
    uint8_t *const b = st_pl_buf;
    uint32_t c = 0;
    for (uint32_t k = 0; k < SR_PER * SR_LEN; k += 256u) {
        const uint32_t n = SR_PER * SR_LEN - k < 256u ? SR_PER * SR_LEN - k : 256u;
        if (ota_fread(sr_at(sec) + SR_HDR + k, b, n)) return ~0u;
        c = ota_crc16(b, n, c);
    }
    return c & 0xFFFFu;
}
static int sr_hdr_get(uint32_t sec, sr_hdr_t *h)       /* the sector's header, if it is one of ours (not its records' CRC) */
{
    if (ota_fread(sr_at(sec), h, sizeof *h)) return 0;
    return h->magic == SR_MAGIC && h->ver == SR_VER && h->per == SR_PER && h->idx < SR_NIDX &&
           (h->len_lo | (uint32_t)h->len_hi << 8) == SR_LEN;
}
/* boot (px_store.h st_load): each index's newest whole sector */
static void sr_boot(void)
{
    uint32_t seq[SR_NIDX];
    memset(sr_sec, 0xFF, sizeof sr_sec);
    for (uint32_t s = 0; s < SR_NSEC; s++) {
        sr_hdr_t h;
        if (!sr_hdr_get(s, &h) || sr_crc_of(s) != h.crc) continue;
        if (sr_sec[h.idx] != 0xFFu && (int32_t)(h.seq - seq[h.idx]) <= 0) continue;
        sr_sec[h.idx] = (uint8_t)s; seq[h.idx] = h.seq;
    }
    sr_put = 0xFFu;
}
static uint8_t sr_put_from = 0xFFu;
static void sr_blank(px_sr_t *r, uint32_t slot)        /* a record with nothing stored: no scene sound, no switch, the boost's default */
{
    memset(r, 0xFF, sizeof *r);
    r->slot = (uint8_t)slot; r->flags = 0;
}
static int sr_valid(const px_sr_t *r, uint32_t slot)
{
    return r->slot == slot && (r->crc[0] | (uint32_t)r->crc[1] << 8) == (ota_crc16((const uint8_t *)r, SR_LEN - 2u, 0) & 0xFFFFu);
}
static void sr_seal(px_sr_t *r)
{
    const uint32_t c = ota_crc16((const uint8_t *)r, SR_LEN - 2u, 0);
    r->crc[0] = (uint8_t)c; r->crc[1] = (uint8_t)(c >> 8);
}
/* slot's record into r, from the copy in use (blank if there is none, or it does not read right) */
static void sr_read(uint32_t slot, px_sr_t *r)
{
    const uint32_t idx = slot / SR_PER;
    if (slot < ST_NSLOT && sr_sec[idx] != 0xFFu &&
        !ota_fread(sr_at(sr_sec[idx]) + SR_HDR + (slot % SR_PER) * SR_LEN, r, SR_LEN) && sr_valid(r, slot)) return;
    sr_blank(r, slot);
}
static void px_sr_load(uint32_t slot)                  /* (PX_SC_LOAD: the playing preset's) */
{
    sr_read(slot, &px_sr);
#if !PX_AMP_FIT
    for (uint32_t n = 0; n < PX_SC_N; n++)             /* (beta 57: a scene kept with a fitted amp, before 57: a NAM one, as it
                                                        * loads, so it reads as it plays and is not EDITED; engine/px_dsp.c) */
        if (px_sr.flags >> n & 1u) px_amp_fix(&px_sr.snap[n][PX_B_AMP][0], &px_sr.snap[n][PX_B_AMP][1]);
#endif
    px_sr_loaded();
}

/* write slot's record into a spare sector with its 8 neighbours, the header last; 0 = ok. The record: r (RAM), else slot
 * from's as stored (a copy), else blank (from >= ST_NSLOT). Called with the audio held (st_commit) */
static int sr_write(uint32_t slot, const px_sr_t *r, uint32_t from)
{
    const uint32_t idx = slot / SR_PER, old = sr_sec[idx];
    px_sr_t *const b = (px_sr_t *)(void *)st_pl_buf;
    uint32_t sp = SR_NSEC, c = 0, t;
    sr_hdr_t h;
    if (slot >= ST_NSLOT) return -1;
    for (uint32_t k = 0; k < SR_NSEC && sp == SR_NSEC; k++) {   /* a sector no index holds now */
        const uint32_t s = (sr_next + k) % SR_NSEC;
        uint32_t i;
        for (i = 0; i < SR_NIDX && sr_sec[i] != s; i++) { }
        if (i == SR_NIDX) sp = s;
    }
    if (sp == SR_NSEC) return -1;
    sr_next = (uint8_t)((sp + 1u) % SR_NSEC);
    if (fl_erase4k(sr_at(sp), &t)) return -2;
    for (uint32_t j = 0; j < SR_PER; j++) {            /* the 9 records: this one new, the others from the old sector */
        const uint32_t s2 = idx * SR_PER + j, at = sr_at(sp) + SR_HDR + j * SR_LEN;
        if (s2 >= ST_NSLOT) { memset(b, 0xFF, SR_LEN); c = ota_crc16((const uint8_t *)b, SR_LEN, c); continue; }   /* (index
                                                         * 5's last two places: left erased) */
        if (s2 == slot) {
            if (r) memcpy(b, r, SR_LEN); else if (from < ST_NSLOT) sr_read(from, b); else sr_blank(b, slot);
            b->slot = (uint8_t)slot; sr_seal(b);
        } else if (old == 0xFFu || ota_fread(sr_at(old) + SR_HDR + j * SR_LEN, b, SR_LEN) || !sr_valid(b, s2)) {
            sr_blank(b, s2); sr_seal(b);
        }
        c = ota_crc16((const uint8_t *)b, SR_LEN, c);
        if (fl_write(at, (const uint8_t *)b, SR_LEN)) return -3;
    }
    memset(&h, 0, sizeof h);
    h.magic = SR_MAGIC; h.idx = (uint8_t)idx; h.ver = SR_VER; h.per = SR_PER;
    h.len_lo = (uint8_t)SR_LEN; h.len_hi = (uint8_t)(SR_LEN >> 8); h.crc = (uint16_t)c; h.pad = 0xFFu;
    h.seq = 1u;
    if (old != 0xFFu) { sr_hdr_t o; if (sr_hdr_get(old, &o)) h.seq = o.seq + 1u; }
    if (fl_write(sr_at(sp), (const uint8_t *)&h, sizeof h)) return -4;   /* header last */
    {
        sr_hdr_t back;
        if (!sr_hdr_get(sp, &back) || memcmp(&back, &h, sizeof h) || sr_crc_of(sp) != (c & 0xFFFFu)) return -5;
    }
    sr_sec[idx] = (uint8_t)sp;
    return 0;
}
/* st_commit, with the audio held: the record a save, a reset or a copy left to write (sr_put: its slot; sr_put_from: 0xFF the
 * playing preset's from RAM, 0xFE blank, else the slot it is copied from) */
static int sr_commit(void)
{
    int rc = 0;
    if (sr_put != 0xFFu) {
        if (sr_put_from == 0xFFu) { px_sr.slot = sr_put; sr_seal(&px_sr); rc = sr_write(sr_put, &px_sr, ST_NSLOT); }
        else rc = sr_write(sr_put, 0, sr_put_from == 0xFEu ? ST_NSLOT : sr_put_from);
    }
    sr_put = sr_put_from = 0xFFu;
    return rc ? -6 : 0;
}
