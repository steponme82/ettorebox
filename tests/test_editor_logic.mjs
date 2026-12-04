// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket — the web editor's own logic, without a browser or a pedal: the Control Change map and the learned
// controls (docs/pxmidi.js) against docs/MIDI.md, and the model library and slot arithmetic (docs/pxlib.js) against
// the engine's rule (engine/px_dsp.c px_nam_model / px_nam_knob); TONE3000's key by site and its same-tab bookkeeping
// (docs/pxt3k.js), in a stand-in page address and session storage. Run by tests/run_tests.sh.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { webcrypto } from "node:crypto";
import { ccParam, ccOn, ccToggle, ccType, ccTarget, toCc, fromCc, typeToCc, typeFromCc, decode, learn, resolve, action, cleanMappings, NBLK, NPAR,
  pedalDst, pedalTarget, pedalLearn, switchMode, PEDAL_MAP_N, MAP_PRESS, MAP_EACH, MAP_VALUE, CC_NEXT, CC_PREV, CC_SCENE0, SCENES, presetEntry, sameTgt,
  PL_DUAL, plKind, dualOk, dualDefault, B_GATE, B_PITCH, B_SFX, MAP_HOLD, HOLD_MS, isHold, holdDst, switchJobs, entryTgt, pedalForget, expJob,
  pressMode } from "../docs/pxmidi.js";
import { cleanSceneName, Editor, NOTES, syncTop, usesNotes, noteName, encodePreset, presetFromJSON, presetToJSON, clonePreset, C, J, encodeSwitches, decodeSwitches, WAH_SPOTS, wahSpotOk } from "../docs/pxedit.js";
import { knobIndex, indexKnob, slotRef, presetSlot, retarget, usage, packedName, renamePacked, cleanSlotName, Library, pedalKey, planMove, smartName } from "../docs/pxlib.js";

const ROOT = fileURLToPath(new URL("..", import.meta.url));
const check = async (what, fn) => { await fn(); console.log(`${what.padEnd(76)} ok`); };

// ---- MIDI ----
await check("the Control Change map is the one docs/MIDI.md prints", () => {
  const md = readFileSync(`${ROOT}docs/MIDI.md`, "utf8");
  const rows = [...md.matchAll(/^\| (GATE|COMP|PITCH|SFX|DRIVE|AMP|CAB|EQ|MOD|DELAY|REVERB|SYN) \| (\d+) \| (\d+) \| (\d+) \| (\d+) \| (\d+) \| (\d+) \| (\d+) \|$/gm)];
  assert.equal(rows.length, NBLK);
  rows.forEach((r, b) => {
    assert.equal(ccOn(b), +r[2]); assert.equal(ccType(b), +r[3]);
    for (let k = 0; k < NPAR; k++) assert.equal(ccParam(b, k), +r[4 + k]);
  });
  assert.equal(ccToggle(5), 13);
});
await check("every number of the map is unique, and ccTarget is its inverse", () => {
  const seen = new Set([7]);
  for (let b = 0; b < NBLK; b++) {
    for (const [cc, t] of [[ccOn(b), { kind: "on", b }], [ccToggle(b), { kind: "toggle", b }], [ccType(b), { kind: "type", b }],
      ...Array.from({ length: NPAR }, (_, k) => [ccParam(b, k), { kind: "param", b, k }])]) {
      assert.ok(!seen.has(cc), `CC ${cc} twice`); seen.add(cc);
      assert.deepEqual(ccTarget(cc), t);
    }
  }
  assert.deepEqual(ccTarget(7), { kind: "master" });
  for (const free of [0, 6, 32, 38, 64, 98, 101, 120, 127]) assert.equal(ccTarget(free), null);
});
await check("values scale as the pedal's: 0..100 to 0..127 and back exactly", () => {
  for (let v = 0; v <= 100; v++) assert.equal(fromCc(toCc(v)), v);
  assert.equal(toCc(100), 127); assert.equal(fromCc(64), 50);
  for (const n of [1, 4, 9, 11]) for (let t = 0; t < n; t++) assert.equal(typeFromCc(typeToCc(t, n), n), t);
  assert.equal(typeFromCc(127, 9), 8);
});
await check("messages are decoded; SysEx and data bytes are not musical", () => {
  assert.deepEqual(decode([0xB2, 11, 99]), { type: "cc", ch: 3, cc: 11, value: 99 });
  assert.deepEqual(decode([0xC0, 51]), { type: "pc", ch: 1, program: 51 });
  assert.equal(decode([0xF8]).type, "clock");
  assert.equal(decode([0xF0, 0x7D, 0xF7]), null);
  assert.equal(decode([0x40, 0x10]), null);
  assert.equal(decode([]), null);
});
await check("a learned control: one control per target and one target per control, in its scope", () => {
  let m = learn([], { ch: 1, cc: 11 }, { kind: "param", b: 5, k: 1 }, null, "a");
  m = learn(m, { ch: 1, cc: 12 }, { kind: "param", b: 5, k: 1 }, null, "b");           // the target taught again
  assert.deepEqual(m.map((x) => x.id), ["b"]);
  m = learn(m, { ch: 1, cc: 12 }, { kind: "on", b: 9, mode: "toggle" }, null, "c");      // the control taught again
  assert.deepEqual(m.map((x) => x.id), ["c"]);
  m = learn(m, { ch: 1, cc: 12 }, { kind: "param", b: 10, k: 2 }, 4, "d");               // the same control, for preset 05 only
  assert.deepEqual(m.map((x) => x.id), ["c", "d"]);
  assert.deepEqual(resolve(m, { ch: 1, cc: 12 }, 4).map((x) => x.id), ["d"], "the preset's own wins in that preset");
  assert.deepEqual(resolve(m, { ch: 1, cc: 12 }, 3).map((x) => x.id), ["c"]);
  assert.deepEqual(resolve(m, { ch: 2, cc: 12 }, 3), [], "another channel is another control");
});
await check("what a learned control does: settings, switches (flip or follow), types, preset steps", () => {
  const ctx = { on: (b) => b === 9, ntypes: () => 8 };
  assert.deepEqual(action({ tgt: { kind: "param", b: 5, k: 1 } }, 127, ctx), { do: "param", b: 5, k: 1, v: 100 });
  assert.deepEqual(action({ tgt: { kind: "on", b: 9, mode: "toggle" } }, 127, ctx), { do: "on", b: 9, v: 0 });
  assert.equal(action({ tgt: { kind: "on", b: 9, mode: "toggle" } }, 0, ctx), null, "the release of a footswitch does nothing");
  assert.deepEqual(action({ tgt: { kind: "on", b: 9, mode: "follow" } }, 0, ctx), { do: "on", b: 9, v: 0 });
  assert.deepEqual(action({ tgt: { kind: "on", b: 2, mode: "follow" } }, 64, ctx), { do: "on", b: 2, v: 1 });
  assert.deepEqual(action({ tgt: { kind: "type", b: 9 } }, 127, ctx), { do: "type", b: 9, t: 7 });
  assert.deepEqual(action({ tgt: { kind: "preset", step: -1 } }, 100, ctx), { do: "preset", step: -1 });
  assert.equal(action({ tgt: { kind: "preset", step: 1 } }, 10, ctx), null);
});
await check("stored controls that are not well formed are dropped", () => {
  const good = { id: "a", src: { ch: 1, cc: 11 }, tgt: { kind: "param", b: 5, k: 1 }, slot: null };
  const list = [good, { src: { ch: 0, cc: 11 }, tgt: good.tgt, slot: null }, { src: good.src, tgt: { kind: "param", b: 12, k: 0 }, slot: null },
    { src: good.src, tgt: { kind: "on", b: 1 }, slot: null }, { src: good.src, tgt: { kind: "preset", step: 2 }, slot: null }, null, "x"];
  assert.deepEqual(cleanMappings(list), [good]);
  assert.deepEqual(cleanMappings("nonsense"), []);
});

