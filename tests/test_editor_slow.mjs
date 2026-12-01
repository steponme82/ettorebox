// SPDX-License-Identifier: GPL-3.0-only
// ettorebox beta 55: the web editor (docs/pxedit.js) over a slow, lossy link, as a phone's Bluetooth is, against the simulated
// pedal (tests/edsim.c) the USB way, with a link in between that holds replies back, loses requests, hands a reply in twice and
// goes deaf halfway through the catalogue.
//   cc -O1 -o build/edsim tests/edsim.c engine/px_dsp.c firmware/px_math.c -lm && node tests/test_editor_slow.mjs
// What it checks: a reply 3.5 s late whose retry is lost; a request lost twice (the third try gets through); a late second copy
// of a reply, not taken for the next request's; a catalogue read cut short, then the next connect going on from there (in the
// same page, and in a new page from the browser's storage); a browser that keeps nothing (the page's own copy); INFO lost twice.
// Each "page" is a fresh instance of docs/pxedit.js (its own catMem); localStorage is a Map that can refuse to keep anything.
import { spawn } from "node:child_process";
import { join, dirname } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";

const ROOT = join(dirname(fileURLToPath(import.meta.url)), "..");
const SIM = process.env.EDSIM || join(ROOT, "build", "edsim");
const store = new Map();
let keeps = true;                                    // false: a browser that keeps nothing (setItem refuses, getItem finds nothing)
// as a browser's Storage, its keys are its own properties: ettorebox beta 60's catalogue walks them (Object.keys) to drop the
// pedal's older catalogues and the part once the read is whole (docs/pxedit.js catalog)
globalThis.localStorage = new Proxy({}, {
  get: (_, k) => (k === "getItem" ? (x) => (keeps && store.has(x) ? store.get(x) : null)
    : k === "setItem" ? (x, v) => { if (!keeps) throw new Error("QuotaExceededError"); store.set(x, String(v)); }
    : k === "removeItem" ? (x) => { store.delete(x); } : keeps ? store.get(k) : undefined),
  ownKeys: () => (keeps ? [...store.keys()] : []),
  getOwnPropertyDescriptor: (_, k) => (keeps && store.has(k) ? { value: store.get(k), enumerable: true, configurable: true, writable: true } : undefined),
});
let failed = 0;
const ok = (c, what) => { console.log(`${what.padEnd(78)} ${c ? "ok" : "FAIL"}`); if (!c) failed++; };
let pages = 0;
const page = () => import(`${pathToFileURL(join(ROOT, "docs", "pxedit.js")).href}?page=${pages++}`);
const { C } = await page();
const CAT = new Set([C.CAT_BLOCK, C.CAT_TYPE, C.TEXTS]);
const eq = (a, b) => a.length === b.length && a.every((x, i) => x === b[i]);

