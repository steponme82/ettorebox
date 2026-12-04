// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket — end-to-end test of the web editor's protocol (docs/pxedit.js) against a simulated pedal (tests/edsim.c)
// that runs the pedal's real editor code (firmware/px_editor.h), preset store (px_store.h) and engine catalogue.
//   cc -O1 -o build/edsim tests/edsim.c engine/px_dsp.c -lm && node tests/test_editor.mjs
// Over Bluetooth MIDI (the Bluetooth audio image's editor, test build 27):
//   cc -O1 -DED_BT=1 -o build/edsim_bt tests/edsim.c engine/px_dsp.c firmware/px_math.c -lm && EDSIM_BLE=1 node tests/test_editor.mjs
import { spawn } from "node:child_process";
import { mkdtempSync, readFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { fileURLToPath } from "node:url";
import { Editor, presetToJSON, presetFromJSON, filePresets, parsePresetFile, clonePreset, C } from "../docs/pxedit.js";
import { slotRef, presetSlot, indexKnob } from "../docs/pxlib.js";
import { parseNam, levelTrim, packModel, readDi, a2Run, KERNELS, DILATIONS, NW } from "../docs/pxnam.js";
import { parseWav, prepareIr, packIr, irName, resample, IR_LEN } from "../docs/pxir.js";
import { pedalLearn, switchMode, MAP_EACH, MAP_VALUE, PEDAL_MAP_N, CC_NEXT, MAP_PRESS, ccParam, presetEntry, PRESET_MAP_N, CC_SCENE0,
  PL_DUAL, B_GATE, B_PITCH, B_SFX, dualOk, dualDefault } from "../docs/pxmidi.js";

const ROOT = fileURLToPath(new URL("..", import.meta.url));
// EDSIM_BLE=1: the same tests over BLE MIDI, as the Bluetooth audio image (test build 27) talks to the editor, against
// build/edsim_bt (tests/edsim.c -DED_BT=1). The editor's SysEx is cut into writes as a central cuts them (CoreMIDI, Android:
// the header, a timestamp before each status byte, the data without), at the write sizes centrals use and some smaller ones;
// the pedal's notifications are read as Android's BluetoothPacketDecoder reads them, each checked: a header first, 20 bytes
// at most.
const BLE = !!process.env.EDSIM_BLE;
const FX = !!process.env.EDSIM_FX;           // the Bluetooth audio image's (tests/edsim.c -DPX_OWN_FX=1): protocol 5, test build 39
const NOFIT = !!process.env.EDSIM_NOFIT;     // ettorebox beta 57's (-DPX_AMP_FIT=0): no fitted amp, INFO "FX12"; beta 58 "FX13"; 59 "FX14";
                                             // 60 "FX15"
const FXV = NOFIT ? "v39 FX15" : "v39 FX11";
const FXP = 15;                              // the Bluetooth image's editor protocol (ettorebox beta 64: GLOBALS' last byte, the WAH SWEET
                                             // SPOT; 14, beta 63: the byte before it, the Chocolate
                                             // by Bluetooth and a button twice; 13, beta 62: GLOBALS' base switches, a job's
                                             // fourth bit; 12, beta 60: GLOBALS' long presses, INFO's catalogue fingerprint; the pedal
                                             // reads only A-D, their long presses and the pedal)
const SIM = process.env.EDSIM || join(ROOT, "build", BLE ? "edsim_bt" : "edsim");
const TMP = mkdtempSync(join(tmpdir(), "opedit-"));
globalThis.localStorage = { getItem: () => null, setItem: () => {} };
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(72)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

// BLE MIDI: a message -> writes of at most `max` bytes, as a central makes them
function bleWrites(msg, max) {
  const t = Date.now() & 0x1FFF, hdr = 0x80 | t >> 7, ts = 0x80 | (t & 0x7F), out = [];
  let p = [hdr];
  for (const b of msg) {
    if (p.length + (b & 0x80 ? 2 : 1) > max) { out.push(p); p = [hdr]; }
    if (b & 0x80) p.push(ts);
    p.push(b);
  }
  if (p.length > 1) out.push(p);
  return out;
}
// and a notification -> its bytes, timestamps out (after the header, a byte with bit 7 set is a timestamp unless the byte
// before was one); the SysEx kept across notifications and handed on whole
function bleRead(st, p, deliver) {
  if (!p.length || p.length > 20 || (p[0] & 0xC0) !== 0x80) st.bad++;
  let ts = false;
  for (let i = 1; i < p.length; i++) {
    const b = p[i];
    if ((b & 0x80) && !ts) { ts = true; continue; }
    ts = false;
    if (b === 0xF0) st.sx = [b];
    else if (st.sx) { st.sx.push(b); if (b === 0xF7) { deliver(Uint8Array.from(st.sx)); st.sx = null; } }
    else st.bad++;                                  // (the pedal sends nothing but the editor's SysEx over Bluetooth)
  }
}

function sim(args) {
  const child = spawn(SIM, args, { stdio: ["pipe", "pipe", "inherit"] });
  const ble = BLE ? { sizes: [20, 182, 3, 514, 7, 244], k: 0, sx: null, bad: 0, notes: 0, writes: 0, after: null, between: null,
    c: { sx: null, bad: 0, notes: 0, got: [] } } : null;   // (c: the second LE link's notifications, read apart)
  if (ble) ble.raw = (l) => child.stdin.write(`${l}\n`);   // (a line as it is: another link's writes)
  const usb = [];                                    // (BLE: what came back the USB way)
  const access = { inputs: new Map(), outputs: new Map() };
  const lines = [];
  let port = null, buf = "", readyFn;
  const ready = new Promise((r) => { readyFn = r; });
  child.stdout.on("data", (d) => {
    buf += d.toString();
    let i;
    while ((i = buf.indexOf("\n")) >= 0) {
      const ln = buf.slice(0, i); buf = buf.slice(i + 1);
      if (ln.startsWith("#port ")) {
        const name = ln.slice(6);
        const input = { name, state: "connected", onmidimessage: null, open: async () => {} };
        const output = { name, state: "connected", open: async () => {}, send: (b) => {
          if (!ble) { child.stdin.write(Buffer.from(b).toString("hex") + "\n"); return; }
          for (const w of bleWrites(b, ble.sizes[ble.k++ % ble.sizes.length])) {
            ble.writes++; child.stdin.write(`b${Buffer.from(w).toString("hex")}\n`);
            if (ble.between) child.stdin.write(`${ble.between}\n`);   // (a line after each write: another link's, in turns)
          }
          if (ble.after) { child.stdin.write(`${ble.after}\n`); ble.after = null; }   // (a line right after this request's writes)
        } };
        port = { input, output };
        access.inputs.set(name, input); access.outputs.set(name, output);
        readyFn();
      } else if (ln.startsWith("#")) lines.push(ln);
      else if (ble && ln.startsWith("b")) {
        ble.notes++;
        bleRead(ble, Buffer.from(ln.slice(1), "hex"), (data) => { if (port && port.input.onmidimessage) port.input.onmidimessage({ data }); });
      } else if (ble && ln.startsWith("c")) {                     // the second LE link's notifications
        ble.c.notes++;
        bleRead(ble.c, Buffer.from(ln.slice(1), "hex"), (data) => ble.c.got.push(data));
      } else if (ble && ln) usb.push(ln);
      else if (port && port.input.onmidimessage && ln) port.input.onmidimessage({ data: Uint8Array.from(Buffer.from(ln, "hex")) });
    }
  });
  const done = new Promise((r) => child.on("exit", r));
  return {
    access, ready, lines,
    pedal: (l) => child.stdin.write(`#pedal ${l}\n`),
    cc: (n, v) => child.stdin.write(`#cc ${n} ${v}\n`),       // (FX) a Control Change from a controller on the pedal
    dump: async () => { lines.length = 0; child.stdin.write("#dump\n"); for (let i = 0; i < 50 && !lines.length; i++) await sleep(10); return lines[0] || ""; },
    ble, usb,
    usbSend: (b) => child.stdin.write(Buffer.from(b).toString("hex") + "\n"),
    bt: async (l = "") => {                     // "#bt": [frames answered, notifications, replies lost, SysEx dropped]
      lines.length = 0; child.stdin.write(`#bt${l ? ` ${l}` : ""}\n`);
      if (l) return null;
      for (let i = 0; i < 50 && !lines.length; i++) await sleep(10);
      return (lines[0] || "").split(" ").slice(1).map(Number);
    },
    end: () => { child.stdin.end(); return done; },
  };
}

// over BLE MIDI: every frame was answered, nothing dropped either way, every notification well formed
async function bleCheck(s) {
  if (!BLE) return;
  const [frames, notes, lost, drop] = await s.bt();
  ok(frames > 0 && notes === s.ble.notes + s.ble.c.notes && !lost && !drop && !s.ble.bad && !s.ble.c.bad,
     `BLE: ${frames} frames in ${s.ble.writes} writes, ${notes} notifications back, none lost or malformed`);
}

// ---- 1. connect, catalogue, current sound ----
const flash1 = join(TMP, "flash1.bin");
let s = sim(["--dump", flash1]);
await s.ready;
let ed = new Editor(s.access);
const info = await ed.connect();
ok(info && info.proto === (FX ? FXP : 4) && info.version === (FX ? FXV : "v39") && info.identity === "PocketX_939", `INFO: ${info && `${info.version} ${info.identity}`}`);
ok(info && info.nblk === 12 && info.npar === 5 && info.nslot === 52 && info.nameMax === 13, "INFO: 12 blocks, 5 parameters, 52 slots, names of 13");
const t0 = Date.now();
const cat = await ed.catalog();
const ntypes = cat.blocks.reduce((n, b) => n + b.types.length, 0);
ok(cat.blocks.length === 12 && cat.blocks[5].label === "AMP" && cat.blocks[5].types.length === 9 && cat.blocks[5].types[8].name === "NAM", `catalogue: 12 blocks, ${ntypes} types (${Date.now() - t0} ms)`);
ok(cat.blocks[11].label === "SYN" && cat.blocks[11].color === "#ff1494", `catalogue: the SYN block and its tile colour (${cat.blocks[11].color})`);
// protocol 12 (ettorebox beta 60): INFO's 3 bytes after the name's length, the catalogue's fingerprint (firmware/px_editor.h
// ed_cat_sum, 21 bits), the Bluetooth image's only. The editor files the catalogue it keeps under it (docs/pxedit.js catalog): the
// same fingerprint is not read again, another one is (a build whose catalogue changed under the same version text), and the same
// pedal's older catalogues leave the browser's storage (a Storage stand-in here: its keys are its own properties), another pedal's stay
{
  const raw = await ed.request(C.INFO, [], 600);
  const head = 1 + (FX ? FXV : "v39").length + 1 + "PocketX_939".length + 1 + 4, f = raw.slice(head);
  const fp = f.length === 3 ? (f[0] | f[1] << 7 | f[2] << 14).toString(36) : undefined;
  ok(FX ? raw.length === head + 3 && typeof info.cat === "string" && info.cat === fp && parseInt(info.cat, 36) < 1 << 21 : raw.length === head && info.cat === undefined,
     FX ? `INFO (protocol 12): the catalogue's fingerprint after the name's length (${info.cat})` : "INFO: no catalogue fingerprint (the release's protocol 4)");
  const ls = new Map(), stub = globalThis.localStorage;
  globalThis.localStorage = new Proxy({}, {
    get: (_, k) => (k === "getItem" ? (x) => (ls.has(x) ? ls.get(x) : null) : k === "setItem" ? (x, v) => { ls.set(x, String(v)); }
      : k === "removeItem" ? (x) => { ls.delete(x); } : ls.get(k)),
    ownKeys: () => [...ls.keys()],
    getOwnPropertyDescriptor: (_, k) => (ls.has(k) ? { value: ls.get(k), enumerable: true, configurable: true, writable: true } : undefined),
  });
  const base = `openpocket-cat-${info.identity}-${info.version}`, key0 = info.cat ? `${base}-${info.cat}` : base;
  for (const k of [base, `${base}-0`, `${key0}-part`, "openpocket-cat-BlackBox_942-v42", "openpocket-other"]) ls.set(k, "{}");
  let reads = 0;
  ed.request = (cmd, ...a) => { if (cmd === C.CAT_BLOCK || cmd === C.CAT_TYPE) reads++; return Editor.prototype.request.call(ed, cmd, ...a); };
  await ed.catalog();
  const same = reads;
  const other = ((parseInt(info.cat || "0", 36) ^ 0x2A5) & 0x1FFFFF).toString(36), key1 = `${base}-${other}`;
  ed.info = { ...info, cat: other };
  reads = 0;
  const c1 = await ed.catalog();
  const again = reads, names = (c) => c.blocks.map((b) => b.types.map((t) => t && t.name).join()).join("|");
  ed.info = { ...info };
  reads = 0;
  await ed.catalog();
  delete ed.request;
  globalThis.localStorage = stub;
  ok(same === 0 && again === 12 + ntypes && reads === 0 && names(c1) === names(cat) && ls.has(key1) &&
     [...ls.keys()].sort().join() === [key1, "openpocket-cat-BlackBox_942-v42", "openpocket-other"].sort().join(),
     `catalogue (protocol 12): kept under the fingerprint: the same not read again, another read again whole (${again} requests), the pedal's older ones dropped`);
}
if (FX) {   // (ettorebox beta 55: the WAH's fifth setting, AUTO OFF, its texts from the pedal: OFF, then tenths of a second)
  const wah = cat.blocks[3].types.find((t) => t.name === "WAH"), ao = wah && wah.params[4];
  ok(wah && wah.params.length === 5 && ao.name === "AUTO OFF" && ao.texts && ao.texts[0] === "OFF" && ao.texts[10] === "1.0 S" && ao.texts[100] === "10 S",
     `catalogue: the WAH's AUTO OFF (${ao && ao.texts ? `${ao.texts[0]}, ${ao.texts[10]}, ${ao.texts[100]}` : "missing"})`);
}
const withTexts = cat.blocks.flatMap((b) => b.types.flatMap((t) => t.params.filter((p) => p.texts))).length;
ok(withTexts > 0 && cat.blocks[9].types[0].params.some((p) => p.texts && p.texts.some((x) => /ms|\d/.test(x))), `catalogue: value texts for ${withTexts} parameters (delay time...)`);
let st = await ed.state();
ok(st.slot === 0 && !st.dirty && st.preset.name.length > 0, `STATE: slot 1 "${st.preset.name}", not changed`);

// ---- 2. live editing ----
const amp = 5;
const v1 = await ed.setParam(amp, 0, 77);
st = await ed.state();
ok(v1 === 77 && st.preset.p[amp][0] === 77 && st.dirty, "SET: AMP's 1st knob = 77, the sound is now changed (*)");
ok(await ed.setParam(amp, 1, 120) === 100, "SET: a value above 100 is clamped to 100");
ok(await ed.setType(amp, 99) === 8, "SET: a type out of range is clamped to the last one (NAM)");
await ed.setOn(9, 1);
ok((await ed.state()).preset.on[9] === 1, "SET: the delay switched on");
ok(await ed.name("my toneé longer than thirteen") === "my tone? long", "NAME: 13 characters at most, other characters become ?");
const ord = [...st.preset.order]; [ord[0], ord[11]] = [ord[11], ord[0]];
ok(await ed.order(ord) === 0 && (await ed.state()).preset.order.join() === ord.join(), "ORDER: the block order changed");
ok(await ed.order([0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10]) === 1, "ORDER: not a permutation -> refused");
const bad = clonePreset(st.preset); bad.p[0][0] = 100; bad.on[3] = 1; bad.type[4] = 60;
ok(await ed.put(bad) === 1, "PUT: a type that does not exist -> refused");
await ed.focus(9);
ok((await ed.state()).focus === 9, "FOCUS: the pedal shows the delay page");

// ---- 3. pushes: a change on the pedal reaches the editor, the editor's own does not come back ----
const pushes = [];
ed.onState = (x) => pushes.push(x);
await ed.watch(true);
s.pedal(`set ${amp} 2 33`);
for (let i = 0; i < 40 && !pushes.length; i++) await sleep(10);
ok(pushes.length === 1 && pushes[0].preset.p[amp][2] === 33, "WATCH: a knob turned on the pedal is pushed to the editor");
pushes.length = 0;
await ed.setParam(amp, 3, 12);
await sleep(150);
ok(pushes.length === 0, "WATCH: the editor's own change is not echoed back");
s.pedal("preset 7");
for (let i = 0; i < 40 && !pushes.length; i++) await sleep(10);
ok(pushes.length >= 1 && pushes.at(-1).slot === 7, "WATCH: a footswitch (slot 8) is pushed");
if (BLE) {                                     // the LE link goes: the pushes stop; a new one, and the editor goes on
  await s.bt("drop");
  pushes.length = 0;
  s.pedal(`set ${amp} 2 44`);
  await sleep(150);
  const quiet = pushes.length === 0;
  await s.bt("link");
  await ed.watch(true);
  s.pedal(`set ${amp} 2 45`);
  for (let i = 0; i < 40 && !pushes.length; i++) await sleep(10);
  ok(quiet && pushes.length >= 1 && pushes.at(-1).preset.p[amp][2] === 45, "BLE: the link gone, nothing is pushed; a new link, and WATCH again");
  s.usb.length = 0;                            // USB and Bluetooth at once: each frame is answered the way it came
  s.usbSend([0xF0, 0x7D, 0x4F, 0x50, 1, 0xF7]);
  const st2 = await ed.state();
  for (let i = 0; i < 40 && !s.usb.length; i++) await sleep(10);
  const u = s.usb.length ? Buffer.from(s.usb[0], "hex") : null;
  ok(u && u[4] === 1 && s.usb.length === 1 && st2.slot === 7, "BLE: a USB INFO meanwhile is answered over USB, the editor's STATE over Bluetooth");
  // a push and a reply cross: a knob turned on the pedal right after a request (its line comes after the request's writes)
  // while the long reply goes out; then a request right after a knob, while the push goes out. Each waits for the other's
  // notifications (two a pass), nothing is lost. (60 ms first: the pedal pushes at most every 40 ms)
  pushes.length = 0;
  await sleep(60);
  s.ble.k = 0; s.ble.after = `#pedal set ${amp} 2 46`;          // (k 0: each request in one write of 20 bytes)
  const l1 = await ed.list();
  for (let i = 0; i < 40 && !pushes.length; i++) await sleep(10);
  await sleep(60);
  s.ble.k = 0;
  s.pedal(`set ${amp} 2 47`);
  const pg = await ed.ping();
  for (let i = 0; i < 40 && !pushes.some((x) => x.preset.p[amp][2] === 47); i++) await sleep(10);
  const [, , lost] = await s.bt();
  ok(l1.length === 52 && pg && pushes.some((x) => x.preset.p[amp][2] === 46) && pushes.some((x) => x.preset.p[amp][2] === 47) && lost === 0,
     "BLE: a push and a reply cross: each waits for the other, nothing lost");
  // two LE links (test build 27): the Chocolate on link 1 presses between every write of the editor's requests on link 0
  // (a Control Change, then a Program Change); the editor's frames still come whole, and nothing goes to link 1
  s.ble.between = "c808eb0187f";
  const n0 = s.ble.c.notes, two = await ed.state(), l2 = await ed.list();
  s.ble.between = "c808ec003";
  const nm2 = await ed.namList();
  s.ble.between = null;
  ok(two.slot === 7 && l2.length === 52 && nm2.models.length === 28 && s.ble.c.notes === n0,
     "BLE, two links: the Chocolate's writes between the editor's on the other link spoil nothing, nothing goes to it");
  // a second editor on link 1: INFO from there is answered there only, while the editor on link 0 goes on
  s.ble.c.got.length = 0;
  for (const w of bleWrites([0xF0, 0x7D, 0x4F, 0x50, 1, 0xF7], 7)) s.ble.raw(`c${Buffer.from(w).toString("hex")}`);
  const st3 = await ed.state();
  for (let i = 0; i < 40 && !s.ble.c.got.length; i++) await sleep(10);
  const ci = s.ble.c.got[0];
  ok(ci && ci[4] === 1 && s.ble.c.got.length === 1 && st3.slot === 7, "BLE, two links: INFO asked on link 1 is answered on link 1; link 0's STATE on link 0");
  // link 1 goes: the editor on link 0, the last to ask, is still pushed, without asking again
  await ed.state();
  await s.bt("drop 1");
  pushes.length = 0;
  await sleep(60);
  s.pedal(`set ${amp} 2 48`);
  for (let i = 0; i < 40 && !pushes.length; i++) await sleep(10);
  ok(pushes.length >= 1 && pushes.at(-1).preset.p[amp][2] === 48, "BLE, two links: link 1 gone, the editor on link 0 is still pushed");
  await s.bt("link 1");
}

// ---- 4. saving, slots ----
await ed.select(2);
await ed.setParam(amp, 0, 11);
await ed.name("SAVED THREE");
ok(await ed.save(4) === 0, "SAVE: the current sound into slot 5");
st = await ed.state();
let list = await ed.list();
ok(st.slot === 4 && !st.dirty && list[4].saved && list[4].name === "SAVED THREE", "SAVE: slot 5 is current, saved, named");
ok(list.length === 52 && list.filter((x) => x.saved).length === 1, "LIST: 52 slots, 1 saved");
const g = await ed.slotGet(10);
ok(!g.saved && g.preset.name === list[10].name, `SLOT_GET: slot 11, factory "${g.preset.name}"`);
const a = clonePreset(g.preset); a.name = "STAGED A";
const b = clonePreset(g.preset); b.name = "STAGED B"; b.p[amp][0] = 99;
ok(await ed.slotPut(20, a, false) === 0 && await ed.slotPut(21, b, false) === 0, "SLOT_PUT: two slots staged in memory");
ok(await ed.commit() === 0, "COMMIT: one flash write");
ok(await ed.slotPut(4, null, true) === 0 && !(await ed.list())[4].saved, "SLOT_PUT: slot 5 back to its factory preset, written at once");
const dumpLine = await s.dump();
ok(dumpLine.split("|")[2] === "1", "the flash was written only inside the preset store");

// ---- 5. files ----
const q = (await ed.slotGet(21)).preset;
const file = JSON.stringify(filePresets([presetToJSON(q, cat, 21)]));
const back = parsePresetFile(file);
const r = presetFromJSON(back[0], cat, (await ed.slotGet(0)).preset);
ok(r.warn.length === 0 && JSON.stringify(r.preset) === JSON.stringify(q), "file: a preset survives export -> import exactly");
const odd = presetFromJSON({ name: "X", blocks: [{ block: "AMP", on: true, type: "NO SUCH AMP", params: [1, 2, 3] }, { block: "FOO" }] }, cat, q);
ok(odd.warn.length === 2 && odd.preset.p[amp][0] === 1, "file: unknown type and block are reported, the rest comes through");
const v33 = presetFromJSON({ name: "OLD", blocks: [{ block: "AMP", on: true, type: "RECTIFIED" }, { block: "DRV", on: true, type: "MUFF PI" }, { block: "CAB", on: true, type: "4x12 H30" }] }, cat, q);
const tn = (b, t) => cat.blocks[b].types[t].name;
ok(v33.warn.length === 3 && tn(amp, v33.preset.type[amp]) === (NOFIT ? "NAM" : "5150") && tn(4, v33.preset.type[4]) === "M77 OD" &&
   (FX ? cat.blocks[6].label === "USB" : tn(6, v33.preset.type[6]) === "4x12 V30"),
   NOFIT ? "file: a v33 preset file -> a NAM amp (beta 57: no fitted one), the nearest v34 drive, the cab reported"
   : FX ? "file: a v33 preset file -> the nearest v34 amp and drive, the cab reported (beta 56: its place is the USB block)"
      : "file: a v33 preset file -> the nearest v34 amp / drive / cab, each one reported");
if (NOFIT) {   // (beta 57: a file's fitted amp -> NAM on the first user profile, GAIN BASS MID TREBLE kept, as px_amp_fix)
  const nl0 = await ed.namList(), nref = slotRef(cat, "nam", nl0.nfact, nl0.nuser);
  const fit = presetFromJSON({ name: "FIT", blocks: [{ block: "AMP", on: true, type: "SHIRLEY", params: [70, 40, 60, 55, 30] }] }, cat, q, nref);
  ok(fit.warn.length === 1 && tn(amp, fit.preset.type[amp]) === "NAM" && presetSlot(fit.preset, nref) === 0 &&
     JSON.stringify(fit.preset.p[amp].slice(1)) === "[70,40,60,55]", "file: a fitted amp -> NAM on the first profile, the same GAIN, BASS, MID, TREBLE");
  ok(cat.blocks[amp].types.filter((x) => x.name).map((x) => x.name).join() === "NAM", "catalogue: the AMP's only model named is NAM");
  ok(await ed.put(fit.preset) === 0 && tn(amp, (await ed.state()).preset.type[amp]) === "NAM", "the pedal takes it, NAM");
  const hid = clonePreset(q); hid.type[amp] = 5; hid.p[amp] = [70, 40, 60, 55, 30];
  const hs = await ed.put(hid) === 0 ? (await ed.state()).preset : null;
  ok(hs && tn(amp, hs.type[amp]) === "NAM" && JSON.stringify(hs.p[amp].slice(1)) === "[70,40,60,55]",
     "PUT with a fitted amp (an older editor): the pedal plays NAM, the same GAIN, BASS, MID, TREBLE");
  const far = clonePreset(q); far.type[amp] = 60;
  ok(await ed.put(far) === 1, "PUT: an AMP type that does not exist is still refused");
}
const dl = cat.blocks.findIndex((b) => b.label === "DLY");
const oldDly = presetFromJSON({ name: "ECHO", blocks: [{ block: "DLY", on: true, type: "TAPE EP-3", params: [50, 30, 20, 50, 50] }] }, cat, q);
const newDly = presetFromJSON(presetToJSON(oldDly.preset, cat), cat, q);
ok(oldDly.preset.p[dl][0] === 40 && oldDly.warn.length === 1 && newDly.preset.p[dl][0] === 40 && newDly.warn.length === 0,
   "file: a delay TIME from before v35 keeps its time (50 -> 40 = 510 ms); a v35 file is taken as is");
// ---- v42: USB AUDIO (protocol 4): off until asked for; kept in the store ----
{
  const u0 = await ed.usbAudio();
  const u1 = await ed.usbAudio(true);
  ok(ed.hasUsbAudio && !u0.on && u0.rc === 0 && u1.on && u1.rc === 0, "USB audio: off by default; switched on");
}
// ---- test build 39 (protocol 5, the Bluetooth audio image): controls learned on the pedal, MIDI_IN, SWITCH ----
if (FX) {
  const eq = cat.blocks.findIndex((b) => b.label === "EQ"), dly = cat.blocks.findIndex((b) => b.label === "DLY");
  let m = await ed.pedalMap();
  ok(ed.hasPedalLearn && m.rc === 0 && !m.each && m.inputDb === 0 && !m.tails && m.btPower === 0 && m.entries.length === PEDAL_MAP_N && m.entries.every((e) => !e),
     "MAP: nothing learned, SWITCH MOMENT, INPUT 0 dB, TAILS off, BT POWER HIGH, 8 places");
  const got = [];
  ed.onMidiIn = (x) => got.push(x);
  ok(await ed.watch(true) === 3, "WATCH 3: the pedal also pushes what a controller sends it");
  s.cc(80, 127); await sleep(150); s.cc(80, 0); await sleep(150);
  ok(got.length === 2 && got[0].type === "cc" && got[0].n1 === 80 && got[0].n2 === 127 && got[1].n2 === 0,
     `MIDI_IN: a controller's CC 80 = 127, then 0, pushed (${got.map((x) => `${x.n1}=${x.n2}`).join(" ")})`);
  // ettorebox beta 56: nothing is learned any more (each scene's switches instead): entries sent are not kept, none come back
  m = await ed.setPedalMap(false, pedalLearn(m.entries, 80, { kind: "on", b: eq }, switchMode([127, 0])));
  ok(m.rc === 0 && m.entries.every((e) => !e), "MAP (beta 56): entries sent are not kept, nothing is learned");
  const was = (await ed.state()).preset.on[eq];
  s.cc(80, 127); await sleep(100); s.cc(80, 0); await sleep(100);
  ok((await ed.state()).preset.on[eq] === was, "MAP (beta 56): a controller's CC 80 does nothing (not one of the pedal's numbers)");
  m = await ed.setPedalMap(true, m.entries, 4, true, 2, 1);
  ok(m.rc === 0 && m.each && m.inputDb === 4 && m.tails && m.btPower === 2 && m.outMode === 1, "MAP: SWITCH LATCH, INPUT +4 dB, TAILS on, BT POWER LOW, OUTPUT STEREO");
  // test build 43: USB audio's routing, the byte after the entries
  ok(m.usb && m.usb.send === 0 && m.usb.ret === 0 && !m.usb.cut, "MAP: USB audio's routing read, the default (USB SEND OUTPUT, USB RETURN OUTPUT, GUITAR MIX)");
  m = await ed.setPedalMap(true, m.entries, 4, true, 2, 1, { send: 2, ret: 2 + dly, cut: true });
  ok(m.rc === 0 && m.usb.send === 2 && m.usb.ret === 2 + dly && m.usb.cut && m.outMode === 1 && m.entries.every((e) => !e),
     "MAP: USB SEND DI + OUT, USB RETURN before DELAY, GUITAR CUT (the rest kept)");
  m = await ed.setPedalMap(true, m.entries, 4, true, 2, 1);
  ok(m.rc === 0 && m.usb.send === 2 && m.usb.ret === 2 + dly && m.usb.cut, "MAP: an editor that sends no routing leaves it as it is");
  {
    const raw = [1, 1, 14, 1 | 2 << 1 | 1 << 3, ...m.entries.flatMap((e) => (e ? [1, e.src, e.dst, e.mode] : [0, 0, 0, 0]))];
    const r1 = ed._map(await ed.request(30, [...raw, 3], 4000)), r2 = ed._map(await ed.request(30, [...raw, 15 << 3], 4000));
    ok(r1.rc === 1 && r2.rc === 1 && r2.usb.ret === 2 + dly && r2.usb.send === 2, "MAP: a routing no build writes (SEND 3, RETURN 15) is refused, the one set kept");
  }
  ed.onMidiIn = null;
}
await bleCheck(s);
await s.end();

// ---- 6. after a power cycle: the store is read back from the flash ----
s = sim([flash1]);
await s.ready;
ed = new Editor(s.access);
{
  const info6 = await ed.connect();
  ok(info6 && info6.cat === info.cat, `power cycle: INFO's catalogue fingerprint the same build's (${info6 && info6.cat})`);
}
list = await ed.list();
{
  let u = await ed.usbAudio();
  ok(u.on && u.rc === 0, "USB audio: still on after a power cycle");
  ok(!u.recording && !u.playing && Object.keys(u.counts).length === 20, "USB audio: the streams' state and 20 counts");
  u = await ed.usbAudio(false);
  ok(!u.on && u.rc === 0 && !(await ed.usbAudio()).on, "USB audio: switched off again");
}
if (FX) {
  const m = await ed.pedalMap();
  ok(m.rc === 0 && m.each && m.inputDb === 4 && m.tails && m.btPower === 2 && m.outMode === 1 && m.entries.every((e) => !e),
     "power cycle: LATCH, INPUT, TAILS, BT POWER and OUTPUT are still there (beta 56: nothing learned)");
  ok(m.usb && m.usb.send === 2 && m.usb.cut && m.usb.ret === 2 + cat.blocks.findIndex((b) => b.label === "DLY"),
     "power cycle: USB SEND, USB RETURN and GUITAR are still there (test build 43)");
}

// ---- 7. v37: NAM models (an A2 file -> a user slot -> the AMP block's NAM type) ----
{
  let seed = 7;
  const rnd = () => { seed = (seed * 1103515245 + 12345) >>> 0; return seed / 4294967296 - 0.5; };
  const w = Array.from({ length: NW }, () => rnd() * 0.6);
  w[NW - 1] = 0.02;                                                    // head_scale
  const layer = { input_size: 1, condition_size: 1, head: { out_channels: 1, kernel_size: 16, bias: true }, channels: 3,
    kernel_sizes: KERNELS, dilations: DILATIONS, activation: KERNELS.map(() => ({ type: "LeakyReLU", negative_slope: 0.01 })),
    bottleneck: 3, head1x1: { active: false }, layer1x1: { active: true }, gating_mode: KERNELS.map(() => "none") };
  const a2 = { version: "0.7.0", architecture: "WaveNet", config: { layers: [layer], head: null, head_scale: 0.02 }, weights: w, sample_rate: 48000 };
  const file = JSON.stringify({ architecture: "SlimmableContainer", config: { submodels: [{ max_value: 0.5, model: a2 }] } });
  let m = null, why = "";
  try { m = parseNam(file, "My Test Amp.nam"); } catch (e) { why = e.message; }
  ok(m && m.name === "MY TEST AMP" && m.weights.length === NW && /semitones/.test(m.note), `NAM: an A2 file's A2-Lite part is read (${m ? m.name : why})`);
  let a1why = "";
  try { parseNam(JSON.stringify({ architecture: "WaveNet", config: { layers: [{ channels: 16 }] }, weights: [1] }), "a1.nam"); } catch (e) { a1why = e.message; }
  ok(/not an A2 model/.test(a1why), "NAM: an A1 capture is refused, with the reason");
  const di = readDi(readFileSync(join(ROOT, "docs", "nam_di.wav")).buffer);
  const lv = levelTrim(m.weights, di);
  ok(Number.isFinite(lv) && Math.abs(lv) <= 24, `NAM: level measured on the DI clip (${lv.toFixed(2)} dB)`);
  let nl = await ed.namList();
  ok(nl.nfact === 12 && nl.nuser === 16 && nl.models.filter((x) => !x.user && x.used).length === 12 && nl.models.every((x) => !x.user || !x.used),
     "NAM_LIST: 12 factory models, 16 empty user slots");
  const rc = await ed.namUpload(4, packModel(m.name, m.weights, lv));
  nl = await ed.namList();
  ok(rc === 0 && nl.models[12 + 4].used && nl.models[12 + 4].name === "MY TEST AMP", "NAM: the model is written into user slot 5");
  await ed.catalog();
  const nt = cat.blocks[amp].types.findIndex((t) => t.name === "NAM");
  await ed.namTexts();
  const texts = ed.cat.blocks[amp].types[nt].params[0].texts;
  const kv = texts.indexOf("MY TEST ");
  ok(nt === 8 && kv >= 0, `NAM: the AMP block's NAM type offers it as a MODEL (knob ${kv})`);
  await ed.setType(amp, nt);
  ok(await ed.setParam(amp, 0, kv) === kv && (await ed.state()).preset.type[amp] === nt, "NAM: a sound uses it");
  const bad = packModel(m.name, m.weights, lv); bad[64 + 100] ^= 0x55;           // a weight changed: the CRC no longer matches
  ok(await ed.namUpload(5, bad) === 1 && !(await ed.namList()).models[12 + 5].used, "NAM: a damaged model is refused, the slot stays empty");
  if (FX) {                                       // test build 40 (protocol 5): NAM_RENAME, on the pedal itself
    ok(ed.hasNamRename && await ed.namRename(4, "VOX AC30 VX") === 0 && (await ed.namList()).models[12 + 4].name === "VOX AC30 VX",
       "NAM_RENAME: user slot 5 renamed on the pedal (no re-upload)");
    const st4 = await ed.state();
    ok(st4.preset.type[amp] === nt && st4.preset.p[amp][0] === kv, "NAM_RENAME: the sound using it is unchanged");
    ok(await ed.namRename(6, "NOTHING") === 1, "NAM_RENAME: an empty slot is refused");
    ok(await ed.namRename(4, "") === 1 && (await ed.namList()).models[12 + 4].name === "VOX AC30 VX", "NAM_RENAME: an empty name is refused, the name kept");
  }
  ok(await ed.namErase(4) === 0 && !(await ed.namList()).models[12 + 4].used, "NAM: the slot is cleared again");
}
// ---- 8. v38: cabinet IRs (a WAV file -> an IR slot -> the CAB block's USER IR type) ----
if (FX) {   // ettorebox beta 56: no IR in the Bluetooth image: none listed; the CAB's place is the USB block
  const il = await ed.irList();
  ok(il.length === 0, "IR_LIST (beta 56): no IR slots in this image");
  const ub = cat.blocks.findIndex((b) => b.label === "USB");
  ok(ub === 6 && cat.blocks[ub].types.map((t) => t.name).join() === "USB LOOP,USB SEND,USB RETURN" &&
     cat.blocks[ub].types[0].params.map((p) => p.name).join() === "SEND,RETURN,MIX" && cat.blocks[ub].types[1].params.map((p) => p.name).join() === "LEVEL",
     "catalogue (beta 56): block 6 is USB, LOOP (SEND, RETURN, MIX), SEND and RETURN (LEVEL)");
} else {
  const wav = (sr, bits, ch, frames) => {        // a WAV file of `frames` (arrays of channel samples, -1..1)
    const bps = bits >> 3, n = frames.length, b = new ArrayBuffer(44 + n * ch * bps), v = new DataView(b);
    const str = (o, t) => { for (let i = 0; i < 4; i++) v.setUint8(o + i, t.charCodeAt(i)); };
    str(0, "RIFF"); v.setUint32(4, 36 + n * ch * bps, true); str(8, "WAVE"); str(12, "fmt "); v.setUint32(16, 16, true);
    v.setUint16(20, bits === 32 ? 3 : 1, true); v.setUint16(22, ch, true); v.setUint32(24, sr, true);
    v.setUint32(28, sr * ch * bps, true); v.setUint16(32, ch * bps, true); v.setUint16(34, bits, true);
    str(36, "data"); v.setUint32(40, n * ch * bps, true);
    frames.forEach((f, i) => f.forEach((x, c) => {
      const o = 44 + (i * ch + c) * bps;
      if (bits === 16) v.setInt16(o, Math.round(x * 32767), true);
      else if (bits === 24) { const k = Math.round(x * 8388607); v.setUint8(o, k & 255); v.setUint8(o + 1, k >> 8 & 255); v.setInt8(o + 2, k >> 16); }
      else v.setFloat32(o, x, true);
    }));
    return b;
  };
  let seed = 11;
  const rnd = () => { seed = (seed * 1103515245 + 12345) >>> 0; return seed / 4294967296 - 0.5; };
  const resp = (sr, ms) => Array.from({ length: Math.round(sr * ms / 1000) }, (_, i) => [i < 20 ? 0 : rnd() * Math.exp(-(i - 20) / (sr * 0.004)), 0]);
  const w48 = parseWav(wav(48000, 24, 2, resp(48000, 200)));
  ok(w48.sampleRate === 48000 && w48.channels === 2 && w48.bits === 24 && w48.x.length === 9600, "IR: a 24-bit stereo WAV at 48 kHz is read");
  const ir = prepareIr(w48);
  ok(ir.h.length === IR_LEN && Math.abs(ir.h[0]) > 0 && /48 kHz/.test(ir.note) && /23 ms/.test(ir.note) && Math.abs(ir.h[IR_LEN - 1]) < 1e-3,
     `IR: from its onset, at 44.1 kHz, 1024 samples, faded (${ir.note})`);
  const sine = Array.from({ length: 4800 }, (_, i) => Math.sin(2 * Math.PI * 1000 * i / 48000));
  const rs = resample(sine, 48000, 1000), errs = rs.slice(100, 900).map((v, i) => v - Math.sin(2 * Math.PI * 1000 * (i + 100) / 44100));
  ok(Math.max(...errs.map(Math.abs)) < 1e-3, "IR: the resampling keeps a 1 kHz tone (error below -60 dB)");
  let bad = ""; try { parseWav(new ArrayBuffer(40)); } catch (e) { bad = e.message; }
  ok(/not a WAV/.test(bad), "IR: a file that is not a WAV is refused, with the reason");
  const f32 = prepareIr(parseWav(wav(44100, 32, 1, resp(44100, 10).map((f) => [f[0]]))));
  ok(f32.note === "" && f32.h[1000] === 0, "IR: a short float WAV at 44.1 kHz is kept as it is (zeros after its end)");
  let il = await ed.irList();
  ok(il.length === 8 && il.every((x) => !x.used), "IR_LIST: 8 empty slots");
  const name = irName("Mesa_4x12 V30.wav");
  const rc = await ed.irUpload(2, packIr(name, ir.h));
  il = await ed.irList();
  ok(rc === 0 && name === "MESA 4X12 V" && il[2].used && il[2].name === name, `IR: written into slot 3 (${il[2].name})`);
  await ed.catalog();
  const cabB = cat.blocks.findIndex((b) => b.label === "CAB"), it = cat.blocks[cabB].types.findIndex((t) => t.name === "USER IR");
  await ed.irTexts();
  const texts = ed.cat.blocks[cabB].types[it].params[0].texts, kv = texts.indexOf("MESA 4X1");
  ok(it === 7 && kv >= 0 && ed.cat.blocks[cabB].types[it].params.map((p) => p.name).join() === "IR,LOW CUT,HIGH CUT",
     `IR: the CAB block's USER IR type offers it (knob ${kv})`);
  await ed.setType(cabB, it);
  ok(await ed.setParam(cabB, 0, kv) === kv && (await ed.state()).preset.type[cabB] === it, "IR: a sound uses it");
  const dmg = packIr(name, ir.h); dmg[64 + 300] ^= 0x21;
  ok(await ed.irUpload(3, dmg) === 1 && !(await ed.irList())[3].used, "IR: a damaged IR is refused, the slot stays empty");
  ok(await ed.irErase(2) === 0 && !(await ed.irList())[2].used, "IR: the slot is cleared again");
}
ok(list[20].name === "STAGED A" && list[21].name === "STAGED B" && list[20].saved && !list[4].saved, "power cycle: the saved slots are still there");
st = await ed.state();
ok(st.slot === 4, "power cycle: the pedal starts on the last slot SAVEd (imports do not move it)");
await bleCheck(s);
await s.end();

// ---- 8. protocol 6 (the Bluetooth audio image's editor for test builds 46 to 49): MAP's settings bytes, a preset's own
// controls learned on the pedal (PL), scenes (SCENE); then a power cycle. A store of its own (section 6's stays as it is) ----
if (FX) {
  const flash2 = join(TMP, "flash2.bin");
  s = sim(["--dump", flash2]);
  await s.ready;
  ed = new Editor(s.access);
  const inf = await ed.connect();
  const eq = cat.blocks.findIndex((b) => b.label === "EQ"), dly = cat.blocks.findIndex((b) => b.label === "DLY");
  ok(inf.proto === FXP && ed.hasLong && ed.hasBase && !ed.hasPresetLearn && ed.hasScenes && ed.hasScenes10 && ed.hasInputPerPreset && ed.sceneNameMax === 8,
     "protocol 13 (beta 62; 12, beta 60; 11, beta 59; 10, beta 56): the base, the long presses, scenes with their sounds and switches, names of 8 letters, MAP's settings bytes, the preset's input; nothing learned (6 to 9: a preset's own controls)");
  // MAP: GUITAR TONE and PICKUP, PLAY VIEW, SCENE+SWITCH, SCENE FOOTSW
  let m = await ed.pedalMap();
  ok(m.rc === 0 && m.more && m.more.tone === 0 && m.more.pickup === 0 && m.more.view === 0 && !m.more.sceneWins && !m.more.feetPresets,
     "MAP: GUITAR TONE NATURAL, PICKUP SINGLE, PLAY VIEW CHAIN, SWITCH WINS, the footswitches on the scenes (the defaults)");
  m = await ed.setPedalMap(m.each, m.entries, m.inputDb, m.tails, m.btPower, m.outMode, { send: 1, ret: 0, cut: false },
    { tone: 8, pickup: 1, view: 2, sceneWins: true, feetPresets: true });
  ok(m.rc === 0 && m.more.tone === 8 && m.more.pickup === 1 && m.more.view === 2 && m.more.sceneWins && m.more.feetPresets && m.usb.send === 1,
     "MAP: GUITAR TONE BRIGHT, PICKUP HUMBUCK, PLAY VIEW SCENES, SCENE WINS, the footswitches on the presets (and the routing)");
  m = await ed.setPedalMap(m.each, m.entries, m.inputDb, m.tails, m.btPower, m.outMode, m.usb);
  ok(m.rc === 0 && m.more.tone === 8 && m.more.pickup === 1 && m.more.view === 2 && m.more.feetPresets, "MAP: an editor that sends no settings bytes leaves them as they are");
  {
    const raw = [1, m.each ? 1 : 0, m.inputDb + 10, (m.tails ? 1 : 0) | m.btPower << 1 | m.outMode << 3,
      ...m.entries.flatMap((e) => (e ? [1, e.src, e.dst, e.mode] : [0, 0, 0, 0])), m.usb.send | (m.usb.cut ? 4 : 0) | m.usb.ret << 3];
    const r1 = ed._map(await ed.request(30, [...raw, 9, 2], 4000)), r2 = ed._map(await ed.request(30, [...raw, 3 << 4, 2], 4000));
    const r3 = ed._map(await ed.request(30, [...raw, 8, 3], 4000)), r4 = ed._map(await ed.request(30, [...raw, 8, 32], 4000));   // (51: bit 4 is VOL PEDAL; bit 5 none)
    ok(r1.rc === 1 && r2.rc === 1 && r3.rc === 1 && r4.rc === 1 && r4.more.tone === 8 && r4.more.view === 2,
       "MAP: a GUITAR TONE, PICKUP or PLAY VIEW no build writes is refused, the ones set kept");
  }
  // test build 51 (protocol 7): VOL PEDAL, bit 4 of the last settings byte (the editor's "Volume pedal" row)
  ok(ed.hasTwoJobs && m.more.volAt === 0, "MAP: VOL PEDAL AT INPUT, the default (protocol 7)");
  m = await ed.setPedalMap(m.each, m.entries, m.inputDb, m.tails, m.btPower, m.outMode, m.usb, { ...m.more, volAt: 1 });
  ok(m.rc === 0 && m.more.volAt === 1 && m.more.tone === 8 && m.more.view === 2 && m.more.sceneWins && m.more.feetPresets,
     "MAP: VOL PEDAL BEFORE DLY, the other settings kept");
  m = await ed.setPedalMap(m.each, m.entries, m.inputDb, m.tails, m.btPower, m.outMode, m.usb, { ...m.more, view: 1 });
  ok(m.rc === 0 && m.more.volAt === 1 && m.more.view === 1, "MAP: another setting changed, VOL PEDAL kept");
  m = await ed.setPedalMap(m.each, m.entries, m.inputDb, m.tails, m.btPower, m.outMode, m.usb, { ...m.more, view: 2 });
  // ettorebox beta 53 (protocol 8): SETTINGS' EQ, five bytes after the settings bytes (the editor's two EQ rows)
  ok(m.eq && m.eq.bass === 0 && m.eq.mid === 0 && m.eq.freq === 7 && m.eq.width === 2 && m.eq.treble === 0,
     "MAP: the EQ flat, the mid at 800 Hz, MEDIUM (the defaults)");
  m = await ed.setPedalMap(m.each, m.entries, m.inputDb, m.tails, m.btPower, m.outMode, m.usb, m.more, { bass: 3, mid: -4, freq: 11, width: 3, treble: -12 });
  ok(m.rc === 0 && m.eq.bass === 3 && m.eq.mid === -4 && m.eq.freq === 11 && m.eq.width === 3 && m.eq.treble === -12 &&
     m.more.view === 2 && m.more.volAt === 1, "MAP: the EQ set (BASS +3, MID -4 at 2000 Hz NARROW, TREBLE -12), the other settings kept");
  m = await ed.setPedalMap(m.each, m.entries, m.inputDb, m.tails, m.btPower, m.outMode, m.usb, { ...m.more, view: 1 });
  ok(m.rc === 0 && m.eq.bass === 3 && m.eq.freq === 11 && m.eq.treble === -12 && m.more.view === 1, "MAP: an editor that sends no EQ leaves it as it is");
  {
    const raw = [1, m.each ? 1 : 0, m.inputDb + 10, (m.tails ? 1 : 0) | m.btPower << 1 | m.outMode << 3,
      ...m.entries.flatMap((e) => (e ? [1, e.src, e.dst, e.mode] : [0, 0, 0, 0])), m.usb.send | (m.usb.cut ? 4 : 0) | m.usb.ret << 3,
      m.more.tone | m.more.pickup << 4, m.more.view | (m.more.sceneWins ? 4 : 0) | (m.more.feetPresets ? 8 : 0) | m.more.volAt << 4];
    const r1 = ed._map(await ed.request(30, [...raw, 25, 12, 7, 2, 12], 4000)), r2 = ed._map(await ed.request(30, [...raw, 12, 12, 16, 2, 12], 4000));
    const r3 = ed._map(await ed.request(30, [...raw, 12, 12, 7, 5, 12], 4000));
    ok(r1.rc === 1 && r2.rc === 1 && r3.rc === 1 && r3.eq.bass === 3 && r3.eq.treble === -12,
       "MAP: an EQ value no build writes (+13 dB, a 17th frequency, a 6th width) is refused, the EQ set kept");
  }
  m = await ed.setPedalMap(m.each, m.entries, m.inputDb, m.tails, m.btPower, m.outMode, m.usb, { ...m.more, view: 2 }, { bass: 0, mid: 0, freq: 7, width: 2, treble: 0 });
  ok(m.rc === 0 && m.eq.bass === 0 && m.eq.treble === 0 && m.eq.freq === 7, "MAP: the EQ flat again");
  // PL: a preset's own controls. Ettorebox beta 56: none any more (each scene's switches instead): PL answers with none, refuses one
  const slot = (await ed.state()).slot, other = (slot + 7) % 52;
  let pl = await ed.presetMap(slot);
  ok(pl.rc === 0 && pl.slot === slot && pl.used === 0 && !pl.entries.length, "PL (beta 56): none in a preset, nothing learned");
  pl = await ed.presetPut(slot, { ...presetEntry(30, { kind: "param", b: eq, k: 0 }, MAP_PRESS), lo: 20, hi: 80 });
  ok(pl.rc === 1 && pl.used === 0 && !pl.entries.length, "PL (beta 56): a control sent is refused, none kept");
  // ---- protocol 10 (ettorebox beta 56): the boost in STATE, GLOBALS, PATH, each scene's sound and switches ----
  {
    let st0 = await ed.state();
    ok(st0.boost && st0.boost.on === false && st0.boost.db === 6, "STATE (protocol 10): the boost off, this preset's +6 dB");
    let g = await ed.globals();
    const jobs = (t) => `${t.sw.map((x) => x.job).join()}|${t.exp.job}`;
    ok(g.rc === 0 && g.choc.join() === "1,2,3,4" && g.expCc === null && g.expHeel === 0 && g.expToe === 127 && g.boostSw === 0 && !g.boostStays &&
       g.start.every((x) => x === null) && g.boostDb.every((d) => d === 6) && !g.boostOn && Array.isArray(g.long) && g.long.join() === "51,52,53,54" &&
       g.base && jobs(g.base) === "8,4,0,0,0,0|0",
       "GLOBALS: the Chocolate on CC 1-4, their long presses on CC 51-54 (protocol 12), the pedal OFF (no number), from 0 to 127, no boost switch, the boost +6 dB everywhere and off; the base (protocol 13): FOOT L BOOST, FOOT R TAP, A-D nothing, the pedal its own");
    const bd = [...g.boostDb]; bd[slot] = 9;
    const baseA = (j) => ({ sw: g.base.sw.map((x, i) => (i === 2 ? { job: j, block: 0, a: 0, b: 0 } : { ...x })), exp: { ...g.base.exp } });
    g = await ed.setGlobals({ ...g, choc: [20, null, 3, 4], boostSw: 3, base: baseA(8), boostStays: true, boostDb: bd, boostRaw: null, boostOn: true, start: [slot, null, null, null],
      long: [60, null, 53, 54], expCc: 117 });
    st0 = await ed.state();
    ok(g.rc === 0 && g.choc[0] === 20 && g.choc[1] === null && g.boostSw === 0 && jobs(g.base) === "8,4,8,0,0,0|0" && g.boostStays && g.boostDb[slot] === 9 && g.boostOn && g.start[0] === slot &&
       st0.boost.on && st0.boost.db === 9, "GLOBALS: A on CC 20, B off, the base's A on BOOST (protocol 13: no boost switch, 0), it stays, this preset +9 dB, on; a starting point; STATE says so");
    ok(g.long.join() === "60,,53,54" && g.long[1] === null && g.expCc === 117, "GLOBALS (protocol 12): LONG A on CC 60, LONG B OFF (127 on the wire); the pedal on CC 117");
    const bad = await ed.setGlobals({ ...g, expHeel: 50, expToe: 50 });
    ok(bad.rc === 1 && bad.expToe === 127, "GLOBALS: the heel and the toe the same: refused, the ones set kept");
    {   // protocol 12: an editor before it sends no long presses (ED_G6_LEN + 1 bytes): they stay; one on 126 (no number): refused
      const p12 = ed.info;
      ed.info = { ...p12, proto: 11 };
      const old = await ed.setGlobals({ ...g, long: [1, 2, 3, 4] });
      ed.info = p12;
      const bad126 = await ed.setGlobals({ ...g, long: [126, null, 53, 54] });
      ok(old.rc === 0 && old.long.join() === "60,,53,54" && bad126.rc === 1 && bad126.long.join() === "60,,53,54",
         "GLOBALS (protocol 12): an editor before 12 sends no long presses, they stay; LONG A on CC 126 refused, the ones set kept");
    }
    {   // protocol 13 (ettorebox beta 62): the base switches after the long presses, a job's fourth bit in byte 22; an editor of 12
        // sends none, they stay; a job of 15 or a heel past 100 refused, the base kept
      const p13 = ed.info, set = { sw: g.base.sw.map((x) => ({ ...x })), exp: { ...g.base.exp } };
      set.sw[5] = { job: 12, block: dly, a: 70, b: 20 };
      set.exp = { job: 2, block: dly, k: 1, dual: true, heel: 10, toe: 90 };
      const b13 = await ed.setGlobals({ ...g, base: set }), d = b13.base.sw[5];
      ok(b13.rc === 0 && d.job === 12 && d.block === dly && d.a === 70 && d.b === 20 && b13.base.sw[2].job === 8 &&
         b13.base.exp.job === 2 && b13.base.exp.k === 1 && b13.base.exp.dual && b13.base.exp.heel === 10 && b13.base.exp.toe === 90,
         "GLOBALS (protocol 13): the base's D on DLY's third setting, 70 pressed, 20 again; the pedal on DLY's second, two jobs: written, read back");
      ed.info = { ...p13, proto: 12 };
      const old12 = await ed.setGlobals({ ...b13, base: { ...set, sw: set.sw.map(() => ({ job: 0, block: 0, a: 0, b: 0 })) } });
      ed.info = p13;
      const bad15 = await ed.setGlobals({ ...b13, base: { ...set, sw: set.sw.map((x, i) => (i === 0 ? { job: 15, block: 0, a: 0, b: 0 } : x)) } });
      const bad101 = await ed.setGlobals({ ...b13, base: { ...set, exp: { ...set.exp, heel: 101 } } });
      ok(old12.rc === 0 && old12.base.sw[5].job === 12 && bad15.rc === 1 && bad15.base.sw[0].job === 8 && bad101.rc === 1 && bad101.base.exp.heel === 10,
         "GLOBALS (protocol 13): an editor of 12 sends no base, it stays; a job of 15, a heel of 101: refused, the base kept");
      g = await ed.setGlobals({ ...b13, base: baseA(8) });
      ok(g.rc === 0 && jobs(g.base) === "8,4,8,0,0,0|0", "GLOBALS (protocol 13): the base as before (A BOOST)");
    }
    {   // protocol 14 (ettorebox beta 63): GLOBALS' last byte, the Chocolate by Bluetooth (off at first) and the double taps'
        // buttons (none at first); an editor of 13 sends no byte, all three stay
      const p14 = ed.info;
      ok(g.chocBt === false && g.twicePrev === 0 && g.twiceNext === 0, "GLOBALS (protocol 14): the Chocolate not linked by Bluetooth, no double tap, at first");
      const c1 = await ed.setGlobals({ ...g, chocBt: true, twicePrev: 2, twiceNext: 4 });
      ed.info = { ...p14, proto: 13 };
      const c13 = await ed.setGlobals({ ...c1, chocBt: false, twicePrev: 0, twiceNext: 0 });
      ed.info = p14;
      ok(c1.rc === 0 && c1.chocBt === true && c1.twicePrev === 2 && c1.twiceNext === 4 && c13.rc === 0 && c13.chocBt === true &&
         c13.twicePrev === 2 && c13.twiceNext === 4,
         "GLOBALS (protocol 14): linked by Bluetooth, B the previous, D the next: written, read back; an editor of 13 sends no byte, all stay");
      const same = await ed.setGlobals({ ...c13, twicePrev: 3, twiceNext: 3 });
      ok(same.rc === 0 && same.twicePrev === 3 && same.twiceNext === 0, "GLOBALS (protocol 14): C for both: the next's none");
      g = await ed.setGlobals({ ...same, chocBt: false, twicePrev: 0, twiceNext: 0 });
      ok(g.rc === 0 && g.chocBt === false && g.twicePrev === 0 && g.twiceNext === 0 && g.boostStays === c13.boostStays,
         "GLOBALS (protocol 14): back as at first, BOOST STAYS untouched");
    }
    {   // protocol 15 (ettorebox beta 64): GLOBALS' last byte, the WAH SWEET SPOT (EVEN at first); an editor of 14 sends none, it
        // stays; a spot off the pedal's steps refused, the one set kept; left on 65 % for the power cycle below
      const p15 = ed.info;
      ok(g.wahSpot === 0, "GLOBALS (protocol 15): the WAH SWEET SPOT EVEN at first");
      const w65 = await ed.setGlobals({ ...g, wahSpot: 65 });
      ed.info = { ...p15, proto: 14 };
      const w14 = await ed.setGlobals({ ...w65, wahSpot: 30, twicePrev: 2 });
      ed.info = p15;
      const w66 = await ed.setGlobals({ ...w14, wahSpot: 66, twicePrev: 0 }), w85 = await ed.setGlobals({ ...w14, wahSpot: 85 });
      ok(w65.rc === 0 && w65.wahSpot === 65 && w14.rc === 0 && w14.wahSpot === 65 && w14.twicePrev === 2 && w66.rc === 1 && w66.wahSpot === 65 &&
         w66.twicePrev === 2 && w85.rc === 1 && w85.wahSpot === 65,
         "GLOBALS (protocol 15): 65 % written, read back; an editor of 14 sends none, it stays; 66 and 85 refused with the rest of the write, 65 kept");
      const w0 = await ed.setGlobals({ ...w85, wahSpot: 0, twicePrev: 0 });
      g = await ed.setGlobals({ ...w0, wahSpot: 65 });
      ok(w0.rc === 0 && w0.wahSpot === 0 && w0.twicePrev === 0 && g.rc === 0 && g.wahSpot === 65, "GLOBALS (protocol 15): EVEN again, then 65 %");
    }
    g = await ed.setGlobals({ ...g, choc: [1, 2, 3, 4], boostOn: false });
    g = await ed.boost(true);
    ok(g.rc === 0 && g.boostOn && g.choc.join() === "1,2,3,4" && (await ed.state()).boost.on, "GLOBALS, one byte: the boost on alone (the LIVE page's BOOST)");
    {   // protocol 12 (ettorebox beta 60): CC 69 is no number of the pedal's any more; the Chocolate's A, on BOOST here (the
        // base's A, protocol 13; BOOST SWITCH on CHOC A before), switches it at its press, its release nothing
      let pushed = null;
      ok(await ed.watch(true) > 0, "WATCH: on");
      ed.onState = (x) => { pushed = x; };
      await sleep(100); pushed = null;
      s.cc(69, 0); await sleep(150);
      const kept = (await ed.state()).boost.on && !(pushed && pushed.boost && !pushed.boost.on);
      pushed = null;
      s.cc(1, 127); await sleep(150);
      const off = pushed && pushed.boost && !pushed.boost.on;
      s.cc(1, 0); await sleep(150);
      ok(kept && off && !(await ed.state()).boost.on,
         "CC 69 from a controller: nothing any more (protocol 12); A, the boost's switch: the boost off at its press, the change pushed, the release nothing");
      ed.onState = null;
    }
    // PATH: the parallel section
    let pt = await ed.path();
    ok(pt.rc === 0 && pt.split === null, "PATH: none to begin with");
    const ord = st0.preset.order, cd = ord.indexOf(dly);
    const half = Math.floor(cd / 6) * 6, mg = Math.min(cd + 2, half + 6);
    pt = await ed.setPath({ split: cd, merge: mg, blocksB: 1 << dly, levelA: 28, levelB: 31 });
    ok(pt.rc === 0 && pt.split === cd && pt.merge === mg && pt.blocksB === 1 << dly && pt.levelA === 28 && pt.levelB === 31 && (await ed.state()).dirty,
       "PATH: the delay on path B, path A -3 dB: set, a change until SAVE");
    const across = await ed.setPath({ split: 5, merge: 7, blocksB: 0, levelA: 31, levelB: 31 });
    ok(across.rc === 1 && across.split === cd, "PATH: a section across the two halves is refused, the one set kept");
    const amp = cat.blocks.findIndex((b) => b.label === "AMP");
    pt = await ed.setPath({ split: cd, merge: mg, blocksB: 1 << dly | 1 << amp, levelA: 28, levelB: 31 });
    ok(pt.blocksB === 1 << dly, "PATH: never the AMP on path B");
    // SCENE: the scenes' sounds and switches
    let s10 = await ed.scenes();
    ok(s10.rc === 0 && Array.isArray(s10.sounds) && s10.sounds.length === 4 && s10.sounds[s10.cur] && s10.sounds[s10.cur].length === 12 &&
       Array.isArray(s10.switches), "SCENE (protocol 10): the scenes' sounds (the one playing as it plays) and their switches");
    const rev = cat.blocks.findIndex((b) => b.label === "REV"), here = s10.cur, other = (here + 1) % 4;
    const snd = s10.sounds[here].map((x) => ({ type: x.type, p: [...x.p] }));
    snd[rev].type = (snd[rev].type + 1) % cat.blocks[rev].types.length;
    s10 = await ed.sceneSound(other, snd);
    ok(s10.rc === 0 && s10.sounds[other] && s10.sounds[other][rev].type === snd[rev].type && (s10.set >> other & 1),
       "SCENE 7: another scene's sound set (another REVERB model), the scene stored");
    if (NOFIT) {   // (beta 57: an older editor's fitted amp in a scene: a NAM one, its GAIN, BASS, MID and TREBLE kept)
      const nl1 = await ed.namList(), want = [indexKnob(nl1.nfact, nl1.nfact + nl1.nuser), 70, 40, 60, 55].join();
      const fo = snd.map((x) => ({ type: x.type, p: [...x.p] })), fh = s10.sounds[here].map((x) => ({ type: x.type, p: [...x.p] }));
      fo[amp] = { type: 5, p: [70, 40, 60, 55, 30] }; fh[amp] = { type: 5, p: [70, 40, 60, 55, 30] };
      const a1 = (await ed.sceneSound(other, fo)).sounds[other][amp];
      const s57 = await ed.sceneSound(here, fh), a2 = s57.sounds[here][amp], st57 = (await ed.state()).preset;
      ok(s57.rc === 0 && tn(amp, a1.type) === "NAM" && [...a1.p].join() === want && tn(amp, a2.type) === "NAM" && [...a2.p].join() === want &&
         tn(amp, st57.type[amp]) === "NAM" && st57.p[amp].join() === want,
         "SCENE 7 with a fitted amp (an older editor): NAM on the first profile, the same GAIN, BASS, MID, TREBLE, the scene playing too");
    }
    const sw = { sw: [{ job: 1, block: dly, a: 0, b: 0 }, { job: 2, block: rev, a: 0, b: 1 }, { job: 3, block: 0, a: here, b: 0 }, { job: 4, block: 0, a: 0, b: 0 },
      { job: 0, block: 0, a: 0, b: 0 }, { job: 6, block: 0, a: 0, b: 0 }], exp: { job: 2, block: dly, k: 2, dual: true, heel: 20, toe: 80 } };
    s10 = await ed.sceneSwitches(other, sw);
    const back = s10.switches[other];
    ok(s10.rc === 0 && back && back.sw[0].job === 1 && back.sw[0].block === dly && back.sw[1].job === 2 && back.sw[1].b === 1 && back.sw[2].a === here &&
       back.sw[3].job === 4 && back.sw[5].job === 6 && back.exp.job === 2 && back.exp.k === 2 && back.exp.dual && back.exp.heel === 20 && back.exp.toe === 80,
       "SCENE 8: another scene's switches set: FOOT L on DELAY, FOOT R REVERB's two models, A to a scene, B TAP, D PREV, the pedal on DELAY's third setting, two jobs");
    s10 = await ed.sceneRecall(other);
    const st1 = await ed.state();
    ok(s10.cur === other && st1.preset.type[rev] === snd[rev].type, "SCENE: recalled, its own sound plays (its REVERB model)");
    s10 = await ed.sceneRecall(here);
    ok((await ed.state()).preset.type[rev] !== snd[rev].type, "SCENE: back to the first, its sound back");
    // a scene not stored yet given its own switches: recalled, it keeps them (else it takes the switches of the one left)
    const third = (here + 2) % 4, tap = { sw: [{ job: 4, block: 0, a: 0, b: 0 }], exp: { job: 1, block: 0, k: 0, dual: false, heel: 0, toe: 100 } };
    s10 = await ed.sceneSwitches(third, tap);
    ok(s10.rc === 0 && !(s10.set >> third & 1) && s10.switches[third] && s10.switches[third].sw[0].job === 4, "SCENE 8: a scene not stored given its own switches (FOOT L TAP)");
    s10 = await ed.sceneRecall(third);
    ok(s10.cur === third && s10.switches[third] && s10.switches[third].sw[0].job === 4 && s10.switches[third].exp.job === 1,
       "SCENE: that scene recalled keeps its own switches, not the ones of the scene left");
    s10 = await ed.sceneRecall(here);
    s10 = await ed.sceneForget(third);
    ok(!(s10.set >> third & 1) && s10.switches[third] === null && s10.sounds[third] === null, "SCENE: forgotten, its sound and its switches go too");
    if (ed.hasBase) {   // protocol 13: scene 4's own switches, the flags' bit 7 in a byte of its own (the 7-bit flags byte loses it)
      s10 = await ed.sceneSwitches(3, sw);
      const four = s10.switches[3], f4 = s10.flags;
      s10 = await ed.sceneForget(3);
      ok(four && four.sw[0].job === 1 && four.sw[0].block === dly && four.exp.k === 2 && (f4 & 0x80) && s10.switches[3] === null,
         "SCENE 8 (protocol 13): scene 4's own switches come back (the flags' bit 7 in a byte of its own); forgotten, they go");
    }
    for (const n of [other, here]) await ed.sceneForget(n);   // (as the scenes' tests below begin: none stored)
    await ed.setPath({ split: null });
    // wholeOf / putWhole (moving a preset, docs/edpresets.js): a preset with scenes of its own, path B and switches, read whole,
    // put on another preset playing and saved there, reads back the same
    {
      const home = (await ed.state()).slot, a0 = (home + 5) % 52, b0 = (home + 3) % 52;
      await ed.select(a0);
      await ed.sceneName(1, "JZ");
      await ed.sceneSound(1, snd);
      await ed.sceneSwitches(1, sw);
      await ed.sceneTone(2, 3);
      await ed.setPath({ split: cd, merge: mg, blocksB: 1 << dly, levelA: 28, levelB: 33 });
      ok(await ed.save(a0) === 0, "SAVE: a preset with two scenes of their own, a name, switches and path B");
      const w = await ed.wholeOf();
      ok(await ed.select(b0) !== undefined && (await ed.state()).slot === b0, "SELECT another preset");
      await ed.putWhole(w);
      ok(await ed.save(b0) === 0, "putWhole on it, then SAVE");
      await ed.select(a0); await ed.select(b0);
      const v = await ed.wholeOf(), key = (x) => JSON.stringify([x.preset, x.sc.cur, x.sc.set, x.sc.masks, x.sc.names, x.sc.tones, x.sc.steps, x.sc.flags, x.sc.sounds, x.sc.switches,
        x.path.split, x.path.merge, x.path.blocksB, x.path.levelA, x.path.levelB]);
      ok(key(v) === key(w), "wholeOf after putWhole and SAVE into another slot: the same sound, scenes, names, tones, sounds, switches and path B");
      await ed.select(home);
      await ed.slotPut(b0, null, false); await ed.slotPut(a0, null, true);   // (both back to their factory presets)
    }
  }
  // SCENE
  const onNow = async () => (await ed.state()).preset.on;
  const maskNow = async () => (await onNow()).reduce((a, v, b) => a | (v ? 1 << b : 0), 0);
  let sc = await ed.scenes();
  ok(sc.rc === 0 && sc.cur === 0 && sc.set === 0 && sc.saved.set === 0, "SCENE: none stored, scene 1 playing");
  const m0 = await maskNow();
  sc = await ed.sceneSet(2, 1 << dly);
  ok(sc.rc === 0 && sc.set === 4 && sc.masks[2] === 1 << dly && sc.cur === 0 && await maskNow() === m0, "SCENE: scene 3 set to the delay alone and stored; scene 1 plays on");
  sc = await ed.sceneRecall(2);
  ok(sc.rc === 0 && sc.cur === 2 && (sc.set & 5) === 5 && sc.masks[0] === m0 && await maskNow() === 1 << dly,
     "SCENE: scene 3 recalled, the delay alone on (SCENE WINS); scene 1 kept as it played");
  ok((await ed.state()).dirty, "SCENE: scenes not saved yet: the preset differs from its saved one");
  let pushes = 0;
  ok(await ed.watch(true) > 0, "WATCH: on");
  ed.onState = () => pushes++;
  s.cc(CC_SCENE0, 127); await sleep(150);
  sc = await ed.scenes();
  ok(sc.cur === 2 && await maskNow() === 1 << dly, "CC 65 from a controller: no scene any more (protocol 12)");
  pushes = 0;
  s.cc(51, 127); await sleep(150);
  const was51 = (await ed.scenes()).cur;                      // (LONG A is on CC 60 here, GLOBALS above: CC 51 is nothing)
  s.cc(60, 127); await sleep(150);
  sc = await ed.scenes();
  ok(was51 === 2 && sc.cur === 0 && await maskNow() === m0 && pushes > 0,
     "LONG A (CC 60, as GLOBALS set it; CC 51 nothing) from a controller recalls scene 1, the blocks as they played; the change pushed");
  s.cc(60, 0); s.cc(53, 127); await sleep(150);
  sc = await ed.scenes();
  ok(sc.cur === 2 && await maskNow() === 1 << dly, "its release nothing; LONG C (CC 53) recalls scene 3");
  ed.onState = null;
  ok(await ed.save(slot) === 0, "SAVE: the preset with its scenes");
  sc = await ed.sceneRecall(0);
  ok(sc.saved.set === sc.set && sc.saved.masks[2] === 1 << dly && sc.cur === 0 && !(await ed.state()).dirty, "SCENE: saved with the sound; recalling one is no change");
  sc = await ed.sceneSet(1, 0);
  ok(sc.rc === 0 && (sc.set & 2) && sc.masks[1] === 0 && (await ed.state()).dirty, "SCENE: scene 2 set to no block: a change until SAVE");
  sc = await ed.sceneForget(1);
  ok(sc.rc === 0 && !(sc.set & 2) && !(await ed.state()).dirty, "SCENE: scene 2 forgotten: as saved again");
  const badSc = await ed.request(33, [2, 4, 0, 0]);
  ok(badSc[0] === 1, "SCENE: a fifth scene is refused");
  // test build 50: the scenes' names, typed in the editor, 3 characters, every preset its own
  ok(sc.names && sc.names.every((t) => t === "") && sc.saved.names && sc.saved.names.every((t) => t === ""), "SCENE: no scene named yet (test build 50)");
  sc = await ed.sceneName(2, "cho");
  ok(sc.rc === 0 && sc.names[2] === "CHO" && sc.names[0] === "" && sc.saved.names[2] === "" && (await ed.state()).dirty,
     "SCENE: scene 3 named CHO (typed cho): a change until SAVE");
  sc = await ed.sceneName(0, "A");
  ok(sc.rc === 0 && sc.names[0] === "A" && sc.names[2] === "CHO", "SCENE: a name of one character");
  const bn1 = await ed.request(33, [4, 1, 65, 0, 66]), bn2 = await ed.request(33, [4, 1, 127, 0, 0]), bn3 = await ed.request(33, [4, 4, 65, 0, 0]);
  ok(bn1[0] === 1 && bn2[0] === 1 && bn3[0] === 1, "SCENE: a character after a name's end, one past ASCII 126, a fifth scene: refused");
  if (ed.info.proto >= 11) {   // protocol 11 (ettorebox beta 59): names of up to 8 letters; 3, as an editor before it sends them
    sc = await ed.sceneName(3, "ritornello");
    ok(sc.rc === 0 && sc.names[3] === "RITORNEL" && sc.names[2] === "CHO" && sc.saved.names[3] === "",
       "SCENE: scene 4 named RITORNEL (typed ritornello: 8 letters at most, protocol 11): a change until SAVE");
    const old3 = await ed.request(33, [4, 1, 86, 69, 82]);
    ok(old3[0] === 0 && (await ed.scenes()).names[1] === "VER", "SCENE: a name in 3 bytes, as an editor before beta 59 sends it, taken");
    const b9 = await ed.request(33, [4, 1, 65, 66, 67, 0, 68, 0, 0, 0]);
    ok(b9[0] === 1 && (await ed.scenes()).names[1] === "VER", "SCENE: a letter after an 8-letter name's end: refused");
    sc = await ed.sceneName(1, "");
    const sw0 = await ed.scenes(), cur = sw0.cur, tbl = sw0.switches && sw0.switches[cur];
    if (tbl) {                                  // (beta 59: a switch's job HOLD, 7, kept as sent)
      const x = { sw: tbl.sw.map((s) => ({ ...s })), exp: { ...tbl.exp } };
      x.sw[0] = { job: 7, block: dly, a: 0, b: 0 };
      const r7 = await ed.sceneSwitches(cur, x);
      ok(r7.rc === 0 && r7.switches[cur].sw[0].job === 7 && r7.switches[cur].sw[0].block === dly, "SCENE: FOOT L's job HOLD (the DELAY), protocol 11");
      await ed.sceneSwitches(cur, tbl);
    }
  }
  if (ed.hasInputPerPreset) {   // protocol 8 (test build 53): a scene's own tone; the GT page's input settings
    let t = await ed.sceneTone(1, 2);
    ok(t.rc === 0 && (t.set & 2) && t.tones && t.tones[1] === 2 && t.masks.every((x) => x < 4096) && (await ed.state()).dirty,
       "SCENE: scene 2's own tone NATURAL, stored as things are; the masks the blocks alone (protocol 8): a change until SAVE");
    t = await ed.sceneSet(1, 1 << dly);
    ok(t.rc === 0 && t.tones[1] === 2 && t.masks[1] === 1 << dly, "SCENE: scene 2's blocks set again: its tone kept");
    const bt = await ed.request(33, [5, 1, 10]);
    ok(bt[0] === 1 && (await ed.scenes()).tones[1] === 2, "SCENE: a tone past MUDDY is refused");
    t = await ed.sceneStep(1, 5);
    ok(t.rc === 0 && t.steps && t.steps[1] === 5 && t.tones[1] === 2 && t.saved.steps && t.saved.steps[1] === 0,
       "SCENE: scene 2's INPUT step +9 DB over the patch, its tone kept; not saved yet (protocol 8)");
    const bs = await ed.request(33, [6, 1, 8]);
    ok(bs[0] === 1 && (await ed.scenes()).steps[1] === 5, "SCENE: a step past +15 DB is refused");
    const gt = cat.blocks[B_GATE].types[0], tx = gt.params[4].texts, tt = gt.params[3].texts;
    ok(gt.params.map((x) => x.name).join() === "THRESH,RELEASE,PRESET LVL,GTR TONE,INPUT" && tx && tx[0] === "SETTINGS" && tx[1] === "-10 DB" &&
       tx[11] === "0 DB" && tx[21] === "+10 DB" && tx[60] === "+10 DB" && tt && tt[0] === "SETTINGS" && tt[4] === "WARM" && tt[24] === "WARM",
       "catalogue: GT's GTR TONE (its tone's name) and INPUT (SETTINGS, -10 DB .. +10 DB)");
    ok(await ed.setParam(B_GATE, 3, 24) === 24 && await ed.setParam(B_GATE, 4, 14) === 14 && (await ed.state()).preset.p[B_GATE][3] === 24,
       "SET: GT's GTR TONE WARM with PICKUP HUMBUCK (24), INPUT +3 dB (14)");
    const no = await ed.presetPut(other, { src: 90, dst: ccParam(B_GATE, 3), mode: MAP_VALUE, lo: 0, hi: 100, clo: 0, chi: 127 });
    ok(no.rc === 1, "PL: no controller on GT's GTR TONE + PICKUP (refused)");
    sc = await ed.scenes();                     // (what SAVE below is compared with)
  }
  ok(await ed.save(other) === 0 && (await ed.state()).slot === other, "SAVE into another slot");
  const sc2 = await ed.scenes();
  ok(sc2.saved.set === sc.set && sc2.saved.masks[2] === 1 << dly, "SAVE into another slot takes its scenes along");
  ok(sc2.saved.names[2] === "CHO" && sc2.saved.names[0] === "A" && (ed.info.proto < 11 || sc2.saved.names[3] === "RITORNEL") && !(await ed.state()).dirty,
     "SAVE keeps the scenes' names (test build 50; 8 letters, beta 59)");
  if (ed.hasInputPerPreset) ok(sc2.saved.tones && sc2.saved.tones[1] === 2 && sc2.saved.steps && sc2.saved.steps[1] === 5 &&
                               (await ed.state()).preset.p[B_GATE][4] === 14,
                               "SAVE keeps scene 2's tone and INPUT step, and the GT page's INPUT (test build 53)");
  await bleCheck(s);
  await s.end();
  // a power cycle: all of it read back from the flash
  s = sim([flash2]);
  await s.ready;
  ed = new Editor(s.access);
  await ed.connect();
  m = await ed.pedalMap();
  ok(m.more && m.more.tone === 8 && m.more.pickup === 1 && m.more.view === 2 && m.more.sceneWins && m.more.feetPresets,
     "power cycle: GUITAR TONE, PICKUP, PLAY VIEW and the two scene rows are still there");
  ok(m.more.volAt === 1, "power cycle: VOL PEDAL still BEFORE DLY (test build 51)");
  {
    const g8 = await ed.globals();
    ok(g8.rc === 0 && g8.long && g8.long.join() === "60,,53,54" && g8.expCc === 117 && g8.choc.join() === "1,2,3,4" &&
       g8.base && g8.base.sw.map((x) => x.job).join() === "8,4,8,0,0,0" && g8.wahSpot === 65,
       "power cycle: LONG A on CC 60, LONG B OFF, EXP CC 117, the base's A on BOOST, the WAH SWEET SPOT on 65 % still there (protocols 12, 13, 15: the store's OPG8 and its spare byte)");
  }
  ok((await ed.state()).slot === other, "power cycle: the pedal starts on the slot saved last");
  sc = await ed.scenes();
  ok(sc.set === sc2.saved.set && sc.masks[2] === 1 << dly && sc.cur === sc2.saved.cur, "power cycle: the preset opens with its scenes, in the scene it was saved in");
  ok(sc.names && sc.names[2] === "CHO" && sc.names[0] === "A" && sc.names[1] === "" && (ed.info.proto < 11 || sc.names[3] === "RITORNEL"),
     "power cycle: the scenes' names are still there (test build 50; RITORNEL whole, beta 59)");
  await ed.select(slot);
  const scOther = await ed.scenes();
  await ed.select(other);
  const scBack = await ed.scenes();
  ok(scOther.names.every((t) => t === "") && scBack.names[2] === "CHO" && !(await ed.state()).dirty, "every preset has its own names: none in the first slot, CHO again in the other");
  await bleCheck(s);
  await s.end();
}

// ---- 8b. protocol 12 (ettorebox beta 60): what a controller's Control Change does on the pedal (tests/edsim.c "#cc", as
// firmware/px_midi_io.h px_midi_in): only the Chocolate's A-D (their jobs in the scene playing, at the press, at once; HOLD until
// the release), their long presses (scenes 1-4) and the expression pedal (once EXP CC is set) are read; the pedal's own numbers do
// nothing; every message is counted and pushed (MIDI_IN) to a watching editor ----
if (FX) {
  s = sim([]);
  await s.ready;
  ed = new Editor(s.access);
  await ed.connect();
  const dly = cat.blocks.findIndex((b) => b.label === "DLY"), rev = cat.blocks.findIndex((b) => b.label === "REV");
  const got = [];
  ed.onMidiIn = (x) => got.push(x);
  ok(await ed.watch(true) === 3, "WATCH 3: what a controller sends the pedal is pushed too");
  const now = async () => { const x = await ed.state(); return { on: [...x.preset.on], p: x.preset.p.map((r) => [...r]), slot: x.slot, tempo: x.tempo, boost: x.boost.on }; };
  let sent = 0;
  const cc = async (n, v, ms = 60) => { s.cc(n, v); sent++; await sleep(ms); };
  await ed.setParam(dly, 2, 50);
  const a0 = await now(), sc0 = (await ed.scenes()).cur;
  for (const [n, v] of [[20 + dly, 0], [20 + dly, 127], [8 + dly, 0], [ccParam(dly, 0), 9], [7, 0], [64, 127], [65 + 2, 127], [69, 127],
    [116, 127], [116, 127], [117, 30], [118, 127], [119, 127], [126, 127], [127, 127]]) await cc(n, v, 30);
  await sleep(150);
  const a1 = await now();
  ok(JSON.stringify(a1) === JSON.stringify(a0) && (await ed.scenes()).cur === sc0,
     "#cc: the pedal's own numbers (ON, flip, a setting, MASTER, 64, a scene, 69, 116, 117, 118, 119) and 126 / 127: nothing (protocol 12)");
  // scene 1's own switches: A the DELAY on and off, B HOLD the REVERB; the pedal on the DELAY's third setting (one job)
  let sc = await ed.sceneSwitches(sc0, { sw: [{ job: 0 }, { job: 0 }, { job: 1, block: dly, a: 0, b: 0 }, { job: 7, block: rev, a: 0, b: 0 }, { job: 0 }, { job: 0 }],
    exp: { job: 2, block: dly, k: 2, dual: false, heel: 0, toe: 100 } });
  ok(sc.rc === 0 && sc.switches[sc0].sw[2].job === 1 && sc.switches[sc0].sw[3].job === 7, "SCENE 8: A on the DELAY, B HOLD the REVERB, the pedal on DLY's third setting");
  await cc(1, 127, 150);
  const b1 = await now();
  await cc(1, 0, 150);
  const b2 = await now();
  ok(b1.on[dly] === (a0.on[dly] ? 0 : 1) && b2.on[dly] === b1.on[dly], "#cc: A (CC 1) does its job at its press, at once (the DELAY switched); its release nothing");
  await cc(2, 127, 150);
  const h1 = await now();
  await cc(2, 0, 150);
  const h2 = await now();
  ok(h1.on[rev] === (a0.on[rev] ? 0 : 1) && h2.on[rev] === a0.on[rev], "#cc: B's job HOLD: the REVERB switched while B is held, back at its release");
  await cc(52, 127, 150);
  const l2 = (await ed.scenes()).cur;
  await cc(52, 0); await cc(51, 127, 150);
  const l1 = (await ed.scenes()).cur;
  ok(l2 === 1 && l1 === 0, "#cc: LONG B (CC 52) recalls scene 2, its release nothing, LONG A (CC 51) scene 1");
  await cc(117, 127, 150);
  const e0 = (await now()).p[dly][2];
  let g = await ed.setGlobals({ ...(await ed.globals()), expCc: 117 });
  await cc(117, 127, 150);
  const e1 = (await now()).p[dly][2];
  await cc(117, 0, 150);
  const e2 = (await now()).p[dly][2];
  ok(e0 === 50 && g.rc === 0 && g.expCc === 117 && e1 === 100 && e2 === 0,
     "#cc: EXP CC OFF, CC 117 nothing; set to 117, the scene's pedal: DLY's third setting 100 at the toe, 0 at the heel");
  {   // protocol 13 (ettorebox beta 62): C on the DELAY's third setting between 70 and 20, a scene's own; D NOTHING over the base's
      // BOOST; then A on BASE: the base's BOOST
    const t = { sw: [{ job: 0 }, { job: 0 }, { job: 1, block: dly, a: 0, b: 0 }, { job: 7, block: rev, a: 0, b: 0 }, { job: 12, block: dly, a: 70, b: 20 }, { job: 9 }],
      exp: { job: 2, block: dly, k: 2, dual: false, heel: 0, toe: 100 } };
    sc = await ed.sceneSwitches(sc0, t);
    const gb = await ed.globals(), base = { sw: gb.base.sw.map((x, i) => (i === 2 || i === 5 ? { job: 8, block: 0, a: 0, b: 0 } : { ...x })), exp: { ...gb.base.exp } };
    g = await ed.setGlobals({ ...gb, base });
    await cc(3, 127, 150); await cc(3, 0, 400);         // (beta 63: the next press half a second later, no pair pressed twice)
    const p1 = (await now()).p[dly][2];
    await cc(3, 127, 150); await cc(3, 0, 60);
    const p2 = (await now()).p[dly][2];
    await cc(4, 127, 150); await cc(4, 0, 60);
    const d4 = await now();
    ok(sc.rc === 0 && sc.switches[sc0].sw[4].job === 12 && sc.switches[sc0].sw[5].job === 9 && g.rc === 0 && p1 === 70 && p2 === 20 && !d4.boost,
       "#cc (protocol 13): C on DLY's third setting: 70 at a press, 20 at the next; D NOTHING over the base's BOOST: the boost not switched");
    t.sw[2] = { job: 0 };
    sc = await ed.sceneSwitches(sc0, t);
  }
  await cc(1, 127, 150);
  const o1 = await now();
  await cc(1, 0, 150);
  const o2 = await now();
  ok(g.rc === 0 && o1.boost && o1.on[dly] === b2.on[dly] && o2.boost, "#cc: A on BASE, the base's BOOST: the boost on at its press, the DELAY not switched; its release nothing");
  let m = await ed.pedalMap();
  m = await ed.setPedalMap(true, m.entries, m.inputDb, m.tails, m.btPower, m.outMode, m.usb, m.more, m.eq);
  await sleep(500);                                    // (beta 63: half a second after A's press, so this one is no second press)
  await cc(1, 0, 150);
  ok(m.rc === 0 && m.each && !(await now()).boost, "#cc: SWITCH LATCH: A's 0 is a press too (the boost off)");
  for (let i = 0; i < 40 && !(got.length && got.at(-1).count === (sent & 127)); i++) await sleep(20);
  ok(got.length > 0 && got.every((x) => x.type === "cc") && got.at(-1).count === (sent & 127) && got.at(-1).n1 === 1 && got.at(-1).n2 === 0,
     `MIDI_IN: all ${sent} Control Changes counted, read or not, the last pushed with the count (${got.length} pushes)`);
  ed.onMidiIn = null;
  {   // ettorebox beta 63: a double tap (DOUBLE TAP PREV and NEXT, GLOBALS' last byte, protocol 14; none at first): the button
      // chosen pressed twice within 500 ms, the first press's job taken back, the previous or the next preset (the Chocolate
      // keeps A+B and C+D for its banks and sends nothing for them); a button not chosen, each press its own job. Here A is on
      // the base's BOOST, D on NOTHING (both take a double tap), and SWITCH on LATCH: presses only. (The boost after a step is
      // the new preset's: its take-back is uisim's)
    const p0 = (await now()).slot;
    s.cc(4, 127); s.cc(4, 127); sent += 2; await sleep(600);
    const none = (await now()).slot;
    let gp = await ed.setGlobals({ ...(await ed.globals()), twicePrev: 1, twiceNext: 4 });
    s.cc(1, 127); s.cc(1, 127); sent += 2; await sleep(300);
    const pa = (await now()).slot;
    s.cc(4, 127); s.cc(4, 127); sent += 2; await sleep(600);
    const pd = (await now()).slot;
    ok(none === p0 && gp.rc === 0 && gp.twicePrev === 1 && gp.twiceNext === 4 && pa !== p0 && pd === p0,
       `#cc: none at first, D twice no step; A for the previous, D for the next: A twice the previous preset (${p0} -> ${pa}), D twice the next (${pd})`);
    gp = await ed.setGlobals({ ...(await ed.globals()), twicePrev: 0, twiceNext: 2 });   // (read again: GLOBALS carries the boost too)
    const s1 = await now();
    s.cc(4, 127); s.cc(4, 127); s.cc(1, 127); sent += 3; await sleep(600);
    const so = await now();
    s.cc(1, 127); sent += 1; await sleep(600);           // (A's BOOST back as it was)
    const sb = await now();
    gp = await ed.setGlobals({ ...(await ed.globals()), twiceNext: 0 });
    ok(so.slot === s1.slot && so.boost !== s1.boost && sb.boost === s1.boost && gp.rc === 0 && gp.twicePrev === 0 && gp.twiceNext === 0,
       "#cc: B alone for the next: D twice and A once, no preset step (each its own job: A's BOOST switched); then none again");
  }
  await bleCheck(s);
  await s.end();
}

// ---- 9. protocol 9 (ettorebox beta 55): TIME's and RATE's note values, the tempo (STATE, TEMPO, PUT, SLOT_GET and SLOT_PUT's
// tail), SAVE keeping it with a preset that has a note value, a preset without leaving it; then a power cycle ----
if (FX) {
  const flash3 = join(TMP, "flash3.bin");
  s = sim(["--dump", flash3]);
  await s.ready;
  ed = new Editor(s.access);
  const inf = await ed.connect();
  const B_DLY = 9, B_MOD = 8;
  ok(inf.proto === FXP && ed.hasTempo && inf.version === FXV, `protocol 9 (beta 55): note values and the tempo, INFO ${FXV} (protocol 12, beta 60)`);
  let st = await ed.state();
  ok(st.tempo === 120 && st.own === 0 && st.preset.tempo === 0, "STATE: 120 BPM playing, the preset has none of its own");
  ok(await ed.setParam(B_DLY, 0, 105) === 105 && await ed.setParam(B_DLY, 0, 111) === 108, "SET: TIME 1/8. (105); past 1/2 (111), 1/2 (108)");
  await ed.setType(B_MOD, 9);
  ok(await ed.setParam(B_MOD, 0, 105) === 100, "SET: ROTARY's SPEED takes no note value (100)");
  await ed.setType(B_MOD, 6);
  ok(await ed.setParam(B_MOD, 0, 103) === 103 && await ed.setParam(B_MOD, 1, 105) === 100, "SET: OPTO TREMOLO's RATE 1/8 (103); DEPTH stops at 100");
  await ed.setParam(B_DLY, 0, 105);
  let t = await ed.tempo();
  ok(t.rc === 0 && t.tempo === 120 && t.own === 0, "TEMPO: 120 BPM, none of the preset's own");
  t = await ed.tempo(97.4);
  st = await ed.state();
  ok(t.rc === 0 && t.tempo === 97.4 && st.tempo === 97.4 && st.preset.tempo === 97, "TEMPO 97.4: playing (the preset's note values would keep 97)");
  ok((await ed.tempo(20)).rc === 1 && (await ed.tempo()).tempo === 97.4, "TEMPO 20: out of range, refused");
  const a = st.slot, b = (a + 1) % inf.nslot;
  ok(await ed.save(a) === 0, "SAVE");
  st = await ed.state();
  ok(st.own === 97 && st.tempo === 97 && !st.dirty, "SAVE kept 97 BPM with the preset (TIME 1/8.), and plays it");
  await ed.select(b);
  ok((await ed.state()).tempo === 97 && (await ed.state()).own === 0, "another preset without one: the tempo stays 97");
  await ed.tempo(140);
  await ed.select(a);
  st = await ed.state();
  ok(st.tempo === 97 && st.preset.p[B_DLY][0] === 105 && st.preset.p[B_MOD][0] === 103, "back: the preset's own 97 BPM, TIME 1/8., RATE 1/8");
  let g = await ed.slotGet(a);
  const g2 = await ed.slotGet(b);
  ok(g.preset.tempo === 97 && g.preset.p[B_DLY][0] === 105 && g2.preset.tempo === 0, "SLOT_GET: the slot's tempo after its preset (0: none)");
  ok(await ed.slotPut(b, g.preset, true) === 0, "SLOT_PUT: the preset with its tempo into another slot");
  g = await ed.slotGet(b);
  ok(g.saved && g.preset.tempo === 97 && g.preset.p[B_DLY][0] === 105 && g.preset.p[B_MOD][0] === 103, "SLOT_GET: there with its tempo and note values");
  ok(await ed.put({ ...clonePreset(g.preset), tempo: 133 }) === 0 && (await ed.state()).tempo === 133, "PUT with a tempo: it plays (a file's)");
  const bad = clonePreset(g.preset); bad.p[B_DLY][0] = 127;
  ok(await ed.put(bad) === 0 && (await ed.state()).preset.p[B_DLY][0] === 111, "PUT: a value past the note values is sent as the last one (the page's clamp)");
  const j = presetToJSON(g.preset, cat), back = presetFromJSON(j, cat, clonePreset(g.preset)).preset;
  ok(j.tempo === 97 && back.tempo === 97 && back.p[B_DLY][0] === 105 && back.p[B_MOD][0] === 103, "a preset file keeps the tempo and the note values");
  await bleCheck(s);
  await s.end();
  s = sim([flash3]);
  await s.ready;
  ed = new Editor(s.access);
  await ed.connect();
  g = await ed.slotGet(b);
  ok(g.preset.tempo === 97 && g.preset.p[B_DLY][0] === 105, "power cycle: the slot's tempo and note value are still there");
  await ed.select(a); await ed.select(b);
  ok((await ed.state()).tempo === 97, "power cycle: its load brings 97 BPM back");
  await bleCheck(s);
  await s.end();
}

console.log(failed ? `\n${failed} FAILED` : "\nall editor tests passed");
process.exit(failed ? 1 : 0);
