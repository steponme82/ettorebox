// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket — the web editor's demo pedal (docs/eddemo.js and docs/eddemo.wasm, the pedal's own code: tests/edwasm.c), driven
// by the editor's protocol code (docs/pxedit.js), in Node: the browser's localStorage and the fetch of the module's file: URL
// are stand-ins. The wasm against its sources (else: node tools/op.mjs wasm); the ports; INFO, the whole catalogue, the state
// and the presets; a block switched, a setting changed, saved and read back, then found again after a reload from the flash
// kept; the Chocolate's CC 1 and a Program Change as the pedal's USB MIDI takes them; every reply after its send(); resetDemo,
// persist off, a browser that keeps nothing. Run by tests/run_tests.sh.
//   node tests/test_demo.mjs
import { createHash } from "node:crypto";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { Editor } from "../docs/pxedit.js";
import { PORT_RE } from "../docs/pxota.js";
import { ccOn, ccParam, toCc } from "../docs/pxmidi.js";
import { demoAccess, resetDemo } from "../docs/eddemo.js";

const ROOT = new URL("..", import.meta.url);
const KEY = "openpocket-demo-flash";
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(100)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

// ---- stand-ins: the browser's storage (a Map), fetch for file: URLs ----
const store = new Map();
const storage = {
  getItem: (k) => (store.has(k) ? store.get(k) : null), setItem: (k, v) => { store.set(k, String(v)); }, removeItem: (k) => { store.delete(k); },
  key: (i) => [...store.keys()][i] ?? null, clear: () => store.clear(), get length() { return store.size; },
};
globalThis.localStorage = storage;
const fetched = [];
globalThis.fetch = async (url) => {
  const u = new URL(String(url));
  fetched.push(u.href);
  if (u.protocol !== "file:") throw new TypeError(`no network here: ${u.href}`);
  try { return new Response(readFileSync(fileURLToPath(u)), { status: 200, headers: { "content-type": "application/wasm" } }); }
  catch (_) { return new Response(null, { status: 404 }); }
};

// ---- 0. the wasm against its sources ----
{
  const [hash, list] = readFileSync(new URL("docs/eddemo.wasm.sources", ROOT), "utf8").split("\n");
  const files = list.trim().split(" "), h = createHash("sha256");
  for (const f of files) h.update(readFileSync(new URL(f, ROOT)));
  ok(["engine/eddemo.sh", "tests/edwasm.c", "tests/edsim.c", "firmware/px_editor.h", "firmware/px_midi_io.h", "engine/px_dsp.c"].every((f) => files.includes(f)) &&
     h.digest("hex") === hash.trim(), `docs/eddemo.wasm is built from these ${files.length} sources (else: node tools/op.mjs wasm)`);
}

// every message the editor sends counted, and every one the pedal sends checked: never while a send() runs
let sends = 0, inSend = false, early = 0;
function watchAsync(access) {
  const out = [...access.outputs.values()][0], inp = [...access.inputs.values()][0], send = out.send;
  out.send = (d) => { inSend = true; sends++; try { send(d); } finally { inSend = false; } };
  inp.addEventListener("midimessage", () => { if (inSend) early++; });
  return out;
}

// ---- 1. the ports, INFO, the catalogue, the state, the presets ----
let access = await demoAccess();
const ins = [...access.inputs.values()], outs = [...access.outputs.values()];
ok(ins.length === 1 && outs.length === 1 && ins[0].name === "ettorebox" && outs[0].name === ins[0].name && PORT_RE.test(ins[0].name) &&
   ins[0].state === "connected" && fetched.length === 1 && fetched[0].endsWith("/docs/eddemo.wasm"),
   `one input, one output: "${ins[0] && ins[0].name}" as the pedal's USB port (PORT_RE), the wasm next to the module`);