// the simulated pedal behind a link this test steers
const child = spawn(SIM, [], { stdio: ["pipe", "pipe", "inherit"] });
const L = {
  access: { inputs: new Map(), outputs: new Map() }, port: null,
  sent: [],         // every request the editor sent: { cmd, args }
  lose: [],         // (cmd, args) => true: that request is lost (not passed on)
  late: [],         // { cmd, args, ms }: the first reply that begins so comes ms late
  twice: [],        // { cmd, args }: the first reply that begins so comes again, while the next request of its kind waits
  stale: null, staleGiven: 0,
  deaf: false,      // every request lost: the link stopped
  deafAt: null,     // { cmd, n }: deaf from the n-th request of that kind on
  counts: {},
  reset() { this.lose = []; this.late = []; this.twice = []; this.stale = null; this.staleGiven = 0; this.deaf = false; this.deafAt = null; this.counts = {}; },
};
const deliver = (b) => { if (L.port && L.port.input.onmidimessage) L.port.input.onmidimessage({ data: Uint8Array.from(b) }); };
const begins = (w, cmd, args) => w.cmd === cmd && w.args.every((x, i) => args[i] === x);
let buf = "", readyFn;
const ready = new Promise((r) => { readyFn = r; });
child.stdout.on("data", (d) => {
  buf += d.toString();
  let i;
  while ((i = buf.indexOf("\n")) >= 0) {
    const ln = buf.slice(0, i); buf = buf.slice(i + 1);
    if (ln.startsWith("#port ")) {
      const name = ln.slice(6);
      const input = { name, state: "connected", onmidimessage: null, open: async () => {} };
      const output = { name, state: "connected", open: async () => {}, send: (m) => {
        const cmd = m[4], args = m.slice(5, -1);
        L.sent.push({ cmd, args });
        L.counts[cmd] = (L.counts[cmd] || 0) + 1;
        if (L.deafAt && cmd === L.deafAt.cmd && L.counts[cmd] >= L.deafAt.n) L.deaf = true;
        const k = L.lose.findIndex((f) => f(cmd, args));
        if (L.deaf || k >= 0) return;
        child.stdin.write(Buffer.from(m).toString("hex") + "\n");
        if (L.stale && L.stale.cmd === cmd) { const s = L.stale; L.stale = null; L.staleGiven++; deliver(s.b); }   // (before its own reply)
      } };
      L.port = { input, output };
      L.access.inputs.set(name, input); L.access.outputs.set(name, output);
      readyFn();
      continue;
    }
    if (!ln || ln.startsWith("#")) continue;
    const b = [...Buffer.from(ln, "hex")];
    if (b[0] === 0xF0 && b.length >= 6) {
      const cmd = b[4], args = b.slice(5, -1);
      const h = L.late.findIndex((w) => begins(w, cmd, args));
      if (h >= 0) { const w = L.late.splice(h, 1)[0]; setTimeout(() => deliver(b), w.ms); continue; }
      const t = L.twice.findIndex((w) => begins(w, cmd, args));
      if (t >= 0) { L.twice.splice(t, 1); L.stale = { cmd, b }; }
    }
    deliver(b);
  }
});
await ready;

// one connect and catalogue read in page `mod`: what it sent, how long it took, the catalogue or the error
async function read(mod, opts = {}) {
  const e = new mod.Editor(L.access, opts);
  const n0 = L.sent.length, t0 = Date.now();
  const info = await e.connect();
  let cat = null, err = null;
  if (info) { try { cat = await e.catalog(); } catch (x) { err = x; } }
  e.close();
  const reqs = L.sent.slice(n0);
  const n = (cmd) => reqs.filter((r) => r.cmd === cmd).length;
  return { info, cat, err, reqs, ms: Date.now() - t0, types: n(C.CAT_TYPE), blocks: n(C.CAT_BLOCK), json: cat && JSON.stringify(cat) };
}
const fresh = async () => { store.clear(); L.reset(); return page(); };

// the catalogue as read with nothing in the way
const base = await read(await fresh());
ok(!!base.info && !!base.cat && !base.err, `a whole read: ${base.blocks} blocks, ${base.types} types, ${base.reqs.filter((r) => CAT.has(r.cmd)).length} catalogue requests`);
const TEXTS = base.reqs.filter((r) => r.cmd === C.TEXTS).map((r) => r.args);
const X = TEXTS[Math.floor(TEXTS.length / 2)];      // a request in the middle of the read
const pair = TEXTS.findIndex((a, i) => i + 1 < TEXTS.length && a[0] === TEXTS[i + 1][0] && a[1] === TEXTS[i + 1][1]);   // two texts of one type
const same = (r) => r.json === base.json && !r.err;

