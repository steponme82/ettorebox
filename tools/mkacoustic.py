#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# ettorebox beta 59: SYN's ACOUSTIC bodies -> engine/px_acoustic.h (18 images of 512 taps, 16-bit, and their scales).
#
# A body is what a microphone in front of a guitar hears that its piezo does not: the air inside, the top, the wood. Six
# family curves (tools/acoustic_curves.json: each the average of several real guitars' piezo-to-microphone images, not the
# images themselves) give DREADNOUGHT, GIBSON, TAYLOR, OM and JUMBO; PARLOR, NYLON, FLAMENCO and RESO are made from them and
# from the physics of those guitars. Each gets a grain of our own (400 random modes from 250 Hz to 9 kHz, 3 dB of fine
# structure: the wood, which an average smooths away), is made minimum phase and cut to 512 taps (11.6 ms: the real images
# hold 90 to 98 % of their energy there). Two sets: for a steel-string piezo (the images add the body) and for a nylon one
# (dark: they add the air too, as the Cordoba's image does). Each image's level: the dry guitar's loudness (BS.1770 over the
# five bundled loops, through the engine's 90 Hz low cut), so MIX moves between the two without a jump.
#   python3 tools/mkacoustic.py            (numpy, scipy; writes engine/px_acoustic.h)
import json, os, sys
import numpy as np
from scipy.io import wavfile
from scipy.signal import butter, sosfilt, fftconvolve

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools"))
import calib_levels as cl                                   # (its BS.1770 loudness)

SR = 44100
N = 8192
TAPS = 512
FADE = 64
NAMES = ["DREADNOUGHT", "GIBSON", "TAYLOR", "OM", "JUMBO", "PARLOR", "NYLON", "FLAMENCO", "RESO"]
fb = np.fft.rfftfreq(N, 1 / SR)


def peq(f, f0, g, q):                                       # a peaking filter's response, dB (RBJ)
    w = 2 * np.pi * f / SR; w0 = 2 * np.pi * f0 / SR; A = 10 ** (g / 40); al = np.sin(w0) / (2 * q)
    b = [1 + al * A, -2 * np.cos(w0), 1 - al * A]; a = [1 + al / A, -2 * np.cos(w0), 1 - al / A]
    z = np.exp(-1j * w)
    return 20 * np.log10(np.abs((b[0] + b[1] * z + b[2] * z * z) / (a[0] + a[1] * z + a[2] * z * z)))


def bodies(cur, fg):
    """the nine bodies' curves (dB on fg), for a steel piezo and for a nylon one"""
    lg = np.log(fg)
    om = cur["OM"]
    par = np.where(fg < 900, np.interp(lg - np.log(1.3), lg, om), om)          # a smaller box than the OM: its hump a third up,
    par = par + peq(fg, 950, 2.5, 0.8) + np.where(fg < 110, -6 * np.log2(110 / fg), 0)   # less low end, the mids forward
    co = cur["CORDOBA"]
    c2k = np.interp(np.log(2000), lg, co)
    nyl = np.where(fg < 2000, co, c2k - 4 * np.log2(fg / 2000))                # nylon strings from a steel piezo: darker on top
    hump = 3 * np.exp(-0.5 * (np.log2(fg / 180) / 0.7) ** 2)
    fla = nyl - hump + peq(fg, 2800, 4, 0.7) + np.where((fg > 1500) & (fg < 9000), 2 * np.log2(fg / 1500), 0)
    res = 0.35 * cur["DREAD"] + peq(fg, 620, 7, 3) + peq(fg, 1350, 6, 4) + peq(fg, 2600, 5, 5) + peq(fg, 4300, 3, 5)
    res = res + np.where(fg < 160, -12 * np.log2(160 / fg), 0)                 # the cone's honk and bright peaks, thin lows
    steel = [cur["DREAD"], cur["GIBSON"], cur["TAYLOR"], om, cur["JUMBO"], par, nyl, fla, res]
    air = co - nyl                                                              # what a nylon piezo lacks on top (0 under 2 kHz)
    nylon = [c + air for c in steel[:6]] + [co, co - hump + peq(fg, 2800, 3, 0.7), res + air]
    return steel, nylon