ok(await demoAccess() === access, "demoAccess() again: the demo pedal running, not another");
let out = watchAsync(access);
let ed = new Editor(access);
const t0 = performance.now();
const info = await ed.connect();
ok(info && info.proto === 14 && info.version === "v42 FX15" && info.identity === "Demo_942" && info.port === "ettorebox" && info.nblk === 12 &&
   info.npar === 5 && info.nslot === 52 && info.nameMax === 13 && /^[0-9a-z]+$/.test(info.cat || ""),
   `INFO: protocol ${info && info.proto}, "${info && info.version}", ${info && info.identity}, catalogue ${info && info.cat}`);
const cat = await ed.catalog();
let st = await ed.state();
const slots = await ed.list();
const tConnect = performance.now() - t0, nConnect = sends;
const ntypes = cat.blocks.reduce((n, b) => n + b.types.length, 0);
const ntexts = cat.blocks.reduce((n, b) => n + b.types.reduce((m, t) => m + t.params.filter((p) => p.texts).length, 0), 0);
const blk = (label) => cat.blocks.findIndex((b) => b.label === label);
const named = (label, name) => cat.blocks[blk(label)].types.some((t) => t.name === name);
ok(cat.blocks.length === 12 && cat.blocks.every((b) => b.types.length && b.types.every(Boolean)) && cat.blocks[blk("AMP")].types.at(-1).name === "NAM" &&
   named("SYN", "RHODES") && named("PIT", "12-STRING"), `catalogue: 12 blocks, ${ntypes} types, ${ntexts} settings with their texts (AMP NAM, SYN RHODES...)`);
ok(st.slot >= 0 && st.slot < 52 && !st.dirty && st.preset.name.length > 0 && slots.length === 52 && slots.every((s) => !s.saved && s.name),
   `STATE: preset ${st.slot + 1} "${st.preset.name}"; LIST: 52 factory presets`);
console.log(`(the first connect: INFO, the catalogue, STATE, LIST: ${nConnect} requests in ${Math.round(tConnect)} ms)`);

// ---- 2. a block switched, a setting changed, a name, as the editor changes them; the pedal tells USB its changes ----
const dly = blk("DLY"), k = 1, pedalSays = [];
ed.onMidi = (d) => pedalSays.push([...d]);
const on0 = st.preset.on[dly], v = st.preset.p[dly][k] === 33 ? 34 : 33;
const on1 = await ed.setOn(dly, !on0), v1 = await ed.setParam(dly, k, v), nm = await ed.name("DEMO TEST");
await sleep(40);
st = await ed.state();
ok(on1 === (on0 ? 0 : 1) && v1 === v && nm === "DEMO TEST" && st.preset.on[dly] === on1 && st.preset.p[dly][k] === v && st.preset.name === "DEMO TEST" && st.dirty,
   "SET: the DELAY switched, its second setting changed; NAME; STATE has them, the sound changed (*)");
const has = (m) => pedalSays.some((d) => d.join() === m.join());
ok(has([0xB0, ccOn(dly), on1 ? 127 : 0]) && has([0xB0, ccParam(dly, k), toCc(v)]), "the pedal sends its changes as Control Changes, as it does to a USB host");

// ---- 3. saved, read back ----
const SLOT = 7;
const rc = await ed.save(SLOT), back = await ed.slotGet(SLOT), list2 = await ed.list();
st = await ed.state();
ok(rc === 0 && back.saved && back.preset.on[dly] === on1 && back.preset.p[dly][k] === v && back.preset.name === "DEMO TEST" && list2[SLOT].saved &&
   list2[SLOT].name === "DEMO TEST" && st.slot === SLOT && !st.dirty, "SAVE into preset 8; SLOT_GET and LIST read it back; the sound is that preset, unchanged");
const kept = store.get(KEY) || "";
ok(kept.startsWith("1:") && kept.length > 1000, `the flash kept in localStorage after the save (${Math.round(kept.length / 1024)} KB)`);