{ // the same page, a second connect: nothing read again
  const mod = await fresh();
  await read(mod);
  const r = await read(mod);
  ok(same(r) && r.types === 0 && r.blocks === 0, "a second connect in the same page reads no block or type again");
}
{ // a new page: from the browser
  const mod = await fresh();
  await read(mod);
  const r = await read(await page());
  ok(same(r) && r.types === 0 && r.blocks === 0, "a new page reads no block or type again (the browser kept it)");
}
{ // a browser that keeps nothing: the page's own copy
  const mod = await fresh();
  keeps = false;
  const a = await read(mod), r = await read(mod);
  keeps = true;
  ok(same(a) && same(r) && r.types === 0 && store.size === 0, "a browser that keeps nothing: the page keeps it (no type read again)");
}
{ // a reply 3.5 s late whose retry is lost (the pedal drops a request that comes while one waits)
  const mod = await fresh();
  let seen = 0;
  L.late.push({ cmd: C.TEXTS, args: X, ms: 3500 });
  L.lose.push((cmd, args) => cmd === C.TEXTS && eq(args, X) && ++seen === 2);
  const r = await read(mod);
  ok(same(r) && r.ms >= 3400, `a reply 3.5 s late, its retry lost: read whole (${(r.ms / 1000).toFixed(1)} s)`);
}
{ // a request lost twice: the third try gets through
  const mod = await fresh();
  let seen = 0;
  L.lose.push((cmd, args) => cmd === C.TEXTS && eq(args, X) && ++seen <= 2);
  const r = await read(mod, { timeout: 300 });
  ok(same(r) && r.reqs.filter((q) => q.cmd === C.TEXTS && eq(q.args, X)).length === 3, "a request lost twice: the third try gets through, the read is whole");
}
{ // a late second copy of a reply comes while the next request of its kind waits: not taken for that one's
  const mod = await fresh();
  L.twice.push({ cmd: C.TEXTS, args: TEXTS[pair] });
  const r = await read(mod);
  ok(pair >= 0 && L.staleGiven === 1 && same(r), "a late copy of the last texts, while the next texts wait: not taken for them");
}
{ // cut short halfway, then a second connect in the same page goes on from there
  const mod = await fresh();
  L.deafAt = { cmd: C.CAT_TYPE, n: 30 };
  const a = await read(mod, { timeout: 200 });
  L.reset();
  const r = await read(mod, { timeout: 200 });
  ok(!!a.err && /29 of \d+ types read and kept/.test(a.err.message), `cut short: "${a.err ? a.err.message : "no error"}"`);
  ok(same(r) && r.types === base.types - 29 && r.blocks === 0, `the next connect in the page goes on: ${r.types} types read, not ${base.types}`);
}
{ // cut short, then a new page goes on from what the browser kept
  const mod = await fresh();
  L.deafAt = { cmd: C.CAT_TYPE, n: 45 };
  await read(mod, { timeout: 200 });
  L.reset();
  const r = await read(await page(), { timeout: 200 });
  ok(same(r) && r.types === base.types - 44 && !store.has([...store.keys()].find((k) => k.endsWith("-part"))),
    `a new page goes on from the browser's part: ${r.types} types read; the part is gone once whole`);
}
{ // cut short among the blocks: the blocks read are kept too
  const mod = await fresh();
  L.deafAt = { cmd: C.CAT_BLOCK, n: 5 };
  const a = await read(mod, { timeout: 200 });
  L.reset();
  const r = await read(mod, { timeout: 200 });
  ok(!!a.err && /4 of \d+ blocks read and kept/.test(a.err.message) && same(r) && r.blocks === base.blocks - 4,
    `cut short among the blocks, then on from the fifth: ${r.blocks} blocks read`);
}
{ // INFO lost twice: the pedal is still found
  const mod = await fresh();
  let seen = 0;
  L.lose.push((cmd) => cmd === C.INFO && ++seen <= 2);
  const r = await read(mod);
  ok(!!r.info && same(r), `INFO lost twice: the pedal is found on the third try (${(r.ms / 1000).toFixed(1)} s)`);
}

child.kill();
if (failed) { console.log(`${failed} check(s) FAILED`); process.exit(1); }
console.log("editor over a slow link: all checks passed");
