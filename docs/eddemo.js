// SPDX-License-Identifier: GPL-3.0-only
// OpenPocket — the web editor's demo pedal: a pedal that runs in the page. It is the pedal's own code (its editor protocol,
// preset and scene store, MIDI glue, screen and engine catalogue: tests/edwasm.c, the hosted simulator's pedal) compiled to
// WebAssembly (docs/eddemo.wasm, made by node tools/op.mjs wasm), behind a MIDI access of its own, as
// navigator.requestMIDIAccess() gives one (tools/sim/webmidi-shim.js has the same shape). The editor connects to it as to a
// pedal on USB: INFO says protocol 12, "v42 FX15", the identity "Demo_942". No sound, no Bluetooth, no USB audio.
//   const access = await demoAccess();         // (demoAccess({ persist: false }): nothing kept in this browser)
//   const info = await new Editor(access).connect();
//   await resetDemo();                         // the next demoAccess() starts from the factory presets
// One input and one output, named as the pedal's USB port ("ettorebox", docs/pxota.js PORT_RE). output.send() puts the bytes
// into the pedal as its USB MIDI takes them; what the pedal sends (replies, pushes, its Control and Program Changes) reaches
// input.onmidimessage({ data }) afterwards, never inside send(). Its main loop runs every 10 ms, and once more for each message.
// With persist its flash (presets, scenes, settings, NAM models) is kept in localStorage after each write and read back by the
// next demoAccess(), after a reload too; a page that cannot keep it (a private window, storage full or cleared) starts from the
// factory presets each time. One demo pedal runs at a time: demoAccess() gives the one running. The access has two things Web
// MIDI's has not: demo (true), and close(), which stops the pedal: its ports go "disconnected" (a statechange), and the next
// demoAccess() starts another from the flash kept.

const PORT = "ettorebox";                      // (firmware/px_usb.h FELUCCA_USB_PRODUCT: the Bluetooth audio image's USB name)
const KEY = "openpocket-demo-flash";           // "1:" + base64 of each 4 KB sector that holds anything: its index, its bytes
const SECTOR = 4096, TICK_MS = 10;

let current = null, gen = 0;                   // the demo pedal running (a promise of { access, stop }), and which one

export async function demoAccess({ persist = true } = {}) {
  if (!current) {
    const g = ++gen;
    current = start(!!persist, () => { if (gen === g) current = null; });
  }
  const p = current;
  try { return (await p).access; } catch (e) { if (current === p) current = null; throw e; }
}

// the flash kept in this browser wiped; a demo pedal running stops (its ports go "disconnected"), and the next demoAccess()
// starts from the factory presets
export async function resetDemo() {
  const p = current;
  gen++; current = null;
  if (p) { try { (await p).stop(); } catch (_) { } }
  try { localStorage.removeItem(KEY); } catch (_) { }
}

// ---- the flash in localStorage: only its sectors that hold anything (the presets' and scenes' few) ----
function restore(f) {
  let s = null;
  try { s = localStorage.getItem(KEY); } catch (_) { }
  if (typeof s !== "string" || !s.startsWith("1:")) return;
  let b;
  try { const t = atob(s.slice(2)); b = new Uint8Array(t.length); for (let i = 0; i < t.length; i++) b[i] = t.charCodeAt(i); } catch (_) { return; }
  if (!b.length || b.length % (SECTOR + 1)) return;
  for (let i = 0; i < b.length; i += SECTOR + 1) if (b[i] >= f.length / SECTOR) return;   // (all of it or none)
  for (let i = 0; i < b.length; i += SECTOR + 1) f.set(b.subarray(i + 1, i + 1 + SECTOR), b[i] * SECTOR);
}
function keep(f) {
  let t = "";
  for (let s = 0; s < f.length; s += SECTOR) {
    let used = false;
    for (let i = s; i < s + SECTOR; i++) if (f[i] !== 0xFF) { used = true; break; }
    if (!used) continue;
    t += String.fromCharCode(s / SECTOR);
    for (let i = s; i < s + SECTOR; i += 1024) t += String.fromCharCode.apply(null, f.subarray(i, i + 1024));
  }
  try { localStorage.setItem(KEY, `1:${btoa(t)}`); } catch (_) { }   // (full, or not allowed: the demo goes on unkept)
}

// whole MIDI messages, as Web MIDI's send() takes them (no running status); a TypeError otherwise
function split(d) {
  const out = [];
  for (let i = 0; i < d.length;) {
    const s = d[i];
    let n = s === 0xF0 ? d.indexOf(0xF7, i) + 1 - i : s >= 0xF8 || s === 0xF6 ? 1 : s === 0xF1 || s === 0xF3 ? 2 : s === 0xF2 ? 3
      : s >= 0x80 && s < 0xF0 ? ((s & 0xE0) === 0xC0 ? 2 : 3) : 0;
    if (n <= 0 || i + n > d.length) throw new TypeError("MIDI data: not whole messages");
    for (let k = i + 1; k < i + n - (s === 0xF0 ? 1 : 0); k++) if (d[k] & 0x80) throw new TypeError("MIDI data: not whole messages");
    out.push(d.slice(i, i + n));
    i += n;
  }
  return out;
}