def texture(seed, sd=3.0):
    """our own wood: 400 modes at random, their fine structure (against a 1/3-octave smoothing) at sd dB, 250 Hz up"""
    rng = np.random.default_rng(seed); M = 400
    fk = rng.uniform(250, 9000, M); ak = rng.normal(0, 1, M); ph = rng.uniform(0, 2 * np.pi, M); tau = 0.008 * np.sqrt(1000 / fk)
    t = np.arange(int(0.04 * SR)) / SR
    h = (ak[:, None] * np.exp(-t[None, :] / tau[:, None]) * np.sin(2 * np.pi * fk[:, None] * t[None, :] + ph[:, None])).sum(0)
    P = np.abs(np.fft.rfft(h, N)) ** 2; c = np.concatenate([[0], np.cumsum(P)])
    lo = np.searchsorted(fb, fb * 2 ** (-1 / 6)); hi = np.minimum(np.maximum(np.searchsorted(fb, fb * 2 ** (1 / 6)), lo + 1), len(P))
    D = 10 * np.log10(P + 1e-30) - 10 * np.log10((c[hi] - c[lo]) / (hi - lo) + 1e-30)
    w = np.clip((fb - 250) / 150, 0, 1) * np.where(fb > 6000, np.clip(1 - (fb - 6000) / 12000, 0.5, 1), 1)
    m = (fb > 300) & (fb < 5000)
    return np.clip(D / np.std(D[m]) * sd, -12, 9) * w


def design(curve_db, fg, D):
    """the minimum-phase image of a curve (dB on fg) and a grain, cut to TAPS with a FADE"""
    T = np.interp(np.log(np.maximum(fb, fg[0])), np.log(fg), curve_db) + D
    c = np.fft.irfft(T / 20 * np.log(10), N)
    cm = np.zeros(N); cm[0] = c[0]; cm[1:N // 2] = 2 * c[1:N // 2]; cm[N // 2] = c[N // 2]
    h = np.fft.irfft(np.exp(np.fft.rfft(cm, N)), N)
    kept = float(np.sum(h[:TAPS] ** 2) / np.sum(h ** 2))
    h = h[:TAPS].copy(); h[-FADE:] *= 0.5 * (1 + np.cos(np.linspace(0, np.pi, FADE)))
    return h, kept


def main():
    cj = json.load(open(os.path.join(ROOT, "tools", "acoustic_curves.json")))
    fg = np.array(cj["hz"], float)
    cur = {k: np.array(v, float) for k, v in cj["curves"].items()}
    steel, nylon = bodies(cur, fg)
    loops = []
    d = os.path.join(ROOT, "assets", "loops")
    for f in sorted(os.listdir(d)):
        if f.endswith(".wav"):
            sr, x = wavfile.read(os.path.join(d, f)); loops.append(x.astype(np.float64) / 32768 * 0.15)
    hp = butter(2, 90, "high", fs=SR, output="sos")
    dry = np.mean([cl.lufs(x) for x in loops])
    out = []
    for s, set_ in enumerate((steel, nylon)):
        row = []
        for i, curve in enumerate(set_):
            h, kept = design(curve, fg, texture(11 + i))
            L = np.mean([cl.lufs(sosfilt(hp, fftconvolve(x, h)[:len(x)])) for x in loops])
            h *= 10 ** ((dry - L) / 20)
            row.append(h)
            print("%-6s %-12s kept %5.1f %% of its energy in %d taps, level %+.1f dB" % (("STEEL", "NYLON")[s], NAMES[i], 100 * kept, TAPS, dry - L))
        out.append(row)
    with open(os.path.join(ROOT, "engine", "px_acoustic.h"), "w") as f:
        f.write("/* SPDX-License-Identifier: GPL-3.0-only\n"
                " * Generated by tools/mkacoustic.py (ettorebox beta 59, SYN's ACOUSTIC): the bodies' images, 512 taps at 44.1 kHz, for a\n"
                " * steel-string piezo [0] and a nylon one [1], in the order of PX_AC_NAME. A tap is PX_AC_IR x PX_AC_SC. Do not edit. */\n")
        f.write("#define PX_AC_N %d\n#define PX_AC_TAPS %d\n" % (len(NAMES), TAPS))
        f.write("static const char *const PX_AC_NAME[PX_AC_N] = {%s};\n" % ", ".join('"%s"' % n for n in NAMES))
        sc = [[float(np.max(np.abs(h))) / 32767.0 for h in row] for row in out]
        f.write("static const float PX_AC_SC[2][PX_AC_N] = {\n")
        for row in sc: f.write("    {%s},\n" % ", ".join("%.9ef" % v for v in row))
        f.write("};\nstatic const int16_t PX_AC_IR[2][PX_AC_N][PX_AC_TAPS] = {\n")
        for s, row in enumerate(out):
            f.write("  {\n")
            for i, h in enumerate(row):
                q = np.round(h / sc[s][i]).astype(int)
                f.write("    {" + ",".join(str(v) for v in q) + "},\n")
            f.write("  },\n")
        f.write("};\n")
    print("wrote engine/px_acoustic.h")


if __name__ == "__main__":
    main()