// ---- slots ----
await check("MODEL and IR knobs: the engine's rule (v * n / 101), the knob at the middle of its span", () => {
  for (const n of [28, 8]) {
    for (let v = 0; v <= 100; v++) assert.equal(knobIndex(v, n), Math.floor(v * n / 101));
    for (let i = 0; i < n; i++) {
      const k = indexKnob(i, n);
      assert.equal(knobIndex(k, n), i);
      const span = Array.from({ length: 101 }, (_, v) => v).filter((v) => knobIndex(v, n) === i);
      assert.equal(k, (span[0] + span[span.length - 1]) >> 1);
    }
  }
  assert.equal(knobIndex(200, 28), 27); assert.equal(knobIndex(-3, 28), 0);
});
const cat = { blocks: [{ label: "GT", types: [{ name: "NOISE GATE" }] }, { label: "AMP", types: [{ name: "TWIN" }, { name: "NAM" }] }, { label: "CAB", types: [{ name: "4x12" }, { name: "USER IR" }] }] };
const preset = (ampType, model, cabType = 0, ir = 0) => ({ name: "P", on: [1, 1, 1], type: [0, ampType, cabType], p: [[0, 0, 0, 0, 0], [model, 50, 50, 50, 50], [ir, 0, 0, 0, 0]], order: [0, 1, 2] });
await check("which slot a preset plays, which presets play a slot, and a preset following its slot", () => {
  const nam = slotRef(cat, "nam", 12, 16), ir = slotRef(cat, "ir", 0, 8);
  assert.deepEqual([nam.b, nam.t, nam.n], [1, 1, 28]);
  assert.equal(slotRef({ blocks: [{ label: "AMP", types: [{ name: "TWIN" }] }] }, "nam", 12, 16), null, "a firmware without NAM");
  const u3 = preset(1, indexKnob(12 + 3, 28));
  assert.equal(presetSlot(u3, nam), 3);
  assert.equal(presetSlot(preset(1, indexKnob(4, 28)), nam), -8, "a factory model is no user slot");
  assert.equal(presetSlot(preset(0, indexKnob(15, 28)), nam), -1, "another amp type plays no model");
  assert.equal(presetSlot(preset(0, 0, 1, indexKnob(5, 8)), ir), 5);
  const bank = [{ saved: true, preset: u3 }, { saved: false, preset: u3 }, undefined, { saved: true, preset: preset(1, indexKnob(12, 28)) }, { saved: true, preset: u3 }];
  assert.deepEqual([...usage(bank, nam)], [[3, [0, 4]], [0, [3]]], "saved presets only; holes are skipped");
  const moved = retarget(u3, nam, new Map([[3, 0]]));
  assert.equal(presetSlot(moved, nam), 0);
  assert.equal(u3.p[1][0], indexKnob(15, 28), "the original is not touched");
  assert.equal(retarget(u3, nam, new Map([[5, 0]])), null);
});
await check("a stored file's name: read, cleaned, changed without touching its data", () => {
  const b = new Uint8Array(96); b.set([..."PLEXI LEAD"].map((c) => c.charCodeAt(0)), 8); b[70] = 9;
  assert.equal(packedName(b), "PLEXI LEAD");
  assert.equal(cleanSlotName("  my plexi é lead long "), "MY PLEXI ?");
  const r = renamePacked(b, "My Twin");
  assert.equal(packedName(r), "MY TWIN"); assert.equal(r[70], 9); assert.equal(r[18], 0);
  assert.equal(packedName(b), "PLEXI LEAD");
});
await check("the library (in memory here): no duplicate of the same data, links to the pedal's slots", async () => {
  const lib = await Library.open({});
  assert.equal(lib.persistent, false);
  const bytes = (seed) => { const b = new Uint8Array(96); b[64] = seed; return b; };
  const a = await lib.add({ kind: "nam", name: "ONE", bytes: bytes(1), source: { from: "file", file: "one.nam" } });
  const twin = await lib.add({ kind: "nam", name: "ONE AGAIN", bytes: bytes(1), source: { from: "file", file: "copy.nam" } });
  assert.equal(twin.id, a.id);
  const b = await lib.add({ kind: "nam", name: "TWO", bytes: bytes(2) });
  await lib.add({ kind: "ir", name: "CAB", bytes: bytes(3) });
  assert.deepEqual((await lib.all("nam")).map((e) => e.name), ["ONE", "TWO"]);
  lib.setLink("PocketX", "nam", 0, a.id); lib.setLink("PocketX", "nam", 2, b.id); lib.setLink("PocketX", "nam", 5, "gone");
  const held = await lib.onPedal("PocketX", "nam", [{ slot: 0, used: true, name: "ONE" }, { slot: 2, used: true, name: "RENAMED" }, { slot: 5, used: true, name: "X" }, { slot: 6, used: false, name: "" }]);
  assert.deepEqual([...held.keys()], [0], "a slot that no longer reads the entry's name is not that entry any more");
  assert.deepEqual(lib.links("PocketX", "nam"), { 0: a.id });
  assert.deepEqual(lib.links("BlackBox", "nam"), {});
  await lib.remove(a.id);
  assert.equal(await lib.get(a.id), null);
  assert.equal(pedalKey("PocketX_940"), "PocketX");
});
await check("moving a slot's file: to an empty slot, two changing places, and what cannot move", () => {
  const A = { id: "a" }, B = { id: "b" }, held = new Map([[0, A], [1, B]]), used = (s) => s === 0 || s === 1 || s === 2;
  let p = planMove(0, 4, held, used);
  assert.deepEqual(p.writes, [[4, A], [0, null]]); assert.deepEqual([...p.map], [[0, 4]]);
  p = planMove(0, 1, held, used);
  assert.deepEqual(p.writes, [[1, A], [0, B]]); assert.deepEqual([...p.map], [[0, 1], [1, 0]]);
  assert.ok(planMove(2, 4, held, used).error, "a file the library does not hold cannot move");
  assert.ok(planMove(0, 2, held, used).error, "nor change places with one it does not hold");
  assert.deepEqual(planMove(0, 0, held, used).writes, []);
});
// ---- TONE3000 (docs/pxt3k.js): the key by site, and what the editor's tab keeps for t3k.html when no second window opens ----
{
  if (!globalThis.crypto) globalThis.crypto = webcrypto;
  const store = new Map();
  globalThis.sessionStorage = { getItem: (k) => (store.has(k) ? store.get(k) : null), setItem: (k, v) => { store.set(k, String(v)); }, removeItem: (k) => { store.delete(k); } };
  const at = (href) => { const u = new URL(href); globalThis.location = { href: u.href, origin: u.origin, pathname: u.pathname, assigned: null, assign(x) { this.assigned = x; } }; };
  const FORK = "t3k_pub_dlDUT4gBuF5xAs0MpjZHnU7EeQ09DESn", EDITOR = "https://steponme82.github.io/openpocket/editor.html#models";
  at(EDITOR);
  const t = await import("../docs/pxt3k.js");
  const ask = (o) => sessionStorage.setItem("openpocket-t3k", JSON.stringify({ state: "S1", verifier: "V1", client: FORK, back: EDITOR, at: Date.now(), ...o }));
  await check("TONE3000: the fork's site uses its own key, every other site the project's", () => {
    assert.equal(t.t3kClientFor("https://steponme82.github.io"), FORK);
    for (const o of ["https://isod89.github.io", "http://127.0.0.1:8765", "http://localhost:8765", "https://steponme82.github.io.example.com"]) assert.equal(t.t3kClientFor(o), t.T3K_CLIENT_ID);
    assert.equal(t.t3kRedirect(), "https://steponme82.github.io/openpocket/t3k.html", "the redirect registered for the fork's key");
  });
  await check("TONE3000 in this tab: the Select page with this site's key, the S256 of the verifier kept", async () => {
    await t.t3kSelectHere(EDITOR);
    const u = new URL(location.assigned), p = JSON.parse(sessionStorage.getItem("openpocket-t3k"));
    assert.equal(u.origin + u.pathname, "https://www.tone3000.com/api/v1/oauth/authorize");
    assert.equal(u.searchParams.get("client_id"), FORK);
    assert.equal(u.searchParams.get("redirect_uri"), "https://steponme82.github.io/openpocket/t3k.html");
    assert.equal(u.searchParams.get("prompt"), "select_tone");
    assert.equal(u.searchParams.get("state"), p.state);
    assert.equal(u.searchParams.get("code_challenge_method"), "S256");
    const s256 = Buffer.from(await crypto.subtle.digest("SHA-256", new TextEncoder().encode(p.verifier))).toString("base64url");
    assert.equal(u.searchParams.get("code_challenge"), s256);
    assert.equal(p.client, FORK);
    assert.equal(p.back, EDITOR);
  });
  await check("t3k.html in that tab: the answer checked against the request, which is used once", () => {
    const p = JSON.parse(sessionStorage.getItem("openpocket-t3k"));
    at("https://steponme82.github.io/openpocket/t3k.html");
    assert.deepEqual(t.t3kHere({ code: "C", state: p.state, tone_id: "42" }), { code: "C", tone_id: "42", verifier: p.verifier, client: FORK, back: EDITOR });
    assert.equal(sessionStorage.getItem("openpocket-t3k"), null);
    assert.equal(t.t3kHere({ code: "C", state: p.state, tone_id: "42" }), null, "no request: the page was opened some other way");
  });
  await check("t3k.html: a wrong state, an old request, a cancel, no tone: nothing signed in, back to the editor", () => {
    ask(); assert.match(t.t3kHere({ code: "C", state: "S2", tone_id: "42" }).error, /did not send/);
    assert.equal(sessionStorage.getItem("openpocket-t3k"), null, "a wrong state uses the request up too");
    ask({ at: Date.now() - 31 * 60000 }); assert.match(t.t3kHere({ code: "C", state: "S1", tone_id: "42" }).error, /old one/);
    ask(); assert.equal(t.t3kHere({ state: "S1", error: "access_denied" }).error, "cancelled");
    ask(); assert.equal(t.t3kHere({ code: "C", state: "S1", canceled: "true" }).error, "cancelled");
    ask(); assert.equal(t.t3kHere({ state: "S1" }).error, "no tone was chosen");
    ask(); assert.equal(t.t3kHere({ state: "S1", error: "server_error" }).error, "TONE3000: server_error");
    ask({ back: "https://example.com/x" }); assert.equal(t.t3kHere({ code: "C", state: "S1", tone_id: "1" }).back, EDITOR, "back only to this site");
    ask({ verifier: 7 }); assert.equal(t.t3kHere({ code: "C", state: "S1", tone_id: "1" }), null, "a damaged request is no request");
  });
  await check("t3k.html's note to the editor: read once", () => {
    t.t3kNote({ captures: [{ name: "PLEXI", bytes: "AA==", detail: "", source: { from: "tone3000" } }] });
    assert.equal(t.t3kNoteRead().captures[0].name, "PLEXI");
    assert.equal(t.t3kNoteRead(), null);
  });
}
// ---- test build 39: controls learned on the pedal (firmware/px_midi.h mid_map; px_midi_map_in) ----
{
  assert.deepEqual(pedalDst({ kind: "on", b: 7 }), { dst: 15, value: false });                    // a block: its flip number
  assert.deepEqual(pedalDst({ kind: "preset", step: -1 }), { dst: CC_PREV, value: false });
  assert.deepEqual(pedalDst({ kind: "param", b: 9, k: 0 }), { dst: ccParam(9, 0), value: true });
  assert.equal(pedalTarget(118).kind, "next"); assert.equal(pedalTarget(117).kind, "exp"); assert.equal(pedalTarget(15).kind, "toggle");
  assert.equal(switchMode([127, 0]), MAP_PRESS);                     // 127, then 0 when let go
  assert.equal(switchMode([127]), MAP_EACH);                         // one message a press
  assert.equal(switchMode([0]), MAP_EACH);                           // an alternating switch caught going off
  const empty = new Array(PEDAL_MAP_N).fill(null);
  let t = pedalLearn(empty, 80, { kind: "on", b: 7 }, MAP_PRESS);
  assert.deepEqual(t[0], { src: 80, dst: 15, mode: MAP_PRESS });
  t = pedalLearn(t, 81, { kind: "param", b: 7, k: 0 }, MAP_EACH);  // a knob: always by its value
  assert.equal(t[1].mode, MAP_VALUE);
  t = pedalLearn(t, 80, { kind: "on", b: 9 }, MAP_EACH);           // the same controller number again: it moves, one meaning
  assert.equal(t.filter((e) => e && e.src === 80).length, 1);
  assert.equal(t.find((e) => e && e.src === 80).dst, 17);
  const full = new Array(PEDAL_MAP_N).fill(0).map((_, i) => ({ src: i, dst: 8, mode: 0 }));
  assert.equal(pedalLearn(full, 100, { kind: "on", b: 0 }, MAP_PRESS), null);   // full: nothing learned
  assert.equal(pedalLearn(empty, 128, { kind: "on", b: 0 }, MAP_PRESS), null);  // not a controller number
  assert.equal(CC_NEXT, 118);
}
// ---- editor protocol 6 (test builds 46 to 49): scenes as a target, a preset's own controls (px_midi.h mid_pl) ----
await check("scenes: CC 65 to 68 recall SCENE 1 to 4, learnable on the pedal and on this page", () => {
  assert.equal(CC_SCENE0, 65); assert.equal(SCENES, 4);
  assert.deepEqual(pedalDst({ kind: "scene", n: 3 }), { dst: 68, value: false });
  assert.deepEqual(pedalTarget(66), { kind: "scene", n: 1 });
  assert.equal(pedalTarget(69), null);                                // (not a scene, nor anything else of the pedal's)
  assert.deepEqual(action({ tgt: { kind: "scene", n: 2 } }, 127, {}), { do: "scene", n: 2 });
  assert.equal(action({ tgt: { kind: "scene", n: 2 } }, 0, {}), null);   // a switch's release: nothing
  assert.ok(sameTgt({ kind: "scene", n: 1 }, { kind: "scene", n: 1 }) && !sameTgt({ kind: "scene", n: 1 }, { kind: "scene", n: 2 }));
  const kept = cleanMappings([{ id: "a", src: { ch: 1, cc: 20 }, tgt: { kind: "scene", n: 3 }, slot: null },
    { id: "b", src: { ch: 1, cc: 21 }, tgt: { kind: "scene", n: 4 }, slot: null }]);
  assert.deepEqual(kept.map((m) => m.id), ["a"]);                      // (a fifth scene is dropped)
  const t = pedalLearn(new Array(PEDAL_MAP_N).fill(null), 20, { kind: "scene", n: 0 }, MAP_PRESS);
  assert.deepEqual(t[0], { src: 20, dst: 65, mode: MAP_PRESS });
});
await check("a scene's name: 8 characters of ASCII 32..126 (3 for a pedal before protocol 11), in capitals (docs/pxedit.js cleanSceneName)", () => {
  assert.equal(cleanSceneName("chorus"), "CHORUS");
  assert.equal(cleanSceneName("ritornello"), "RITORNEL");
  assert.equal(cleanSceneName("chorus", 3), "CHO");
  assert.equal(cleanSceneName(" v1 "), "V1");
  assert.equal(cleanSceneName("\u00e92b"), "2B");                       // (what the pedal cannot draw is left out)
  assert.equal(cleanSceneName("a b c", 3), "A B");
  assert.equal(cleanSceneName("a b c d e"), "A B C D");
  assert.equal(cleanSceneName(""), ""); assert.equal(cleanSceneName(null), "");
});
await check("a two-job pedal (protocol 7): a pedal on a block's setting, not the GATE's, never a switch; its kind is the mode's low bits", () => {
  assert.equal(PL_DUAL, 0x40); assert.equal(plKind(MAP_VALUE | PL_DUAL), MAP_VALUE); assert.equal(plKind(MAP_EACH), MAP_EACH);
  assert.ok(dualOk({ dst: ccParam(B_SFX, 0), mode: MAP_VALUE | PL_DUAL }));
  assert.ok(dualOk({ dst: ccParam(9, 2), mode: MAP_VALUE }));               // (the delay's: may have it)
  assert.ok(!dualOk({ dst: ccParam(B_GATE, 2), mode: MAP_VALUE }));          // (PRESET LVL: the preset's own level)
  assert.ok(!dualOk({ dst: ccToggle(B_SFX), mode: MAP_PRESS }));             // (a switch)
  assert.ok(!dualOk({ dst: CC_SCENE0, mode: MAP_VALUE }));                   // (not a setting)
  assert.ok(dualDefault(B_SFX, "WAH", 0) && dualDefault(B_SFX, "AUTO WAH", 3) && dualDefault(B_PITCH, "WHAMMY", 3));
  assert.ok(!dualDefault(B_SFX, "WAH", 3) && !dualDefault(B_SFX, "ENVELOPE WAH", 3) && !dualDefault(B_PITCH, "OCTAVER", 3) && !dualDefault(9, "WAH", 0));
});
await check("VOL PEDAL (MAP's last byte, bit 4) is sent to a protocol 7 pedal only: a test build 50 one refuses it", async () => {
  const sent = [];
  const reply = [0, 0, 10, 0, PEDAL_MAP_N, ...new Array(PEDAL_MAP_N * 4).fill(0), 0, 0, 0x10];
  const ed = new Editor({ inputs: new Map(), outputs: new Map() });
  ed.request = async (cmd, a) => { sent.push(a); return reply; };
  const more = { tone: 0, pickup: 0, view: 0, sceneWins: false, feetPresets: false, volAt: 1 }, usb = { send: 0, ret: 0, cut: false };
  ed.info = { proto: 6 };
  await ed.setPedalMap(false, new Array(PEDAL_MAP_N).fill(null), 0, false, 0, 0, usb, more);
  ed.info = { proto: 7 };
  const r = await ed.setPedalMap(false, new Array(PEDAL_MAP_N).fill(null), 0, false, 0, 0, usb, more);
  assert.equal(sent[0][sent[0].length - 1] & 0x10, 0);
  assert.equal(sent[1][sent[1].length - 1] & 0x10, 0x10);
  assert.equal(r.more.volAt, 1);
});
await check("a preset's own control: a switch by how it pressed, a pedal on a setting from 0 at the heel to 100 at the toe", () => {
  assert.deepEqual(presetEntry(30, { kind: "param", b: 7, k: 1 }, MAP_PRESS), { src: 30, dst: ccParam(7, 1), mode: MAP_VALUE, lo: 0, hi: 100, clo: 0, chi: 127 });
  assert.deepEqual(presetEntry(31, { kind: "on", b: 9 }, MAP_EACH), { src: 31, dst: 17, mode: MAP_EACH, lo: 0, hi: 100, clo: 0, chi: 127 });
  assert.equal(presetEntry(32, { kind: "scene", n: 2 }, MAP_PRESS).dst, 67);
  assert.equal(presetEntry(128, { kind: "on", b: 0 }, MAP_PRESS), null);
  assert.equal(presetEntry(5, { kind: "nothing" }, MAP_PRESS), null);
});
// ---- after beta 55: HOLD, a learned switch's fourth mode; the phone's LIVE page (docs/edlive.js) reads the tables so ----
await check("HOLD: mode 3 on a scene, a flip, a preset step or a tap; one hold and one other entry a number", () => {
  assert.equal(MAP_HOLD, 3); assert.equal(HOLD_MS, 600);
  assert.ok(isHold(MAP_HOLD) && !isHold(MAP_PRESS) && !isHold(MAP_EACH) && !isHold(MAP_VALUE | PL_DUAL));
  assert.ok(holdDst(65) && holdDst(68) && holdDst(ccToggle(9)) && holdDst(CC_NEXT) && holdDst(CC_PREV) && holdDst(116));
  assert.ok(!holdDst(ccParam(9, 0)) && !holdDst(20 + 9) && !holdDst(117) && !holdDst(64) && !holdDst(7));   // (a value, an on/off number, the pedal)
  const empty = new Array(PEDAL_MAP_N).fill(null);
  let t = pedalLearn(empty, 20, { kind: "on", b: 4 }, MAP_PRESS);
  t = pedalLearn(t, 20, { kind: "scene", n: 0 }, MAP_HOLD);                 // the same number held: beside its press
  assert.deepEqual(t.filter(Boolean), [{ src: 20, dst: ccToggle(4), mode: MAP_PRESS }, { src: 20, dst: 65, mode: MAP_HOLD }]);
  t = pedalLearn(t, 20, { kind: "scene", n: 1 }, MAP_HOLD);                 // held again: the hold moves, the press stays
  assert.deepEqual(t.filter(Boolean).map((e) => [e.dst, e.mode]), [[ccToggle(4), MAP_PRESS], [66, MAP_HOLD]]);
  t = pedalLearn(t, 20, { kind: "tap" }, MAP_EACH);                         // a press again: the press moves, the hold stays
  assert.deepEqual(t.filter(Boolean).map((e) => [e.dst, e.mode]).sort(), [[116, MAP_EACH], [66, MAP_HOLD]].sort());
  assert.equal(pedalLearn(empty, 21, { kind: "master" }, MAP_HOLD)[0].mode, MAP_VALUE);   // a value: never a hold
  assert.deepEqual(pedalForget(t, 20, true).filter(Boolean).map((e) => e.mode), [MAP_EACH]);
  assert.deepEqual(pedalForget(t, 20, false).filter(Boolean).map((e) => e.mode), [MAP_HOLD]);
  assert.deepEqual(presetEntry(20, { kind: "preset", step: 1 }, MAP_HOLD), { src: 20, dst: CC_NEXT, mode: MAP_HOLD, lo: 0, hi: 100, clo: 0, chi: 127 });
  assert.equal(presetEntry(20, { kind: "param", b: 9, k: 1 }, MAP_HOLD).mode, MAP_VALUE);
});
await check("a switch's jobs, as the pedal looks them up: each kind the preset's own, else every preset's", () => {
  const map = [{ src: 20, dst: ccToggle(4), mode: MAP_PRESS }, { src: 20, dst: 65, mode: MAP_HOLD }, { src: 21, dst: 66, mode: MAP_HOLD }, null];
  const pl = [{ src: 21, dst: ccToggle(9), mode: MAP_EACH, lo: 0, hi: 100, clo: 0, chi: 127 },
    { src: 20, dst: 67, mode: MAP_HOLD, lo: 0, hi: 100, clo: 0, chi: 127 }];
  let j = switchJobs(20, pl, map);                                          // its press every preset's, its hold the preset's own
  assert.ok(j.press.dst === ccToggle(4) && !j.pressOwn && j.hold.dst === 67 && j.holdOwn && j.own && j.learned);
  j = switchJobs(21, pl, map);                                              // its press the preset's own, its hold every preset's
  assert.ok(j.press.dst === ccToggle(9) && j.pressOwn && j.hold.dst === 66 && !j.holdOwn);
  j = switchJobs(21, [], map);                                              // elsewhere: only a hold (a press: the pedal's own number)
  assert.ok(!j.own && j.learned && j.press === null && j.hold.dst === 66);
  j = switchJobs(22, pl, map);
  assert.ok(!j.learned && j.press === null && j.hold === null);
  assert.deepEqual(entryTgt({ dst: ccToggle(4) }), { kind: "on", b: 4 });
  assert.deepEqual(entryTgt({ dst: 20 + 4 }), { kind: "on", b: 4 });       // (its on/off number: the same block)
  assert.deepEqual(entryTgt({ dst: CC_PREV }), { kind: "preset", step: -1 });
  assert.deepEqual(entryTgt({ dst: 67 }), { kind: "scene", n: 2 });
  assert.equal(entryTgt({ dst: 69 }), null);
  assert.deepEqual(pedalDst({ kind: "master" }), { dst: 7, value: true });
  assert.deepEqual(pedalDst({ kind: "exp" }), { dst: 117, value: true });
});
await check("a switch learned by how it was pressed, as the pedal's learn: let go after 0.6 s a hold, sooner a press, never: latching", () => {
  assert.equal(pressMode([127, 0], [0, 150]), MAP_PRESS);
  assert.equal(pressMode([127, 0], [0, 599]), MAP_PRESS);
  assert.equal(pressMode([127, 0], [0, 600]), MAP_HOLD);
  assert.equal(pressMode([127, 127, 0], [0, 100, 1900]), MAP_HOLD);        // (held past the window, its release waited for)
  assert.equal(pressMode([127], [0]), MAP_EACH);                            // one message a press: it latches
  assert.equal(pressMode([0], [0]), MAP_EACH);                              // a latching switch caught going off
});
await check("PL forget (beta 55): a fourth byte forgets only a control's hold (1) or its other entry (0); none, both", async () => {
  const sent = [], ed = new Editor({ inputs: new Map(), outputs: new Map() });
  ed.request = async (cmd, a) => { sent.push(a); return [0, a[0], 0, 64, 0]; };
  await ed.presetForget(3, 20);
  await ed.presetForget(3, 20, true);
  await ed.presetForget(3, 20, false);
  assert.deepEqual(sent, [[3, 2, 20], [3, 2, 20, 1], [3, 2, 20, 0]]);
});
await check("the expression pedal's job: CC 117's own, a learned setting, a two-job pedal by its block's on/off", () => {
  const off = () => false, names = (o) => (b) => o[b] || "X";
  // CC 117, nothing learned: a WHAMMY that is on, else a WAH or an AUTO WAH that is on, else the volume
  assert.equal(expJob(117, [], [], (b) => b === B_PITCH || b === B_SFX, names({ [B_PITCH]: "WHAMMY", [B_SFX]: "WAH" })).job, "whammy");
  assert.equal(expJob(117, [], [], (b) => b === B_SFX, names({ [B_PITCH]: "WHAMMY", [B_SFX]: "AUTO WAH" })).job, "wah");
  assert.equal(expJob(117, [], [], off, names({ [B_SFX]: "WAH" })).job, "volume");
  assert.equal(expJob(117, [], [], (b) => b === B_SFX, names({ [B_SFX]: "ENVELOPE WAH" })).job, "volume");
  assert.equal(expJob(117, [], [], off, names({})).from, "pedal");
  // a preset's own two-job pedal on the WAH's PEDAL: the setting with SFX on, the volume with it off
  const dual = [{ src: 4, dst: ccParam(B_SFX, 0), mode: MAP_VALUE | PL_DUAL, lo: 0, hi: 100, clo: 0, chi: 127 }];
  let x = expJob(4, dual, [], (b) => b === B_SFX, names({ [B_SFX]: "WAH" }));
  assert.ok(x.from === "own" && x.job === "param" && x.dual && x.b === B_SFX && x.k === 0);
  x = expJob(4, dual, [], off, names({ [B_SFX]: "WAH" }));
  assert.ok(x.job === "volume" && x.dual);
  // every preset's: MASTER; CC 117 learned onto a setting is that setting's
  assert.equal(expJob(4, [], [{ src: 4, dst: 7, mode: MAP_VALUE }], off, names({})).job, "master");
  x = expJob(117, [], [{ src: 117, dst: ccParam(9, 2), mode: MAP_VALUE }], off, names({}));
  assert.ok(x.from === "every" && x.job === "param" && !x.dual && x.b === 9 && x.k === 2);
  // a number the pedal does not read, or one with only a hold: nothing
  assert.equal(expJob(3, [], [], off, names({})).job, "none");
  assert.equal(expJob(3, [], [{ src: 3, dst: 65, mode: MAP_HOLD }], off, names({})).job, "none");
});
// ---- test build 40: a name a player reads for a TONE3000 capture (docs/pxlib.js smartName) ----
{
  assert.equal(smartName("Vox AC30 Top Boost", "VX"), "VOX AC30 VX");
  assert.equal(smartName("Fender Deluxe Reverb", "FD"), "FENDER FD");
  assert.equal(smartName("Marshall JCM800 2203 capture pack", "CH1"), "JCM800 CH1");   // a first word too long is passed over
  assert.equal(smartName("Klon Centaur", "Gain 2"), "KLON GAIN 2");
  assert.equal(smartName("", "VX"), "VX");
  assert.equal(smartName("NAM A2 Pack", "G6"), "G6");                               // words that name nothing are left out
  assert.equal(smartName("Friedman BE-100", ""), "FRIEDMAN");
  assert.equal(smartName("", ""), "MODEL");
  for (const [t, m] of [["A very long title of many words", "and a long model name"], ["X", "Y"]]) assert.ok(smartName(t, m).length <= 11);
}
// ---- ettorebox beta 55 (protocol 9): note values and Tap tempo ----
await check("note values: each setting's top as the engine's (px_sync_top), their names", () => {
  assert.equal(NOTES.length, 11); assert.equal(noteName(101), "1/16"); assert.equal(noteName(105), "1/8."); assert.equal(noteName(111), "4 BARS");
  for (let t = 0; t < 8; t++) assert.equal(syncTop(9, t, 0), 108);                     // every delay: to 1/2
  [0, 2, 3, 4, 5, 6, 7, 8, 10].forEach((t) => assert.equal(syncTop(8, t, 0), 111));     // the modulations with a RATE
  assert.equal(syncTop(8, 1, 0), 100); assert.equal(syncTop(8, 9, 0), 100);           // DIMENSION's MODE, ROTARY's SPEED
  assert.equal(syncTop(3, 1, 0), 111); assert.equal(syncTop(3, 4, 0), 106); assert.equal(syncTop(3, 0, 0), 100);
  assert.equal(syncTop(9, 0, 1), 100); assert.equal(syncTop(10, 0, 0), 100);
});
await check("a preset with a note value its model plays keeps the tempo; the bytes keep note values for protocol 9 only", () => {
  const q = { name: "T", on: Array(12).fill(0), type: Array(12).fill(0), p: Array.from({ length: 12 }, () => [50, 50, 50, 50, 50]), order: [...Array(12).keys()] };
  assert.equal(usesNotes(q), false);
  q.type[8] = 9; q.p[8][0] = 105; assert.equal(usesNotes(q), false);                  // (ROTARY's: kept, not played)
  q.p[9][0] = 104; assert.equal(usesNotes(q), true);
  const at = 14 + 12 + 12 + 9 * 5;                                                     // (DLY's TIME in the 110 bytes)
  assert.equal(encodePreset(q, 12, 5, true)[at], 104); assert.equal(encodePreset(q, 12, 5, false)[at], 100);
  q.p[9][1] = 120; assert.equal(encodePreset(q, 12, 5, true)[at + 1], 100);           // (FDBK: 100 at most)
  assert.equal(clonePreset({ ...q, tempo: 97 }).tempo, 97);
});
await check("a switch learned as Tap tempo: the pedal's CC 116, a press only, kept in the page's mappings", () => {
  assert.deepEqual(pedalDst({ kind: "tap" }), { dst: 116, value: false });
  assert.deepEqual(pedalTarget(116), { kind: "tap" });
  assert.deepEqual(action({ tgt: { kind: "tap" } }, 127, {}), { do: "tap" });
  assert.equal(action({ tgt: { kind: "tap" } }, 0, {}), null);
  assert.equal(cleanMappings([{ src: { ch: 1, cc: 20 }, tgt: { kind: "tap" }, slot: null }]).length, 1);
});
// ---- ettorebox beta 60 (protocol 12): the Chocolate's long presses in GLOBALS; INFO's catalogue fingerprint, the catalogue kept
// under it (docs/pxedit.js); a stand-in pedal answering the requests, a Storage stand-in whose keys are its own properties ----
const zstr = (t) => [...t].map((c) => c.charCodeAt(0)).concat(0);
const storage = (ls) => new Proxy({}, {
  get: (_, k) => (k === "getItem" ? (x) => (ls.has(x) ? ls.get(x) : null) : k === "setItem" ? (x, v) => { ls.set(x, String(v)); }
    : k === "removeItem" ? (x) => { ls.delete(x); } : ls.get(k)),
  ownKeys: () => [...ls.keys()],
  getOwnPropertyDescriptor: (_, k) => (ls.has(k) ? { value: ls.get(k), enumerable: true, configurable: true, writable: true } : undefined),
});
await check("INFO (protocol 12): the 3 bytes after the name's length are the catalogue's fingerprint (base 36); a pedal before: none", async () => {
  const conn = async (tail) => {
    const input = { name: "ettorebox", state: "connected", onmidimessage: null, open: async () => {} };
    const output = { name: "ettorebox", open: async () => {}, send: (b) => {
      const rep = b[4] === C.INFO ? [12, ...zstr("v42 FX15"), ...zstr("BlackBox_942"), 12, 5, 52, 13, ...tail] : [];
      setTimeout(() => input.onmidimessage({ data: Uint8Array.from([0xF0, 0x7D, 0x4F, 0x50, b[4], ...rep, 0xF7]) }), 1);
    } };
    const ed = new Editor({ inputs: new Map([["i", input]]), outputs: new Map([["o", output]]) });
    return ed.connect();
  };
  const a = await conn([0x55, 0x2A, 0x7F]), b = await conn([]);
  assert.equal(a.proto, 12); assert.equal(a.nameMax, 13);
  assert.equal(a.cat, (0x55 | 0x2A << 7 | 0x7F << 14).toString(36));
  assert.equal(b.cat, undefined, "no fingerprint: none");
});
await check("GLOBALS (protocol 12): the long presses after the boost's byte (127 OFF); none from a pedal before; sent to a pedal of 12 only", async () => {
  const g65 = [1, 2, 3, 4, 127, 0, 127, 0, 0, 127, 127, 127, 127, ...new Array(52).fill(0)];   // (A-D, EXP CC OFF, heel, toe, boost switch,
  const sent = [], ed = new Editor({ inputs: new Map(), outputs: new Map() });                // flags, the 4 starting points, 52 boosts)
  let reply = [0, ...g65, 0, 51, 127, 53, 54];
  ed.request = async (cmd, a) => { sent.push({ cmd, a }); return reply; };
  ed.info = { proto: 12 };
  assert.ok(ed.hasLong);
  let g = await ed.globals();
  assert.deepEqual(g.long, [51, null, 53, 54]); assert.equal(g.expCc, null); assert.equal(g.boostOn, false); assert.deepEqual(g.choc, [1, 2, 3, 4]);
  await ed.setGlobals({ ...g, long: [60, null, 0, 125] });
  assert.equal(sent.at(-1).cmd, C.GLOBALS); assert.equal(sent.at(-1).a.length, 65 + 1 + 4);
  assert.deepEqual(sent.at(-1).a.slice(66), [60, 127, 0, 125], "after the boost's byte, OFF as 127");
  await ed.setGlobals({ ...g, long: null });
  assert.equal(sent.at(-1).a.length, 66, "none given: none sent (the pedal keeps its own)");
  ed.info = { proto: 11 };
  assert.ok(!ed.hasLong);
  await ed.setGlobals({ ...g, long: [60, null, 0, 125] });
  assert.equal(sent.at(-1).a.length, 66, "a pedal before protocol 12 gets the 66 bytes it knows");
  reply = [0, ...g65, 1];
  g = await ed.globals();
  assert.equal(g.long, null); assert.equal(g.boostOn, true);
});
await check("GLOBALS (protocol 13): the base switches after the long presses, a job's fourth bit in byte 22; sent to a pedal of 13 only", async () => {
  const g65 = [1, 2, 3, 4, 127, 0, 127, 0, 0, 127, 127, 127, 127, ...new Array(52).fill(0)];
  // the pedal's base: FOOT L BOOST (8: 0 in bits 4-6, bit 0 of byte 22), FOOT R TAP, D on block 3's second setting 70 / 20 (11),
  // the pedal on block 3's first, two jobs (0x40), heel 10, toe 90
  const wire = [0 << 4, 0, 0, 4 << 4, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, (11 & 7) << 4 | 3, 70, 20, 2 << 4 | 3, 0x40, 10, 90, 1 | 1 << 5, 0];
  const sent = [], ed = new Editor({ inputs: new Map(), outputs: new Map() });
  ed.request = async (cmd, a) => { sent.push({ cmd, a }); return [0, ...g65, 0, 51, 52, 53, 54, ...wire]; };
  ed.info = { proto: 13 };
  assert.ok(ed.hasBase && ed.hasLong);
  const g = await ed.globals();
  assert.deepEqual(g.base.sw.map((x) => x.job), [J.BOOST, J.TAP, 0, 0, 0, J.SET + 1]);
  assert.deepEqual(g.base.sw[5], { job: 11, block: 3, a: 70, b: 20 });
  assert.deepEqual(g.base.exp, { job: 2, block: 3, k: 0, dual: true, heel: 10, toe: 90 });
  assert.deepEqual(encodeSwitches(g.base), wire, "the table back as it came");
  await ed.setGlobals({ ...g, boostSw: 3 });
  assert.equal(sent.at(-1).a.length, 65 + 1 + 4 + 24); assert.deepEqual(sent.at(-1).a.slice(70), wire, "the base after the long presses");
  assert.equal(sent.at(-1).a[7], 0, "no boost switch to a pedal of 13 (the boost a job)");
  ed.info = { proto: 12 };
  assert.ok(!ed.hasBase);
  await ed.setGlobals({ ...g, boostSw: 3 });
  assert.equal(sent.at(-1).a.length, 70, "a pedal of 12: the long presses, no base"); assert.equal(sent.at(-1).a[7], 3, "its boost switch");
  // every job 0..14 through the wire and back, the fourth bit of each switch its own
  for (let j = 0; j < 15; j++) {
    const t = { sw: Array.from({ length: 6 }, (_, i) => ({ job: (j + i) % 15, block: i, a: 10 * i, b: 100 - i })), exp: { job: 1, block: 0, k: 0, dual: false, heel: 0, toe: 100 } };
    assert.deepEqual(decodeSwitches(encodeSwitches(t)).sw, t.sw, `jobs from ${j}`);
  }
  assert.equal(decodeSwitches([...new Array(22).fill(0x10), 0, 0]).sw[0].job, 1, "a pedal before 13: byte 22 is 0, a job of 3 bits");
});
await check("GLOBALS (protocol 14): the Chocolate by Bluetooth and the double taps' buttons in one byte after the base; sent to a pedal of 14 only", async () => {
  const g65 = [1, 2, 3, 4, 127, 0, 127, 0, 0, 127, 127, 127, 127, ...new Array(52).fill(0)], base = [0, 0, 0, 4 << 4, ...new Array(19).fill(0), 1];
  const sent = [], ed = new Editor({ inputs: new Map(), outputs: new Map() });
  let ctl = 0;
  ed.request = async (cmd, a) => { sent.push({ cmd, a }); return [0, ...g65, 0, 51, 52, 53, 54, ...base, ctl]; };
  ed.info = { proto: 14 };
  assert.ok(ed.hasChocLink && ed.hasBase);
  let g = await ed.globals();
  assert.equal(g.chocBt, false, "bit 0 clear: not linked by Bluetooth (the pedal's start)");
  assert.equal(g.twicePrev, 0); assert.equal(g.twiceNext, 0, "bits 1-3 and 4-6 clear: no double tap (the pedal's start)");
  await ed.setGlobals({ ...g, chocBt: true, twicePrev: 1, twiceNext: 3 });
  assert.equal(sent.at(-1).a.length, 65 + 1 + 4 + 24 + 1);
  assert.equal(sent.at(-1).a.at(-1), 1 | 1 << 1 | 3 << 4, "linked, A the previous, C the next: 51, after the base");
  await ed.setGlobals({ ...g, twicePrev: 4, twiceNext: 4 });
  assert.equal(sent.at(-1).a.at(-1), 4 << 1, "D for both: the next's none, as the pedal does");
  await ed.setGlobals({ ...g, twicePrev: 9, twiceNext: -1 });
  assert.equal(sent.at(-1).a.at(-1), 0, "past D or below none: none");
  ctl = 1 | 2 << 1 | 4 << 4; g = await ed.globals();
  assert.equal(g.chocBt, true); assert.equal(g.twicePrev, 2); assert.equal(g.twiceNext, 4, "B the previous, D the next");
  ctl = 7 << 1 | 5 << 4; g = await ed.globals();
  assert.equal(g.twicePrev, 0); assert.equal(g.twiceNext, 0, "a value past D read: none");
  ed.info = { proto: 13 };
  assert.ok(!ed.hasChocLink);
  await ed.setGlobals({ ...g, chocBt: false });
  assert.equal(sent.at(-1).a.length, 65 + 1 + 4 + 24, "a pedal of 13: no byte after the base (it keeps its own)");
  ed.request = async () => [0, ...g65, 0, 51, 52, 53, 54, ...base];
  g = await ed.globals();
  assert.equal(g.chocBt, null); assert.equal(g.twicePrev, null); assert.equal(g.twiceNext, null, "a pedal of 13 sends none: null, the rows not shown");
});
await check("GLOBALS (protocol 15): the WAH SWEET SPOT in one byte after the Chocolate's; sent to a pedal of 15 only", async () => {
  const g65 = [1, 2, 3, 4, 127, 0, 127, 0, 0, 127, 127, 127, 127, ...new Array(52).fill(0)], base = [0, 0, 0, 4 << 4, ...new Array(19).fill(0), 1];
  const sent = [], ed = new Editor({ inputs: new Map(), outputs: new Map() });
  let spot = 0;
  ed.request = async (cmd, a) => { sent.push({ cmd, a }); return [0, ...g65, 0, 51, 52, 53, 54, ...base, 1 << 1, spot]; };
  ed.info = { proto: 15 };
  assert.ok(ed.hasWahSpot && ed.hasChocLink);
  let g = await ed.globals();
  assert.equal(g.wahSpot, 0, "0: EVEN (the pedal's start)"); assert.equal(g.twicePrev, 1, "the Chocolate's byte as before");
  await ed.setGlobals({ ...g, wahSpot: 65 });
  assert.equal(sent.at(-1).a.length, 65 + 1 + 4 + 24 + 1 + 1);
  assert.equal(sent.at(-1).a.at(-1), 65, "65 %, after the Chocolate's byte"); assert.equal(sent.at(-1).a.at(-2), 1 << 1, "the Chocolate's byte kept");
  await ed.setGlobals({ ...g, wahSpot: 66 });
  assert.equal(sent.at(-1).a.at(-1), 66, "a spot the pedal does not take, sent as it is (the pedal refuses it)");
  spot = 80; g = await ed.globals(); assert.equal(g.wahSpot, 80);
  spot = 85; g = await ed.globals(); assert.equal(g.wahSpot, 0, "a value past 80 read: EVEN");
  spot = 15; g = await ed.globals(); assert.equal(g.wahSpot, 0, "below 20: EVEN");
  ed.info = { proto: 14 };
  assert.ok(!ed.hasWahSpot);
  await ed.setGlobals({ ...g, wahSpot: 40 });
  assert.equal(sent.at(-1).a.length, 65 + 1 + 4 + 24 + 1, "a pedal of 14: nothing after the Chocolate's byte (it keeps its own)");
  ed.request = async () => [0, ...g65, 0, 51, 52, 53, 54, ...base, 0];
  g = await ed.globals();
  assert.equal(g.wahSpot, null, "a pedal of 14 sends none: null, the row not shown");
  assert.deepEqual(WAH_SPOTS, [0, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80]);
  assert.ok(WAH_SPOTS.every(wahSpotOk) && ![1, 15, 19, 21, 66, 81, 85, 127, -5, 65.5].some(wahSpotOk), "the pedal's own values (px_wahspot_ok)");
});
await check("the catalogue kept under the pedal, its version and its fingerprint: the same not read again, another read again, older ones dropped", async () => {
  const ls = new Map(), had = Object.getOwnPropertyDescriptor(globalThis, "localStorage");
  globalThis.localStorage = storage(ls);
  const reqs = [];
  const mk = (Ed, cat, version = "v42 FX15") => {   // (a pedal of one block, one model, one setting with texts)
    const ed = new Ed({ inputs: new Map(), outputs: new Map() });
    ed.info = { proto: cat === undefined ? 11 : 12, identity: "BlackBox_942", version, nblk: 1, npar: 5, cat };
    ed.request = async (cmd, a) => {
      reqs.push(cmd);
      if (cmd === C.CAT_BLOCK) return [a[0], ...zstr("GT"), ...zstr("GATE"), 1, 0, 0, 0];
      if (cmd === C.CAT_TYPE) return [a[0], a[1], ...zstr("NOISE GATE"), 1, 1, ...zstr("THRESH")];
      if (cmd === C.TEXTS) return [a[0], a[1], a[2], ...Array.from({ length: 101 }, (_, v) => zstr(`${v} DB`)).flat()];
      throw new Error(`no such request ${cmd}`);
    };
    return ed;
  };
  for (const k of ["openpocket-cat-BlackBox_942-v42 FX14", "openpocket-cat-BlackBox_942-v42 FX15-zz-part", "openpocket-cat-PocketX_939-v39"]) ls.set(k, "{}");
  const c1 = await mk(Editor, "abc").catalog();
  assert.ok(reqs.includes(C.CAT_BLOCK) && c1.blocks[0].types[0].name === "NOISE GATE" && c1.blocks[0].types[0].params[0].texts[3] === "3 DB");
  assert.deepEqual([...ls.keys()].sort(), ["openpocket-cat-BlackBox_942-v42 FX15-abc", "openpocket-cat-PocketX_939-v39"], "this pedal's older ones dropped, another's kept");
  reqs.length = 0;
  await mk(Editor, "abc").catalog();
  assert.equal(reqs.length, 0, "the same fingerprint: the page's copy, nothing read");
  const { Editor: Page2 } = await import("../docs/pxedit.js?page=2");   // (a new page: its own memory, the browser's storage)
  await mk(Page2, "abc").catalog();
  assert.equal(reqs.length, 0, "the same fingerprint in a new page: the browser's copy, nothing read");
  const c2 = await mk(Page2, "abd").catalog();
  assert.ok(reqs.includes(C.CAT_BLOCK) && c2.blocks[0].types[0].name === "NOISE GATE", "another fingerprint (the same version text): read again");
  assert.deepEqual([...ls.keys()].sort(), ["openpocket-cat-BlackBox_942-v42 FX15-abd", "openpocket-cat-PocketX_939-v39"]);
  reqs.length = 0;
  await mk(Page2, undefined, "v42 FX14").catalog();
  assert.ok(reqs.includes(C.CAT_BLOCK) && ls.has("openpocket-cat-BlackBox_942-v42 FX14") && !ls.has("openpocket-cat-BlackBox_942-v42 FX15-abd"),
    "a pedal before protocol 12: the key without a fingerprint, as before");
  if (had) Object.defineProperty(globalThis, "localStorage", had); else delete globalThis.localStorage;
});
console.log("editor logic test passed");