// as soon as the page is free (a task of its own: the page draws between two of the editor's requests)
const soon = typeof setImmediate === "function" ? (f) => setImmediate(f)
  : typeof MessageChannel === "function" ? (() => {
    const ch = new MessageChannel(), q = [];
    ch.port1.onmessage = () => { const f = q.shift(); if (f) f(); };
    return (f) => { q.push(f); ch.port2.postMessage(0); };
  })()
  : (f) => setTimeout(f, 0);

async function start(persist, gone) {
  const url = new URL("eddemo.wasm", import.meta.url);
  const res = await fetch(url);
  if (!res.ok) throw new Error(`the demo pedal could not be loaded: ${res.status} ${url}`);
  const x = (await WebAssembly.instantiate(await res.arrayBuffer(), {})).instance.exports;
  const mem = (p, n) => new Uint8Array(x.memory.buffer, p, n);
  const flash = () => mem(x.ed_flash(), x.ed_flash_size());
  const t0 = performance.now(), now = () => (1e6 + Math.floor(performance.now() - t0)) >>> 0;   // (the pedal's ms, wrapping as its own)
  x.ed_erase();
  if (persist) restore(flash());
  x.ed_boot(now());

  // ---- the ports, as Web MIDI's ----
  const access = { inputs: new Map(), outputs: new Map(), sysexEnabled: true, onstatechange: null, demo: true };
  const ls = new Map();                        // object -> { type: Set of listeners }
  const listen = (o, types) => {
    const m = Object.fromEntries(types.map((t) => [t, new Set()]));
    ls.set(o, m);
    o.addEventListener = (t, f) => { if (m[t] && typeof f === "function") m[t].add(f); };
    o.removeEventListener = (t, f) => { if (m[t]) m[t].delete(f); };
  };
  const fire = (o, type, ev) => {
    for (const f of [o[`on${type}`], ...ls.get(o)[type]]) {
      if (typeof f === "function") try { f.call(o, ev); } catch (e) { console.error(e); }
    }
  };
  const mkPort = (type) => {
    const p = {
      id: `ettorebox-demo-${type}`, name: PORT, manufacturer: PORT, version: "demo", type, state: "connected", connection: "closed",
      onstatechange: null,
      open() {
        if (this.state !== "connected") return Promise.reject(new DOMException("the demo pedal has stopped", "InvalidAccessError"));
        this.connection = "open"; return Promise.resolve(this);
      },
      close() { this.connection = "closed"; return Promise.resolve(this); },
    };
    listen(p, type === "input" ? ["midimessage", "statechange"] : ["statechange"]);
    return p;
  };
  listen(access, ["statechange"]);
  const input = mkPort("input"), output = mkPort("output");
  input.onmidimessage = null;
  access.inputs.set(input.id, input); access.outputs.set(output.id, output);

  // ---- the pedal: messages in one at a time, a pass of its main loop after each, what it sends handed on ----
  const inq = [];                              // messages sent, not yet taken by the pedal
  let stopped = false, pumping = false;
  const flush = () => {
    const n = x.ed_out_len();
    if (n) {
      const out = mem(x.ed_out_buf(), n).slice();
      x.ed_out_take();
      for (const data of split(out)) if (!stopped) fire(input, "midimessage", { type: "midimessage", data, target: input, timeStamp: performance.now() });
    }
    if (x.ed_flash_dirty() && persist && !stopped) keep(flash());
  };
  const pass = () => { x.ed_tick(now()); flush(); };
  const take = (m) => { mem(x.ed_in_buf(), m.length).set(m); return x.ed_in(m.length, now()); };
  const pump = () => {
    pumping = false;
    try {
      while (inq.length && !stopped) {
        const m = inq[0];
        if (m.length > x.ed_in_max()) { inq.shift(); continue; }   // (longer than any request: the pedal would drop it)
        let r = take(m);
        if (r === 0) { pass(); r = stopped ? -1 : take(m); }   // (the pedal busy: one pass, then again)
        if (r === 0) break;                    // (still busy: the next tick)
        inq.shift();
        pass();
      }
    } catch (e) { fail(e); }
  };
  output.send = (data) => {
    if (output.state !== "connected") throw new DOMException("the demo pedal has stopped", "InvalidStateError");
    const d = Uint8Array.from(data, (b) => { if (!(Number.isInteger(b) && b >= 0 && b <= 255)) throw new TypeError("MIDI data: bytes 0..255"); return b; });
    inq.push(...split(d));
    if (!pumping) { pumping = true; soon(pump); }
  };
  output.clear = () => { inq.length = 0; };
  const timer = setInterval(() => {
    if (stopped) return;
    try { pass(); } catch (e) { fail(e); return; }
    if (inq.length && !pumping) pump();
  }, TICK_MS);
  if (timer && typeof timer.unref === "function") timer.unref();   // (Node: no reason to stay alive)

  const stop = () => {
    if (stopped) return;
    stopped = true;
    clearInterval(timer);
    inq.length = 0;
    for (const p of [input, output]) { p.state = "disconnected"; p.connection = "closed"; }
    access.inputs.clear(); access.outputs.clear();
    for (const p of [input, output]) { const ev = { type: "statechange", port: p, target: access }; fire(access, "statechange", ev); fire(p, "statechange", ev); }
    gone();
  };
  const fail = (e) => { console.error("the demo pedal stopped:", e); stop(); };
  access.close = stop;
  return { access, stop };
}