// ---- 4. a reload: another pedal from the flash kept ----
ed.close();
access.close();
ok([...ins, ...outs].every((p) => p.state === "disconnected") && !access.inputs.size && !access.outputs.size, "access.close(): the ports \"disconnected\"");
let threw = false;
try { outs[0].send([0xB0, 1, 127]); } catch (e) { threw = e.name === "InvalidStateError"; }
ok(threw, "send() on a stopped demo pedal: InvalidStateError");
access = await demoAccess();
out = watchAsync(access);
ed = new Editor(access);
const info2 = await ed.connect();
await ed.catalog();
st = await ed.state();
const back2 = await ed.slotGet(SLOT);
ok(info2 && fetched.length === 2 && st.slot === SLOT && st.preset.name === "DEMO TEST" && st.preset.on[dly] === on1 && st.preset.p[dly][k] === v &&
   back2.saved && !st.dirty, "reloaded from the flash kept: preset 8 as saved, and playing (the last one saved)");

// ---- 5. a controller on the pedal's USB MIDI: the Chocolate's A (CC 1), a Program Change ----
const sc0 = (await ed.scenes()).cur;
const sc = await ed.sceneSwitches(sc0, { sw: [{ job: 0 }, { job: 0 }, { job: 1, block: dly, a: 0, b: 0 }, { job: 0 }, { job: 0 }, { job: 0 }],
  exp: { job: 0, block: 0, k: 0, dual: false, heel: 0, toe: 100 } });
const pushes = [], heard = [];
ed.onState = (s) => pushes.push(s);
ed.onMidiIn = (m) => heard.push(m);
await ed.watch(true);
const before = (await ed.state()).preset.on[dly];
out.send([0xB0, 1, 127]);                              // (A pressed, as the Chocolate sends it)
await sleep(120);
const after = (await ed.state()).preset.on[dly];
out.send([0xB0, 1, 0]);                                // (let go)
await sleep(120);
const released = (await ed.state()).preset.on[dly];
ok(sc.rc === 0 && sc.switches[sc0].sw[2].job === 1 && after === (before ? 0 : 1) && released === after,
   "CC 1 = 127, the Chocolate's A: its job in the scene, the DELAY switched; its release (CC 1 = 0) nothing");
ok(pushes.some((s) => s.preset.on[dly] === after) && heard.some((m) => m.type === "cc" && m.n1 === 1 && m.n2 === 127),
   "watched: STATE pushed with the DELAY switched, MIDI_IN CC 1 = 127");
out.send([0xC0, 3]);
await sleep(60);
st = await ed.state();
ok(st.slot === 3, `Program Change 3: preset ${st.slot + 1}`);
ok(early === 0 && sends > 150, `every message from the pedal came after its send() returned (${sends} sent)`);

// ---- 6. resetDemo: the factory presets again; persist off; a browser that keeps nothing ----
ed.close();
await resetDemo();
ok(!store.has(KEY) && access.inputs.size === 0, "resetDemo(): the flash kept wiped, the demo pedal running stopped");
access = await demoAccess();
ed = new Editor(access);
await ed.connect();
let list3 = await ed.list();
st = await ed.state();
ok(list3.every((s) => !s.saved) && st.slot === 0 && st.preset.name !== "DEMO TEST", "after resetDemo(): the factory presets");
ed.close();
access.close();
access = await demoAccess({ persist: false });
ed = new Editor(access);
await ed.connect();
const rc2 = await ed.save(5);
list3 = await ed.list();
ok(rc2 === 0 && list3[5].saved && !store.has(KEY), "persist: false: a save works, nothing kept in the browser");
ed.close();
access.close();
globalThis.localStorage = { getItem() { throw new Error("denied"); }, setItem() { throw new Error("denied"); }, removeItem() { throw new Error("denied"); } };
access = await demoAccess();
ed = new Editor(access);
const info3 = await ed.connect();
const rc3 = await ed.save(9);
ok(info3 && rc3 === 0 && (await ed.list())[9].saved, "a browser that refuses its storage: the demo runs all the same");
ed.close();
access.close();
globalThis.localStorage = storage;

console.log(failed ? `demo pedal: ${failed} FAILED` : "demo pedal: all ok");
process.exit(failed ? 1 : 0);
