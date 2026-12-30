#!/usr/bin/env python3
"""Placeholder sound effects for To the Moon, synthesized from scratch (no samples, no downloads).

Style: a cheery, slightly cartoony 1960s retro-future airline. Mechanical clunks, vintage bleeps and
buzzers, a ding-dong PA chime. Every sound is built from sine/additive oscillators, filtered noise and
decaying "modes" (struck-metal partials), so the files are free of any copyright.

Pure standard library (math, random, wave, struct, zlib): no numpy needed.

Output: Art/Audio/SFX/SFX_<Name>.wav, 48 kHz, 16-bit, mono, peak normalized to -3 dBFS.
  One-shots: DC removed, raised-cosine fade in (1 ms) and fade out, first and last samples exactly 0.
  Loops: built a little longer than the loop and crossfaded tail-into-head, so the last sample flows into
         the first one; periodic layers use whole cycles per loop. The loop is then rotated to start on an
         upward zero crossing. The script checks the wrap-around step against the loop's own sample steps.
Also writes Art/Audio/README.md (the slot mapping) from the SOUNDS table below.

Re-run:  python Tools/Audio/synth_sfx.py                 (all sounds)
         python Tools/Audio/synth_sfx.py PumpThrum FullDing   (only these)
         python Tools/Audio/synth_sfx.py --preview <png>  (also a waveform sheet, one row per sound)
Deterministic: each sound's random generator is seeded from SEED and its name.
"""

import argparse
import math
import os
import random
import struct
import sys
import wave
import zlib

SR = 48000
SEED = 1962
PEAK_DBFS = -3.0
TAU = 2.0 * math.pi

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
OUT_DIR = os.path.join(ROOT, "Art", "Audio", "SFX")
README = os.path.join(ROOT, "Art", "Audio", "README.md")


# --------------------------------------------------------------------------------------------------
# Building blocks
# --------------------------------------------------------------------------------------------------

def ns(sec):
    return int(round(sec * SR))


def zeros(n):
    return [0.0] * n


def add_into(dst, src, at=0.0, gain=1.0):
    """Mix src into dst starting at time `at` (s); clipped to dst's length."""
    o = ns(at)
    n = min(len(src), len(dst) - o)
    for i in range(max(0, n)):
        dst[o + i] += src[i] * gain
    return dst


def mul(a, b):
    return [x * y for x, y in zip(a, b)]


def scale(a, g):
    return [x * g for x in a]


def noise(rng, n):
    return [rng.uniform(-1.0, 1.0) for _ in range(n)]


def brown(rng, n, leak=0.995):
    out, y = [0.0] * n, 0.0
    for i in range(n):
        y = y * leak + rng.uniform(-1.0, 1.0) * 0.1
        out[i] = y
    return out


def sat(x, drive=1.5):
    """Soft clip (tanh), level kept roughly the same for small signals."""
    k = math.tanh(drive)
    return [math.tanh(v * drive) / k for v in x]


def sweep(f0, f1, n, tau=None):
    """Per-sample frequency: exponential glide from f0 to f1 (time constant tau s; None = over n)."""
    if tau is None:
        return [f0 * (f1 / f0) ** (i / max(1, n - 1)) for i in range(n)]
    return [f1 + (f0 - f1) * math.exp(-i / SR / tau) for i in range(n)]


def osc(freq, n, shape="sine", phase=0.0, max_harm=40):
    """Band-limited oscillator. freq: number or per-sample list. shape: sine, saw, square, tri."""
    const = not isinstance(freq, list)
    fmax = freq if const else max(freq)
    harm = max(1, min(max_harm, int(0.45 * SR / max(fmax, 1.0))))
    if shape == "sine":
        ks = [(1, 1.0)]
    elif shape == "saw":
        ks = [(k, 1.0 / k) for k in range(1, harm + 1)]
    elif shape == "square":
        ks = [(k, 1.0 / k) for k in range(1, harm + 1, 2)]
    elif shape == "tri":
        ks = [(k, (-1) ** ((k - 1) // 2) / (k * k)) for k in range(1, harm + 1, 2)]
    else:
        raise ValueError(shape)
    norm = 1.0 / sum(abs(a) for _, a in ks) if shape != "sine" else 1.0
    out = [0.0] * n
    ph = phase
    step = TAU * freq / SR if const else 0.0
    for i in range(n):
        v = 0.0
        for k, a in ks:
            v += a * math.sin(k * ph)
        out[i] = v * norm
        ph += step if const else TAU * freq[i] / SR
    if shape == "saw":
        m = max(1e-9, max(abs(v) for v in out))
        out = [v / m for v in out]
    return out


def env_perc(n, attack, decay):
    """Linear attack (s), then exponential decay (time constant, s)."""
    a = max(1, ns(attack))
    out = [0.0] * n
    for i in range(n):
        out[i] = i / a if i < a else math.exp(-(i - a) / SR / decay)
    return out


def env_gate(n, attack, hold, release):
    """Raised-cosine attack, hold, raised-cosine release; zero afterwards."""
    a, h, r = max(1, ns(attack)), ns(hold), max(1, ns(release))
    out = [0.0] * n
    for i in range(n):
        if i < a:
            out[i] = 0.5 - 0.5 * math.cos(math.pi * i / a)
        elif i < a + h:
            out[i] = 1.0
        elif i < a + h + r:
            out[i] = 0.5 + 0.5 * math.cos(math.pi * (i - a - h) / r)
    return out


def modes(n, freqs, decays, amps, bend=0.0):
    """Struck object: decaying sines (start at phase 0, so no click). bend = pitch drop share at the hit."""
    out = [0.0] * n
    for f, d, a in zip(freqs, decays, amps):
        if f >= 0.45 * SR:
            continue
        ph = 0.0
        for i in range(n):
            t = i / SR
            e = math.exp(-t / d)
            if e < 1e-4:
                break
            out[i] += a * e * math.sin(ph)
            ph += TAU * f * (1.0 + bend * math.exp(-t / 0.015)) / SR
    return out


def thump(n, f0, f1, glide, decay, attack=0.0008):
    """Kick-drum style low thud: sine gliding f0->f1 under a percussive envelope."""
    return mul(osc(sweep(f0, f1, n, glide), n), env_perc(n, attack, decay))


def burst(rng, n, decay, attack=0.0003):
    return mul(noise(rng, n), env_perc(n, attack, decay))


# --- filters -------------------------------------------------------------------------------------

def _biquad_coefs(kind, f0, q):
    f0 = min(max(f0, 10.0), 0.45 * SR)
    w0 = TAU * f0 / SR
    cw, sw = math.cos(w0), math.sin(w0)
    alpha = sw / (2.0 * q)
    if kind == "lp":
        b0, b1, b2 = (1 - cw) / 2, 1 - cw, (1 - cw) / 2
    elif kind == "hp":
        b0, b1, b2 = (1 + cw) / 2, -(1 + cw), (1 + cw) / 2
    elif kind == "bp":  # 0 dB peak gain
        b0, b1, b2 = alpha, 0.0, -alpha
    else:
        raise ValueError(kind)
    a0, a1, a2 = 1 + alpha, -2 * cw, 1 - alpha
    return b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0


def filt(x, kind, f0, q=0.707):
    """RBJ biquad. f0 may be a function of time (s): coefficients are updated every 32 samples."""
    dyn = callable(f0)
    b0, b1, b2, a1, a2 = _biquad_coefs(kind, f0(0.0) if dyn else f0, q)
    x1 = x2 = y1 = y2 = 0.0
    out = [0.0] * len(x)
    for i, v in enumerate(x):
        if dyn and (i & 31) == 0:
            b0, b1, b2, a1, a2 = _biquad_coefs(kind, f0(i / SR), q)
        y = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, v, y1, y
        out[i] = y
    return out


def lp(x, f, q=0.707):
    return filt(x, "lp", f, q)


def hp(x, f, q=0.707):
    return filt(x, "hp", f, q)


def bp(x, f, q=1.0):
    return filt(x, "bp", f, q)


def dc_block(x, fc=20.0):
    r = 1.0 - TAU * fc / SR
    out, xp, yp = [0.0] * len(x), 0.0, 0.0
    for i, v in enumerate(x):
        yp = v - xp + r * yp
        xp = v
        out[i] = yp
    return out


# --- composite pieces ---------------------------------------------------------------------------

def click(rng, n, freq, amp=1.0, decay=0.012, nf=None):
    """A small mechanical click: a 2 ms filtered noise tick plus a short ringing mode."""
    tick = bp(burst(rng, n, 0.0012), nf or freq * 1.3, 1.2)
    ring = modes(n, [freq, freq * 1.73], [decay, decay * 0.6], [0.6, 0.3])
    return scale([a + b for a, b in zip(tick, ring)], amp)


def ping(n, freq, decay, amp):
    """Glass/metal bit: a partial pair with an inharmonic second partial."""
    return modes(n, [freq, freq * 2.41, freq * 3.9], [decay, decay * 0.55, decay * 0.3], [amp, amp * 0.45, amp * 0.2])


# --------------------------------------------------------------------------------------------------
# The sounds (each returns a list of floats; one-shots are finalized, loops crossfaded, afterwards)
# --------------------------------------------------------------------------------------------------

def s_crate_dent(rng, n):
    out = zeros(n)
    add_into(out, thump(n, 170, 55, 0.035, 0.07), 0, 0.9)
    # the cartoony "bonk" of thin sheet metal giving way: a bent pitch plus panel modes
    add_into(out, modes(n, [310, 742, 1210, 1693, 2380], [0.12, 0.09, 0.06, 0.05, 0.035],
                        [0.55, 0.4, 0.33, 0.22, 0.16], bend=0.35), 0, 1.0)
    add_into(out, mul(osc(sweep(560, 360, n, 0.05), n), env_perc(n, 0.001, 0.07)), 0, 0.3)
    # the crunch: a crumple of micro-bursts in the first 100 ms
    crunch = zeros(n)
    t = 0.0
    for k in range(9):
        m = ns(rng.uniform(0.004, 0.014))
        add_into(crunch, burst(rng, m, m / SR / 3.0), t, 1.0 - k * 0.08)
        t += rng.uniform(0.006, 0.016)
    add_into(out, bp(crunch, 2400, 0.8), 0, 0.9)
    add_into(out, hp(crunch, 5000), 0, 0.25)
    return sat(out, 1.6)


def s_crate_dent_fragile(rng, n):
    out = zeros(n)
    add_into(out, s_crate_dent(rng, ns(0.5)), 0, 0.8)
    # a glass crack, then a tinkle of bits settling
    add_into(out, hp(burst(rng, ns(0.08), 0.02), 4000), 0.008, 0.45)
    t = 0.03
    for k in range(10):
        f = rng.uniform(2800, 6800)
        add_into(out, ping(ns(0.3), f, rng.uniform(0.04, 0.11), 1.0), t, 0.32 * (0.86 ** k))
        t += rng.uniform(0.02, 0.09) * (1.0 + 0.15 * k)
    return out


def s_delivery_buzzer(rng, n):
    # 1960s game-show "nope" buzzer: two detuned saws beating at 6 Hz, nasal and a bit fuzzy.
    # Loop 0.5 s: every frequency is a multiple of 2 Hz (whole cycles per loop).
    a = osc(110.0, n, "saw")
    b = osc(116.0, n, "saw")
    raw = [x + y for x, y in zip(a, b)]
    body = lp(raw, 2600)
    nasal = bp(raw, 900, 2.0)
    mix = [p + 0.8 * q for p, q in zip(body, nasal)]
    return sat(mix, 2.2)


def s_launch_key_buzzer(rng, n):
    # Higher, pulsed "ehh-ehh" reject buzzer: square 220 Hz + a little 222 Hz, two pulses per 0.5 s loop.
    sq = [x + 0.4 * y for x, y in zip(osc(220.0, n, "square"), osc(222.0, n, "square"))]
    sq = lp(sq, 3500)
    period, on, ramp = 0.25, 0.17, 0.008
    gate = []
    for i in range(n):
        t = (i / SR) % period
        if t < ramp:
            g = 0.5 - 0.5 * math.cos(math.pi * t / ramp)
        elif t < on - ramp:
            g = 1.0
        elif t < on:
            g = 0.5 + 0.5 * math.cos(math.pi * (t - on + ramp) / ramp)
        else:
            g = 0.0
        gate.append(g)
    return sat(mul(sq, gate), 1.8)


def s_stamp_slam(rng, n):
    out = zeros(n)
    add_into(out, thump(n, 130, 45, 0.03, 0.09), 0, 1.0)
    slap = burst(rng, ns(0.06), 0.008)
    add_into(out, bp(slap, 1200, 0.7), 0, 1.1)
    add_into(out, hp(slap, 3500), 0, 0.35)
    add_into(out, modes(n, [180, 410, 655, 980], [0.07, 0.05, 0.04, 0.03], [0.5, 0.32, 0.2, 0.12]), 0, 0.8)
    # pens and paper clips hop on the desk
    t = 0.035
    for k in range(4):
        add_into(out, click(rng, ns(0.05), rng.uniform(2200, 4200), 1.0, 0.012), t, 0.16 * (0.8 ** k))
        t += rng.uniform(0.03, 0.06)
    return sat(out, 1.3)


def s_preflight_sign(rng, n):
    out = zeros(n)
    add_into(out, click(rng, ns(0.05), 2100, 0.8, 0.01), 0, 1.0)
    add_into(out, modes(n, [240, 610, 1020], [0.06, 0.04, 0.03], [0.6, 0.35, 0.2]), 0.004, 1.0)
    add_into(out, thump(ns(0.15), 120, 70, 0.02, 0.04), 0.004, 0.6)
    # the lamp comes on with a cheery two-note "bip-bip" (C6, G6)
    for f, t, d in ((1046.5, 0.07, 0.06), (1568.0, 0.14, 0.11)):
        m = ns(d + 0.06)
        tone = [x + 0.25 * y for x, y in zip(osc(f, m), osc(2 * f, m))]
        add_into(out, mul(tone, env_gate(m, 0.004, d, 0.05)), t, 0.32)
    return out


def s_pump_handle_clank(rng, n):
    out = zeros(n)
    for k, t in enumerate((0.0, 0.03, 0.058)):  # ratchet
        add_into(out, click(rng, ns(0.04), 2800 - 200 * k, 1.0, 0.01), t, 0.4)
    t0 = 0.085
    add_into(out, thump(n, 150, 70, 0.025, 0.06), t0, 0.7)
    add_into(out, modes(n, [196, 523, 887, 1340, 2010], [0.35, 0.25, 0.18, 0.12, 0.08],
                        [0.5, 0.4, 0.35, 0.25, 0.15], bend=0.05), t0, 1.0)
    add_into(out, bp(burst(rng, ns(0.1), 0.02), 1500, 0.8), t0, 0.6)
    return sat(out, 1.4)


def s_pump_clip_click(rng, n):
    out = zeros(n)
    add_into(out, click(rng, ns(0.06), 3200, 0.8, 0.012, nf=4500), 0, 1.0)
    add_into(out, click(rng, ns(0.08), 2600, 1.0, 0.014, nf=3800), 0.022, 1.0)
    add_into(out, modes(ns(0.1), [900], [0.02], [0.25]), 0.022, 1.0)
    return out


def s_pump_thrum(rng, n):
    # Motor hum (50 Hz saw), piston chugs 4 per second, a gurgle of fuel, a faint 60s whir.
    # Loop 2.0 s: all periodic layers repeat a whole number of times in 2 s.
    t = [i / SR for i in range(n)]
    motor = lp(osc(50.0, n, "saw", max_harm=20), 650)
    chug = [0.65 + 0.35 * (0.5 + 0.5 * math.cos(TAU * 4.0 * x)) ** 3 for x in t]
    out = [m * c * 0.55 for m, c in zip(motor, chug)]
    add_into(out, osc(100.0, n), 0, 0.22)
    beat = 0.0
    one = thump(ns(0.2), 75, 45, 0.02, 0.05)
    while beat < n / SR:  # piston thump on every chug (times measured from sample 0, so periodic)
        add_into(out, one, beat, 0.35)
        beat += 0.25
    gurgle = lp(noise(rng, n), 320)
    swell = [0.6 + 0.4 * math.sin(TAU * 1.0 * x) for x in t]
    add_into(out, mul(gurgle, swell), 0, 1.6)
    for _ in range(int(n / SR * 5)):  # bubbles
        m = ns(0.04)
        b = mul(osc(sweep(280, 620, m), m), env_gate(m, 0.004, 0.02, 0.016))
        add_into(out, b, rng.uniform(0, n / SR - 0.05), 0.07)
    whir = osc([420.0 + 4.0 * math.sin(TAU * 0.5 * x) for x in t], n)
    add_into(out, whir, 0, 0.05)
    return sat(out, 1.2)


def s_surge_warning(rng, n):
    out = zeros(n)
    # amber warning "boop-beep" (square, low passed)
    for f, t in ((660.0, 0.0), (880.0, 0.14)):
        m = ns(0.13)
        add_into(out, mul(lp(osc(f, m, "square", max_harm=7), 4000), env_gate(m, 0.004, 0.1, 0.02)), t, 0.4)
    # pressure groan under it all
    m = ns(0.95)
    groan_f = [72.0 - 15.0 * (i / m) + 3.0 * math.sin(TAU * 7.0 * i / SR) for i in range(m)]
    add_into(out, mul(lp(osc(groan_f, m, "saw"), 450), env_gate(m, 0.08, 0.7, 0.17)), 0.3, 0.45)
    # three coughs
    for t, g in ((0.32, 1.0), (0.56, 0.8), (0.74, 0.9)):
        m = ns(0.18)
        cough = lp(burst(rng, m, 0.035, attack=0.004), 900)
        add_into(out, cough, t, 1.3 * g)
        add_into(out, thump(m, 95, 50, 0.02, 0.04), t, 0.7 * g)
    # rattle: loose fittings ticking
    t = 0.3
    while t < 1.1:
        g = math.sin(math.pi * (t - 0.3) / 0.8)
        add_into(out, click(rng, ns(0.03), rng.uniform(1500, 3000), 1.0, 0.008), t, 0.22 * g)
        t += rng.uniform(0.015, 0.035)
    return sat(out, 1.3)


def s_brace_thunk(rng, n):
    out = zeros(n)
    add_into(out, thump(n, 110, 45, 0.03, 0.1), 0, 1.0)
    add_into(out, lp(burst(rng, ns(0.2), 0.05), 500), 0, 0.6)
    add_into(out, modes(n, [150, 340, 590, 910], [0.15, 0.1, 0.07, 0.05], [0.4, 0.3, 0.2, 0.1]), 0, 0.8)
    # the pressure held back: a short hiss
    m = ns(0.4)
    add_into(out, mul(hp(noise(rng, m), 3000), env_perc(m, 0.02, 0.12)), 0.02, 0.16)
    return sat(out, 1.3)


def s_pop_spray(rng, n):
    out = zeros(n)
    m = ns(0.12)
    add_into(out, mul(osc(sweep(950, 240, m, 0.012), m), env_perc(m, 0.0005, 0.03)), 0, 0.9)
    add_into(out, hp(burst(rng, ns(0.03), 0.003), 1000), 0, 0.7)
    # the spray: bright hiss with a flutter, held then tailing off
    m = n - ns(0.01)
    hiss = bp(noise(rng, m), 5000, 0.5)
    hiss = [a + 0.6 * b for a, b in zip(hiss, hp(noise(rng, m), 2000))]
    env = []
    for i in range(m):
        t = i / SR
        a = min(1.0, t / 0.02)
        d = 1.0 if t < 0.45 else math.exp(-(t - 0.45) / 0.3)
        flutter = 0.75 + 0.25 * math.sin(TAU * 13.0 * t + 2.0 * math.sin(TAU * 3.1 * t))
        env.append(a * d * flutter)
    add_into(out, mul(hiss, env), 0.01, 0.5)
    for _ in range(6):  # splats of fuel
        k = ns(0.08)
        add_into(out, lp(burst(rng, k, 0.02, 0.002), 500), rng.uniform(0.1, 0.9), 0.35)
    return out


def s_seat_clunk(rng, n):
    out = zeros(n)
    add_into(out, click(rng, ns(0.04), 2400, 0.6, 0.015, nf=3000), 0, 1.0)
    t0 = 0.045
    add_into(out, thump(n, 130, 60, 0.025, 0.06), t0, 0.9)
    add_into(out, modes(n, [230, 560, 980, 1450], [0.12, 0.08, 0.05, 0.04], [0.5, 0.35, 0.25, 0.15]), t0, 1.0)
    add_into(out, bp(burst(rng, ns(0.06), 0.015), 1000, 0.8), t0, 0.5)
    return sat(out, 1.3)


def s_full_ding(rng, n):
    out = zeros(n)
    # the nozzle's auto shut-off clack, then the gas-station bell (E6)
    add_into(out, click(rng, ns(0.06), 1800, 0.7, 0.02, nf=2500), 0, 1.0)
    f = 1318.5
    bell = modes(n, [f, 2.0 * f, 2.76 * f, 4.07 * f, 5.4 * f], [0.6, 0.45, 0.32, 0.2, 0.12],
                 [1.0, 0.3, 0.42, 0.18, 0.1])
    add_into(out, bell, 0.06, 0.9)
    add_into(out, hp(burst(rng, ns(0.02), 0.002), 5000), 0.06, 0.2)
    return out


def s_hose_rip(rng, n):
    out = zeros(n)
    # rubber stretching: a stick-slip creak rising in pitch
    m = ns(0.3)
    creak_f = sweep(90, 260, m)
    creak = osc(creak_f, m, "saw")
    stick = [0.5 + 0.5 * math.sin(TAU * 28.0 * i / SR) ** 2 + rng.uniform(-0.15, 0.15) for i in range(m)]
    creak = bp(mul(creak, stick), 700, 1.0)
    add_into(out, mul(creak, [min(1.0, (i / m) * 1.4) for i in range(m)]), 0, 0.6)
    snap = 0.28
    add_into(out, hp(burst(rng, ns(0.1), 0.02), 800), snap, 1.0)
    add_into(out, thump(ns(0.3), 160, 60, 0.02, 0.05), snap, 0.8)
    # the cartoony "sproing" of the hose whipping back
    m = ns(0.75)
    f = sweep(380, 140, m, 0.2)
    f = [x * (1.0 + 0.08 * math.sin(TAU * 18.0 * i / SR)) for i, x in enumerate(f)]
    add_into(out, mul(osc(f, m, "tri"), env_perc(m, 0.003, 0.22)), snap + 0.01, 0.5)
    add_into(out, mul(hp(noise(rng, m), 3000), env_perc(m, 0.01, 0.25)), snap, 0.18)
    for k in range(3):
        add_into(out, ping(ns(0.2), rng.uniform(2000, 4000), 0.05, 1.0), snap + 0.07 + 0.09 * k + rng.uniform(0, 0.04), 0.14)
    return sat(out, 1.3)


def s_clamp_clunk(rng, n):
    out = zeros(n)
    add_into(out, hp(burst(rng, ns(0.05), 0.01), 3000), 0, 0.25)  # hydraulic "tsk"
    # "ka-"
    add_into(out, modes(n, [520, 1240, 2100], [0.04, 0.03, 0.02], [0.5, 0.3, 0.15]), 0.07, 0.6)
    add_into(out, bp(burst(rng, ns(0.05), 0.008), 1800, 0.8), 0.07, 0.4)
    # "-CHUNK" and the hull ringing
    t0 = 0.15
    add_into(out, thump(n, 90, 35, 0.04, 0.15), t0, 1.0)
    add_into(out, lp(burst(rng, ns(0.3), 0.06), 600), t0, 0.8)
    add_into(out, modes(n, [73, 118, 187, 263, 411, 587], [0.9, 0.7, 0.5, 0.35, 0.25, 0.15],
                        [0.5, 0.45, 0.35, 0.25, 0.15, 0.1], bend=0.04), t0, 0.9)
    m = ns(0.8)
    add_into(out, mul(bp(noise(rng, m), 4000, 0.7), env_perc(m, 0.03, 0.25)), 0.35, 0.18)
    return sat(out, 1.4)


def s_launch_rumble(rng, n):
    # Brown-noise roar, a low engine tone (41 Hz: whole cycles in 3 s), crackle, a slow swell.
    t = [i / SR for i in range(n)]
    roar = lp(brown(rng, n), 180)
    pk = max(1e-9, max(abs(v) for v in roar))
    out = [v / pk for v in roar]
    add_into(out, bp(noise(rng, n), 420, 0.5), 0, 0.35)
    add_into(out, lp(osc(41.0, n, "saw", max_harm=12), 220), 0, 0.3)
    crackle = zeros(n)
    for _ in range(int(n / SR * 30)):
        add_into(crackle, burst(rng, ns(0.02), 0.003), rng.uniform(0, n / SR), rng.uniform(0.3, 1.0))
    add_into(out, bp(crackle, 1500, 0.7), 0, 0.3)
    swell = [0.85 + 0.15 * math.sin(TAU * x / 3.0) for x in t]
    return sat(mul(out, swell), 1.6)


def vibe_note(n, f, amp=1.0):
    """Vibraphone-ish bar: fundamental, the 4x and 10x bar partials, motor tremolo at 6 Hz."""
    out = modes(n, [f, 4.0 * f, 10.0 * f], [1.0, 0.25, 0.08], [1.0, 0.16, 0.04])
    att = ns(0.003)
    for i in range(n):
        trem = 0.85 + 0.15 * math.sin(TAU * 6.0 * i / SR)
        out[i] *= trem * (min(1.0, i / att)) * amp
    return out


def s_pa_chime(rng, n):
    # Airline "ding-dong": E5 then C5.
    out = zeros(n)
    add_into(out, vibe_note(n, 659.26), 0.0, 1.0)
    add_into(out, vibe_note(n, 523.25), 0.5, 0.95)
    return out


def s_hold_door_slide(rng, n):
    out = zeros(n)
    m = ns(1.55)
    ramp = [0.8 + 0.2 * min(1.0, (i / SR) / 0.12) - 0.15 * max(0.0, (i / SR - 1.4) / 0.15) for i in range(m)]
    whine = [a + 0.5 * b for a, b in zip(osc([120.0 * r for r in ramp], m, "saw"), osc([480.0 * r for r in ramp], m))]
    gate = env_gate(m, 0.08, 1.37, 0.1)
    add_into(out, mul(bp(whine, 900, 0.9), gate), 0, 0.6)
    rumble = lp(noise(rng, m), 250)
    rumble = [v * (0.8 + 0.2 * math.sin(TAU * 22.0 * i / SR)) for i, v in enumerate(rumble)]
    add_into(out, mul(rumble, gate), 0, 1.2)
    t0 = 1.5  # the leaf hits its stop
    add_into(out, thump(ns(0.25), 100, 50, 0.02, 0.07), t0, 0.8)
    add_into(out, modes(ns(0.3), [180, 430, 760], [0.1, 0.07, 0.05], [0.5, 0.3, 0.15]), t0, 0.6)
    return sat(out, 1.2)


def s_hold_door_bang(rng, n):
    out = zeros(n)
    add_into(out, click(rng, ns(0.05), 2800, 1.0, 0.02), 0, 0.6)  # the latch gives
    m = ns(0.36)
    whoosh = filt(noise(rng, m), "bp", lambda t: 600 + 2500 * t, 0.8)
    add_into(out, mul(whoosh, env_gate(m, 0.05, 0.25, 0.06)), 0.02, 0.45)
    add_into(out, mul(lp(noise(rng, m), 200), env_gate(m, 0.05, 0.25, 0.06)), 0.02, 0.8)
    t0 = 0.36
    add_into(out, thump(n, 120, 40, 0.03, 0.12), t0, 1.0)
    add_into(out, modes(n, [140, 330, 620, 980, 1530], [0.4, 0.3, 0.2, 0.12, 0.08], [0.5, 0.4, 0.3, 0.2, 0.1]), t0, 0.9)
    add_into(out, bp(burst(rng, ns(0.1), 0.02), 1300, 0.8), t0, 0.7)
    t = t0 + 0.05
    while t < 0.85:  # the leaf rattles in its track
        add_into(out, click(rng, ns(0.03), rng.uniform(900, 1800), 1.0, 0.012), t, 0.25 * (1 - (t - t0) / 0.5))
        t += rng.uniform(0.025, 0.05)
    return sat(out, 1.4)


def s_hold_door_latch(rng, n):
    out = zeros(n)
    for k in range(3):  # lever scraping over its detents
        add_into(out, click(rng, ns(0.03), 3000 + 300 * k, 1.0, 0.006), 0.012 * k, 0.25)
    t0 = 0.06
    add_into(out, modes(n, [700, 1650, 2900], [0.05, 0.035, 0.02], [0.5, 0.3, 0.2]), t0, 1.0)
    add_into(out, thump(ns(0.2), 160, 80, 0.02, 0.03), t0, 0.6)
    add_into(out, bp(burst(rng, ns(0.04), 0.006), 2000, 0.8), t0, 0.5)
    return out


def s_draft_wind(rng, n):
    # Gusting draft through the open hold door. Loop 3.0 s: all modulations have whole cycles in 3 s.
    def fc(t):
        return 750 + 380 * math.sin(TAU * t / 3.0) + 180 * math.sin(TAU * 2.0 * t / 3.0 + 1.0)
    gust = lambda t: 0.75 + 0.25 * math.sin(TAU * t / 3.0 + 0.6)
    out = filt(noise(rng, n), "bp", fc, 1.1)
    out = [v * gust(i / SR) for i, v in enumerate(out)]
    add_into(out, lp(noise(rng, n), 150), 0, 0.6)
    whistle = osc([1200.0 + 60.0 * math.sin(TAU * i / SR / 1.5) for i in range(n)], n)
    add_into(out, [w * 0.04 * gust(i / SR) ** 3 for i, w in enumerate(whistle)], 0, 1.0)
    return sat(out, 1.1)


def s_crate_bump(rng, n):
    out = zeros(n)
    add_into(out, thump(n, 140, 80, 0.02, 0.04), 0, 0.8)
    add_into(out, modes(n, [260, 640, 1100], [0.06, 0.04, 0.025], [0.4, 0.25, 0.15]), 0, 1.0)
    add_into(out, bp(burst(rng, ns(0.04), 0.01), 1200, 0.8), 0, 0.4)
    return out


def s_button_press(rng, n):
    out = zeros(n)
    add_into(out, click(rng, ns(0.04), 1900, 0.8, 0.01), 0, 1.0)
    add_into(out, modes(n, [320, 780], [0.03, 0.02], [0.5, 0.2]), 0.003, 1.0)
    add_into(out, thump(n, 140, 90, 0.015, 0.025), 0.003, 0.5)
    return out


def s_key_turn(rng, n):
    out = zeros(n)
    add_into(out, click(rng, ns(0.04), 3400, 0.5, 0.008), 0, 1.0)
    add_into(out, click(rng, ns(0.04), 3100, 0.6, 0.008), 0.05, 1.0)
    t0 = 0.1  # the detent drops in
    add_into(out, modes(n, [880, 2050, 3300], [0.04, 0.025, 0.015], [0.5, 0.3, 0.15]), t0, 1.0)
    add_into(out, thump(ns(0.15), 180, 100, 0.01, 0.025), t0, 0.5)
    return out


def fizz_sparkle(rng, n, start, end, rate, gain):
    """Carbonation: a crackle of tiny bright ticks, denser at the start, between start and end (s)."""
    out = zeros(n)
    t = start
    while t < end:
        g = 1.0 - 0.6 * (t - start) / max(1e-6, end - start)
        add_into(out, burst(rng, ns(0.004), 0.0006), t, rng.uniform(0.3, 1.0) * g)
        t += rng.expovariate(rate)
    return scale(hp(out, 5500), gain)


def s_fizz_pour(rng, n):
    out = zeros(n)
    # the dispenser lever: a chunky click-clack
    add_into(out, click(rng, ns(0.05), 1700, 0.9, 0.012), 0, 1.0)
    add_into(out, modes(ns(0.1), [420, 980], [0.03, 0.02], [0.4, 0.2]), 0.004, 0.8)
    # the stream: filtered noise whose resonance climbs as the cup fills (the classic rising pour)
    t0, t1 = 0.035, 0.62
    m = ns(t1 - t0 + 0.06)
    stream = filt(noise(rng, m), "bp", lambda t: 450 + 1300 * min(1.0, t / (t1 - t0)) ** 0.8, 3.0)
    gurgle = [0.75 + 0.25 * math.sin(TAU * 17.0 * i / SR + 1.5 * math.sin(TAU * 5.0 * i / SR)) for i in range(m)]
    add_into(out, mul(mul(stream, gurgle), env_gate(m, 0.02, t1 - t0 - 0.02, 0.06)), t0, 1.4)
    add_into(out, mul(lp(noise(rng, m), 300), env_gate(m, 0.02, t1 - t0 - 0.02, 0.06)), t0, 0.35)
    # glugs: little rising sine blips, rising in pitch with the stream
    t = t0 + 0.02
    while t < t1 - 0.04:
        k = (t - t0) / (t1 - t0)
        b = ns(0.035)
        f0 = rng.uniform(380, 520) * (1.0 + 1.2 * k)
        add_into(out, mul(osc(sweep(f0, f0 * 1.9, b), b), env_gate(b, 0.003, 0.018, 0.014)), t, 0.16)
        t += rng.uniform(0.03, 0.07)
    # the tap shuts off with a small clack
    add_into(out, click(rng, ns(0.04), 2300, 0.6, 0.008), t1, 0.5)
    # and the fizz keeps sparkling in the cup
    add_into(out, fizz_sparkle(rng, n, 0.08, 0.78, 260.0, 0.6), 0, 1.0)
    m = n - ns(0.1)
    add_into(out, mul(hp(noise(rng, m), 7000), env_gate(m, 0.1, 0.45, 0.2)), 0.1, 0.05)
    return sat(out, 1.2)


def s_fizz_serve(rng, n):
    out = zeros(n)
    # the slurp: a short gurgly suck, filter sweeping up
    m = ns(0.17)
    slurp = filt(noise(rng, m), "bp", lambda t: 700 + 2200 * min(1.0, t / 0.15), 2.5)
    wob = [0.6 + 0.4 * math.sin(TAU * 32.0 * i / SR) ** 2 for i in range(m)]
    add_into(out, mul(mul(slurp, wob), env_gate(m, 0.03, 0.09, 0.05)), 0, 1.3)
    # the satisfied "ahh", abstract: a warm triangle tone gliding down with a happy wobble
    t0 = 0.15
    m = n - ns(t0)
    f = sweep(620, 470, m, 0.09)
    f = [x * (1.0 + 0.025 * math.sin(TAU * 7.0 * i / SR)) for i, x in enumerate(f)]
    tone = lp(osc(f, m, "tri"), 2500)
    add_into(out, mul(tone, env_gate(m, 0.025, 0.08, 0.14)), t0, 0.55)
    add_into(out, mul(osc([2 * x for x in f], m), env_gate(m, 0.02, 0.05, 0.1)), t0, 0.08)
    # a last little sparkle of bubbles
    add_into(out, fizz_sparkle(rng, n, 0.02, 0.32, 140.0, 0.35), 0, 1.0)
    return out


# --------------------------------------------------------------------------------------------------
# The table: name, generator, length (s), loop?, fade-out (s), what it is, where it goes.
# --------------------------------------------------------------------------------------------------

# --- F4 asteroid field (Docs/Art/AsteroidField_Brief.md, section 6) -------------------------------------

def _klaxon_f(t):
    """One 1.0 s 'ah-OOO-gah' cycle: ah glides 220 -> 330 Hz (0.25 s), OOO holds 330 (0.35 s), gah drops to 260 (0.25 s),
    then a 0.15 s gap. Returns (frequency, amplitude, growl)."""
    c = t % 1.0
    if c < 0.25:
        f = 220.0 * (330.0 / 220.0) ** (c / 0.25)
        a = min(1.0, c / 0.03) * (0.75 + 0.25 * c / 0.25)
        return f, a, 0.0
    if c < 0.60:
        return 330.0, 1.0 - 0.25 * max(0.0, 1.0 - (c - 0.25) / 0.03), 0.0
    if c < 0.85:
        k = (c - 0.60) / 0.25
        f = 330.0 * (260.0 / 330.0) ** min(1.0, k / 0.4)
        a = (1.0 - 0.25 * max(0.0, 1.0 - (c - 0.60) / 0.03)) * min(1.0, (0.85 - c) / 0.04)
        return f, a, 1.0
    return 260.0, 0.0, 0.0


def s_rock_klaxon(rng, n):
    # the cheery car-horn "ah-OOO-gah": two slightly detuned saws through a reed-like 600 Hz band-pass, periodic at 1 s
    fa = [_klaxon_f(i / SR) for i in range(n)]
    f = [x[0] for x in fa]
    saw = [a + b for a, b in zip(osc([v * 0.993 for v in f], n, "saw", max_harm=24), osc([v * 1.007 for v in f], n, "saw", max_harm=24))]
    reed = [0.75 * a + 0.35 * b for a, b in zip(bp(saw, 600, 1.4), lp(saw, 1400))]
    out = [0.0] * n
    for i in range(n):
        _f, a, g = fa[i]
        growl = 1.0 - g * 0.45 * (0.5 + 0.5 * math.sin(TAU * 34.0 * i / SR))
        out[i] = reed[i] * a * growl
    return sat(out, 1.8)


def s_rock_hit_light(rng, n):
    # "CLANG": a hull plate struck from outside, then small rattles
    out = zeros(n)
    add_into(out, thump(ns(0.3), 90, 60, 0.04, 0.09), 0, 1.0)
    add_into(out, modes(n, [310, 523, 811, 1240], [0.6, 0.45, 0.35, 0.3], [0.7, 0.5, 0.35, 0.25], bend=0.02), 0, 0.8)
    add_into(out, hp(burst(rng, ns(0.02), 0.003), 2500), 0, 0.5)
    for k in range(5):
        add_into(out, click(rng, ns(0.05), rng.uniform(1500, 3200), 0.35, 0.01), 0.18 + 0.3 * k / 5 + rng.uniform(0, 0.04))
    return sat(out, 1.3)


def s_rock_hit_heavy(rng, n):
    # "KA-RUNCH" plus a bell: boom, three crumples, then a cheery ship's-bell ding and a debris rattle
    out = zeros(n)
    add_into(out, thump(ns(0.9), 75, 55, 0.05, 0.25), 0, 1.2)
    for t0 in (0.0, 0.11, 0.22):
        cr = sat(bp(burst(rng, ns(0.2), 0.06), rng.uniform(800, 2500), 0.7), 2.5)
        add_into(out, cr, t0, 0.8)
    f = 1318.5                                    # E6
    add_into(out, modes(ns(1.5), [f, 2.0 * f, 2.76 * f, 5.4 * f], [1.2, 0.7, 0.4, 0.2], [1.0, 0.3, 0.4, 0.1]), 0.45, 0.5)
    for k in range(8):
        add_into(out, click(rng, ns(0.05), rng.uniform(1200, 3500), 0.25, 0.012), 0.5 + rng.uniform(0, 0.6))
    return out


def s_rock_glance(rng, n):
    # glancing blow: a grinding scrape (resonant band sliding 1,800 -> 700 Hz) and gravel ticks, no boom
    m = ns(0.6)
    scrape = bp(noise(rng, m), lambda t: 1800.0 * (700.0 / 1800.0) ** min(1.0, t / 0.55), 4.0)
    rough = [0.7 + 0.3 * math.sin(TAU * 47.0 * i / SR + 2.0 * math.sin(TAU * 7.0 * i / SR)) for i in range(m)]
    out = zeros(n)
    add_into(out, mul(mul(scrape, rough), env_gate(m, 0.01, 0.35, 0.24)), 0, 1.0)
    for k in range(9):
        add_into(out, click(rng, ns(0.03), rng.uniform(2500, 5000), 0.3, 0.006), rng.uniform(0.02, 0.55))
    return sat(out, 1.4)


def s_rock_shatter(rng, n):
    # a stony crack, then a gravel burst (layered on RockHitLight)
    out = zeros(n)
    add_into(out, hp(burst(rng, ns(0.05), 0.006), 1800), 0, 1.0)
    add_into(out, thump(ns(0.15), 140, 90, 0.02, 0.04), 0, 0.6)
    for k in range(26):
        t0 = 0.01 + 0.35 * (rng.random() ** 1.6)
        add_into(out, click(rng, ns(0.03), rng.uniform(1800, 6000), rng.uniform(0.15, 0.45), 0.005), t0)
    add_into(out, mul(bp(noise(rng, ns(0.4)), 3000, 0.8), env_perc(ns(0.4), 0.005, 0.09)), 0.01, 0.35)
    return out


def s_rock_whoosh(rng, n):
    # near miss: band-passed noise swelling 300 -> 1,500 Hz, then a doppler dip to 400 Hz, a 40 Hz rumble under it
    def fc(t):
        return 300.0 * 5.0 ** min(1.0, t / 0.45) if t < 0.45 else 1500.0 * (400.0 / 1500.0) ** min(1.0, (t - 0.45) / 0.4)
    swell = [math.sin(math.pi * min(1.0, i / n)) ** 2.2 for i in range(n)]
    air = bp(noise(rng, n), fc, 1.6)
    rum = osc(40.0, n)
    return [2.5 * a * s + 0.12 * r * s for a, r, s in zip(air, rum, swell)]


def s_junk_splat(rng, n):
    # a soft wet splat (low-passed noise slap, 150 Hz thump) and two hollow plastic tray clicks
    out = zeros(n)
    add_into(out, lp(burst(rng, ns(0.15), 0.035, 0.002), 900), 0, 1.0)
    add_into(out, thump(ns(0.2), 150, 110, 0.03, 0.05), 0, 0.8)
    add_into(out, click(rng, ns(0.06), 900, 0.5, 0.03, nf=1400), 0.12)
    add_into(out, click(rng, ns(0.06), 1150, 0.4, 0.025, nf=1700), 0.21)
    return out


def s_scope_ping(rng, n):
    # a soft sonar pip: 1,100 Hz sine, 2 ms attack, about 0.3 s decay
    return mul(osc(1100.0, n), env_perc(n, 0.002, 0.07))


def s_scope_static(rng, n):
    # crackling static: noise band-passed 1-5 kHz with about 15 random pops a second
    hiss = lp(hp(noise(rng, n), 1000), 5000)
    out = [0.35 * v * (0.8 + 0.2 * math.sin(TAU * 0.5 * i / SR)) for i, v in enumerate(hiss)]
    t = 0.0
    while True:
        t += rng.expovariate(15.0)
        if t > n / SR - 0.02:
            break
        add_into(out, hp(burst(rng, ns(0.015), rng.uniform(0.0008, 0.003)), 1200), t, rng.uniform(0.4, 1.0))
    return out


def s_rock_caution(rng, n):
    # a soft two-note "bing-bong" a fourth apart (A5, E5) on the vibraphone, quieter than PAChime
    out = zeros(n)
    add_into(out, vibe_note(n, 880.0), 0.0, 1.0)
    add_into(out, vibe_note(n, 659.26), 0.2, 0.95)
    return out


# --- F5 inside repairs (Docs/Art/InsideRepairs_Brief.md, section 12) --------------------------------------

def s_leak_hiss(rng, n):
    # air rushing out: noise band-passed 2-6 kHz, a slow 0.5 Hz swell (one per 2 s loop), a low rumble under it
    air = lp(hp(noise(rng, n), 2000), 6000)
    out = [v * (0.75 + 0.25 * math.sin(TAU * 0.5 * i / SR)) for i, v in enumerate(air)]
    add_into(out, lp(noise(rng, n), 120), 0, 4.0)
    return out


def s_fire_crackle(rng, n):
    # campfire: a low roar with soft "fwoo" gusts (0.5 and 1.5 Hz, whole cycles in 2 s) and random crackle pops
    roar = bp(noise(rng, n), 350, 0.8)
    gust = [0.5 + 0.3 * math.sin(TAU * 0.5 * i / SR) + 0.2 * math.sin(TAU * 1.5 * i / SR + 1.0) for i in range(n)]
    out = scale(mul(roar, gust), 1.2)
    t = 0.0
    while True:
        t += rng.expovariate(22.0)
        if t > n / SR - 0.03:
            break
        add_into(out, hp(burst(rng, ns(0.012), rng.uniform(0.0005, 0.002)), 1500), t, rng.uniform(0.2, 0.9))
        if rng.random() < 0.15:
            add_into(out, click(rng, ns(0.03), rng.uniform(600, 1200), 0.5, 0.01), t, 0.5)
    return out


def s_box_sparks(rng, n):
    # electric crackle and spits: short gated bursts of a 120 Hz buzz (whole cycles in 1.5 s) with bright ticks
    out = zeros(n)
    hum = osc(120.0, n, "square", max_harm=15)
    t = 0.0
    while True:
        t += rng.expovariate(9.0)
        if t > n / SR - 0.12:
            break
        m = ns(rng.uniform(0.03, 0.09))
        o = ns(t)
        seg = [hum[(o + i) % n] * (0.6 + 0.4 * rng.random()) for i in range(m)]
        add_into(out, mul(seg, env_gate(m, 0.002, m / SR - 0.017, 0.015)), t, 0.35)
        for _k in range(rng.randint(2, 5)):
            add_into(out, hp(burst(rng, ns(0.01), 0.0008), 2500), t + rng.uniform(0, m / SR), rng.uniform(0.4, 1.0))
    add_into(out, hp(noise(rng, n), 4000), 0, 0.03)
    return out


def s_leak_burst(rng, n):
    # the first second of a hole: a thump, a big "FWOOOSH" falling 2,500 -> 350 Hz, the 2-6 kHz hiss fading in under it
    out = zeros(n)
    add_into(out, thump(ns(0.4), 90, 45, 0.04, 0.12), 0, 1.0)
    whoosh = bp(noise(rng, n), lambda t: 2500 * (350 / 2500) ** min(1.0, t / 0.6), 1.2)
    add_into(out, mul(whoosh, env_perc(n, 0.01, 0.35)), 0, 3.0)
    hiss = lp(hp(noise(rng, n), 2000), 6000)
    add_into(out, mul(hiss, [min(1.0, max(0.0, (i / SR - 0.25) / 0.4)) for i in range(n)]), 0, 0.6)
    return sat(out, 1.3)


def s_plug_whistle(rng, n):
    # a thin wavering 2.2 kHz whistle, a kettle almost boiling (every modulation has whole cycles in 1.5 s)
    f = [2200.0 + 18.0 * math.sin(TAU * i / SR / 0.75) + 7.0 * math.sin(TAU * 4.0 * i / SR) for i in range(n)]
    amp = [0.7 + 0.2 * math.sin(TAU * i / SR / 1.5) + 0.1 * math.sin(TAU * 6.0 * i / SR) for i in range(n)]
    out = mul(osc(f, n), amp)
    add_into(out, bp(noise(rng, n), 2200, 4.0), 0, 0.5)
    return out


def s_cork_whistle(rng, n):
    # a squeaky rubbery whistle with a comic 3 Hz wobble
    f = [1400.0 * (1.0 + 0.10 * math.sin(TAU * 3.0 * i / SR) + 0.03 * math.sin(TAU * 11.0 * i / SR)) for i in range(n)]
    out = mul(lp(osc(f, n, "tri"), 4000), [0.75 + 0.25 * math.sin(TAU * 2.0 * i / SR) ** 2 for i in range(n)])
    add_into(out, bp(noise(rng, n), 1400, 3.0), 0, 0.3)
    return out


def s_cork_thwump(rng, n):
    # a suction-cup "thwump": a short suck sweeping down, then a soft low thump
    out = zeros(n)
    m = ns(0.08)
    add_into(out, mul(bp(noise(rng, m), lambda t: 1800 - 15000 * t, 2.0), env_gate(m, 0.01, 0.04, 0.03)), 0, 0.5)
    add_into(out, thump(n - ns(0.05), 220, 70, 0.03, 0.08), 0.05, 1.0)
    b = ns(0.12)
    add_into(out, mul(osc(sweep(300, 120, b), b), env_perc(b, 0.003, 0.03)), 0.05, 0.4)
    return out


def s_cork_pop(rng, n):
    # a champagne-cork pop: a click, a quick rising tube "pop" and a little fizz
    out = zeros(n)
    add_into(out, hp(burst(rng, ns(0.01), 0.0015), 800), 0, 1.0)
    m = ns(0.08)
    add_into(out, mul(osc(sweep(380, 900, m, 0.02), m), env_perc(m, 0.001, 0.02)), 0, 0.9)
    add_into(out, thump(ns(0.1), 160, 90, 0.01, 0.02), 0, 0.5)
    add_into(out, mul(hp(noise(rng, ns(0.2)), 3000), env_perc(ns(0.2), 0.005, 0.05)), 0.01, 0.15)
    return out


def s_plate_clunk(rng, n):
    # a metal plate slapped flat on a wall: thunk and a short ring
    out = zeros(n)
    add_into(out, thump(n, 130, 60, 0.02, 0.06), 0, 1.0)
    add_into(out, modes(n, [240, 575, 1010, 1620], [0.16, 0.12, 0.08, 0.05], [0.5, 0.4, 0.25, 0.12], bend=0.02), 0, 0.8)
    add_into(out, bp(burst(rng, ns(0.03), 0.006), 1500, 0.8), 0, 0.5)
    return sat(out, 1.2)


def s_magnet_clack(rng, n):
    # two fast clacks, the magnets grabbing
    out = zeros(n)
    for k, t in enumerate((0.0, 0.045)):
        add_into(out, click(rng, ns(0.06), 2600 - 300 * k, 1.0, 0.012, nf=3200), t, 0.9)
        add_into(out, modes(ns(0.08), [820 + 60 * k, 1900], [0.025, 0.015], [0.4, 0.2]), t, 0.8)
    return out


def s_plate_pop_clang(rng, n):
    # the plate pops off: a rising "ploink", then two clanging bounces on the floor
    out = zeros(n)
    m = ns(0.15)
    add_into(out, mul(osc(sweep(420, 760, m, 0.03), m), env_perc(m, 0.002, 0.05)), 0, 0.9)
    add_into(out, click(rng, ns(0.05), 1800, 0.6, 0.01), 0, 0.6)
    for t, g in ((0.42, 1.0), (0.68, 0.6)):
        add_into(out, thump(ns(0.25), 110, 60, 0.02, 0.05), t, 0.7 * g)
        add_into(out, modes(ns(0.5), [260, 610, 1070, 1700, 2450], [0.22, 0.16, 0.1, 0.07, 0.05],
                            [0.45, 0.4, 0.3, 0.18, 0.1], bend=0.03), t, g)
    return sat(out, 1.3)


def s_weld_buzz(rng, n):
    # arc hum: a 120 Hz buzzy square (whole cycles in 1 s) under fizzing noise that flickers with it, steady
    out = scale(lp(osc(120.0, n, "square", max_harm=30), 2500), 0.5)
    fizz = hp(noise(rng, n), 3000)
    add_into(out, [v * (0.8 + 0.2 * math.sin(TAU * 120.0 * i / SR)) for i, v in enumerate(fizz)], 0, 0.35)
    t = 0.0
    while True:
        t += rng.expovariate(30.0)
        if t > n / SR - 0.01:
            break
        add_into(out, hp(burst(rng, ns(0.006), 0.0006), 2000), t, rng.uniform(0.2, 0.6))
    return sat(out, 1.4)


def s_weld_crackle(rng, n):
    # arc crackle pops: 5-9 bright pops 12-35 ms apart, each with a blip of the 120 Hz buzz (variants by seed)
    out = zeros(n)
    t = 0.0
    for _k in range(rng.randint(5, 9)):
        add_into(out, hp(burst(rng, ns(0.015), rng.uniform(0.0006, 0.002)), rng.uniform(1500, 3500)), t, rng.uniform(0.5, 1.0))
        add_into(out, mul(osc(120.0, ns(0.02), "square", max_harm=20), env_perc(ns(0.02), 0.001, 0.006)), t, 0.25)
        t += rng.uniform(0.012, 0.035)
        if t > 0.24:
            break
    return sat(out, 1.5)


def s_weld_done(rng, n):
    # the big "KA-CLANK", then a short cooling tick-tick-tick
    out = zeros(n)
    add_into(out, click(rng, ns(0.05), 2200, 0.8, 0.01), 0, 0.8)
    t0 = 0.07
    add_into(out, thump(ns(0.4), 110, 50, 0.03, 0.1), t0, 1.2)
    add_into(out, modes(n - ns(t0), [190, 455, 800, 1250, 1870], [0.5, 0.38, 0.25, 0.16, 0.1],
                        [0.6, 0.5, 0.35, 0.2, 0.12], bend=0.02), t0, 1.0)
    add_into(out, bp(burst(rng, ns(0.08), 0.02), 1600, 0.8), t0, 0.7)
    for k, t in enumerate((0.62, 0.78, 0.97)):
        add_into(out, click(rng, ns(0.03), 3600 + 200 * k, 0.35, 0.006), t)
    return sat(out, 1.4)


def s_cable_yank(rng, n):
    # a cable twanging taut (pitch rising), a whip, then a distant clonk
    out = zeros(n)
    m = ns(0.35)
    add_into(out, mul(lp(osc(sweep(140, 210, m, 0.05), m, "saw", max_harm=20), 1800), env_perc(m, 0.002, 0.12)), 0, 0.8)
    w = ns(0.18)
    add_into(out, mul(bp(noise(rng, w), lambda t: 900 + 12000 * t, 1.5), env_gate(w, 0.03, 0.08, 0.07)), 0.12, 1.0)
    add_into(out, thump(ns(0.25), 120, 70, 0.02, 0.05), 0.5, 0.35)
    add_into(out, lp(modes(ns(0.3), [300, 720, 1150], [0.12, 0.08, 0.05], [0.4, 0.3, 0.2]), 1500), 0.5, 0.35)
    return out


def s_tape_rip(rng, n):
    # duct tape off the roll, "zzzrip": noise chopped by the adhesive letting go (70-110 Hz, speeding up), the band
    # rising, and a small tear-off snap (variants by seed: length and rate)
    m = ns(rng.uniform(0.32, 0.42))
    rate = rng.uniform(70, 110)
    grit = [max(0.0, math.sin(TAU * rate * (i / SR) * (1 + 0.6 * i / m))) ** 3 for i in range(m)]
    rip = bp(mul(noise(rng, m), grit), lambda t: 1500 + 3000 * t, 0.9)
    out = zeros(n)
    add_into(out, mul(rip, env_gate(m, 0.02, m / SR - 0.08, 0.06)), 0.01, 2.0)
    add_into(out, hp(burst(rng, ns(0.02), 0.002), 2500), 0.01 + m / SR - 0.05, 0.4)
    return sat(out, 1.3)


def s_tape_flutter(rng, n):
    # a loose flap fluttering "brrrt" in the draft: 26 Hz flaps of mid noise, gusting (whole cycles in 1 s)
    flap = [max(0.0, math.sin(TAU * 26.0 * i / SR)) ** 4 for i in range(n)]
    gust = [0.55 + 0.3 * math.sin(TAU * 1.0 * i / SR) + 0.15 * math.sin(TAU * 3.0 * i / SR + 0.7) for i in range(n)]
    out = mul(mul(bp(noise(rng, n), 700, 1.0), flap), gust)
    add_into(out, mul(lp(noise(rng, n), 300), gust), 0, 0.25)
    return sat(scale(out, 2.0), 1.3)


def s_tape_peel(rng, n):
    # a rude raspberry "pbbbt", a rip, then a little "fwip" as the strips go out of the hole
    out = zeros(n)
    m = ns(0.42)
    f = [95.0 + 25.0 * math.sin(TAU * 7.0 * i / SR) + rng.uniform(-6, 6) for i in range(m)]
    flut = [0.55 + 0.45 * max(0.0, math.sin(TAU * 31.0 * i / SR)) for i in range(m)]
    add_into(out, mul(bp(mul(osc(f, m, "saw", max_harm=30), flut), 650, 0.7), env_gate(m, 0.02, 0.32, 0.08)), 0, 1.4)
    add_into(out, s_tape_rip(rng, ns(0.45)), 0.38, 0.7)
    w = ns(0.14)
    add_into(out, mul(bp(noise(rng, w), lambda t: 1200 + 20000 * t, 2.0), env_gate(w, 0.02, 0.05, 0.07)), 0.8, 0.8)
    return sat(out, 1.2)


def s_wrench_ratchet(rng, n):
    # ratchet clicks, 8 a second (4 per 0.5 s loop)
    out = zeros(n)
    k = 0
    while k * 0.125 < n / SR:
        add_into(out, click(rng, ns(0.05), rng.uniform(3000, 3300), 1.0, 0.008), k * 0.125 + 0.01)
        add_into(out, modes(ns(0.06), [1250, 2700], [0.02, 0.012], [0.3, 0.15]), k * 0.125 + 0.01, 0.6)
        k += 1
    return out


def s_fuse_click(rng, n):
    # a fuse snapping home: click-thunk, then the box's 120 Hz hum starting
    out = zeros(n)
    add_into(out, click(rng, ns(0.04), 2400, 1.0, 0.01), 0, 0.8)
    add_into(out, thump(ns(0.15), 170, 90, 0.01, 0.03), 0.01, 0.7)
    m = n - ns(0.06)
    add_into(out, mul(lp(osc(120.0, m, "square", max_harm=20), 1200), [min(1.0, i / ns(0.12)) for i in range(m)]), 0.06, 0.25)
    return out


def s_box_door_slam(rng, n):
    # a small steel door slammed shut, then a rattle
    out = zeros(n)
    add_into(out, thump(ns(0.2), 160, 80, 0.015, 0.04), 0, 0.9)
    add_into(out, modes(n, [420, 980, 1650, 2400], [0.1, 0.07, 0.05, 0.03], [0.5, 0.4, 0.25, 0.12], bend=0.02), 0, 0.9)
    add_into(out, bp(burst(rng, ns(0.03), 0.005), 2200, 0.8), 0, 0.6)
    t = 0.04
    while t < 0.3:
        add_into(out, click(rng, ns(0.03), rng.uniform(1600, 2800), 1.0, 0.008), t, 0.3 * (1 - (t - 0.04) / 0.28))
        t += rng.uniform(0.02, 0.04)
    return sat(out, 1.3)


def s_smack_thud(rng, n):
    # a palm on a metal box: a soft slap and a hollow "BONK"
    out = zeros(n)
    add_into(out, lp(burst(rng, ns(0.03), 0.006, 0.001), 1200), 0, 0.6)
    add_into(out, thump(n, 210, 150, 0.02, 0.07), 0, 1.0)
    add_into(out, modes(n, [205, 530, 870], [0.12, 0.06, 0.035], [0.6, 0.3, 0.12], bend=0.04), 0, 0.8)
    return sat(out, 1.2)


def s_zap(rng, n):
    # "BZZT-POW" and a cartoon spring "boing" as you fly back
    out = zeros(n)
    m = ns(0.2)
    bz = [0.8 * a + 0.5 * b for a, b in zip(osc(95.0, m, "saw", max_harm=60), hp(noise(rng, m), 2500))]
    add_into(out, mul(bz, env_gate(m, 0.003, 0.17, 0.02)), 0, 1.0)
    t0 = 0.2
    add_into(out, thump(ns(0.4), 140, 45, 0.03, 0.1), t0, 1.3)
    add_into(out, bp(burst(rng, ns(0.12), 0.03), 1200, 0.7), t0, 1.0)
    t1 = 0.33
    b = n - ns(t1)
    f = [330.0 * (1.0 + 0.35 * math.exp(-i / SR / 0.18) * math.sin(TAU * 16.0 * i / SR)) for i in range(b)]
    add_into(out, mul(osc(f, b, "tri"), env_perc(b, 0.005, 0.18)), t1, 0.55)
    return sat(out, 1.5)


def s_bolt_clunk(rng, n):
    # a bolt run home: one heavy clunk
    out = zeros(n)
    add_into(out, click(rng, ns(0.03), 2600, 0.5, 0.006), 0, 0.6)
    add_into(out, thump(n - ns(0.012), 150, 70, 0.015, 0.05), 0.012, 1.0)
    add_into(out, modes(n - ns(0.012), [340, 860, 1500], [0.07, 0.045, 0.03], [0.5, 0.3, 0.15]), 0.012, 0.8)
    return sat(out, 1.3)


def s_strap_twang(rng, n):
    # a strap snapping loose: a snap, a low twang bending down, and the crate's hop thump
    out = zeros(n)
    add_into(out, hp(burst(rng, ns(0.015), 0.002), 1500), 0, 0.7)
    m = ns(0.45)
    f = [110.0 * (1.0 + 0.15 * math.exp(-i / SR / 0.05)) * (1.0 + 0.02 * math.sin(TAU * 9.0 * i / SR)) for i in range(m)]
    add_into(out, mul(lp(osc(f, m, "saw", max_harm=25), 1500), env_perc(m, 0.002, 0.14)), 0, 0.9)
    add_into(out, thump(ns(0.2), 120, 60, 0.02, 0.05), 0.28, 0.8)
    add_into(out, modes(ns(0.2), [230, 560], [0.06, 0.04], [0.4, 0.2]), 0.28, 0.5)
    return sat(out, 1.2)


def s_extinguisher_spray(rng, n):
    # pressurised foam "FSSHHH" (noise 0.9-9 kHz, a slight flow wobble) with wet sputters, about 14 a second
    jet = lp(hp(noise(rng, n), 900), 9000)
    out = [v * (0.85 + 0.1 * math.sin(TAU * 2.0 * i / SR) + 0.05 * math.sin(TAU * 7.0 * i / SR)) for i, v in enumerate(jet)]
    t = 0.0
    while True:
        t += rng.expovariate(14.0)
        if t > n / SR - 0.05:
            break
        m = ns(rng.uniform(0.015, 0.04))
        add_into(out, mul(lp(noise(rng, m), 700), env_gate(m, 0.003, m / SR - 0.013, 0.01)), t, rng.uniform(0.6, 1.4))
    return out


def s_extinguisher_empty(rng, n):
    # a weak "pfft" and a sad wheeze sliding down
    out = zeros(n)
    m = ns(0.12)
    add_into(out, mul(hp(noise(rng, m), 1200), env_perc(m, 0.004, 0.03)), 0, 0.8)
    w = ns(0.42)
    wz = [0.5 * a + 0.5 * b for a, b in zip(bp(noise(rng, w), 900, 2.0), osc(sweep(700, 380, w), w, "tri"))]
    add_into(out, mul(wz, env_gate(w, 0.05, 0.22, 0.15)), 0.13, 0.45)
    return out


def s_fire_whoomph(rng, n):
    # a fire growing a size: a soft "WHOOMPH" (low noise swelling up and back, a slow-attack thump)
    out = zeros(n)
    m = ns(0.7)
    roar = bp(noise(rng, m), lambda t: 180 + 700 * min(1.0, t / 0.15) * math.exp(-t / 0.4), 0.9)
    add_into(out, mul(roar, env_gate(m, 0.06, 0.1, 0.5)), 0, 2.0)
    add_into(out, thump(ns(0.5), 70, 40, 0.08, 0.15, attack=0.03), 0, 0.9)
    return sat(out, 1.2)


def s_steam_hiss(rng, n):
    # a fire going out: a sizzle of tiny pops, into a long "tssss"
    out = zeros(n)
    t = 0.0
    while t < 0.3:
        add_into(out, hp(burst(rng, ns(0.01), 0.001), 3000), t, rng.uniform(0.3, 0.9))
        t += rng.expovariate(90.0)
    hiss = lp(hp(noise(rng, n), 3500), 10000)
    add_into(out, mul(hiss, [min(1.0, i / ns(0.15)) * math.exp(-max(0.0, i / SR - 0.2) / 0.4) for i in range(n)]), 0, 0.9)
    return out


def s_foam_splat(rng, n):
    # foam hitting someone: a wet "splut" and a few bubble blips
    out = zeros(n)
    add_into(out, lp(burst(rng, ns(0.12), 0.03, 0.002), 1400), 0, 1.0)
    add_into(out, thump(ns(0.12), 190, 120, 0.02, 0.03), 0, 0.5)
    for k in range(5):
        b = ns(0.025)
        f0 = rng.uniform(600, 1100)
        add_into(out, mul(osc(sweep(f0, f0 * 1.8, b), b), env_gate(b, 0.002, 0.01, 0.012)), 0.06 + 0.03 * k + rng.uniform(0, 0.015), 0.12)
    return out


def s_lost_overboard(rng, n):
    # a rising slide-whistle "fwooop" (600 -> 2,000 Hz) and a tiny distant "plink"
    out = zeros(n)
    m = ns(0.55)
    f = [600.0 * (2000.0 / 600.0) ** ((i / m) ** 0.8) * (1.0 + 0.012 * math.sin(TAU * 6.0 * i / SR)) for i in range(m)]
    tone = [a + 0.15 * b for a, b in zip(lp(osc(f, m, "tri"), 5000), bp(noise(rng, m), 1500, 0.8))]
    add_into(out, mul(tone, env_gate(m, 0.04, 0.4, 0.11)), 0, 0.7)
    add_into(out, lp(ping(ns(0.15), 2900, 0.05, 1.0), 4000), 0.62, 0.12)
    return out


# --------------------------------------------------------------------------------------------------
# F6a: EVA (Docs/Art/EVA_Brief.md "Sounds")
# --------------------------------------------------------------------------------------------------

def gate_pulses(n, period, on, ramp=0.008):
    g = []
    for i in range(n):
        t = (i / SR) % period
        if t < ramp:
            v = 0.5 - 0.5 * math.cos(math.pi * t / ramp)
        elif t < on - ramp:
            v = 1.0
        elif t < on:
            v = 0.5 + 0.5 * math.cos(math.pi * (t - on + ramp) / ramp)
        else:
            v = 0.0
        g.append(v)
    return g


def creak(rng, n, f0, f1, rough=0.35):
    # a hinge groan: a rough saw gliding f0 -> f1 with a stick-slip wobble, band-limited
    f = [a * (1.0 + 0.04 * math.sin(TAU * 11.0 * i / SR) + rough * 0.06 * math.sin(TAU * 37.0 * i / SR))
         for i, a in enumerate(sweep(f0, f1, n))]
    return bp(osc(f, n, "saw"), (f0 + f1) * 1.2, 0.9)


def rustle(rng, n, amt=1.0):
    # fabric: band noise with a slow random swell
    x = bp(noise(rng, n), 2400, 0.6)
    sw, v, tgt = [], 0.0, 0.0
    for i in range(n):
        if i % ns(0.06) == 0:
            tgt = rng.uniform(0.0, 1.0) ** 2
        v += (tgt - v) * 0.0015
        sw.append(v * amt)
    return mul(x, sw)


def zip_run(rng, n, rate=60.0):
    out = zeros(n)
    t = 0.0
    while t < n / SR - 0.01:
        add_into(out, bp(burst(rng, ns(0.006), 0.0012), rng.uniform(3500, 4500), 2.0), t, rng.uniform(0.5, 0.9))
        t += 1.0 / rate * rng.uniform(0.8, 1.2)
    return out


def hiss_shape(rng, n, f, env):
    return mul(lp(hp(noise(rng, n), f), 12000), env)


def s_door_wheel(rng, n):
    # three ratchety turns (clicks, 7 a second), a squeal in the middle, a clack at the end
    out = zeros(n)
    t = 0.0
    while t < 1.7:
        add_into(out, click(rng, ns(0.05), rng.uniform(1700, 1900), 1.0, 0.012), t, 0.8)
        t += 1.0 / 7.0
    m = ns(0.5)
    add_into(out, mul(creak(rng, m, 900, 1300), env_gate(m, 0.08, 0.25, 0.17)), 0.7, 0.35)
    add_into(out, modes(ns(0.25), [520, 1210, 2600], [0.12, 0.06, 0.03], [1.0, 0.5, 0.25]), 1.78, 1.0)
    add_into(out, bp(burst(rng, ns(0.03), 0.004), 2200, 1.0), 1.78, 0.6)
    return out


def s_door_seal(rng, n):
    # a heavy clunk and a rubber "squeak-thup"
    out = zeros(n)
    add_into(out, thump(ns(0.3), 120, 70, 0.03, 0.08), 0, 1.0)
    add_into(out, modes(ns(0.3), [310, 740], [0.08, 0.04], [0.5, 0.25]), 0, 0.6)
    m = ns(0.12)
    add_into(out, mul(osc(sweep(1400, 900, m), m, "tri"), env_gate(m, 0.01, 0.06, 0.05)), 0.16, 0.25)
    add_into(out, thump(ns(0.12), 180, 110, 0.02, 0.03), 0.30, 0.6)
    return out


def s_door_swing(rng, n):
    # a low creak and a soft stop
    out = zeros(n)
    m = ns(0.6)
    add_into(out, mul(creak(rng, m, 180, 140, 0.6), env_gate(m, 0.1, 0.35, 0.15)), 0, 0.7)
    add_into(out, thump(ns(0.2), 110, 80, 0.02, 0.05), 0.62, 0.7)
    return out


def s_airlock_buzz(rng, n):
    # a refused CYCLE: low two-pulse "bzz-bzz", grumpier than the launch key (square 150 Hz)
    sq = [x + 0.5 * y for x, y in zip(osc(150.0, n, "square"), osc(151.5, n, "square"))]
    sq = lp(sq, 2600)
    return sat(mul(sq, gate_pulses(n, 0.27, 0.19)), 1.4)


def s_cycle_out(rng, n):
    # depressurising: pump chugs under a hiss that rises then thins to silence, a last frost "tink"
    out = zeros(n)
    for k in range(13):
        add_into(out, thump(ns(0.25), 95, 60, 0.04, 0.07), 0.15 + 0.32 * k, 0.8 * (1.0 - 0.05 * k))
        add_into(out, bp(burst(rng, ns(0.08), 0.02), 500, 1.2), 0.15 + 0.32 * k, 0.25)
    env = []
    for i in range(n):
        t = i / SR
        a = min(1.0, t / 0.8)
        env.append(a * (max(0.0, 1.0 - max(0.0, t - 1.2) / 3.2)) ** 2)
    f = 2000
    add_into(out, hiss_shape(rng, n, f, env), 0, 0.7)
    add_into(out, ping(ns(0.3), 3950, 0.08, 1.0), 4.55, 0.25)
    return out


def s_cycle_in(rng, n):
    # repressurising: rushing air rising in pitch, then a cheery "ding" (E6)
    out = zeros(n)
    rush = noise(rng, n)
    y, lo = [], 0.0
    for i, v in enumerate(rush):                      # a one-pole low-pass whose corner rises 300 -> 6,000 Hz
        t = i / SR
        fc = 300.0 * (20.0 ** min(1.0, t / 4.2))
        a = 1.0 - math.exp(-TAU * fc / SR)
        lo += a * (v - lo)
        y.append(lo)
    env = [min(1.0, (i / SR) / 0.5) * (1.0 if i / SR < 4.0 else max(0.0, 1.0 - (i / SR - 4.0) / 0.3)) for i in range(n)]
    add_into(out, mul(y, env), 0, 1.0)
    add_into(out, vibe_note(ns(0.9), 1318.5), 4.1, 0.5)
    return out


def dogs(rng, out, t0, k=8, gap=0.06):
    for i in range(k):
        add_into(out, click(rng, ns(0.06), rng.uniform(1100, 1300), 1.0, 0.02), t0 + gap * i, 0.7)


def s_hatch_open(rng, n):
    # eight locking dogs clacking in a row, a seal "thwuck", a long hinge groan
    out = zeros(n)
    dogs(rng, out, 0.02)
    add_into(out, lp(burst(rng, ns(0.12), 0.03), 900), 0.55, 0.9)
    add_into(out, thump(ns(0.15), 140, 90, 0.02, 0.04), 0.55, 0.6)
    m = ns(0.8)
    add_into(out, mul(creak(rng, m, 150, 105, 0.8), env_gate(m, 0.1, 0.5, 0.2)), 0.65, 0.6)
    return out


def s_hatch_close(rng, n):
    # a groan, a deep BOOM, the dogs clacking home
    out = zeros(n)
    m = ns(0.5)
    add_into(out, mul(creak(rng, m, 110, 150, 0.8), env_gate(m, 0.05, 0.3, 0.15)), 0, 0.5)
    add_into(out, thump(ns(0.6), 75, 42, 0.05, 0.22), 0.5, 1.0)
    add_into(out, modes(ns(0.6), [180, 410, 930], [0.25, 0.12, 0.05], [0.5, 0.3, 0.15]), 0.5, 0.6)
    dogs(rng, out, 0.95)
    return out


def s_suit_up(rng, n):
    # a 5 s wiggle: rustles, a zip, two buckle clicks, the helmet clunk and a seal "pssht" at 4.6 s
    out = zeros(n)
    add_into(out, rustle(rng, ns(2.0)), 0.0, 0.7)
    add_into(out, zip_run(rng, ns(0.6)), 1.9, 0.6)
    for t in (2.8, 3.2):
        add_into(out, click(rng, ns(0.06), 2600, 1.0, 0.015), t, 0.7)
    add_into(out, rustle(rng, ns(0.8), 0.6), 3.3, 0.5)
    add_into(out, thump(ns(0.2), 160, 100, 0.02, 0.05), 4.25, 0.8)
    add_into(out, modes(ns(0.3), [700, 1550], [0.08, 0.04], [0.4, 0.2]), 4.25, 0.6)
    m = ns(0.3)
    add_into(out, hiss_shape(rng, m, 3000, env_gate(m, 0.01, 0.1, 0.19)), 4.6, 0.5)
    return out


def s_suit_off(rng, n):
    # the reverse in 3 s: a seal pop, the helmet lifting, a zip, rustles
    out = zeros(n)
    add_into(out, thump(ns(0.08), 400, 200, 0.01, 0.02), 0.05, 0.7)
    m = ns(0.2)
    add_into(out, hiss_shape(rng, m, 2500, env_gate(m, 0.005, 0.05, 0.14)), 0.06, 0.4)
    add_into(out, modes(ns(0.25), [650, 1450], [0.06, 0.03], [0.4, 0.2]), 0.5, 0.5)
    add_into(out, zip_run(rng, ns(0.5), 70), 1.0, 0.6)
    add_into(out, rustle(rng, ns(1.3)), 1.6, 0.7)
    return out


def s_clip_on(rng, n):
    # a carabiner "click-clack" and a little spring ring
    out = zeros(n)
    add_into(out, click(rng, ns(0.08), 3200, 1.0, 0.01), 0.0, 0.9)
    add_into(out, click(rng, ns(0.12), 2500, 1.0, 0.02), 0.07, 1.0)
    add_into(out, ping(ns(0.2), 4100, 0.06, 1.0), 0.08, 0.2)
    return out


def s_reel_ratchet(rng, n):
    # chunky ratchet clicks, 6 a second (3 per 0.5 s loop), lower than the wrench
    out = zeros(n)
    k = 0
    while k / 6.0 < n / SR:
        add_into(out, click(rng, ns(0.07), rng.uniform(1500, 1650), 1.0, 0.012), k / 6.0 + 0.01)
        add_into(out, modes(ns(0.08), [620, 1400], [0.03, 0.015], [0.4, 0.2]), k / 6.0 + 0.01, 0.6)
        k += 1
    return out


def s_reel_payout(rng, n):
    # a free-spooling reel: fast light ticking (20 a second)
    out = zeros(n)
    k = 0
    while k / 20.0 < n / SR:
        add_into(out, click(rng, ns(0.03), rng.uniform(3600, 4000), 1.0, 0.004), k / 20.0 + 0.003, rng.uniform(0.5, 0.8))
        k += 1
    add_into(out, bp(noise(rng, n), 900, 0.7), 0, 0.05)
    return out


def s_reel_lever(rng, n):
    # a detent scrape and a heavy clack
    out = zeros(n)
    m = ns(0.12)
    add_into(out, mul(bp(noise(rng, m), 2800, 1.5), env_gate(m, 0.01, 0.06, 0.05)), 0, 0.4)
    add_into(out, modes(ns(0.2), [480, 1150, 2400], [0.06, 0.03, 0.015], [1.0, 0.5, 0.2]), 0.13, 1.0)
    add_into(out, bp(burst(rng, ns(0.02), 0.003), 2000, 1.0), 0.13, 0.5)
    return out


def s_self_reel(rng, n):
    # a small winch motor whirring: a 180 Hz buzz with a 2 Hz load wobble (two cycles per 1 s loop), gear whine
    f = [180.0 * (1.0 + 0.03 * math.sin(TAU * 2.0 * i / SR)) for i in range(n)]
    m = lp(osc(f, n, "saw"), 1800)
    w = osc([x * 7.0 for x in f], n)
    return [a + 0.12 * b + 0.04 * c for a, b, c in zip(m, w, bp(noise(rng, n), 1200, 0.8))]


def s_rail_grab(rng, n):
    # a glove landing on a rail: a padded "thunk", a faint ring
    out = zeros(n)
    add_into(out, thump(ns(0.12), 210, 140, 0.01, 0.03), 0, 1.0)
    add_into(out, lp(burst(rng, ns(0.05), 0.01), 1200), 0, 0.5)
    add_into(out, ping(ns(0.25), 1850, 0.09, 1.0), 0.005, 0.12)
    return out


def s_rail_hands(rng, n):
    # hand over hand: soft pats (two per 0.6 s loop) and a rubbery squeak
    out = zeros(n)
    for t in (0.02, 0.32):
        add_into(out, thump(ns(0.08), 230, 160, 0.01, 0.02), t, 0.8)
        add_into(out, lp(burst(rng, ns(0.04), 0.008), 1500), t, 0.4)
    m = ns(0.07)
    add_into(out, mul(osc(sweep(1700, 2300, m), m, "tri"), env_gate(m, 0.01, 0.03, 0.03)), 0.18, 0.15)
    return out


def s_puff_jet(rng, n):
    # a short "pfft" of gas
    m = ns(rng.uniform(0.14, 0.2))
    out = zeros(n)
    env = env_gate(m, 0.004, m / SR * 0.3, m / SR * 0.6)
    add_into(out, mul(bp(noise(rng, m), rng.uniform(2200, 3200), 0.8), env), 0, 1.0)
    add_into(out, mul(lp(noise(rng, m), 500), env), 0, 0.3)
    return out


def s_push_off(rng, n):
    # a springy "thwup"
    out = zeros(n)
    add_into(out, thump(ns(0.2), 140, 320, 0.05, 0.06), 0, 1.0)
    add_into(out, lp(burst(rng, ns(0.06), 0.012), 1000), 0, 0.4)
    return out


def s_grip_break(rng, n):
    # a rubbery BWANG, a rattle of suit gear, a comic slide whistle down
    out = zeros(n)
    m = ns(0.3)
    f = [110.0 * (1.0 + 0.25 * math.exp(-i / SR / 0.08) * math.sin(TAU * 18.0 * i / SR)) for i in range(m)]
    add_into(out, mul(lp(osc(f, m, "saw"), 1500), env_perc(m, 0.002, 0.12)), 0, 1.0)
    for k in range(6):
        add_into(out, click(rng, ns(0.04), rng.uniform(1800, 3200), 1.0, 0.01), 0.08 + 0.04 * k + rng.uniform(0, 0.02), 0.4)
    m = ns(0.5)
    f = [1800.0 * (500.0 / 1800.0) ** ((i / m) ** 0.9) for i in range(m)]
    add_into(out, mul(osc(f, m, "tri"), env_gate(m, 0.03, 0.35, 0.12)), 0.35, 0.45)
    return out


def s_tether_twang(rng, n):
    # the end of the line: a big elastic "twoing" with a yo-yo wobble
    m = ns(0.65)
    f = [95.0 * (1.0 + 0.5 * math.exp(-i / SR / 0.05)) * (1.0 + 0.08 * math.sin(TAU * 6.0 * i / SR)) for i in range(m)]
    out = zeros(n)
    add_into(out, mul(lp(osc(f, m, "saw"), 1300), env_perc(m, 0.003, 0.25)), 0, 1.0)
    add_into(out, thump(ns(0.15), 120, 70, 0.02, 0.04), 0, 0.5)
    return out


def s_hull_bump(rng, n):
    # a soft rubbery "bonk" against the hull
    out = zeros(n)
    add_into(out, thump(ns(0.3), 180, 120, 0.02, 0.06), 0, 1.0)
    add_into(out, modes(ns(0.3), [260, 590], [0.08, 0.04], [0.35, 0.15]), 0, 0.6)
    return out


def s_suit_breath(rng, n):
    # calm helmet breathing, one in and one out per 4 s loop, a valve "tick" between, filtered, no voice
    out = zeros(n)
    for t0, d, f, g in ((0.1, 1.4, 1100, 0.8), (2.1, 1.6, 750, 0.6)):
        m = ns(d)
        env = [math.sin(math.pi * i / m) ** 1.5 for i in range(m)]
        add_into(out, mul(lp(bp(noise(rng, m), f, 0.7), 2500), env), t0, g)
    for t in (1.6, 3.8):
        add_into(out, click(rng, ns(0.03), 2400, 1.0, 0.005), t, 0.12)
    return out


def s_radio_crackle(rng, n):
    # a radio squelch "kssht"
    out = zeros(n)
    m = ns(rng.uniform(0.15, 0.22))
    env = env_gate(m, 0.003, m / SR * 0.5, m / SR * 0.45)
    x = bp(noise(rng, m), rng.uniform(1800, 2600), 0.6)
    x = [v if rng.random() > 0.1 else v * 3.0 for v in x]
    add_into(out, sat(mul(x, env), 2.0), 0, 1.0)
    return out


def s_crew_out_blip(rng, n):
    # one soft vibraphone note: C6
    out = zeros(n)
    add_into(out, vibe_note(n, 1046.5), 0, 1.0)
    return out


def s_adrift_buzzer(rng, n):
    # a rasping, cheery two-tone buzzer: 440 / 554 Hz squares, 0.5 s each tone in a 1 s cycle
    f = [440.0 if (i / SR) % 1.0 < 0.5 else 554.37 for i in range(n)]
    sq = lp(osc(f, n, "square"), 3000)
    g = gate_pulses(n, 0.5, 0.42, 0.01)
    return sat(mul(sq, g), 1.5)


# --- F6b: outside jobs (Docs/Art/EVA_Brief.md "Sounds", F6b rows) -------------------------------

def s_mallet_clang(rng, n):
    # the mallet on the hull: a hard wooden knock into a big ringing steel "CLANG", pitch per variant
    out = zeros(n)
    k = rng.uniform(0.92, 1.08)
    add_into(out, lp(burst(rng, ns(0.03), 0.004), 2500), 0, 0.8)
    add_into(out, thump(ns(0.25), 190 * k, 110 * k, 0.015, 0.05), 0, 0.9)
    add_into(out, modes(n, [k * f for f in (470, 1130, 1790, 2610, 3480)], [0.32, 0.22, 0.14, 0.09, 0.05],
                        [0.6, 0.45, 0.3, 0.18, 0.1], bend=0.015), 0.002, 1.0)
    return sat(out, 1.4)


def s_plate_snap(rng, n):
    # the hull plate snapping flush: a deep magnetic "THUNK" with a short metal buzz
    out = zeros(n)
    add_into(out, click(rng, ns(0.03), 2100, 0.6, 0.006), 0, 0.6)
    add_into(out, thump(n - ns(0.005), 120, 55, 0.02, 0.07), 0.005, 1.2)
    add_into(out, modes(ns(0.3), [260, 640, 1150], [0.09, 0.05, 0.03], [0.5, 0.3, 0.12]), 0.005, 0.7)
    m = ns(0.12)
    add_into(out, mul(lp(osc(100.0, m, "square", max_harm=20), 900), env_perc(m, 0.002, 0.04)), 0.01, 0.25)
    return sat(out, 1.3)


def s_mag_clamps(rng, n):
    # four magnet clamps biting one after another
    out = zeros(n)
    for j in range(4):
        t = 0.02 + 0.12 * j + rng.uniform(-0.01, 0.01)
        add_into(out, click(rng, ns(0.06), rng.uniform(1800, 2200), 1.0, 0.012), t, 0.8)
        add_into(out, thump(ns(0.08), 220, 140, 0.01, 0.02), t, 0.5)
    return out


def s_plate_blown_off(rng, n):
    # a hiss burst as the draft gets under it, then a "ploink" as it springs off
    out = zeros(n)
    m = ns(0.45)
    add_into(out, hiss_shape(rng, m, 1500, env_gate(m, 0.01, 0.2, 0.24)), 0, 0.8)
    b = ns(0.4)
    f = [420.0 * (1.0 + 0.6 * math.exp(-i / SR / 0.04)) for i in range(b)]
    add_into(out, mul(osc(f, b, "tri"), env_perc(b, 0.003, 0.09)), 0.18, 0.9)
    add_into(out, modes(ns(0.4), [520, 1310, 2250], [0.12, 0.07, 0.04], [0.4, 0.25, 0.1]), 0.18, 0.6)
    return sat(out, 1.2)


def s_rivet_gun(rng, n):
    # a battery motor whine "nnnng" spinning up, a rattling "brrrt", then the rivet's "POP"
    out = zeros(n)
    m = ns(1.25)
    f = [180.0 + 520.0 * (1.0 - math.exp(-i / SR / 0.3)) for i in range(m)]
    whine = lp(osc(f, m, "saw", max_harm=20), 2400)
    add_into(out, mul(whine, env_gate(m, 0.05, 1.1, 0.1)), 0, 0.45)
    r = ns(0.7)
    add_into(out, mul(bp(noise(rng, r), 1400, 0.8), mul(gate_pulses(r, 1 / 28.0, 0.018, 0.003), env_gate(r, 0.03, 0.6, 0.07))), 0.5, 0.8)
    t = 1.22
    add_into(out, thump(ns(0.2), 260, 90, 0.01, 0.03), t, 1.2)
    add_into(out, hp(burst(rng, ns(0.03), 0.004), 1800), t, 0.8)
    add_into(out, modes(ns(0.25), [880, 2050, 3300], [0.06, 0.035, 0.02], [0.4, 0.25, 0.12]), t, 0.7)
    return sat(out, 1.3)


def s_rivet_done(rng, n):
    # the last rivet: a satisfying clank and a cheery "ding" (C6 vibraphone over a fifth)
    out = zeros(n)
    add_into(out, thump(ns(0.25), 170, 80, 0.015, 0.05), 0, 0.9)
    add_into(out, modes(ns(0.35), [380, 930, 1620], [0.1, 0.06, 0.035], [0.5, 0.3, 0.15]), 0, 0.8)
    add_into(out, vibe_note(n - ns(0.12), 1046.5), 0.12, 0.6)
    add_into(out, vibe_note(n - ns(0.12), 1568.0), 0.12, 0.3)
    return out


def s_scrape(rng, n):
    # a rubber blade dragged over glass: a squeaky stick-slip "squeeeak" with a rising pitch
    out = zeros(n)
    m = ns(0.5)
    f = [(900.0 + 500.0 * i / m) * (1.0 + 0.03 * math.sin(TAU * 23.0 * i / SR)) for i in range(m)]
    sq = mul(osc(f, m, "saw", max_harm=12), gate_pulses(m, 1 / 45.0, 0.016, 0.003))
    add_into(out, mul(bp(sq, 1700, 0.9), env_gate(m, 0.03, 0.38, 0.09)), 0.02, 1.0)
    add_into(out, mul(bp(noise(rng, m), 3200, 1.0), env_gate(m, 0.03, 0.38, 0.09)), 0.02, 0.2)
    return out


def s_junk_peel(rng, n):
    # a sticky "thwip", then a fading tumble "whup-whup-whup"
    out = zeros(n)
    w = ns(0.12)
    add_into(out, mul(bp(noise(rng, w), lambda t: 600 + 18000 * t, 2.0), env_gate(w, 0.005, 0.05, 0.06)), 0, 1.0)
    add_into(out, click(rng, ns(0.03), 1500, 0.6, 0.008), 0.0, 0.5)
    for j in range(4):
        m = ns(0.08)
        add_into(out, mul(bp(noise(rng, m), 500 + 80 * j, 1.5), env_gate(m, 0.02, 0.02, 0.04)), 0.14 + 0.1 * j, 0.7 * (0.65 ** j))
    return out


def s_pry_creak(rng, n):
    # metal groaning while bent back: a slow creak whose pitch bends up and down twice a second
    # (two whole wobble cycles per 1 s loop, so the loop crossfades clean)
    f = [150.0 * (1.0 + 0.18 * math.sin(TAU * 2.0 * i / SR) + 0.02 * math.sin(TAU * 13.0 * i / SR)) for i in range(n)]
    x = bp(osc(f, n, "saw"), 420, 0.8)
    grit = mul(bp(noise(rng, n), 2600, 1.2), [0.5 + 0.5 * math.sin(TAU * 2.0 * i / SR + 1.0) for i in range(n)])
    return sat([a + 0.25 * b for a, b in zip(x, grit)], 1.4)


def s_lanyard_bonk(rng, n):
    # a dangling tool bonking the hull: a small hollow "tonk"
    out = zeros(n)
    k = rng.uniform(0.9, 1.15)
    add_into(out, thump(ns(0.2), 320 * k, 230 * k, 0.01, 0.035), 0, 0.9)
    add_into(out, modes(ns(0.25), [610 * k, 1490 * k], [0.06, 0.03], [0.4, 0.15]), 0, 0.6)
    return out


def s_hullcam_channel(rng, n):
    # F6d: the hull-camera selector's rotary clunk: a detent click, a Bakelite knock and a low thunk, 0.12 s
    out = zeros(n)
    add_into(out, click(rng, ns(0.03), 2600, 0.7, 0.006), 0, 1.0)
    add_into(out, modes(n, [410, 960, 1730], [0.03, 0.02, 0.012], [0.6, 0.3, 0.15]), 0.006, 1.0)
    add_into(out, thump(n, 150, 85, 0.012, 0.03), 0.006, 0.7)
    return out


def s_hullcam_on(rng, n):
    # F6d: the Hull-O-Vision warming up: a relay tick, then a tube hum rising 60 -> 120 Hz with its harmonics, 0.4 s
    out = zeros(n)
    add_into(out, click(rng, ns(0.03), 3000, 0.6, 0.006), 0, 1.0)
    m = ns(0.38)
    f = [60.0 * (1.0 + i / m) for i in range(m)]
    ph, hum = 0.0, []
    for i in range(m):
        ph += TAU * f[i] / SR
        hum.append(0.55 * math.sin(ph) + 0.25 * math.sin(2 * ph) + 0.12 * math.sin(3 * ph) + 0.06 * math.sin(5 * ph))
    hum = mul(hum, env_gate(m, 0.12, 0.18, 0.08))
    hiss = scale(lp(hp(noise(rng, m), 3000), 9000), 0.05)
    add_into(out, [a + b * min(1.0, i / max(1, m // 2)) for i, (a, b) in enumerate(zip(hum, hiss))], 0.02, 0.8)
    return out


def s_cockpit_door_slide(rng, n):
    # the cockpit door: a pneumatic "pssh" as the latch lets go, a rumbling roller slide, a soft rubber "thup" at the stop
    out = zeros(n)
    add_into(out, click(rng, ns(0.03), 1700, 0.6, 0.008), 0, 0.5)
    m = ns(0.16)
    add_into(out, hiss_shape(rng, m, 2600, env_gate(m, 0.005, 0.05, 0.1)), 0.0, 0.45)
    r = ns(0.42)
    roll = mul(bp(noise(rng, r), lambda t: 260 + 120 * t, 1.2), env_gate(r, 0.04, 0.3, 0.08))
    add_into(out, roll, 0.06, 0.9)
    add_into(out, mul(bp(noise(rng, r), 1900, 2.0), mul(gate_pulses(r, 1 / 22.0, 0.01, 0.002), env_gate(r, 0.04, 0.3, 0.08))), 0.06, 0.25)
    add_into(out, thump(ns(0.12), 150, 95, 0.01, 0.03), 0.47, 0.8)
    return out


def s_cockpit_door_knock(rng, n):
    # a passenger knocking on the cockpit door: three hollow knuckle raps on a thin metal leaf ("tok-tok-tok")
    out = zeros(n)
    for j, t in enumerate((0.0, 0.17, 0.34)):
        k = rng.uniform(0.95, 1.05) * (1.0 - 0.02 * j)
        add_into(out, thump(ns(0.12), 340 * k, 260 * k, 0.006, 0.025), t, 0.9)
        add_into(out, modes(ns(0.18), [880 * k, 1630 * k, 2410 * k], [0.06, 0.035, 0.02], [0.35, 0.2, 0.1]), t, 0.5)
        add_into(out, click(rng, ns(0.02), 2400, 0.4, 0.004), t, 0.4)
    return out


def _tug_honk_note(rng, n, f0, ratio, sag):
    """One tugboat honk: two reedy voices a sour, slightly-too-wide minor third apart, scooping up into pitch, sagging
    as the bellows run down, with a breathy wheeze, a fluttering reed and a droop at the end."""
    att, rel = 0.03, 0.08
    fs = []
    for i in range(n):
        t = i / SR
        scoop = 1.0 - 0.06 * math.exp(-t / 0.035)                       # the reed catches flat and pulls up
        droop = 1.0 - 0.07 * max(0.0, (t - (n / SR - rel - 0.05)) / (rel + 0.05)) ** 1.5
        vib = 1.0 + 0.006 * math.sin(TAU * 5.5 * t) + 0.003 * math.sin(TAU * 13.0 * t + 1.3)
        fs.append(f0 * scoop * droop * vib * (1.0 - sag * t / (n / SR)))
    v1 = [0.6 * a + 0.4 * b for a, b in zip(osc(fs, n, "saw", max_harm=30), osc([f * 1.003 for f in fs], n, "square", max_harm=21))]
    f2 = [f * ratio for f in fs]
    v2 = [0.6 * a + 0.4 * b for a, b in zip(osc(f2, n, "saw", max_harm=26), osc([f * 0.997 for f in f2], n, "square", max_harm=19))]
    mix = [a + 0.8 * b for a, b in zip(v1, v2)]
    body = [0.8 * a + 0.45 * b for a, b in zip(bp(mix, 480, 1.3), lp(mix, 1700))]
    env = env_gate(n, att, max(0.0, n / SR - att - rel), rel)
    # the wheeze: a reed that doesn't quite seal, a fast irregular flutter on the level and breath noise through it
    flut = [1.0 - 0.14 * (0.5 + 0.5 * math.sin(TAU * 23.0 * i / SR + 0.8 * math.sin(TAU * 3.1 * i / SR))) for i in range(n)]
    breath = bp(noise(rng, n), 1300, 0.7)
    chuff = env_perc(n, 0.004, 0.05)                                     # the puff of air as the valve opens
    out = [0.0] * n
    for i in range(n):
        out[i] = env[i] * (body[i] * flut[i] + 0.22 * breath[i] * (0.6 + 0.4 * flut[i])) + 0.35 * breath[i] * chuff[i]
    return sat(out, 1.6)


def s_tug_honk(rng, n):
    # the Gopher Recovery Tug's horn: a comic "HONK-HONNNK", the second a little longer and a little flatter, both a
    # touch out of tune (the third is 30 cents too wide) and wheezy
    out = zeros(n)
    a = ns(0.44)
    add_into(out, _tug_honk_note(rng, a, 196.0, 1.208, 0.02), 0.02, 0.9)
    b = ns(0.50)
    add_into(out, _tug_honk_note(rng, b, 187.0, 1.214, 0.05), 0.60, 1.0)
    return out


def s_dock_beep(rng, n):
    # the BEEP-O-MATIC parking beeper: one bright, round "bip" (a 1.32 kHz sine with a soft square edge and a touch of
    # vibraphone shimmer); the station repeats it faster as the range closes, and the lever's steps reuse it
    m = ns(0.075)
    tone = [0.75 * a + 0.25 * b for a, b in zip(osc(1318.5, m), osc(1318.5, m, "square", max_harm=9))]
    tone = mul(lp(tone, 4200), env_gate(m, 0.003, 0.05, 0.022))
    out = zeros(n)
    add_into(out, tone, 0.0, 1.0)
    add_into(out, vibe_note(n, 2637.0, 0.12), 0.0, 1.0)
    return out


def s_dock_chime(rng, n):
    # a clean latch: the airline's cheery rising "ding-ding-DING" on the vibraphone (G5, C6, E6), the last one held
    out = zeros(n)
    for t, f, a in ((0.0, 783.99, 0.75), (0.12, 1046.5, 0.8), (0.24, 1318.5, 1.0)):
        add_into(out, vibe_note(n, f), t, a)
    return out


def s_dock_wave_off(rng, n):
    # the depot's wave-off klaxon: two falling "BWAAH-bwaah" blasts on a reedy two-saw horn (a sad trombone with a
    # siren's edge), the second lower: "go around, try again"
    out = zeros(n)
    for t, f0, f1, d in ((0.0, 392.0, 330.0, 0.42), (0.50, 349.0, 277.0, 0.55)):
        m = ns(d)
        f = sweep(f0, f1, m)
        wob = [1.0 + 0.012 * math.sin(TAU * 7.0 * i / SR) for i in range(m)]
        f = [a * b for a, b in zip(f, wob)]
        saw = [a + b for a, b in zip(osc([v * 0.994 for v in f], m, "saw", max_harm=24), osc([v * 1.006 for v in f], m, "saw", max_harm=24))]
        horn = [0.75 * a + 0.35 * b for a, b in zip(bp(saw, 700, 1.3), lp(saw, 1500))]
        add_into(out, sat(mul(horn, env_gate(m, 0.02, d - 0.09, 0.07)), 1.8), t, 1.0)
    return out


def s_dock_bonk(rng, n):
    # a bump on the collar: a big hollow cartoon "BONK" (a dropping thud and a ringing can), a rubber squeak off the
    # bumper and a little crunch of dented panel
    out = zeros(n)
    add_into(out, thump(n, 150, 70, 0.05, 0.12), 0.0, 1.0)
    add_into(out, modes(n, [310, 523, 790, 1240], [0.22, 0.14, 0.09, 0.05], [0.7, 0.45, 0.25, 0.12], bend=-0.04), 0.0, 0.8)
    sq = ns(0.09)
    add_into(out, mul(osc(sweep(900, 1500, sq), sq, "tri"), env_gate(sq, 0.005, 0.05, 0.035)), 0.01, 0.18)
    add_into(out, bp(burst(rng, ns(0.12), 0.03), 2600, 0.9), 0.015, 0.35)
    return sat(out, 1.4)


def _putt(rng, f0, f1, amp, bright=900.0, dur=0.07):
    """One small engine 'putt': a low thud gliding down and a dull exhaust puff through a band-pass."""
    m = ns(dur)
    t = thump(m, f0, f1, 0.012, dur * 0.35)
    p = bp(burst(rng, m, dur * 0.2), bright, 1.1)
    return [amp * (a + 0.45 * b) for a, b in zip(t, p)]


def s_engine_cough(rng, n):
    # F7a: the sick engine cuts out: a stumbling "putt-putt-pff", a wheezy cartoon "ka-HUFF" as it gasps, then the
    # backfire "BANG" (a deep thud, a sharp crack and a tinny ring of the nozzle bell) and a couple of rattles settling
    out = zeros(n)
    for t, a, f in ((0.00, 0.55, 170.0), (0.075, 0.45, 150.0), (0.16, 0.3, 135.0)):
        add_into(out, _putt(rng, f, 70.0, 1.0, 800.0), t, a)
    m = ns(0.14)                                                          # the gasp: noise through two formants
    nz = noise(rng, m)
    gasp = [0.6 * a + 0.4 * b for a, b in zip(bp(nz, 650, 3.0), bp(nz, 1150, 3.5))]
    add_into(out, mul(gasp, env_perc(m, 0.012, 0.045)), 0.21, 2.2)
    add_into(out, thump(n, 130, 42, 0.06, 0.16), 0.33, 1.0)              # the backfire
    add_into(out, hp(burst(rng, ns(0.09), 0.012), 1500), 0.33, 0.8)
    add_into(out, lp(burst(rng, ns(0.3), 0.07), 900), 0.335, 0.5)
    add_into(out, modes(ns(0.5), [612, 1030, 1590], [0.12, 0.08, 0.05], [0.25, 0.15, 0.08], bend=-0.03), 0.335, 1.0)
    for t in (0.55, 0.63, 0.68):                                          # loose bits rattling
        add_into(out, click(rng, ns(0.05), 2300 + 400 * rng.random(), 0.5), t, 0.35)
    return sat(out, 1.6)


def s_engine_catch(rng, n):
    # F7a: the engine catches again after a cough: a soft "pff", then a putter that speeds up ("putt.. putt. putt-putt-
    # rrrr") and fades as it settles back under the ship's own rumble
    out = zeros(n)
    add_into(out, mul(bp(noise(rng, ns(0.1)), 500, 0.8), env_perc(ns(0.1), 0.01, 0.03)), 0.0, 0.4)
    t, gap, k = 0.08, 0.13, 0
    while t < 0.78:
        a = 0.75 * min(1.0, 0.5 + 0.25 * k) * (1.0 - max(0.0, (t - 0.45) / 0.4))
        add_into(out, _putt(rng, 150.0 + 6 * k, 75.0, 1.0, 950.0 + 40 * k, dur=0.06), t, a)
        t += gap
        gap = max(0.038, gap * 0.8)
        k += 1
    m = ns(0.45)                                                          # the run-up hum under the last putts
    hum = osc(sweep(55.0, 72.0, m), m, "saw", max_harm=12)
    add_into(out, mul(lp(hum, 300), env_gate(m, 0.15, 0.15, 0.15)), 0.38, 0.25)
    return sat(out, 1.4)


def s_thruster_relight(rng, n):
    # F7a: a mended pod lights again: a deep ignition "THOOMP" with a crack, then a rising "whoosh" that settles into a
    # steady roar and fades (the pod's own running sound is the ship's rumble)
    out = zeros(n)
    add_into(out, thump(n, 110, 38, 0.08, 0.2), 0.0, 1.0)
    add_into(out, hp(burst(rng, ns(0.08), 0.01), 1200), 0.0, 0.6)
    add_into(out, lp(burst(rng, ns(0.35), 0.08), 700), 0.005, 0.5)
    m = ns(0.95)
    nz = noise(rng, m)
    fc = lambda tt: 350.0 + 2200.0 * min(1.0, tt / 0.35) ** 1.5 - 900.0 * max(0.0, tt - 0.35)
    whoosh = filt(nz, 'bp', fc, 0.9)
    roar = lp(brown(rng, m), 400)
    env = env_gate(m, 0.18, 0.35, 0.42)
    add_into(out, [e * (0.7 * w + 0.9 * r) for e, w, r in zip(env, whoosh, roar)], 0.08, 0.9)
    return sat(out, 1.5)


# --- stage 13: shore leave (Docs/Art/Brief_Stage13_Lounge.md, "Sounds") -----------------------------

def _room(x, mix=0.25, decay=0.35):
    """A short room tail: four Schroeder combs (prime delays 23-41 ms) and an all-pass, mixed under the dry sound."""
    n = len(x)
    wet = [0.0] * n
    for d_ms in (23.0, 29.0, 37.0, 41.0):
        d = ns(d_ms / 1000.0)
        g = 10 ** (-3.0 * (d_ms / 1000.0) / decay)          # -60 dB after `decay` seconds
        y = [0.0] * n
        for i in range(n):
            y[i] = x[i] + (g * y[i - d] if i >= d else 0.0)
        for i in range(n):
            wet[i] += 0.25 * y[i]
    d, g = ns(0.005), 0.6
    ap = [0.0] * n
    for i in range(n):
        xd = wet[i - d] if i >= d else 0.0
        yd = ap[i - d] if i >= d else 0.0
        ap[i] = -g * wet[i] + xd + g * yd
    return [a + mix * b for a, b in zip(x, lp(ap, 3500))]


def _brass(n, f, bright=1.0):
    """A big dumb brass air-horn voice: two detuned saws and a square through two formants, a lip scoop into pitch,
    slight vibrato, driven hard."""
    fs = []
    for i in range(n):
        t = i / SR
        scoop = 1.0 - 0.05 * math.exp(-t / 0.03)
        vib = 1.0 + 0.007 * math.sin(TAU * 5.8 * t) * min(1.0, t / 0.15)
        fs.append(f * scoop * vib)
    v = [0.45 * a + 0.35 * b + 0.3 * c for a, b, c in zip(osc(fs, n, "saw", max_harm=28), osc([x * 1.004 for x in fs], n, "saw", max_harm=28),
                                                          osc([x * 0.997 for x in fs], n, "square", max_harm=21))]
    body = [0.7 * a + 0.5 * b + 0.25 * c for a, b, c in zip(bp(v, 620, 1.4), bp(v, 1250 * bright, 1.8), lp(v, 2400))]
    return sat(body, 2.2)


def s_shore_horn(rng, n):
    # the recall horn: a cheerful two-note brass air horn, low then high a fourth up ("bah-BAAH"), three blasts of
    # 0.6 s with 0.2 s gaps, a little distortion and a short room tail: big, dumb and unmissable
    out = zeros(n)
    for k in range(3):
        t0 = 0.8 * k
        lo, hi = ns(0.22), ns(0.38)
        add_into(out, mul(_brass(lo, 233.08), env_gate(lo, 0.015, 0.18, 0.025)), t0, 0.9)
        add_into(out, mul(_brass(hi, 311.13, 1.1), env_gate(hi, 0.012, 0.30, 0.07)), t0 + 0.22, 1.0)
        add_into(out, mul(bp(noise(rng, ns(0.05)), 900, 0.8), env_perc(ns(0.05), 0.002, 0.015)), t0, 0.25)   # the valve chuff
    return _room(out, 0.35, 0.45)


def s_horn_button(rng, n):
    # the post's red mushroom: a heavy plastic "THUNK" going down, the spring's short "boing" and a lighter clack as
    # the cap comes back up
    out = zeros(n)
    add_into(out, thump(n, 210, 90, 0.02, 0.045), 0.0, 0.9)
    add_into(out, modes(n, [380, 690, 1130], [0.035, 0.022, 0.012], [0.5, 0.3, 0.15], bend=-0.03), 0.0, 0.7)
    add_into(out, bp(burst(rng, ns(0.04), 0.006), 1800, 1.0), 0.0, 0.5)
    m = ns(0.16)                                                          # the spring: a wobbly sine falling a little
    f = [520.0 * (1.0 - 0.15 * i / m) * (1.0 + 0.04 * math.sin(TAU * 38.0 * i / SR)) for i in range(m)]
    add_into(out, mul(osc(f, m, "tri"), env_perc(m, 0.003, 0.05)), 0.03, 0.18)
    add_into(out, click(rng, ns(0.06), 1500, 0.8, 0.01), 0.17, 0.45)
    return sat(out, 1.3)


def s_flip_clack(rng, n):
    # one split-flap card falling: a short dry plastic clack (the code varies the pitch per card)
    out = zeros(n)
    add_into(out, bp(burst(rng, ns(0.03), 0.004), 2600, 1.2), 0.0, 1.0)
    add_into(out, modes(ns(0.04), [1450, 2380], [0.008, 0.005], [0.5, 0.25]), 0.0, 0.8)
    add_into(out, thump(ns(0.03), 260, 160, 0.005, 0.008), 0.0, 0.35)
    return out


# The lounge muzak: an 8-bar bossa in F at 96 bpm (exactly 20 s), soft drawbar organ comping on the clave, a round
# bass on 1 and 3, a lazy vibraphone tune, rim clicks and a brushed shaker. Every note starts at a fixed beat, so the
# loop repeats exactly.
_MZ_BPM = 96.0
_MZ_BEAT = 60.0 / _MZ_BPM
_MZ_CHORDS = [  # (root midi, chord tones as semitones over the root) per bar
    (53, (4, 7, 11, 14)), (53, (4, 7, 11, 14)), (55, (3, 7, 10, 14)), (48, (4, 7, 10, 14)),
    (57, (3, 7, 10, 14)), (50, (4, 7, 10, 13)), (55, (3, 7, 10, 14)), (48, (4, 7, 10, 13))]
_MZ_TUNE = [  # (bar, beat, midi, beats) on the vibes
    (0, 0.0, 72, 1.5), (0, 1.5, 69, 0.5), (0, 2.0, 76, 2.0), (1, 0.5, 74, 1.0), (1, 1.5, 72, 2.5),
    (2, 0.0, 70, 1.5), (2, 1.5, 74, 0.5), (2, 2.0, 77, 2.0), (3, 0.5, 76, 1.0), (3, 1.5, 74, 2.5),
    (4, 0.0, 72, 1.5), (4, 1.5, 76, 0.5), (4, 2.0, 79, 2.0), (5, 0.5, 78, 1.0), (5, 1.5, 74, 2.5),
    (6, 0.0, 74, 1.0), (6, 1.0, 72, 1.0), (6, 2.0, 70, 1.0), (6, 3.0, 67, 1.0), (7, 0.0, 69, 3.0)]
_MZ_CLAVE = (0, 3, 6, 10, 13)          # eighth-note hits over two bars (the bossa clave)


def _midi(m):
    return 440.0 * 2 ** ((m - 69) / 12.0)


def _organ(m, f):
    """A soft drawbar organ note (8', 4', 2 2/3') with a slow Leslie wobble and a key click."""
    out = [0.0] * m
    for k, a in ((1.0, 1.0), (2.0, 0.45), (3.0, 0.22)):
        ph, step = 0.0, TAU * f * k / SR
        for i in range(m):
            out[i] += a * math.sin(ph + 0.002 * k * math.sin(TAU * 5.6 * i / SR))
            ph += step
    return mul(out, env_gate(m, 0.008, max(0.0, m / SR - 0.06), 0.05))


def s_lounge_muzak(rng, n):
    out = zeros(n)
    loop = 8 * 4 * _MZ_BEAT
    for rep in range(int(n / SR / loop) + 1):
        base = rep * loop
        for bar, (root, tones) in enumerate(_MZ_CHORDS):
            b0 = base + bar * 4 * _MZ_BEAT
            # organ comping on the clave (an eighth note = half a beat), each hit a short stab of three chord tones
            for hit in _MZ_CLAVE:
                if (bar % 2) != (hit // 8):
                    continue
                t = base + (bar - bar % 2) * 4 * _MZ_BEAT + hit * 0.5 * _MZ_BEAT
                m = ns(0.42 * _MZ_BEAT)
                for st in tones[:3]:
                    add_into(out, _organ(m, _midi(root + 12 + st)), t, 0.07)
            # bass: root on 1, fifth on 3 (a round sine with a little 2nd harmonic)
            for beat, semi in ((0.0, 0), (2.0, 7)):
                m = ns(1.6 * _MZ_BEAT)
                f = _midi(root - 12 + semi)
                note = [a + 0.3 * b for a, b in zip(osc(f, m), osc(2 * f, m))]
                add_into(out, mul(note, env_gate(m, 0.01, 1.2 * _MZ_BEAT, 0.3 * _MZ_BEAT)), b0 + beat * _MZ_BEAT, 0.32)
            # rim click on the clave, soft shaker on every eighth
            for e in range(8):
                t = b0 + e * 0.5 * _MZ_BEAT
                m = ns(0.05)
                add_into(out, mul(hp(noise(rng, m), 5000), env_perc(m, 0.002, 0.012 if e % 2 else 0.02)), t, 0.035 if e % 2 else 0.05)
            for hit in _MZ_CLAVE:
                if (bar % 2) == (hit // 8):
                    t = base + (bar - bar % 2) * 4 * _MZ_BEAT + hit * 0.5 * _MZ_BEAT
                    add_into(out, click(rng, ns(0.04), 1900, 1.0, 0.008), t, 0.06)
        for bar, beat, mid, beats in _MZ_TUNE:
            t = base + (bar * 4 + beat) * _MZ_BEAT
            m = ns(beats * _MZ_BEAT + 0.4)
            add_into(out, mul(vibe_note(m, _midi(mid), 1.0), env_gate(m, 0.001, beats * _MZ_BEAT, 0.38)), t, 0.16)
    return lp(out, 6000)


def s_vending_hum(rng, n):
    # a vending machine idling: a 60 Hz mains hum with its 120/180 Hz overtones and a faint fan, and once a loop the
    # compressor relay clicks in (a rattly 30 Hz motor under the hum for about 14 s), then clunks off
    t = [i / SR for i in range(n)]
    hum = [0.5 * math.sin(TAU * 60 * x) + 0.35 * math.sin(TAU * 120 * x) + 0.12 * math.sin(TAU * 180 * x) + 0.06 * math.sin(TAU * 240 * x)
           for x in t]
    out = [0.35 * h for h in hum]
    add_into(out, lp(noise(rng, n), 900), 0, 0.10)
    on, off = 10.3, 24.3                                     # gen time (the loop drops the first 0.3 s)
    if n / SR > off + 0.3:
        m = ns(off - on)
        comp = [math.sin(TAU * 30 * x) * (0.7 + 0.3 * math.sin(TAU * 0.4 * x)) for x in t[:m]]
        rattle = mul(bp(noise(rng, m), 420, 2.0), [0.5 + 0.5 * math.sin(TAU * 30 * x) for x in t[:m]])
        motor = [0.5 * a + 0.35 * b for a, b in zip(lp(comp, 200), rattle)]
        add_into(out, mul(motor, env_gate(m, 0.4, m / SR - 1.2, 0.8)), on, 0.6)
        add_into(out, click(rng, ns(0.08), 1700, 1.0, 0.02), on, 0.5)
        add_into(out, thump(ns(0.15), 140, 70, 0.02, 0.04), off, 0.4)
        add_into(out, click(rng, ns(0.08), 1300, 1.0, 0.02), off, 0.3)
    return out


def _coin(rng, out, t, f=4100.0):
    """A coin into a slot: a bright clink, then two little bounces down the chute."""
    add_into(out, ping(ns(0.25), f, 0.06, 1.0), t, 0.45)
    add_into(out, ping(ns(0.15), f * 0.93, 0.03, 0.6), t + 0.09, 0.3)
    add_into(out, ping(ns(0.12), f * 0.88, 0.02, 0.5), t + 0.15, 0.2)


def s_vending_use(rng, n):
    # buying a snack: coin clink, a chunky button press, a short motor whirr and the can (or bag) thunking into the tray
    out = zeros(n)
    _coin(rng, out, 0.0)
    add_into(out, click(rng, ns(0.06), 900, 1.0, 0.012), 0.42, 0.6)
    m = ns(0.45)
    whirr = [a * (0.7 + 0.3 * math.sin(TAU * 18 * i / SR)) for i, a in enumerate(osc(sweep(95, 120, m), m, "saw", max_harm=14))]
    add_into(out, mul(lp(whirr, 900), env_gate(m, 0.05, 0.3, 0.1)), 0.5, 0.35)
    add_into(out, thump(n, 120, 55, 0.03, 0.08), 1.0, 0.9)
    add_into(out, modes(n, [240, 470, 830], [0.08, 0.05, 0.03], [0.5, 0.3, 0.15]), 1.0, 0.6)
    add_into(out, thump(ns(0.1), 110, 60, 0.02, 0.03), 1.09, 0.3)
    return sat(out, 1.3)


def s_telescope_coin(rng, n):
    # the coin telescope starts: a coin clink, the chute rattle and the shutter lever's "clunk" opening the view
    out = zeros(n)
    _coin(rng, out, 0.0, 3800.0)
    add_into(out, thump(ns(0.2), 180, 80, 0.02, 0.04), 0.30, 0.6)
    add_into(out, modes(ns(0.3), [520, 910], [0.05, 0.03], [0.5, 0.25]), 0.30, 0.6)
    add_into(out, click(rng, ns(0.05), 2200, 1.0, 0.01), 0.36, 0.3)
    return out


def s_telescope_tick(rng, n):
    # the telescope's clockwork timer while someone looks: a soft "tick-tock" at 4 per second (loop 2 s, periodic)
    out = zeros(n)
    k = 0
    while k * 0.25 < n / SR:
        f = 2600 if k % 2 == 0 else 2150
        add_into(out, click(rng, ns(0.03), f, 1.0, 0.004), k * 0.25, 0.5)
        k += 1
    add_into(out, lp(noise(rng, n), 1200), 0, 0.02)              # the spring's faint whirr
    return out


def s_photo_booth(rng, n):
    # one pose: the flash "POP", the capacitor whining back up, then (after the last pose) the motor whirr and the
    # print strip sliding out of the slot
    out = zeros(n)
    add_into(out, thump(ns(0.15), 300, 120, 0.01, 0.03), 0.0, 0.6)
    add_into(out, hp(burst(rng, ns(0.12), 0.02), 1500), 0.0, 0.8)
    m = ns(0.9)
    whine = osc(sweep(1800, 7200, m, 0.5), m)
    add_into(out, mul(whine, env_gate(m, 0.05, 0.7, 0.15)), 0.05, 0.08)
    m = ns(1.1)                                                   # the developer motor
    motor = [a * (0.75 + 0.25 * math.sin(TAU * 11 * i / SR)) for i, a in enumerate(osc(150.0, m, "saw", max_harm=16))]
    add_into(out, mul(lp(motor, 1100), env_gate(m, 0.08, 0.85, 0.15)), 1.1, 0.25)
    m = ns(0.7)                                                   # the strip sliding out: a papery swish
    add_into(out, mul(bp(noise(rng, m), 3200, 0.9), env_gate(m, 0.1, 0.45, 0.15)), 1.6, 0.35)
    add_into(out, click(rng, ns(0.05), 1300, 1.0, 0.008), 2.3, 0.35)   # it drops into the tray
    return out


def s_corridor_tube(rng, n):
    # the STAFF ONLY corridor's tired fluorescent tube: a 120 Hz ballast buzz with an edgy top, a faint flutter
    # (loop 2 s, the buzz periodic)
    t = [i / SR for i in range(n)]
    buzz = osc(120.0, n, "square", max_harm=40)
    out = [0.5 * a for a in bp(buzz, 1600, 0.8)]
    add_into(out, lp(buzz, 400), 0, 0.4)
    add_into(out, [math.sin(TAU * 60 * x) for x in t], 0, 0.15)
    flut = [0.9 + 0.1 * math.sin(TAU * 3.0 * x) * math.sin(TAU * 0.5 * x) for x in t]
    return mul(out, flut)


def s_corridor_crackle(rng, n):
    # the tube dropping out: a crackly "zzt-zt" and the starter's tiny "tink"
    out = zeros(n)
    for t0, d in ((0.0, 0.05), (0.08, 0.03), (0.15, 0.06)):
        m = ns(d)
        x = [v if rng.random() > 0.15 else v * 3.0 for v in bp(noise(rng, m), 2600, 0.6)]
        add_into(out, mul(x, env_gate(m, 0.002, d * 0.6, d * 0.35)), t0, 0.6)
        add_into(out, mul(bp(osc(120.0, m, "square"), 1600, 0.8), env_gate(m, 0.002, d * 0.6, d * 0.35)), t0, 0.4)
    add_into(out, ping(ns(0.2), 5200, 0.03, 0.5), 0.22, 0.3)
    return sat(out, 1.5)


def s_pax_snore(rng, n):
    # an alien snore (loop 3.2 s): a nasal inhale snort that flutters, a pause, then a whistling exhale through the
    # nose, and a little lip "puh"; the code varies the pitch per passenger
    out = zeros(n)
    L = 3.2
    for rep in range(int(n / SR / L) + 1):
        b = rep * L
        m = ns(1.05)                                              # inhale: noise through nasal formants, fluttering
        nz = noise(rng, m)
        nasal = [0.5 * a + 0.4 * c for a, c in zip(bp(nz, 420, 3.0), bp(nz, 1050, 4.0))]
        flut = [0.45 + 0.55 * (0.5 + 0.5 * math.sin(TAU * (27 + 6 * i / m) * i / SR)) ** 2 for i in range(m)]
        grunt = osc([85.0 + 25.0 * i / m for i in range(m)], m, "saw", max_harm=20)
        env = [math.sin(math.pi * min(1.0, (i / m) * 1.15)) ** 1.2 for i in range(m)]
        add_into(out, [e * f * (a + 0.35 * g) for e, f, a, g in zip(env, flut, nasal, lp(grunt, 700))], b + 0.05, 1.0)
        m = ns(1.25)                                              # exhale: a falling nose whistle over breath
        f = [1500.0 - 350.0 * i / m + 15.0 * math.sin(TAU * 6.0 * i / SR) for i in range(m)]
        env = [math.sin(math.pi * i / m) ** 1.5 for i in range(m)]
        add_into(out, mul(osc(f, m), env), b + 1.55, 0.18)
        add_into(out, mul(bp(noise(rng, m), 900, 0.8), env), b + 1.55, 0.45)
        add_into(out, mul(lp(burst(rng, ns(0.06), 0.012), 800), [1.0] * ns(0.06)), b + 2.82, 0.4)   # the "puh"
    return out


# --- Stage 11: the rear door blowout and the rescue (Docs/Art/Brief_Stage11_Blowout.md section 8) -----------------

def _squeak(n, f0, f1, rng):
    """A rubbery squeak: a bright reedy tone gliding f0 -> f1 with a fast wobble."""
    f = [(f0 * (f1 / f0) ** (i / max(1, n - 1))) * (1.0 + 0.05 * math.sin(TAU * 31.0 * i / SR)) for i in range(n)]
    tone = lp(osc(f, n, "saw", max_harm=12), 3500)
    return mul(tone, env_gate(n, 0.01, max(0.0, n / SR - 0.05), 0.04))


def s_seal_hiss(rng, n):
    # the rear door seal giving way: a thin hiss rising (filtered noise sweeping 2 to 6 kHz), two rubbery squeaks at
    # 1.2 s and 2.4 s, cut dead at 3.0 s (the pop covers it)
    dur = n / SR
    hiss = filt(noise(rng, n), "bp", lambda t: 2000.0 * (3.0 ** (t / dur)), 2.5)
    whistle = osc(sweep(2600.0, 5200.0, n), n)
    out = zeros(n)
    for i in range(n):
        t = i / SR
        g = 0.25 + 0.75 * (t / dur) ** 1.3
        flick = 1.0 + 0.25 * math.sin(TAU * 7.0 * t) * (t / dur)
        out[i] = g * flick * (hiss[i] * 1.6 + 0.10 * whistle[i])
    add_into(out, _squeak(ns(0.16), 620.0, 980.0, rng), 1.2, 0.55)
    add_into(out, _squeak(ns(0.20), 700.0, 1150.0, rng), 2.4, 0.65)
    return out


def s_blowout_pop(rng, n):
    # the burst: a huge cartoon cork THWOOMP (a 60 Hz thump with a bright pop on top) and the door's clang, a short
    # metal rattle
    out = zeros(n)
    add_into(out, thump(n, 140.0, 52.0, 0.05, 0.28, 0.002), 0.0, 1.0)
    add_into(out, lp(burst(rng, ns(0.25), 0.05), 400), 0.0, 0.8)
    m = ns(0.06)                                        # the cork: a bright "pok" falling fast
    add_into(out, mul(osc(sweep(1400.0, 380.0, m, 0.012), m), env_perc(m, 0.0005, 0.018)), 0.0, 0.7)
    add_into(out, bp(burst(rng, ns(0.03), 0.004), 3200, 1.0), 0.0, 0.6)
    add_into(out, modes(ns(0.7), [287.0, 461.0, 803.0, 1312.0, 2010.0], [0.30, 0.22, 0.14, 0.09, 0.05],
                        [0.45, 0.35, 0.25, 0.15, 0.08], bend=-0.02), 0.04, 0.7)
    for k in range(7):                                  # the rattle: loose bits settling
        at = 0.16 + 0.09 * k + rng.uniform(-0.02, 0.02)
        add_into(out, click(rng, ns(0.05), rng.uniform(1400, 2600), 0.6 * (1.0 - k / 8.0), 0.010), at, 0.5)
    return sat(out, 1.4)


def s_blowout_rush(rng, n):
    # the air leaving: a roaring vacuum-cleaner rush at full from the start, pitch rising as it thins, a comic
    # draining "shloooop" at 2.7 s, then silence
    end = 2.7
    m = ns(end + 0.05)
    roar = filt(brown(rng, m, 0.985), "lp", lambda t: 900.0 + 2200.0 * (t / end) ** 1.4, 0.9)
    air = filt(noise(rng, m), "bp", lambda t: 700.0 + 2600.0 * (t / end) ** 1.2, 0.9)
    whine = osc(sweep(320.0, 1250.0, m), m, "tri")
    out = zeros(n)
    for i in range(m):
        t = i / SR
        g = (min(1.0, t / 0.03)) * (1.0 - 0.55 * (t / end)) * (1.0 if t < end else max(0.0, 1.0 - (t - end) / 0.05))
        out[i] = g * (3.0 * roar[i] + 0.9 * air[i] + 0.12 * whine[i] * (t / end))
    k = ns(0.32)                                        # the shloooop: a gurgly falling slide down the drain
    f = [900.0 * (120.0 / 900.0) ** (i / k) * (1.0 + 0.18 * math.sin(TAU * 17.0 * i / SR)) for i in range(k)]
    add_into(out, mul(lp(osc(f, k, "tri"), 1800), env_gate(k, 0.01, 0.22, 0.09)), end - 0.08, 0.55)
    return out


def s_ring_catch(rng, n):
    # the catch: a rubbery WHUMP (a soft 110 Hz thud) with a squeaky rubber "boing" tail
    out = zeros(n)
    add_into(out, thump(n, 170.0, 105.0, 0.03, 0.09, 0.003), 0.0, 1.0)
    add_into(out, lp(burst(rng, ns(0.08), 0.02), 700), 0.0, 0.4)
    m = ns(0.40)
    f = [300.0 * (1.0 + 0.22 * math.exp(-i / SR / 0.12) * math.sin(TAU * 13.0 * i / SR)) for i in range(m)]
    add_into(out, mul(osc(f, m, "tri"), env_perc(m, 0.01, 0.12)), 0.05, 0.45)
    return out


def s_float_squeal(rng, n):
    # a balloon neck squealing "pfweee": short and a little sad (rises, wavers, sags at the end)
    m = n
    f = []
    for i in range(m):
        t = i / m
        base = 820.0 + 520.0 * min(1.0, t / 0.35) - 300.0 * max(0.0, (t - 0.65) / 0.35)
        f.append(base * (1.0 + 0.03 * math.sin(TAU * 26.0 * i / SR) + 0.015 * math.sin(TAU * 61.0 * i / SR)))
    reed = lp(osc(f, m, "square", max_harm=9), 3000)
    air = bp(noise(rng, m), 1800, 0.8)
    env = env_gate(m, 0.03, max(0.0, m / SR - 0.18), 0.15)
    pf = env_perc(m, 0.002, 0.04)
    return [env[i] * (0.8 * reed[i] + 0.25 * air[i]) + 0.5 * air[i] * pf[i] for i in range(m)]


def s_bubble_pop(rng, n):
    # a bubblegum "plip" as the bubble and ring appear (the code plays it at 0.8 pitch when they go)
    out = zeros(n)
    m = ns(0.06)
    add_into(out, mul(osc(sweep(420.0, 1500.0, m, 0.02), m), env_perc(m, 0.001, 0.03)), 0.0, 1.0)
    add_into(out, bp(burst(rng, ns(0.02), 0.003), 2400, 1.2), 0.0, 0.35)
    k = ns(0.12)
    add_into(out, mul(osc(sweep(900.0, 1300.0, k), k), env_perc(k, 0.002, 0.04)), 0.05, 0.25)
    return out


def s_tug_scoop(rng, n):
    # the tug's net at the swing: a net swish, a "boing", a little motor puttering away
    out = zeros(n)
    m = ns(0.35)
    sw_ = filt(noise(rng, m), "bp", lambda t: 700.0 + 2800.0 * t / 0.35, 1.4)
    add_into(out, mul(sw_, env_gate(m, 0.08, 0.12, 0.15)), 0.0, 1.2)
    b = ns(0.45)
    f = [210.0 * (1.0 + 0.30 * math.exp(-i / SR / 0.15) * math.sin(TAU * 11.0 * i / SR)) for i in range(b)]
    add_into(out, mul(osc(f, b, "tri"), env_perc(b, 0.004, 0.14)), 0.33, 0.7)
    t0 = 0.75
    t = t0
    k = 0
    while t < n / SR - 0.05:                            # the putter: pops speeding up and fading as it goes
        rate = 9.0 + 6.0 * (t - t0)
        g = max(0.0, 1.0 - (t - t0) / (n / SR - t0)) ** 1.3
        p = ns(0.05)
        pop = mul(lp(burst(rng, p, 0.012), 900 - 300 * (t - t0)), [1.0] * p)
        add_into(out, pop, t, 0.7 * g)
        add_into(out, thump(p, 120.0, 80.0, 0.01, 0.015), t, 0.5 * g)
        t += 1.0 / rate
        k += 1
    return out


# --- Stage 8: the ticket check and one stowaway (Docs/Art/Brief_Stage8_Stowaway.md section 8) ---------------------

def s_ticket_punch(rng, n):
    # the conductor's punch: a crisp chrome "chk" (a sharp 2 kHz click), a tiny paper snip, a spring "tink" tail
    out = zeros(n)
    add_into(out, click(rng, ns(0.06), 2000.0, 1.0, 0.010, 3200.0), 0.0, 1.0)
    add_into(out, modes(ns(0.05), [2000.0, 3460.0, 5100.0], [0.012, 0.007, 0.004], [0.5, 0.3, 0.15]), 0.0, 0.7)
    add_into(out, hp(burst(rng, ns(0.03), 0.004), 4500.0), 0.012, 0.55)          # the snip through the card
    add_into(out, bp(burst(rng, ns(0.02), 0.003), 2600.0, 1.4), 0.030, 0.35)
    add_into(out, ping(ns(0.20), 3150.0, 0.05, 0.35), 0.045, 1.0)                # the spring's "tink"
    return out


def s_wc_door_rattle(rng, n):
    # two thin plastic leaves rattled hard in their track (about 11 Hz), a hinge squeak at 0.4 s, a last thump
    out = zeros(n)
    t, k = 0.0, 0
    while t < 0.86:
        g = 0.75 + 0.25 * rng.random()
        for leaf, (f0, nf) in enumerate(((620.0, 1500.0), (540.0, 1300.0))):     # each leaf knocks in its track
            at = t + leaf * 0.018 + rng.uniform(-0.004, 0.004)
            m = ns(0.05)
            hollow = modes(m, [f0, f0 * 1.9, f0 * 3.1], [0.018, 0.010, 0.006], [0.6, 0.3, 0.15])
            add_into(out, [a + b for a, b in zip(hollow, bp(burst(rng, m, 0.006), nf, 1.0))], at, g * (0.8 if leaf else 1.0))
        add_into(out, bp(burst(rng, ns(0.03), 0.008), 3800.0, 1.2), t + 0.01, 0.25 * g)   # the track's rattle
        t += 1.0 / 11.0 + rng.uniform(-0.006, 0.006)
        k += 1
    m = ns(0.22)                                                                # the hinge squeak
    f = [1150.0 + 380.0 * math.sin(math.pi * i / m) + 40.0 * math.sin(TAU * 31.0 * i / SR) for i in range(m)]
    add_into(out, mul(lp(osc(f, m, "saw", max_harm=8), 3500.0), env_gate(m, 0.02, 0.12, 0.08)), 0.40, 0.35)
    add_into(out, thump(ns(0.16), 150.0, 85.0, 0.02, 0.05), 0.88, 0.9)          # the last shove: a thump
    add_into(out, modes(ns(0.12), [480.0, 910.0], [0.03, 0.02], [0.5, 0.3]), 0.88, 0.6)
    return out


def s_wc_door_burst(rng, n):
    # the bifold banging open (a hollow plastic clatter), then a comic toilet-flush gurgle tail (the airline's loo)
    out = zeros(n)
    add_into(out, thump(ns(0.2), 190.0, 95.0, 0.02, 0.06), 0.0, 1.0)            # the leaves slam open
    add_into(out, modes(ns(0.18), [410.0, 780.0, 1270.0], [0.05, 0.03, 0.02], [0.6, 0.4, 0.2]), 0.0, 0.8)
    for k_, at in enumerate((0.07, 0.13, 0.17, 0.22, 0.25)):                    # the bounce and clatter
        f0 = rng.uniform(500.0, 900.0)
        add_into(out, modes(ns(0.05), [f0, f0 * 2.2], [0.012, 0.008], [0.5, 0.25]), at, 0.7 * (1.0 - k_ / 6.0))
        add_into(out, bp(burst(rng, ns(0.03), 0.005), 1800.0, 1.2), at, 0.3 * (1.0 - k_ / 6.0))
    m = ns(0.85)                                                                # the flush: a rushing swirl that drains
    rush = filt(noise(rng, m), "bp", lambda t: 900.0 - 500.0 * t / 0.85, 0.8)
    env = env_gate(m, 0.08, 0.45, 0.32)
    add_into(out, mul(rush, env), 0.30, 0.55)
    k = ns(0.6)                                                                 # the gurgle: bubbles sliding down
    gl = [0.0] * k
    t = 0.0
    while t < 0.55:
        b = ns(0.05)
        f = rng.uniform(260.0, 520.0) * (1.0 - 0.45 * t / 0.55)
        add_into(gl, mul(osc(sweep(f, f * 1.6, b, 0.02), b), env_perc(b, 0.003, 0.018)), t, 1.0)
        t += rng.uniform(0.035, 0.07)
    add_into(out, gl, 0.50, 0.45)
    return out


def s_case_stand_up(rng, n):
    # two latch clacks, a scuffle of shoes on the rack floor, the empty case clattering onto its back (thunk at 0.6 s)
    out = zeros(n)
    for at in (0.02, 0.13):                                                     # the latches
        add_into(out, click(rng, ns(0.06), 1650.0, 1.0, 0.012, 2400.0), at, 0.8)
        add_into(out, modes(ns(0.06), [1650.0, 2700.0], [0.014, 0.008], [0.4, 0.2]), at, 0.6)
    t = 0.24                                                                    # the scuffle: shoes on the floor plate
    while t < 0.54:
        m = ns(0.07)
        add_into(out, mul(bp(noise(rng, m), rng.uniform(700.0, 1400.0), 1.1), env_gate(m, 0.01, 0.02, 0.04)), t, 0.45)
        add_into(out, thump(ns(0.05), 140.0, 90.0, 0.01, 0.015), t, 0.25)
        t += rng.uniform(0.05, 0.09)
    add_into(out, thump(ns(0.3), 120.0, 70.0, 0.03, 0.09), 0.60, 1.0)          # the hollow thunk onto its back
    add_into(out, modes(ns(0.3), [230.0, 470.0, 820.0], [0.07, 0.04, 0.025], [0.6, 0.35, 0.2]), 0.60, 0.8)
    for k_, at in enumerate((0.70, 0.76, 0.80)):                                # a little rattle as it settles
        add_into(out, modes(ns(0.05), [900.0 - 80 * k_, 1500.0], [0.01, 0.006], [0.4, 0.2]), at, 0.4 - 0.1 * k_)
    return out


def s_stowaway_pant(rng, n):
    # breathy cartoon panting (loop 2.0 s), 2.5 breaths a second: in/out pairs of filtered noise, the out breath a
    # little lower; no voice. Every breath starts on a 0.4 s grid, so the loop repeats exactly
    out = zeros(n)
    P = 0.4
    for rep in range(int(n / SR / P) + 1):
        b = rep * P
        m_in = ns(0.13)                                                         # in: higher, quick
        nz = noise(rng, m_in)
        add_into(out, mul([0.6 * a + 0.4 * c for a, c in zip(bp(nz, 1700.0, 1.6), bp(nz, 2900.0, 2.5))],
                          env_gate(m_in, 0.03, 0.05, 0.05)), b + 0.01, 0.55)
        m_out = ns(0.19)                                                        # out: lower, a little longer
        nz = noise(rng, m_out)
        add_into(out, mul([0.7 * a + 0.3 * c for a, c in zip(bp(nz, 1050.0, 1.4), bp(nz, 2100.0, 2.2))],
                          env_gate(m_out, 0.02, 0.08, 0.09)), b + 0.17, 0.8)
    return out


def s_stowaway_scamper(rng, n):
    # quick tiptoe pitter-patter on a metal floor (loop 1.0 s), cartoon fast: 10 light steps, alternating feet
    out = zeros(n)
    P = 0.1
    for rep in range(int(n / SR / P) + 1):
        b = rep * P
        foot = rep % 2
        f0 = 980.0 if foot else 1120.0
        add_into(out, modes(ns(0.05), [f0, f0 * 2.3, f0 * 3.7], [0.012, 0.007, 0.004], [0.5, 0.25, 0.12]), b, 0.8)
        add_into(out, hp(burst(rng, ns(0.02), 0.003), 2500.0), b, 0.35)
        add_into(out, thump(ns(0.04), 220.0, 140.0, 0.006, 0.012), b, 0.3)
    return out


# --- Stage 9: the ticket offer and Express Disembarkation (Docs/Art/Brief_Stage9_Lever.md section 7) ---------------

def s_express_alarm(rng, n):
    # the cheery two-tone: the PA chime's two notes (E5 / C5) alternating every 0.125 s for 1.75 s over a soft square an
    # octave below, then a rising C5 -> G5 "ta-daa" glide (0.25 s) so the fire lands on the beat
    out = zeros(n)
    step = 0.125
    for k in range(14):
        f = 659.26 if k % 2 == 0 else 523.25
        add_into(out, vibe_note(ns(0.14), f), k * step, 1.0)
        m = ns(step)
        sq = mul(osc(f / 2.0, m, "square"), env_gate(m, 0.004, step - 0.02, 0.012))
        add_into(out, lp(sq, 2400.0), k * step, 0.25)
    m = ns(0.25)
    glide = mul(osc(sweep(523.25, 783.99, m), m, "tri"), env_gate(m, 0.01, 0.20, 0.04))
    add_into(out, glide, 1.75, 0.9)
    return sat(out, 1.2)


def s_interlock_alarm(rng, n):
    # the urgent one: two detuned squares (as the airlock buzz) switching F#5 / C5 (a sour tritone) six times a second,
    # a relay chatter (40 ms dropouts at 0.45, 0.95, 1.45, 1.95 s) and +3 dB on each second's first tone
    f = [739.99 if int(i / SR * 6.0) % 2 == 0 else 523.25 for i in range(n)]
    sq = [x + 0.5 * y for x, y in zip(osc(f, n, "square"), osc([v * 1.01 for v in f], n, "square"))]
    sq = sat(lp(sq, 3000.0), 1.6)
    g = [1.0] * n
    ramp = ns(0.003)
    for t0 in (0.45, 0.95, 1.45, 1.95):
        a, b = ns(t0), ns(t0 + 0.04)
        for i in range(max(0, a - ramp), min(n, b + ramp)):
            d = (a - i) if i < a else (i - b + 1) if i >= b else 0
            g[i] = min(g[i], d / ramp)
    acc = [1.413 if int(i / SR * 6.0) in (0, 6) else 1.0 for i in range(n)]
    k, y = 1.0 / ns(0.003), 1.413
    for i in range(n):                                                         # no click at the accent's edges
        y += (acc[i] - y) * k
        acc[i] = y
    return [x * y * z for x, y, z in zip(sq, g, acc)]


def s_guard_flip(rng, n):
    # a sprung metal cover snapping up: a tiny hinge squeak, then a bright clack (0.85 pitch for the guard dropping)
    out = zeros(n)
    add_into(out, _squeak(ns(0.06), 900.0, 1300.0, rng), 0.0, 0.3)
    add_into(out, click(rng, ns(0.08), 2200.0), 0.06, 1.0)
    add_into(out, modes(ns(0.24), [610.0, 1450.0, 2900.0], [0.08, 0.05, 0.03], [0.5, 0.3, 0.15]), 0.06, 1.0)
    return out


def s_express_fwoomp(rng, n):
    # the product's signature: a breathy rising "fw-" into a deep, round, rubbery "OOMP" and a soft "mp" close (a giant
    # pneumatic mail tube). No clang, no rattle: a door working as designed
    out = zeros(n)
    m = ns(0.15)
    fw = filt(noise(rng, m), "bp", lambda t: 400.0 * (3.0 ** (t / 0.15)), 1.2)
    add_into(out, mul(fw, env_gate(m, 0.13, 0.0, 0.02)), 0.0, 0.7)
    add_into(out, thump(ns(0.6), 140.0, 45.0, 0.08, 0.35), 0.12, 1.0)
    m = ns(0.3)
    oo = lp(mul(osc(sweep(220.0, 110.0, m), m), env_gate(m, 0.02, 0.12, 0.15)), 600.0)
    add_into(out, oo, 0.12, 0.6)
    add_into(out, thump(ns(0.3), 90.0, 60.0, 0.04, 0.1), 0.34, 0.5)
    return dc_block(out)


def s_express_jingle(rng, n):
    # the Express Disembarkation product sting on the vibraphone over a plucked bass: G4 C5 E5 G5 up, a held C6 with
    # the tremolo, then the button: G5, then C6 + E6
    out = zeros(n)
    for f, at in ((392.00, 0.0), (523.25, 0.14), (659.26, 0.28), (783.99, 0.42)):
        add_into(out, vibe_note(ns(0.6), f), at, 0.8)
    m = ns(1.0)
    held = modes(m, [1046.50, 4186.0], [3.0, 0.4], [1.0, 0.1])
    for i in range(m):
        held[i] *= (0.8 + 0.2 * math.sin(TAU * 6.0 * i / SR)) * min(1.0, i / ns(0.003))
    add_into(out, mul(held, env_gate(m, 0.003, 0.88, 0.1)), 0.56, 0.8)
    add_into(out, vibe_note(ns(0.4), 783.99), 1.62, 0.8)
    add_into(out, vibe_note(ns(0.6), 1046.50), 1.80, 0.75)
    add_into(out, vibe_note(ns(0.6), 1318.51), 1.80, 0.6)
    for f, at in ((130.81, 0.0), (98.00, 0.56), (130.81, 1.80)):
        m = ns(0.5)
        add_into(out, mul(lp(osc(f, m, "tri"), 600.0), env_perc(m, 0.004, 0.18)), at, 0.7)
    return out


def s_walk_up_fare(rng, n):
    # a 60s cash register "ka-CHING": a key clunk, a drawer rumble, a bright bell
    out = zeros(n)
    add_into(out, click(rng, ns(0.08), 900.0), 0.0, 0.8)
    add_into(out, thump(ns(0.15), 200.0, 120.0, 0.02, 0.05), 0.0, 0.8)
    m = ns(0.15)
    add_into(out, mul(lp(brown(rng, m), 300.0), env_gate(m, 0.02, 0.09, 0.04)), 0.05, 2.5)
    add_into(out, modes(ns(0.78), [2093.0, 4186.0, 6279.0], [0.6, 0.35, 0.2], [1.0, 0.35, 0.12]), 0.12, 0.9)
    return out


def s_pocket_pat(rng, n):
    # four soft cloth pats (0.4, 1.0, 1.6, 2.2 s) and a faint coin "tink" on the third
    out = zeros(n)
    for k, at in enumerate((0.4, 1.0, 1.6, 2.2)):
        m = ns(0.25)
        add_into(out, lp(mul(noise(rng, m), env_perc(m, 0.002, 0.05)), 900.0), at, 1.0)
        if k == 2:
            add_into(out, ping(ns(0.3), 3100.0, 0.08, 0.15), at + 0.02, 1.0)
    return out


# ---- Mixed runs 14d oversize luggage (Docs/Art/Brief_Stage14d_Oversize.md section 3): comic, personal dent sounds
def s_oversize_tuba_parp(rng, n):
    # a sad, deflating "parp": a breathy attack (bp 600 Hz, 40 ms), a sawtooth sagging 98 -> 78 Hz over 0.55 s
    # through lp(900) with a 5 Hz +-3 Hz wobble, sat(1.3), the last 0.15 s fading out with a flutter
    out = zeros(n)
    m = ns(0.06)
    add_into(out, bp(mul(noise(rng, m), env_gate(m, 0.004, 0.02, 0.016)), 600.0, 1.2), 0.0, 0.5)
    k = ns(0.64)
    sag = ns(0.55)
    f = [98.0 * (78.0 / 98.0) ** min(1.0, i / sag) + 3.0 * math.sin(TAU * 5.0 * i / SR) for i in range(k)]
    tone = lp(osc(f, k, "saw", max_harm=24), 900.0)
    t0, t1 = 0.47, 0.62
    env = []
    for i in range(k):
        t = i / SR
        e = min(1.0, t / 0.03)
        if t > t0:
            u = min(1.0, (t - t0) / (t1 - t0))
            e *= (1.0 - u) * (0.6 + 0.4 * math.sin(TAU * 17.0 * (t - t0)))
        env.append(e)
    add_into(out, sat(mul(tone, env), 1.3), 0.03, 1.0)
    return out


def s_oversize_clock_bong(rng, n):
    # one deep BONG and a tiny spring twang: a wooden knock (click 600 + thump 180 -> 120), the bell modes, then a
    # squeak-style spring "boing" 300 -> 420 Hz for 0.15 s at 0.25 s, -12 dB
    out = zeros(n)
    add_into(out, click(rng, ns(0.12), 600.0, 0.5), 0.0, 1.0)
    add_into(out, thump(ns(0.4), 180.0, 120.0, 0.05, 0.08), 0.0, 0.6)
    add_into(out, modes(ns(1.98), [130.8, 361.0, 705.0, 1170.0], [2.2, 1.4, 0.8, 0.4], [1.0, 0.45, 0.25, 0.1]), 0.004, 0.8)
    add_into(out, _squeak(ns(0.15), 300.0, 420.0, rng), 0.25, 10.0 ** (-12.0 / 20.0))
    return out


def s_oversize_canoe_thunk(rng, n):
    # a hollow aluminium thunk with a short ring: thump 160 -> 90 (decay 0.25), modes with a small bend, a bp 1200 tick
    out = zeros(n)
    add_into(out, thump(ns(0.6), 160.0, 90.0, 0.04, 0.25), 0.0, 0.9)
    add_into(out, modes(ns(0.6), [210.0, 470.0, 890.0, 1400.0], [0.45, 0.3, 0.18, 0.1], [0.8, 0.4, 0.2, 0.1], bend=-0.01), 0.0, 0.7)
    add_into(out, bp(burst(rng, ns(0.03), 0.004), 1200.0, 1.5), 0.0, 0.6)
    return out


# --- F6e-3 the Gibby Jets (Docs/Art/Brief_F6e_GibbyJets.md section 5) -------------------------------------------

def s_jet_fwip_loop(rng, n):
    # a soft breathy hiss: wide band-pass noise round 2.5 kHz, an 8 Hz flutter of +-15 % (the brief's 7 Hz, rounded to
    # whole cycles per 0.5 s loop), low-passed at 6 kHz
    air = lp(bp(noise(rng, n), 2500.0, 0.45), 6000.0)
    return [v * (1.0 + 0.15 * math.sin(TAU * 8.0 * i / SR)) for i, v in enumerate(air)]


def _jet_fwip(take):
    def gen(rng, n):
        # a short "fwip": a noise burst through a band-pass sweeping up 1.2 -> 3.5 kHz over 60 ms
        f0, f1 = (1200.0, 3500.0) if take == 1 else (1100.0, 3200.0) if take == 2 else (1300.0, 3800.0)
        dur = (0.060, 0.055, 0.068)[take - 1]
        x = mul(noise(rng, n), env_perc(n, 0.002, 0.030))
        return bp(x, lambda t: f0 * (f1 / f0) ** min(1.0, t / dur), 1.6)
    return gen


def s_jet_sputter(rng, n):
    # a "pft": a noise burst through a band-pass dropping 2 kHz -> 700 Hz, a tiny 120 Hz thump
    out = bp(mul(noise(rng, n), env_perc(n, 0.001, 0.035)), lambda t: 2000.0 * (700.0 / 2000.0) ** min(1.0, t / 0.08), 1.4)
    add_into(out, thump(ns(0.12), 140.0, 110.0, 0.02, 0.03), 0.0, 0.5)
    return out


def s_jet_cut_out(rng, n):
    # a cough (two noise bursts 80 ms apart), then a sad descending whistle 1,200 -> 380 Hz over 0.9 s, 5 Hz vibrato
    out = zeros(n)
    for k, at in enumerate((0.0, 0.08)):
        c = bp(burst(rng, ns(0.09), 0.025 if k == 0 else 0.035), 900.0 - 200.0 * k, 1.1)
        add_into(out, c, at, 1.0 - 0.2 * k)
        add_into(out, thump(ns(0.08), 150.0, 100.0, 0.02, 0.025), at, 0.35)
    m = ns(0.9)
    f = [1200.0 * (380.0 / 1200.0) ** (i / m) * (1.0 + 0.025 * math.sin(TAU * 5.0 * i / SR)) for i in range(m)]
    wh = mul(osc(f, m), env_gate(m, 0.04, 0.45, 0.41))
    wh = [a + 0.05 * b for a, b in zip(wh, lp(noise(rng, m), 3000.0))]
    add_into(out, wh, 0.2, 0.55)
    return out


def s_jet_empty_click(rng, n):
    # two dry valve clicks 110 ms apart, a faint 50 ms hiss tail
    out = zeros(n)
    add_into(out, click(rng, ns(0.05), 3000.0, 1.0, 0.006), 0.0, 1.0)
    add_into(out, click(rng, ns(0.05), 2850.0, 1.0, 0.006), 0.11, 0.9)
    add_into(out, mul(hp(noise(rng, ns(0.05)), 3000.0), env_gate(ns(0.05), 0.005, 0.01, 0.035)), 0.13, 0.12)
    return out


def _jet_hold(up):
    def gen(rng, n):
        # "ding-ding": two pings a major third apart, E6 -> G#6 for on, G#6 -> E6 for off
        a, b = (1318.5, 1661.2) if up else (1661.2, 1318.5)
        out = zeros(n)
        add_into(out, ping(ns(0.3), a, 0.12, 1.0), 0.0, 1.0)
        add_into(out, ping(ns(0.3), b, 0.14, 1.0), 0.13, 1.0)
        return out
    return gen


def s_jet_low_beep(rng, n):
    # one soft round beep: 880 Hz sine with its 2nd harmonic at -18 dB, 120 ms
    m = ns(0.12)
    tone = [a + 10.0 ** (-18.0 / 20.0) * b for a, b in zip(osc(880.0, m), osc(1760.0, m))]
    out = zeros(n)
    add_into(out, mul(tone, env_gate(m, 0.008, 0.08, 0.032)), 0.0, 1.0)
    return out


def s_valve_hiss_loop(rng, n):
    # a brighter, steadier hiss than the jets: noise high-passed at 2 kHz, a gentle swell once per 1 s loop (the
    # brief's 0.5 Hz, rounded to a whole cycle per loop)
    air = lp(hp(noise(rng, n), 2000.0), 9000.0)
    return [v * (0.85 + 0.15 * math.sin(TAU * 1.0 * i / SR)) for i, v in enumerate(air)]


def s_valve_dial_tick(rng, n):
    # a small dial tick
    out = zeros(n)
    add_into(out, click(rng, ns(0.04), 4000.0, 1.0, 0.004), 0.0, 1.0)
    return out


# ---- Stage 17 V5 vitals and death (Docs/Art/Brief_Stage17V5_Vitals.md section 6) ---------------------------------

def _phase(i, period):
    """Time within a repeating period (s), so loop layers repeat exactly."""
    return (i / SR) % period


def s_breath_loop(rng, n):
    # helmet breath, period 3.6 s: in = band-pass noise at 900 Hz swelling over 1.2 s; out = band-pass 600 Hz over 1.8 s
    # falling; a 0.6 s gap. The envelopes are functions of the phase, so the 3.6 s loop repeats exactly.
    inn = bp(noise(rng, n), 900.0, 1.2)
    out_ = bp(noise(rng, n), 600.0, 1.0)
    y = zeros(n)
    for i in range(n):
        t = _phase(i, 3.6)
        if t < 1.2:
            e = math.sin(0.5 * math.pi * t / 1.2) ** 2 * (1.0 if t < 1.05 else 0.5 + 0.5 * math.cos(math.pi * (t - 1.05) / 0.15))
            y[i] = inn[i] * e * 0.8
        elif t < 3.0:
            u = (t - 1.2) / 1.8
            e = min(1.0, u / 0.08) * (1.0 - u) ** 1.5
            y[i] = out_[i] * e
    return lp(y, 4000.0)


def s_cold_chatter(rng, n):
    # teeth chatter, period 0.7 s: 0.4 s of 2.5 kHz clicks at 14 Hz, then 0.3 s quiet (two bursts per 1.4 s loop)
    y = zeros(n)
    step = 1.0 / 14.0
    t = 0.0
    while t < n / SR:
        ph = t % 0.7
        if ph < 0.4 - 1e-9:
            amp = 0.7 + 0.3 * rng.random()
            add_into(y, click(rng, ns(0.03), 2500.0 * (0.95 + 0.1 * rng.random()), amp, 0.004, 3200.0), t, 1.0)
        t += step
    return y


def s_heartbeat_lub_dub(rng, n):
    # one beat: lub = thump(55 Hz) 60 ms, dub 140 ms later = a softer thump(48 Hz), through a 400 Hz low-pass
    y = zeros(n)
    add_into(y, thump(ns(0.12), 70.0, 55.0, 0.015, 0.045), 0.0, 1.0)
    add_into(y, thump(ns(0.12), 60.0, 48.0, 0.015, 0.04), 0.14, 0.65)
    return lp(y, 400.0)


def s_blackout_down(rng, n):
    # a TV switching off: a high whine falling 6 kHz to 200 Hz in 0.4 s, a soft "bwomp" thump(70 Hz) and a click
    y = zeros(n)
    m = ns(0.4)
    wh = mul(osc(sweep(6000.0, 200.0, m), m), env_gate(m, 0.01, 0.3, 0.09))
    add_into(y, wh, 0.0, 0.35)
    add_into(y, thump(ns(0.25), 110.0, 70.0, 0.03, 0.08), 0.02, 0.9)
    add_into(y, click(rng, ns(0.04), 1800.0, 0.8, 0.005), 0.0, 0.6)
    add_into(y, lp(burst(rng, ns(0.2), 0.05), 1500.0), 0.03, 0.25)
    return y


def s_wake_up(rng, n):
    # a TV switching on (a whine rising 200 Hz to 4 kHz in 0.25 s), then a cartoon gasp: a noise burst through a
    # band-pass rising 500 to 1,800 Hz
    y = zeros(n)
    m = ns(0.25)
    add_into(y, mul(osc(sweep(200.0, 4000.0, m), m), env_gate(m, 0.02, 0.18, 0.05)), 0.0, 0.3)
    add_into(y, click(rng, ns(0.04), 1600.0, 0.6, 0.005), 0.0, 0.4)
    g = ns(0.45)
    gasp = mul(noise(rng, g), env_gate(g, 0.06, 0.12, 0.27))
    gasp = bp(gasp, lambda t: 500.0 * (1800.0 / 500.0) ** min(1.0, t / 0.3), 1.8)
    add_into(y, gasp, 0.3, 1.0)
    return y


def s_canister_hiss_loop(rng, n):
    # a soda-siphon hiss: high-passed (3 kHz) noise with a fizz of random clicks at about 40 per s
    y = scale(hp(noise(rng, n), 3000.0), 0.5)
    t = rng.random() * 0.025
    while t < n / SR:
        add_into(y, bp(burst(rng, ns(0.006), 0.0008), 5000.0 + 3000.0 * rng.random(), 2.0), t, 0.6 + 0.6 * rng.random())
        t += rng.expovariate(40.0)
    return y


def s_canister_pop(rng, n):
    # a siphon "pssht" (a high noise burst) and a cork "pok" (thump(300 Hz), 8 ms) at its end
    y = zeros(n)
    m = ns(0.22)
    add_into(y, mul(hp(noise(rng, m), 2500.0), env_gate(m, 0.004, 0.08, 0.13)), 0.0, 0.8)
    add_into(y, thump(ns(0.06), 380.0, 300.0, 0.004, 0.008), 0.2, 1.0)
    add_into(y, bp(burst(rng, ns(0.03), 0.004), 1200.0, 1.5), 0.2, 0.5)
    return y


def _trombone(rng, n, f, vib=0.0, wah=(500.0, 1400.0), wah_t=0.25):
    """A muted trombone note: a saw through a 1.2 kHz low-pass, a 'wah' band-pass opening over wah_t s."""
    fr = [f * (1.0 + vib * math.sin(TAU * 5.0 * i / SR) * min(1.0, i / SR / 0.3)) for i in range(n)]
    x = osc(fr, n, "saw", max_harm=24)
    x = lp(x, 1200.0)
    w = bp(x, lambda t: wah[0] * (wah[1] / wah[0]) ** min(1.0, t / wah_t), 1.3)
    return [0.45 * a + 0.9 * b for a, b in zip(x, w)]


def s_death_sting(rng, n):
    # a muted trombone: G4, F#4, F4 descending, then a long wobbling E4 (5 Hz vibrato) - the "wah wah wah wahhh"
    y = zeros(n)
    notes = [(392.0, 0.0, 0.34), (369.99, 0.36, 0.34), (349.23, 0.72, 0.36)]
    for f, at, d in notes:
        m = ns(d)
        add_into(y, mul(_trombone(rng, m, f), env_gate(m, 0.025, d - 0.11, 0.08)), at, 1.0)
    m = ns(1.12)
    add_into(y, mul(_trombone(rng, m, 329.63, vib=0.018, wah=(450.0, 1300.0), wah_t=0.4), env_gate(m, 0.03, 0.62, 0.47)),
             1.08, 1.0)
    return y


def s_halo_chime(rng, n):
    # a tiny harp glissando up an octave: 8 plucked sines 40 ms apart (C6 major scale to C7)
    y = zeros(n)
    for k, semi in enumerate((0, 2, 4, 5, 7, 9, 11, 12)):
        f = 1046.5 * 2.0 ** (semi / 12.0)
        add_into(y, modes(ns(0.3), [f, 2.0 * f], [0.12, 0.05], [1.0, 0.2]), 0.04 * k, 0.75 + 0.03 * k)
    return y


def s_heckle_boop(rng, n):
    # a soft "boop": a sine gliding 660 to 520 Hz, 5 ms attack / 180 ms decay, a 2nd harmonic at -12 dB
    f = sweep(660.0, 520.0, n, 0.06)
    x = [a + 0.25 * b for a, b in zip(osc(f, n), osc([2.0 * v for v in f], n))]
    return mul(x, env_perc(n, 0.005, 0.07))


def s_crew_lost_sting(rng, n):
    # a four-note airline jingle on vibraphone (C5, E5, G5, C6); the last note sags a semitone flat and fades, under a
    # soft organ chord (C4, E4, G4)
    y = zeros(n)
    for k, f in enumerate((523.25, 659.26, 783.99)):
        add_into(y, vibe_note(ns(1.4), f, 0.9), 0.22 * k, 1.0)
    m = ns(2.0)
    fr = [1046.5 * 2.0 ** (-min(1.0, max(0.0, (i / SR - 0.35) / 0.9)) / 12.0) for i in range(m)]
    sag = mul(osc(fr, m), [math.exp(-i / SR / 0.9) * (0.85 + 0.15 * math.sin(TAU * 6.0 * i / SR)) for i in range(m)])
    sag = [a + 0.12 * b for a, b in zip(sag, osc([4.0 * v for v in fr], m))]
    add_into(y, sag, 0.66, 0.9)
    o = ns(2.6)
    org = zeros(o)
    for f in (261.63, 329.63, 392.0):
        for h, a in ((1, 1.0), (2, 0.4), (4, 0.15)):
            add_into(org, osc(f * h, o), 0.0, a)
    org = mul(org, env_gate(o, 0.15, 1.6, 0.85))
    add_into(y, lp(org, 2000.0), 0.0, 0.06)
    return y


# ---------------------------------------------------------------- reward loop R2: the Hangar and Gibby's Wish Book
# (Docs/Art/RewardLoop_Brief.md section 6)
def svf_bp(x, fr, q=1.5):
    """A time-varying band-pass (Chamberlin state-variable filter): fr = centre Hz, a number or a per-sample list."""
    lo = bd = 0.0
    out = [0.0] * len(x)
    damp = 1.0 / q
    const = not isinstance(fr, list)
    for i, v in enumerate(x):
        f = 2.0 * math.sin(math.pi * min(0.2 * SR, fr if const else fr[i]) / SR)
        hi = v - lo - damp * bd
        bd += f * hi
        lo += f * bd
        out[i] = bd
    return out


def s_tube_thunk(rng, n):
    # a pneumatic whoosh: noise through a band-pass sweeping 400 Hz to 3 kHz over 0.35 s (rising), then the hollow thunk
    # from the canopy: a 110 Hz thump and a metallic ring at 900 Hz decaying 0.2 s
    y = zeros(n)
    w = ns(0.4)
    fr = [400.0 * (3000.0 / 400.0) ** min(1.0, i / ns(0.35)) for i in range(w)]
    wh = svf_bp(noise(rng, w), fr, 2.0)
    wh = mul(wh, [math.sin(math.pi * min(1.0, i / w)) ** 1.5 for i in range(w)])
    add_into(y, wh, 0.0, 1.2)
    add_into(y, thump(ns(0.3), 160.0, 110.0, 0.02, 0.07), 0.36, 0.9)
    add_into(y, modes(ns(0.35), [900.0, 900.0 * 2.31, 900.0 * 3.4], [0.2, 0.09, 0.05], [0.35, 0.15, 0.06]), 0.36, 1.0)
    add_into(y, bp(burst(rng, ns(0.05), 0.006), 1800.0, 1.0), 0.36, 0.5)
    return y


def s_till_ka_ching(rng, n):
    # a cash register: two mechanical key clacks, a bell ping at E6 with a 1.5 s tail, and the drawer slide-clunk
    y = zeros(n)
    for t, f in ((0.0, 2400.0), (0.09, 2100.0)):
        add_into(y, click(rng, ns(0.08), f, 0.9, 0.01), t)
    e6 = 1318.5
    add_into(y, modes(ns(1.25), [e6, e6 * 2.0, e6 * 2.76, e6 * 5.4], [0.5, 0.3, 0.12, 0.05], [1.0, 0.35, 0.2, 0.06]), 0.17, 0.8)
    sl = ns(0.16)
    add_into(y, mul(lp(noise(rng, sl), 1800.0), env_gate(sl, 0.02, 0.1, 0.04)), 0.2, 0.18)
    add_into(y, thump(ns(0.2), 140.0, 90.0, 0.015, 0.05), 0.36, 0.6)
    add_into(y, click(rng, ns(0.1), 700.0, 0.6, 0.03), 0.36)
    return y


def s_rejected_honk(rng, n):
    # a bulb-horn honk, two notes falling (A3 then F3), a nasal square through a 1.5 kHz band-pass, a quick bend down
    y = zeros(n)
    for t, f0, L in ((0.0, 220.0, 0.24), (0.27, 174.6, 0.3)):
        m = ns(L)
        fr = [f0 * (1.0 + 0.06 * math.exp(-i / SR / 0.03)) * (1.0 - 0.04 * i / m) for i in range(m)]
        v = osc(fr, m, "square", max_harm=30)
        v = [a * 0.4 + b for a, b in zip(v, bp(v, 1500.0, 2.5))]
        add_into(y, mul(sat(v, 2.0), env_gate(m, 0.012, L - 0.07, 0.05)), t, 1.0)
    return y


def s_fit_out_clatter(rng, n):
    # a toolbox clatter: 6 random metallic clinks over 0.5 s, a wrench drop (a thump and a 2.2 kHz ring), the puff's pop
    y = zeros(n)
    for k in range(6):
        t = 0.02 + k * 0.08 + rng.uniform(-0.02, 0.02)
        f = rng.uniform(1800.0, 4200.0)
        add_into(y, ping(ns(0.25), f, rng.uniform(0.04, 0.09), 1.0), t, rng.uniform(0.35, 0.6))
        add_into(y, bp(burst(rng, ns(0.02), 0.002), f * 1.4, 1.2), t, 0.3)
    add_into(y, thump(ns(0.25), 180.0, 100.0, 0.02, 0.05), 0.5, 0.8)
    add_into(y, modes(ns(0.4), [2200.0, 2200.0 * 2.7, 2200.0 * 4.1], [0.18, 0.08, 0.04], [0.5, 0.2, 0.08]), 0.5, 1.0)
    pop = ns(0.12)
    add_into(y, mul(lp(noise(rng, pop), 1200.0), env_perc(pop, 0.002, 0.03)), 0.66, 0.7)
    add_into(y, thump(ns(0.1), 300.0, 140.0, 0.01, 0.025), 0.66, 0.5)
    return y


def s_gate_lever_clunk(rng, n):
    # a heavy railway lever's latch: a big low clunk with a steel ring, and a short ratchet tooth before it
    y = zeros(n)
    add_into(y, click(rng, ns(0.06), 1500.0, 0.5, 0.01), 0.0)
    add_into(y, thump(ns(0.3), 120.0, 70.0, 0.02, 0.08), 0.03, 1.0)
    add_into(y, modes(ns(0.35), [640.0, 640.0 * 2.2, 640.0 * 3.7], [0.12, 0.06, 0.03], [0.45, 0.2, 0.08]), 0.03, 1.0)
    add_into(y, bp(burst(rng, ns(0.04), 0.005), 1100.0, 1.0), 0.03, 0.6)
    return y


def s_gate_lever_ratchet(rng, n):
    # the ratchet while the 1 s hold runs: a pawl click every 0.125 s (8 Hz), four per 0.5 s loop (whole periods)
    y = zeros(n)
    per = ns(0.125)
    k = 0
    while k * per < n:
        add_into(y, click(rng, ns(0.05), 1700.0 + 120.0 * ((k % 2) * 2 - 1), 1.0, 0.008), k * per / SR)
        k += 1
    return y


def s_shutter_rattle(rng, n):
    # a roll-up shutter going up: slat clicks at 25 Hz slowing to 10 Hz over 1.5 s, and a spring whir under them
    y = zeros(n)
    t = 0.0
    while t < 1.5:
        r = 25.0 + (10.0 - 25.0) * (t / 1.5)
        add_into(y, click(rng, ns(0.04), rng.uniform(900.0, 1300.0), rng.uniform(0.5, 0.8), 0.006), t)
        t += 1.0 / r
    m = ns(1.55)
    fr = [220.0 - 90.0 * i / m for i in range(m)]
    wh = osc(fr, m, "saw", max_harm=12)
    wh = mul(bp(wh, 600.0, 1.2), env_gate(m, 0.08, 1.2, 0.27))
    add_into(y, wh, 0.0, 0.18)
    add_into(y, thump(ns(0.12), 150.0, 100.0, 0.01, 0.03), 1.5, 0.5)
    return y


def s_book_page_flip(rng, n):
    # a paper flip: a noise burst through a 1.5 to 5 kHz band-pass, 120 ms, with a soft swish envelope
    m = ns(0.12)
    x = hp(lp(noise(rng, m), 5000.0), 1500.0)
    x = mul(x, [math.sin(math.pi * i / m) ** 2 * (0.6 + 0.4 * math.sin(TAU * 38.0 * i / SR) ** 2) for i in range(m)])
    y = zeros(n)
    add_into(y, x, 0.005)
    return y


# ---------------------------------------------------------------- reward loop R3: the ship upgrades
# (Docs/Art/RewardLoop_Brief.md R3.6)
def s_quick_ratchet_strap(rng, n):
    # "zip-zip-clack": two fast ratchet runs (8 pawl clicks at 3.5 kHz, 60 per s, the second run a touch higher and
    # louder), 70 ms apart, then the latch: a 220 Hz thump and a click
    y = zeros(n)
    t = 0.0
    for run in range(2):
        for k in range(8):
            f = 3500.0 * (1.0 + 0.04 * run) + rng.uniform(-60.0, 60.0)
            add_into(y, click(rng, ns(0.03), f, (0.95 + 0.3 * run) * (0.8 + 0.2 * k / 7), 0.004), t + k / 60.0)
        t += 7 / 60.0 + 0.07
    t += 0.03 - 0.07                                    # the latch 30 ms after the second run's last click
    add_into(y, thump(ns(0.15), 300.0, 220.0, 0.01, 0.04), t, 1.0)
    add_into(y, click(rng, ns(0.06), 2600.0, 0.8, 0.012), t)
    return y


def s_quick_ratchet_release(rng, n):
    # a pawl release "tchk" (two clicks 12 ms apart), then the strap slithering free: noise through a band-pass
    # falling 1.8 kHz to 700 Hz over 0.2 s
    y = zeros(n)
    add_into(y, click(rng, ns(0.04), 3000.0, 0.9, 0.006), 0.0)
    add_into(y, click(rng, ns(0.05), 1900.0, 0.7, 0.01), 0.012)
    m = ns(0.24)
    fr = [1800.0 * (700.0 / 1800.0) ** min(1.0, i / ns(0.2)) for i in range(m)]
    sl = svf_bp(noise(rng, m), fr, 1.6)
    sl = mul(sl, env_gate(m, 0.015, 0.14, 0.085))
    add_into(y, sl, 0.04, 0.9)
    return y


def s_clamp_held(rng, n):
    # a spring-loaded "clack-CLACK": two metal hits 90 ms apart (a 400 Hz thump and a 2.6 kHz ring, 0.15 s decay), the
    # second louder, then a short relieved hiss tail
    y = zeros(n)
    for t, g in ((0.0, 0.6), (0.09, 1.0)):
        add_into(y, thump(ns(0.12), 520.0, 400.0, 0.006, 0.03), t, g)
        add_into(y, modes(ns(0.3), [2600.0, 2600.0 * 2.29, 2600.0 * 3.6], [0.15, 0.07, 0.035], [0.45, 0.18, 0.07]), t, g)
        add_into(y, bp(burst(rng, ns(0.02), 0.002), 3400.0, 1.2), t, 0.5 * g)
    m = ns(0.26)
    hs = hp(lp(noise(rng, m), 7000.0), 2500.0)
    hs = mul(hs, env_gate(m, 0.03, 0.08, 0.15))
    add_into(y, hs, 0.2, 0.16)
    return y


def s_cushion_sit(rng, n):
    # a soft upholstery "pfff": noise low-passed at 900 Hz with a 0.25 s swell and fade, and a faint spring creak
    # (a sine 300 to 340 Hz, 80 ms)
    y = zeros(n)
    m = ns(0.3)
    pf = lp(noise(rng, m), 900.0)
    pf = mul(pf, [math.sin(math.pi * min(1.0, i / ns(0.25))) ** 1.5 if i < ns(0.25) else 0.0 for i in range(m)])
    add_into(y, pf, 0.0, 1.0)
    c = ns(0.08)
    cr = osc([300.0 + 40.0 * i / c for i in range(c)], c, "tri", max_harm=8)
    add_into(y, mul(cr, env_gate(c, 0.01, 0.04, 0.03)), 0.12, 0.12)
    return y



def s_dispatch_key_clunk(rng, n):
    # S3 Dispatch Console: a heavy piano-key clunk (a 140 Hz thump and a fast wooden knock at 600 Hz), then 80 ms later
    # two spring "thwips" (a sine sweep 900 to 1,400 Hz, 40 ms each) as the other keys pop up
    y = zeros(n)
    add_into(y, thump(ns(0.2), 190.0, 140.0, 0.012, 0.05), 0.0, 1.0)
    add_into(y, modes(ns(0.12), [600.0, 600.0 * 2.4, 600.0 * 3.9], [0.025, 0.012, 0.006], [0.7, 0.25, 0.1]), 0.0, 0.8)
    add_into(y, bp(burst(rng, ns(0.015), 0.002), 1800.0, 1.0), 0.0, 0.35)
    m = ns(0.04)
    for k, t in enumerate((0.08, 0.125)):
        th = mul(osc(sweep(900.0, 1400.0, m), m, "sine"), env_gate(m, 0.004, 0.02, 0.016))
        add_into(y, th, t, 0.32 - 0.06 * k)
        add_into(y, click(rng, ns(0.02), 2400.0, 0.25, 0.004), t + 0.035)
    return y


def s_dispatch_bell(rng, n):
    # S3: a hotel desk bell. A soft plunger click, then a struck metal "ding" at A6 (1,760 Hz) with partials at 2.76x and
    # 5.4x, ringing out over 1.6 s (the upper partials die first); a touch of beating from a 1.5 Hz detuned twin
    y = zeros(n)
    add_into(y, click(rng, ns(0.03), 3200.0, 0.35, 0.006), 0.0)
    t0 = 0.03
    f = 1760.0
    m = ns(1.65)
    ring = modes(m, [f, f + 1.5, f * 2.76, f * 5.4], [0.55, 0.55, 0.22, 0.08], [0.55, 0.35, 0.3, 0.12])
    add_into(y, ring, t0, 1.0)
    add_into(y, bp(burst(rng, ns(0.01), 0.0015), 5000.0, 1.0), t0, 0.25)
    return y


def s_dispatch_buzz(rng, n):
    # S3: a short dry "bzzt": a 110 Hz square, low-passed at 1.2 kHz, 0.25 s, a click at each end of the envelope
    # (unlike the money honk: no reed, no pitch drop)
    y = zeros(n)
    m = ns(0.25)
    sq = lp(osc(110.0, m, "square", max_harm=30), 1200.0)
    sq = mul(sq, env_gate(m, 0.003, 0.235, 0.012))
    add_into(y, sq, 0.02, 0.8)
    add_into(y, click(rng, ns(0.02), 2000.0, 0.45, 0.004), 0.02)
    add_into(y, click(rng, ns(0.02), 1600.0, 0.35, 0.004), 0.27)
    return y

# --- Pillbox P2: the Rock-Buster gun (Docs/Pillbox_Plan.md, Docs/Art/Pillbox_Brief.md "Effects and sounds") ---------

def _pillbox_zap(pitch):
    """A cartoon ray-gun "zee-OW": a bright buzzy rise ("zee", 70 ms), then a falling saw through an 'ow' formant."""
    def gen(rng, n):
        out = zeros(n)
        m1 = ns(0.075)
        f1 = [pitch * (1500.0 + 1300.0 * (i / m1)) for i in range(m1)]
        zee = lp(osc(f1, m1, "square", max_harm=10), 7000.0)
        add_into(out, mul(zee, env_gate(m1, 0.002, 0.055, 0.018)), 0.0, 0.45)
        t0 = 0.055
        m2 = n - ns(t0)
        f2 = [pitch * (260.0 + 760.0 * math.exp(-(i / SR) / 0.07)) for i in range(m2)]
        ow = osc(f2, m2, "saw", max_harm=30)
        ow = [0.7 * a + 0.5 * b for a, b in zip(bp(ow, 750.0 * pitch, 1.4), bp(ow, 1150.0 * pitch, 2.0))]
        add_into(out, mul(ow, env_perc(m2, 0.004, 0.09)), t0, 1.0)
        add_into(out, hp(burst(rng, ns(0.03), 0.006), 5000.0), 0.0, 0.25)
        return sat(out, 1.4)
    return gen


s_pillbox_zap_l = _pillbox_zap(1.0)
s_pillbox_zap_r = _pillbox_zap(0.84)


def s_pillbox_dry_click(rng, n):
    # the trigger on SAFE: a light trigger tick, a dull catch "clack" 40 ms later, a tiny spring after it
    out = zeros(n)
    add_into(out, click(rng, ns(0.04), 3400.0, 0.9, 0.005), 0.0, 0.8)
    add_into(out, click(rng, ns(0.05), 1500.0, 1.0, 0.01, nf=2200.0), 0.04, 1.0)
    add_into(out, thump(ns(0.08), 220.0, 150.0, 0.01, 0.02), 0.04, 0.5)
    add_into(out, mul(osc(2600.0, ns(0.08), "sine"), env_perc(ns(0.08), 0.002, 0.02)), 0.05, 0.12)
    return out


def s_pillbox_ding(rng, n):
    # the heat dial's overheat ding: a small alarm-clock bell (A6), brighter and shorter than FullDing
    out = zeros(n)
    f = 1760.0
    add_into(out, modes(n, [f, 2.0 * f, 2.76 * f, 4.07 * f], [0.32, 0.22, 0.16, 0.09], [1.0, 0.25, 0.35, 0.12]), 0.0, 1.0)
    add_into(out, hp(burst(rng, ns(0.015), 0.002), 6000.0), 0.0, 0.25)
    return out


def s_pillbox_hiss(rng, n):
    # overheat: a few spits, then a kettle "tssss" with a wavering whistle on top, falling away by the end
    out = zeros(n)
    t = 0.0
    while t < 0.25:
        add_into(out, hp(burst(rng, ns(0.01), 0.001), 3000.0), t, rng.uniform(0.3, 0.8))
        t += rng.expovariate(60.0)
    env = [min(1.0, i / ns(0.12)) * (1.0 if i < ns(0.9) else math.exp(-(i / SR - 0.9) / 0.5)) for i in range(n)]
    hiss = lp(hp(noise(rng, n), 3000.0), 11000.0)
    add_into(out, mul(hiss, env), 0.0, 0.8)
    f = [2150.0 + 250.0 * min(1.0, i / ns(0.4)) + 35.0 * math.sin(TAU * 5.5 * i / SR) for i in range(n)]
    add_into(out, mul(osc(f, n, "sine"), env), 0.0, 0.22)
    return out


def s_pillbox_chip(rng, n):
    # a bolt chips a rock that doesn't break: a zap tick falling 2.4 -> 0.9 kHz, a stony "tak", a few grit ticks
    out = zeros(n)
    m = ns(0.04)
    add_into(out, mul(osc(sweep(2400.0, 900.0, m, 0.012), m, "tri"), env_perc(m, 0.001, 0.012)), 0.0, 0.5)
    add_into(out, hp(burst(rng, ns(0.03), 0.004), 1500.0), 0.01, 0.9)
    add_into(out, thump(ns(0.1), 220.0, 140.0, 0.01, 0.025), 0.01, 0.6)
    for k in range(7):
        add_into(out, click(rng, ns(0.02), rng.uniform(2200.0, 5500.0), rng.uniform(0.15, 0.35), 0.004),
                 0.02 + 0.18 * rng.random() ** 1.5)
    return out


def s_pillbox_bust(rng, n):
    # a rock busted: a cartoon "ka-POW" (crack and a deep pop), a gravel burst, and a falling sparkle "pew" over it
    out = zeros(n)
    add_into(out, hp(burst(rng, ns(0.04), 0.005), 2000.0), 0.0, 1.0)
    add_into(out, thump(ns(0.3), 170.0, 55.0, 0.025, 0.08), 0.01, 1.2)
    add_into(out, bp(burst(rng, ns(0.12), 0.025), 900.0, 0.7), 0.01, 0.8)
    for k in range(30):
        add_into(out, click(rng, ns(0.03), rng.uniform(1600.0, 6000.0), rng.uniform(0.12, 0.4), 0.005),
                 0.02 + 0.45 * rng.random() ** 1.6)
    m = ns(0.3)
    add_into(out, mul(osc(sweep(2200.0, 700.0, m, 0.12), m, "tri"), env_perc(m, 0.005, 0.12)), 0.04, 0.3)
    return sat(out, 1.3)


def s_pillbox_save(rng, n):
    # SAVE!: a quick rising vibraphone arpeggio (C6 E6 G6) landing on a held C7, a game-show "you did it"
    out = zeros(n)
    for k, (t, f) in enumerate(((0.0, 1046.5), (0.08, 1318.5), (0.16, 1568.0), (0.26, 2093.0))):
        add_into(out, vibe_note(n - ns(t), f), t, 0.75 if k < 3 else 1.0)
    return out


SOUNDS = [
    ("CrateDent", s_crate_dent, 0.5, False, 0.05,
     "Sheet-metal crate dent: thud, cartoony bonk, crumple crunch",
     "`UCargoCrateType::DamageSound` (Cargo/CargoCrateType.h) on every non-fragile crate type data asset; plays via PlaySoundAtLocation"),
    ("CrateDentFragile", s_crate_dent_fragile, 1.0, False, 0.12,
     "Crate dent plus glass crack and tinkle (the header asks for 'crunch and glass tinkle' on Fragile)",
     "`UCargoCrateType::DamageSound` on the Fragile crate type data asset"),
    ("DeliveryBuzzer", s_delivery_buzzer, 0.5, True, 0.0,
     "Game-show 'nope' buzzer, two detuned saws",
     "`ADeliverySignButton::BuzzerSound` (Arrival/DeliverySignButton.h); played by its BuzzerAudio component while held: set the wave to Looping"),
    ("LaunchKeyBuzzer", s_launch_key_buzzer, 0.5, True, 0.0,
     "Higher pulsed 'ehh-ehh' reject buzzer (2 pulses per loop)",
     "`ALaunchKey::BuzzerSound` (Preflight/LaunchKey.h); played by its BuzzerAudio component while held: set the wave to Looping"),
    ("StampSlam", s_stamp_slam, 0.6, False, 0.08,
     "Rubber stamp slammed on a desk: slap, thud, pens hopping",
     "`URunResultsWidget::StampSound` (Payout/RunResultsWidget.h, EditDefaultsOnly: set on the results widget class/Blueprint); PlaySound2D, no attenuation"),
    ("PreflightSign", s_preflight_sign, 0.45, False, 0.05,
     "Chunky button clunk plus a cheery two-note 'bip-bip' as the lamp lights",
     "`APreflightCheckButton::SignSound` (Preflight/PreflightCheckButton.h) on each check button"),
    ("PumpHandleClank", s_pump_handle_clank, 0.7, False, 0.08,
     "Ratchet clicks then a heavy metal lever clank",
     "`AFuelPumpHandle::ClankSound` (Refuel/FuelPumpControls.h, pump handle)"),
    ("PumpClipClick", s_pump_clip_click, 0.2, False, 0.03,
     "Snappy double click of a spring clip",
     "`AFuelPumpClip::ClickSound` (Refuel/FuelPumpControls.h)"),
    ("PumpThrum", s_pump_thrum, 2.0, True, 0.0,
     "Fuel pump running: 50 Hz motor hum, 4 piston chugs per second, gurgle and bubbles",
     "`AFuelPumpStation::PumpThrumSound` (Refuel/FuelPumpStation.h); PumpAudio plays it while fuel flows and Stop()s it: set the wave to Looping"),
    ("SurgeWarning", s_surge_warning, 1.3, False, 0.12,
     "Amber 'boop-beep', pressure groan, three coughs and a rattle",
     "`AFuelPumpStation::SurgeWarningSound`"),
    ("BraceThunk", s_brace_thunk, 0.6, False, 0.08,
     "Heavy dull thunk with a short held-back hiss (braced surge)",
     "`AFuelPumpStation::BraceThunkSound`"),
    ("PopSpray", s_pop_spray, 1.4, False, 0.2,
     "Cork-style pop then a fluttering fuel spray and splats (unbraced surge)",
     "`AFuelPumpStation::PopSpraySound`"),
    ("SeatClunk", s_seat_clunk, 0.5, False, 0.06,
     "Nozzle seats in the port: 'chk' then a metal clunk",
     "`AFuelPumpStation::SeatClunkSound`"),
    ("FullDing", s_full_ding, 1.8, False, 0.25,
     "Auto shut-off clack then a gas-station bell ding (E6)",
     "`AFuelPumpStation::FullDingSound`"),
    ("HoseRip", s_hose_rip, 1.1, False, 0.15,
     "Rubber creak, snap, cartoony 'sproing' and flying bits",
     "`AFuelPumpStation::HoseRipSound`"),
    # --- extras: no slot in the C++ yet -----------------------------------------------------------
    ("ClampClunk", s_clamp_clunk, 1.6, False, 0.2,
     "Docking clamps close: hydraulic 'tsk', 'ka-CHUNK', ringing hull, hiss",
     "NO SLOT: the clamp clunk is `UArrivalSequenceComponent::DoClunk` (Arrival/ArrivalSequenceComponent.cpp, server) / `AShipInteriorVolume::KickAllLoose`; needs a multicast or replicated cue to play on every machine"),
    ("LaunchRumble", s_launch_rumble, 3.0, True, 0.0,
     "Rocket launch rumble: brown-noise roar, 41 Hz engine tone, crackle",
     "NO SLOT: the launch shake (`ULaunchSequenceComponent` / `AShipInteriorVolume` launch motion, camera shake `UShipRumbleCameraShake`); loop it while the shake runs, volume from the shake strength"),
    ("PAChime", s_pa_chime, 2.4, False, 0.35,
     "Airline PA 'ding-dong' (E5, C5) on a vibraphone",
     "NO SLOT: nothing plays announcements yet (Docs/Vision.md wants chirpy announcements); for phase changes / mission director messages"),
    ("HoldDoorSlide", s_hold_door_slide, 1.75, False, 0.1,
     "Cargo door motor whine and roller rumble over 1.5 s, thunk at the stop",
     "NO SLOT: `AHoldDoor` (Preflight/HoldDoor.h) door button open/shut (CloseSeconds 1.5 s)"),
    ("HoldDoorBang", s_hold_door_bang, 1.2, False, 0.15,
     "Latch gives, door whooshes open and bangs, leaf rattles",
     "NO SLOT: `AHoldDoor` pop open (the unlatched door pops in Cruise, LaunchSequenceComponent)"),
    ("HoldDoorLatch", s_hold_door_latch, 0.35, False, 0.05,
     "Latch lever thrown: detent scrape and clack",
     "NO SLOT: the latch lever, `AHoldDoorControl` (Preflight/HoldDoorControl.h) / `AHoldDoor` latch"),
    ("DraftWind", s_draft_wind, 3.0, True, 0.0,
     "Gusting wind through the open hold door",
     "NO SLOT: the draft in flight (LaunchSequenceComponent bDraftOn / AShipInteriorVolume door draft); loop while the draft is on"),
    ("CrateBump", s_crate_bump, 0.3, False, 0.05,
     "Light crate knock for ordinary (non-denting) collisions",
     "NO SLOT: `ACargoCrate` keeps hit events on 'for sounds' (Physics/CargoCrate.cpp); a Blueprint OnComponentHit could play it scaled by impact speed"),
    ("ButtonPress", s_button_press, 0.25, False, 0.04,
     "Generic chunky cockpit push-button click-thunk",
     "NO SLOT: spare for cockpit buttons/toggles (Docs/ArtStyle.md: pair every control with a click), e.g. `ALaunchReadyButton`, hold door button"),
    ("KeyTurn", s_key_turn, 0.35, False, 0.05,
     "Launch key turned: two ratchet clicks and a detent clack",
     "NO SLOT: `ALaunchKey` press/turn (only BuzzerSound exists)"),
    # --- passenger runs (Docs/PassengerRuns_Plan.md, stage 12) ---------------------------------------
    ("FizzPour", s_fizz_pour, 0.8, False, 0.12,
     "Gibby Fizz pour: lever clack, rising soda stream with glugs, tap clack, fizz sparkle",
     "`AGibbyFizzDispenser::PourSound` (Passengers/GibbyFizzDispenser.h); default path is `FizzPourSoundPath` in GibbyFizzDispenser.cpp (now SFX_PumpClipClick): repoint it or set it on the placed dispenser"),
    ("FizzServe", s_fizz_serve, 0.4, False, 0.08,
     "Passenger sips: short gurgly slurp, then a warm gliding 'ahh' tone and bubbles (no voice)",
     "`APassengerCharacter::ServeSound` (Passengers/PassengerCharacter.h, set on BP_PassengerCharacter); plays when a cup is served"),
    # --- F4 asteroid field (Docs/Art/AsteroidField_Brief.md, section 6) -------------------------------
    ("RockKlaxon", s_rock_klaxon, 1.0, True, 0.0,
     "Cheery two-tone car-horn 'ah-OOO-gah' (detuned saws, 600 Hz reed band-pass), 1 s cycle with a 0.15 s gap",
     "`URadarScopeComponent::KlaxonSound` (Flight/RadarScopeComponent.h); loops while COLLISION is on, from the klaxon horn (or the ThreatBar socket): set the wave to Looping. ATT_SFX_Large"),
    ("RockHitLight", s_rock_hit_light, 0.9, False, 0.15,
     "'CLANG': a hull plate struck from outside, struck-metal modes, then small rattles",
     "`UAsteroidFieldComponent::HitLightSound` (Hazards/AsteroidFieldComponent.h), at the zone's hole point. ATT_SFX_Large"),
    ("RockHitHeavy", s_rock_hit_heavy, 2.0, False, 0.3,
     "'KA-RUNCH': boom and three crumples, then a cheery ship's-bell ding (E6) and a debris rattle",
     "`UAsteroidFieldComponent::HitHeavySound`, at the hole point. ATT_SFX_Large"),
    ("RockGlance", s_rock_glance, 0.7, False, 0.12,
     "Glancing blow: a grinding scrape sliding down (1,800 to 700 Hz) and gravel ticks, no boom",
     "`UAsteroidFieldComponent::GlancingSound`, at the hole point. ATT_SFX_Large"),
    ("RockShatter", s_rock_shatter, 0.6, False, 0.12,
     "A stony crack and a gravel burst (layered on RockHitLight when a small rock breaks)",
     "`UAsteroidFieldComponent::ShatterSound`, at the hole point. ATT_SFX_Large"),
    ("RockWhoosh", s_rock_whoosh, 0.9, False, 0.1,
     "Near miss: noise swelling 300 to 1,500 Hz with a doppler dip to 400 Hz, a 40 Hz rumble under it",
     "`UAsteroidFieldComponent::NearMissSound`, 6 m outside the hull on the rock's side (gain by size: 0.6 / 0.8 / 1.0). ATT_SFX_Large"),
    ("JunkSplat", s_junk_splat, 0.5, False, 0.08,
     "A soft wet splat (noise slap, 150 Hz thump) and two hollow plastic tray clicks",
     "`UAsteroidFieldComponent::JunkSplatSound`, at the windshield centre. ATT_SFX_Medium"),
    ("ScopePing", s_scope_ping, 0.35, False, 0.05,
     "Soft sonar pip: 1,100 Hz sine, 2 ms attack, 0.3 s decay",
     "`URadarScopeComponent::PingSound`, once a turn as the sweep passes ahead, at the scope. ATT_SFX_Small"),
    ("ScopeStatic", s_scope_static, 2.0, True, 0.0,
     "Crackling static: noise band-passed 1-5 kHz with about 15 random pops a second",
     "`URadarScopeComponent::StaticSound`, at the scope, volume = Static (0.25 dented, 1.0 broken): set the wave to Looping. ATT_SFX_Small"),
    ("RockCaution", s_rock_caution, 0.6, False, 0.15,
     "Soft two-note 'bing-bong' a fourth apart (A5, E5) on the vibraphone, quieter than PAChime",
     "`URadarScopeComponent::CautionSound`, when ROCK first lights (not again within 4 s), at the ThreatBar. ATT_SFX_Medium"),
    # --- F5 inside repairs (Docs/Art/InsideRepairs_Brief.md, section 12). The repair code plays these by name with
    # `PlayKitSound(TEXT("<Name>"), At)` (Damage/ShipDamageZoneActor.cpp: loads /Game/Audio/SFX/SFX_<Name>); rows
    # marked "slot to add" are not wired yet. ------------------------------------------------------------------------
    ("LeakHiss", s_leak_hiss, 2.0, True, 0.0,
     "Air rushing out: noise band-passed 2-6 kHz with a slow 0.5 Hz swell and a low rumble (F3 debt)",
     "Slot to add (gameplay-coder): a looping audio component at the zone's `Hole` while it leaks; set the wave to Looping. ATT_SFX_Medium"),
    ("FireCrackle", s_fire_crackle, 2.0, True, 0.0,
     "Campfire crackle with soft 'fwoo' gusts (F3 debt)",
     "Slot to add: looping at the zone's `Fire` socket while burning, volume with the fire's `User.Size` (0.6 / 0.8 / 1.0); set Looping. ATT_SFX_Medium"),
    ("BoxSparks", s_box_sparks, 1.5, True, 0.0,
     "Electric crackle and spits: gated bursts of a 120 Hz buzz with bright ticks (F3 debt)",
     "Slot to add: looping at the junction box's `Sparks` socket while it sparks; set Looping. ATT_SFX_Small"),
    ("LeakBurst", s_leak_burst, 1.0, False, 0.15,
     "The first second of a hole: a thump and a big 'FWOOOSH' falling in pitch into the hiss (Should)",
     "Slot to add: once at the zone's `Hole` when it breaks, then LeakHiss. ATT_SFX_Large"),
    ("PlugWhistle", s_plug_whistle, 1.5, True, 0.0,
     "A thin, slightly wavering 2.2 kHz whistle, a kettle almost boiling",
     "Slot to add: looping at the `Hole` while plugged, a plate is seated, or the tape is older than 50 s; set Looping. ATT_SFX_Small"),
    ("CorkWhistle", s_cork_whistle, 1.0, True, 0.0,
     "A squeaky, rubbery whistle with a comic 3 Hz wobble (Should)",
     "Slot to add: looping at the `Hole` while a crew member corks it; set Looping. ATT_SFX_Small"),
    ("CorkThwump", s_cork_thwump, 0.4, False, 0.06,
     "A suction-cup 'thwump' (Should)",
     "Slot to add: on the corked player when the hole grabs them. ATT_SFX_Medium"),
    ("CorkPop", s_cork_pop, 0.3, False, 0.05,
     "A champagne-cork 'pop' (Should)",
     "Slot to add: on the corked player when they come free. ATT_SFX_Medium"),
    ("PlateClunk", s_plate_clunk, 0.5, False, 0.08,
     "A metal plate slapped flat on a wall: thunk and a short ring",
     "Slot to add: at the plate when it seats on `PatchSeat`. ATT_SFX_Medium"),
    ("MagnetClack", s_magnet_clack, 0.25, False, 0.04,
     "Two fast clacks, the magnet pucks grabbing",
     "Slot to add: at the plate when it is let go and stays stuck. ATT_SFX_Small"),
    ("PlatePopClang", s_plate_pop_clang, 1.0, False, 0.15,
     "The plate pops off: a rising 'ploink', then two clanging bounces on the floor",
     "Slot to add (gameplay-coder / physics-netcode): at the plate when an unwelded plate pops. ATT_SFX_Medium"),
    ("WeldBuzz", s_weld_buzz, 1.0, True, 0.0,
     "Arc hum: a 120 Hz buzzy square under flickering fizz, steady",
     "Slot to add: looping at the welder's `Tip` while welding; set Looping. ATT_SFX_Medium"),
] + [
    ("WeldCrackle_{:02d}".format(k), s_weld_crackle, 0.3, False, 0.05,
     "Arc crackle pops, variant {} of 4".format(k),
     "Slot to add: at the welder's `Tip`, a random variant every 0.3-0.8 s over WeldBuzz; alone for the spark shower. ATT_SFX_Small")
    for k in range(1, 5)
] + [
    ("WeldDone", s_weld_done, 1.2, False, 0.15,
     "The big 'KA-CLANK' and a short cooling tick-tick-tick",
     "Slot to add: at the plate when the bead reaches 100 %. ATT_SFX_Large"),
    ("CableYank", s_cable_yank, 0.8, False, 0.1,
     "A cable twanging taut, a whip, then a distant clonk",
     "Slot to add: at the welder when the 9 m cable yanks it out of the hand. ATT_SFX_Medium"),
] + [
    ("TapeRip_{:02d}".format(k), s_tape_rip, 0.5, False, 0.06,
     "Duct tape pulled off the roll, 'zzzrip', variant {} of 3".format(k),
     "Slot to add: at the hole, a variant every 0.6 s while taping. ATT_SFX_Small")
    for k in range(1, 4)
] + [
    ("TapeFlutter", s_tape_flutter, 1.0, True, 0.0,
     "A loose flap fluttering 'brrrt' in the draft (Should)",
     "Slot to add: looping at the `_Taped` panel's `Flap` socket from 50 to 60 s; set Looping. ATT_SFX_Small"),
    ("TapePeel", s_tape_peel, 1.0, False, 0.12,
     "A rude raspberry 'pbbbt' and a rip, then a little 'fwip' as the strips go out",
     "`PlayKitSound(\"TapePeel\")` (Damage/ShipDamageZoneActor.cpp), at the hole when the tape fails. ATT_SFX_Medium"),
    ("WrenchRatchet", s_wrench_ratchet, 0.5, True, 0.0,
     "Ratchet clicks, 8 a second",
     "Slot to add: looping at the target while a fuse or rail job is wrenched; set Looping. ATT_SFX_Small"),
    ("FuseClick", s_fuse_click, 0.3, False, 0.05,
     "A fuse snapping home: click-thunk and the hum starting",
     "`PlayKitSound(\"FuseClick\")` (Damage/ShipZoneActors.cpp), at the junction box. ATT_SFX_Small"),
    ("BoxDoorSlam", s_box_door_slam, 0.4, False, 0.06,
     "A small steel door slammed, a rattle",
     "`PlayKitSound(\"BoxDoorSlam\")` (Damage/ShipZoneActors.cpp), at the junction box. ATT_SFX_Medium"),
    ("SmackThud", s_smack_thud, 0.3, False, 0.05,
     "A palm on a metal box: hollow 'BONK'",
     "`PlayKitSound(\"SmackThud\")` (Damage/ShipZoneActors.cpp), at the box's sparks point, every smack. ATT_SFX_Medium"),
    ("Zap", s_zap, 0.9, False, 0.12,
     "'BZZT-POW' and a cartoon spring 'boing' as you fly back",
     "`PlayKitSound(\"Zap\")` (Damage/ShipZoneActors.cpp), at the box's sparks point. ATT_SFX_Large"),
    ("BoltClunk", s_bolt_clunk, 0.3, False, 0.05,
     "A bolt run home, one heavy clunk",
     "`PlayKitSound(\"BoltClunk\")` (Damage/ShipZoneActors.cpp), at the rail, three in 3 s. ATT_SFX_Small"),
    ("StrapTwang", s_strap_twang, 0.6, False, 0.08,
     "A strap snapping loose with a twang and a crate hop thump",
     "`PlayKitSound(\"StrapTwang\")` (Damage/ShipZoneActors.cpp), at the tie-down when a rail pops. ATT_SFX_Medium"),
    ("ExtinguisherSpray", s_extinguisher_spray, 1.0, True, 0.0,
     "Pressurised foam 'FSSHHH' with a wet sputter",
     "Slot to add: looping at the extinguisher's `Nozzle` while spraying; set Looping. ATT_SFX_Medium"),
    ("ExtinguisherEmpty", s_extinguisher_empty, 0.6, False, 0.1,
     "A weak 'pfft' and a sad wheeze",
     "Slot to add: at the `Nozzle` when an empty extinguisher is triggered. ATT_SFX_Small"),
    ("FireWhoomph", s_fire_whoomph, 0.8, False, 0.12,
     "A fire growing a size: a soft 'WHOOMPH'",
     "Slot to add: at the zone's `Fire` socket at each size step. ATT_SFX_Medium"),
    ("SteamHiss", s_steam_hiss, 1.2, False, 0.2,
     "A fire going out: a sizzle into a long 'tssss'",
     "Slot to add: at the zone's `Fire` socket when it is put out. ATT_SFX_Medium"),
    ("FoamSplat", s_foam_splat, 0.3, False, 0.05,
     "Foam hitting someone: a wet 'splut' and bubble blips (Should)",
     "Slot to add: on the person hit (with T_UI_FoamSplat on their screen). ATT_SFX_Small"),
    ("LostOverboard", s_lost_overboard, 0.8, False, 0.1,
     "A rising slide-whistle 'fwooop' and a tiny distant 'plink' (Should)",
     "Slot to add: at the hole when a body or prop goes out. ATT_SFX_Medium"),
    ("DoorWheel", s_door_wheel, 2.0, False, 0.1,
     "The inner door's wheel: three ratchety turns, a squeal, a clack at the end",
     "Slot to add: at the door's `Wheel_Hold` / `Wheel_Room` during the 2 s seal or unseal. ATT_SFX_Medium"),
    ("DoorSeal", s_door_seal, 0.5, False, 0.08,
     "The door sealing: a heavy clunk and a rubber 'squeak-thup'",
     'Slot to add: at the door when sealed. ATT_SFX_Medium'),
    ("DoorSwing", s_door_swing, 0.8, False, 0.1,
     'A heavy door swinging on its hinges: a low creak and a soft stop',
     "Slot to add: at the door's `Hinge` when the leaf opens or shuts. ATT_SFX_Medium"),
    ("AirlockBuzz", s_airlock_buzz, 0.6, False, 0.05,
     "A refused CYCLE: a low two-pulse 'bzz-bzz', grumpier than the launch key",
     'Slot to add: at the pressed CYCLE panel on every refusal. ATT_SFX_Small'),
    ("CycleOut", s_cycle_out, 5.0, False, 0.3,
     "Depressurising: pump chugs under a hiss that rises then thins to silence, a last frost 'tink'",
     "Slot to add: at the room's `Interior` socket for the 5 s cycle out. ATT_SFX_Large (the hold hears it)"),
    ("CycleIn", s_cycle_in, 5.0, False, 0.3,
     "Repressurising: air rushing in, rising in pitch, a cheery 'ding' (E6)",
     'Slot to add: at `Interior` for the 5 s cycle in. ATT_SFX_Large'),
    ("HatchOpen", s_hatch_open, 1.5, False, 0.15,
     "Eight locking dogs clacking in a row, a seal 'thwuck', a long hinge groan",
     "Slot to add: at the hatch frame's `Hinge` when it opens. ATT_SFX_Large"),
    ("HatchClose", s_hatch_close, 1.5, False, 0.15,
     'The hatch swinging shut: a groan, a deep BOOM, the dogs clacking home',
     'Slot to add: at `Hinge` when it shuts. ATT_SFX_Large'),
    ("SuitUp", s_suit_up, 5.0, False, 0.2,
     "A 5 s wiggle into the suit: rustles, a zip, two buckle clicks, the helmet clunk, a seal 'pssht' at 4.6 s",
     'Slot to add: at the locker while suiting up. ATT_SFX_Medium'),
    ("SuitOff", s_suit_off, 3.0, False, 0.2,
     'The reverse in 3 s: a seal pop, the helmet lifting, a zip, rustles',
     'Slot to add: at the locker while taking the suit off. ATT_SFX_Medium'),
    ("ClipOn", s_clip_on, 0.3, False, 0.05,
     "A carabiner 'click-clack' and a little spring ring",
     "Slot to add: at the D-ring's `Ring` socket when someone clips on. ATT_SFX_Small"),
    ("ReelRatchet", s_reel_ratchet, 0.5, True, 0.0,
     'The reel cranked: chunky ratchet clicks, 6 a second, lower than the wrench',
     "Slot to add: looping at the reel's `Crank` while cranked and during the auto reel-in; set Looping. ATT_SFX_Small"),
    ("ReelPayout", s_reel_payout, 0.5, True, 0.0,
     'A free-spooling reel: fast light ticking (Should)',
     'Slot to add: looping at the reel while line pays out, volume with speed; set Looping. ATT_SFX_Small'),
    ("ReelLever", s_reel_lever, 0.35, False, 0.05,
     'The LOCK lever thrown: a detent scrape and a heavy clack',
     "Slot to add: at the reel's `Lever` socket. ATT_SFX_Small"),
    ("SelfReel", s_self_reel, 1.0, True, 0.0,
     'A small winch motor whirring inside the backpack',
     'Slot to add: looping at the backpack while the wearer self-reels; set Looping. ATT_SFX_Small (contact)'),
    ("RailGrab", s_rail_grab, 0.3, False, 0.05,
     "A glove landing on a rail: a padded 'thunk' with a faint ring",
     'Slot to add: on the grabbing character when they catch a rail. ATT_SFX_Small (contact)'),
    ("RailHands", s_rail_hands, 0.6, True, 0.0,
     'Hand over hand along a rail: soft pats and a rubbery squeak (Should)',
     'Slot to add: looping on the character while moving on a rail; set Looping. ATT_SFX_Small (contact)'),
    ("PuffJet_01", s_puff_jet, 0.3, False, 0.05,
     "A suit puff: a short 'pfft' of gas, variant 1 of 3",
     "Slot to add: at the backpack's `Puff` socket on every puff and push-off (random variant). ATT_SFX_Small"),
    ("PuffJet_02", s_puff_jet, 0.3, False, 0.05,
     'A suit puff, variant 2 of 3',
     'as above'),
    ("PuffJet_03", s_puff_jet, 0.3, False, 0.05,
     'A suit puff, variant 3 of 3',
     'as above'),
    ("PushOff", s_push_off, 0.4, False, 0.05,
     "A springy 'thwup' as you shove off a rail",
     'Slot to add: on the character at push-off, with a puff variant. ATT_SFX_Small (contact)'),
    ("GripBreak", s_grip_break, 0.9, False, 0.1,
     'Shaken off the rail: a rubbery BWANG, a rattle of suit gear, a comic slide whistle down',
     'Slot to add: on the character at a grip break. ATT_SFX_Medium'),
    ("TetherTwang", s_tether_twang, 0.7, False, 0.1,
     "The end of the line: a big elastic 'twoing' with a yo-yo wobble",
     'Slot to add: on the character when the tether stops them. ATT_SFX_Medium'),
    ("HullBump", s_hull_bump, 0.4, False, 0.08,
     "A soft rubbery 'bonk' of a suit against the hull",
     'Slot to add: on the character when they bump the hull. ATT_SFX_Small (contact)'),
    ("SuitBreath", s_suit_breath, 4.0, True, 0.0,
     'Calm breathing in a helmet: a slow in and out with a little valve tick, filtered, no voice',
     'Slot to add: 2D on the wearer only while outside; set Looping. No attenuation'),
    ("RadioCrackle_01", s_radio_crackle, 0.3, False, 0.05,
     "A radio squelch 'kssht', variant 1 of 3 (Could)",
     'Slot to add: on voice chat start and end while suited. 2D'),
    ("RadioCrackle_02", s_radio_crackle, 0.3, False, 0.05,
     'A radio squelch, variant 2 of 3 (Could)',
     'as above'),
    ("RadioCrackle_03", s_radio_crackle, 0.3, False, 0.05,
     'A radio squelch, variant 3 of 3 (Could)',
     'as above'),
    ("CrewOutBlip", s_crew_out_blip, 0.5, False, 0.1,
     'One soft vibraphone note (C6) as CREW OUT lights (Should)',
     "Slot to add: at the console's `CrewBar` socket when the lamp turns on. ATT_SFX_Small"),
    ("AdriftBuzzer", s_adrift_buzzer, 1.0, True, 0.0,
     'A rasping, cheery two-tone buzzer, 1 s cycle, in step with the ADRIFT lamp',
     "`SFX_AdriftBuzzer` (EVA C++, Source/ToTheMoon/EVA): looping at the console's `CrewBar` while anyone is adrift; set Looping. ATT_SFX_Medium"),
    # F6b: outside jobs (PodClunk and DishClunk wait for the ship redesign: the pods and the dish change)
    ("MalletClang_01", s_mallet_clang, 0.6, False, 0.1,
     "The mallet on the hull: a wooden knock into a big ringing 'CLANG', variant 1 of 3",
     "Slot to add: at the mallet's `Face` on each hit (random variant). ATT_SFX_Medium (contact for the swinger)"),
    ("MalletClang_02", s_mallet_clang, 0.6, False, 0.1,
     'The mallet, variant 2 of 3', 'as above'),
    ("MalletClang_03", s_mallet_clang, 0.6, False, 0.1,
     'The mallet, variant 3 of 3', 'as above'),
    ("PlateSnap", s_plate_snap, 0.4, False, 0.08,
     "The hull plate snapping flush: a deep magnetic 'THUNK'",
     'Slot to add: at `PlateSeat_Out` when the plate snaps. ATT_SFX_Medium'),
    ("MagClamps", s_mag_clamps, 0.6, False, 0.08,
     "Four magnet clamps biting one after another, 'clack-clack-clack-clack'",
     'Slot to add: at the plate when solo mode holds it (2 s). ATT_SFX_Small'),
    ("PlateBlownOff", s_plate_blown_off, 0.8, False, 0.12,
     "A hiss burst and a 'ploink' as the draft throws the plate off a holed zone",
     'Slot to add: at the plate when it fails to seat. ATT_SFX_Medium'),
    ("RivetGun", s_rivet_gun, 1.5, False, 0.1,
     "A rivet: a battery motor whine 'nnnng', a rattling 'brrrt', a final 'POP' at 1.22 s",
     "Slot to add: at the gun's `Muzzle` for each 1.5 s rivet. ATT_SFX_Medium (contact for the holder)"),
    ("RivetDone", s_rivet_done, 0.8, False, 0.15,
     "The last rivet: a satisfying clank and a cheery 'ding'",
     'Slot to add: at the plate at Fixed. ATT_SFX_Medium'),
    ("Scrape", s_scrape, 0.6, False, 0.08,
     "A rubber blade dragged over glass: a squeaky 'squeeeak'",
     "Slot to add: at the junk piece's `ScrapePoint` on each stroke. ATT_SFX_Small (contact)"),
    ("JunkPeel", s_junk_peel, 0.6, False, 0.1,
     "A sticky 'thwip' and a fading tumble 'whup-whup-whup'",
     'Slot to add: at `ScrapePoint` on the third stroke. ATT_SFX_Small'),
    ("PryCreak", s_pry_creak, 1.0, True, 0.0,
     'Metal groaning while bent back: a slow creak with pitch bends (two per loop)',
     'Slot to add: looping at the pried part while pried; set Looping. ATT_SFX_Medium'),
    ("LanyardBonk_01", s_lanyard_bonk, 0.3, False, 0.06,
     "A dangling tool bonking the hull: a hollow 'tonk', variant 1 of 2",
     'Slot to add: at the tool when its dangle hits the hull (at most every 0.4 s). ATT_SFX_Small'),
    ("LanyardBonk_02", s_lanyard_bonk, 0.3, False, 0.06,
     'A dangling tool, variant 2 of 2', 'as above'),
    # Ship layout (Docs/Art/ShipLayout_Brief.md, L3): the cockpit door
    ("CockpitDoorSlide", s_cockpit_door_slide, 0.6, False, 0.06,
     "The cockpit door sliding open or shut in 0.6 s: a latch 'pssh', a roller rumble, a soft rubber stop",
     "Slot to add: at the door leaf (SM_CockpitDoor_Leaf) each time it slides. ATT_SFX_Medium"),
    ("CockpitDoorKnock", s_cockpit_door_knock, 0.6, False, 0.08,
     "Three hollow knuckle raps on the cockpit door, 'tok-tok-tok'",
     "Slot to add: at the leaf's `Knock` socket when a passenger knocks on the shut door. ATT_SFX_Small"),
    # F6d (Docs/Art/EVA_Brief.md section 23): the pilot's hull-camera monitor
    ("HullCamChannel", s_hullcam_channel, 0.12, False, 0.02,
     "The hull-camera selector turning one detent: a short rotary 'clunk'",
     "Slot to add: at the console's HullCamSelector socket each time the channel changes (AUTO, 1-4). ATT_SFX_Small"),
    ("HullCamOn", s_hullcam_on, 0.4, False, 0.06,
     "The Hull-O-Vision monitor warming up: a relay tick and a rising tube hum",
     "Slot to add: at SM_FlightDeck_HullCamMonitor's Screen socket when it powers on (PowerOn 0 -> 1). ATT_SFX_Small"),
    # F6c: the adrift rescue
    ("TugHonk", s_tug_honk, 1.2, False, 0.06,
     "The Gopher Recovery Tug's horn: a cheery, wheezy, slightly off-key tugboat double honk 'HONK-HONNNK'",
     "`UOutsideStateComponent::TugHonkSound` (EVA C++, loads `/Game/Audio/SFX/SFX_TugHonk`, falls back to SFX_DeliveryBuzzer); PlaySound2D on every client, no attenuation"),
    # F7: docking (DockingStation.cpp loads these soft paths when they exist)
    ("DockBeep", s_dock_beep, 0.16, False, 0.02,
     "The BEEP-O-MATIC parking beeper: one bright round 'bip' (also the lever's step and the ON CENTRE tick)",
     "`ADockingStation::BeepSound` (/Game/Audio/SFX/SFX_DockBeep): at the station's `Beeper` socket, repeated faster as the range closes. ATT_SFX_Medium"),
    ("DockChime", s_dock_chime, 1.0, False, 0.15,
     "A clean latch: the airline's rising vibraphone 'ding-ding-DING'",
     "`ADockingStation::HandOffChime` (/Game/Audio/SFX/SFX_DockChime): at the station's `Screen` socket. ATT_SFX_Medium"),
    ("DockWaveOff", s_dock_wave_off, 1.1, False, 0.06,
     "The depot's wave-off klaxon: two falling reedy horn blasts, 'BWAAH-bwaah'",
     "`ADockingStation::WaveOffBuzzer` (/Game/Audio/SFX/SFX_DockWaveOff): at the station's `Beeper` socket. ATT_SFX_Medium"),
    ("DockBonk", s_dock_bonk, 0.6, False, 0.12,
     "A bump on the collar: a hollow cartoon 'BONK', a rubber squeak and a little crunch",
     "`ADockingStation::BumpSound` (/Game/Audio/SFX/SFX_DockBonk): PlaySound2D on every machine for a bump or hard dock, no attenuation"),
    # F7a: damage changes flying (Docs/ShipFlightDamage_Plan.md F7a.3, F7a.4)
    ("EngineCough", s_engine_cough, 0.9, False, 0.1,
     "The sick engine cuts out: a stumbling 'putt-putt-pff', a wheezy 'ka-HUFF', then a cartoon backfire BANG and rattles",
     "F7a sputter start (/Game/Audio/SFX/SFX_EngineCough): PlaySound2D on every machine when a sputter begins (the whole ship coughs), no attenuation"),
    ("EngineCatch", s_engine_catch, 0.9, False, 0.12,
     "The engine catches again: a soft 'pff' and a putter that speeds up and settles",
     "F7a sputter end (/Game/Audio/SFX/SFX_EngineCatch): PlaySound2D on every machine when the sputter ends, no attenuation"),
    ("ThrusterRelight", s_thruster_relight, 1.1, False, 0.15,
     "A mended pod lights again: a deep ignition 'THOOMP' with a crack and a rising whoosh that settles and fades",
     "F7a pod fixed (/Game/Audio/SFX/SFX_ThrusterRelight): at the mended pod's Exhaust socket (a bang from that side). ATT_SFX_Large"),
    # Stage 13: shore leave (Docs/Art/Brief_Stage13_Lounge.md, "Sounds"); the code loads the first four by name
    ("ShoreHorn", s_shore_horn, 2.6, False, 0.3,
     "The recall horn: a cheerful two-note brass air horn 'bah-BAAH' (low then a fourth up), three blasts, a short room tail",
     "`UShoreLeaveComponent::HornSound` (/Game/Audio/SFX/SFX_ShoreHorn, falls back to SFX_TugHonk): from the post's `HornSpeaker` and both `SM_Lounge_HornSpeaker`s at once. ATT_SFX_Large"),
    ("HornButton", s_horn_button, 0.4, False, 0.08,
     "The post's red mushroom: a heavy plastic THUNK, a spring 'boing' and the cap clacking back up",
     "`AShoreLeavePost::ButtonSound` (/Game/Audio/SFX/SFX_HornButton, falls back to SFX_ButtonPress): at the post's `HornCap`. ATT_SFX_Small"),
    ("FlipClack", s_flip_clack, 0.05, False, 0.01,
     "One split-flap card falling: a short dry clack (40 ms); the code varies the pitch per card",
     "`AShoreLeavePost::FlipClackSound` (/Game/Audio/SFX/SFX_FlipClack): per changed card on the post and the repeater. ATT_SFX_Small"),
    ("PaxSnore", s_pax_snore, 3.2, True, 0.0,
     "An alien snore (loop): a fluttering nasal inhale snort, a pause, a whistling nose exhale and a little 'puh'",
     "`APassengerCharacter::SnoreSound` (/Game/Audio/SFX/SFX_PaxSnore): looped at an Asleep passenger's head, pitch varied per passenger. ATT_SFX_Small"),
    ("LoungeMuzak", s_lounge_muzak, 20.0, True, 0.0,
     "The Starview Lounge muzak (loop): a soft synth-organ bossa in F, 96 bpm, 8 bars, vibes tune, rim and shaker",
     "Lounge ambience: an AmbientSound on the middle sputnik lamp (SM_Lounge_SputnikLamp, world (-900, 260, 320)), quiet (volume 0.25). ATT_SFX_Large"),
    ("VendingHum", s_vending_hum, 30.0, True, 0.0,
     "A vending machine idling (loop): a 60 Hz hum and a faint fan; the compressor clicks on for 14 s once a loop",
     "Lounge ambience: an AmbientSound on each vending machine (start each at a different time), volume 0.3. ATT_SFX_Small"),
    ("VendingUse", s_vending_use, 1.4, False, 0.12,
     "Buying a snack: coin clink, a chunky button, a motor whirr and the can thunking into the tray",
     "A passenger using a vending point (the machine's `Button`, then `Tray`). ATT_SFX_Small"),
    ("TelescopeCoin", s_telescope_coin, 0.7, False, 0.1,
     "The coin telescope starts: a coin clink, the chute rattle and the shutter lever's clunk",
     "A passenger starting a telescope point (the telescope's `Eyepiece`). ATT_SFX_Small"),
    ("TelescopeTick", s_telescope_tick, 2.0, True, 0.0,
     "The telescope's clockwork timer (loop): a soft tick-tock, four a second",
     "Looped at the telescope's `Eyepiece` while a passenger looks. ATT_SFX_Small"),
    ("PhotoBooth", s_photo_booth, 2.6, False, 0.12,
     "One sitting: the flash POP, the capacitor whine, then the motor whirr and the print strip sliding out",
     "A passenger in the booth (the booth's `Flash`; show SM_Lounge_PhotoBooth_Flash_On for 0.1 s on the pop). ATT_SFX_Medium"),
    ("CorridorTube", s_corridor_tube, 2.0, True, 0.0,
     "The STAFF ONLY corridor's tired fluorescent tube (loop): a 120 Hz ballast buzz with a faint flutter",
     "At the corridor's `Lamp_1` while the tube is lit; silent while it is out. ATT_SFX_Small"),
    ("CorridorCrackle", s_corridor_crackle, 0.45, False, 0.05,
     "The tube dropping out: a crackly 'zzt-zt' and the starter's tiny 'tink'",
     "At `Lamp_1` on each flicker dropout. ATT_SFX_Small"),
    # Stage 11: the rear door blowout and the rescue (Docs/Art/Brief_Stage11_Blowout.md section 8); the tug's scoop
    # (EVA_Brief section 21, built with stage 11)
    ("SealHiss", s_seal_hiss, 3.0, False, 0.004,
     "The rear door seal giving way: a thin hiss rising (2 to 6 kHz), rubbery squeaks at 1.2 s and 2.4 s, cut dead at 3.0 s",
     "Slot to add: at the rear door at the warning's start (volume 0.7). ATT_SFX_Large"),
    ("BlowoutPop", s_blowout_pop, 1.0, False, 0.15,
     "The burst: a huge cartoon cork THWOOMP (a 60 Hz thump, a bright pop on top) and the door's clang with a short metal rattle",
     "Slot to add: at the rear door at the burst (volume 1.0). The pre-flight pop keeps SFX_HoldDoorBang. ATT_SFX_Large"),
    ("BlowoutRush", s_blowout_rush, 3.0, False, 0.02,
     "The air leaving: a roaring vacuum-cleaner rush, pitch rising as it thins, a comic draining 'shloooop' at 2.7 s, then silence",
     "Slot to add: 2D ship-wide at the burst (volume 0.6); the cabin hears it low-passed (800 Hz) at 0.3 if the inner door was sealed"),
    ("RingCatch", s_ring_catch, 0.5, False, 0.08,
     "The LIFE RING catch: a rubbery WHUMP (a soft 110 Hz thud) with a squeaky rubber 'boing' tail",
     "Slot to add: at the ring when a floater grabs it (volume 0.7). ATT_SFX_Medium"),
    ("FloatSqueal", s_float_squeal, 0.7, False, 0.08,
     "A balloon neck squealing 'pfweee': short and a little sad",
     "Slot to add: at the float ring's `Valve` at each stage swap, 3 per float (volume 0.4). ATT_SFX_Medium"),
    ("BubblePop", s_bubble_pop, 0.3, False, 0.05,
     "A bubblegum 'plip' as the bubble and float ring appear (play it at 0.8 pitch when they go)",
     "Slot to add: at the person when the bubble and ring appear or go. ATT_SFX_Medium"),
    ("TugScoop", s_tug_scoop, 2.0, False, 0.15,
     "The Recovery Tug's net: a swish, a 'boing' and a little motor puttering away",
     "Slot to add: at the tug's `Net` socket at the swing (F6c and stage 11). ATT_SFX_Large"),
    # Stage 8: the ticket check and one stowaway (Docs/Art/Brief_Stage8_Stowaway.md section 8)
    ("TicketPunch", s_ticket_punch, 0.25, False, 0.04,
     "The conductor's punch: a crisp chrome 'chk-tik' (a sharp 2 kHz click), a tiny paper snip, a spring 'tink' tail",
     "At the punch's `Die` socket at the punch (volume 0.6; the puncher hears it local, the others at ATT_SFX_Small)"),
    ("WCDoorRattle", s_wc_door_rattle, 1.0, False, 0.05,
     "Two thin plastic bifold leaves rattled hard in their track (about 11 Hz), a hinge squeak at 0.4 s, a last thump",
     "At the cubicle's `UsePoint` on Use while the stowaway hides there (volume 0.7). ATT_SFX_Medium"),
    ("WCDoorBurst", s_wc_door_burst, 1.2, False, 0.1,
     "The bifold banging open (a hollow plastic clatter), then a comic toilet-flush gurgle tail",
     "At `UsePoint` when the stowaway bursts out (volume 0.8). ATT_SFX_Medium"),
    ("CaseStandUp", s_case_stand_up, 1.0, False, 0.08,
     "Two latch clacks, a scuffle of shoes on the rack floor, the empty case clattering onto its back (a hollow thunk at 0.6 s)",
     "At the suitcase with legs on the reveal (volume 0.7). ATT_SFX_Medium"),
    ("StowawayPant", s_stowaway_pant, 2.0, True, 0.0,
     "Breathy cartoon panting, 2.5 breaths a second: in/out pairs of filtered noise, the out breath lower. No voice",
     "On the stowaway while Tired (volume 0.5). ATT_SFX_Small"),
    ("StowawayScamper", s_stowaway_scamper, 1.0, True, 0.0,
     "Quick tiptoe pitter-patter on a metal floor, cartoon fast (10 steps a second)",
     "On the stowaway while Bolting (volume 0.4; Should). ATT_SFX_Medium"),
    # Stage 9: the ticket offer and Express Disembarkation (Docs/Art/Brief_Stage9_Lever.md section 7)
    ("ExpressAlarm", s_express_alarm, 2.0, False, 0.03,
     "The cheery two-tone: the PA chime's E5 / C5 alternating every 0.125 s for 1.75 s, then a rising C5 to G5 'ta-daa' (the fire lands on the beat)",
     "At the lever panel's `UsePoint` at the hold's start, stopped on release (volume 0.6). ATT_SFX_Medium"),
    ("InterlockAlarm", s_interlock_alarm, 2.0, False, 0.03,
     "The urgent INTERLOCK OPEN two-tone: buzzy squares F#5 / C5 six times a second, a relay chatter every 0.5 s, each second's first tone +3 dB",
     "At `UsePoint`, replaces ExpressAlarm while the inner door is open; stopped on release (volume 0.8). ATT_SFX_Large"),
    ("GuardFlip", s_guard_flip, 0.3, False, 0.03,
     "A sprung metal cover snapping up: a tiny hinge squeak, then a bright clack (0.85 pitch for the guard dropping)",
     "At the panel's `GuardHinge` (volume 0.6). ATT_SFX_Small"),
    ("ExpressFwoomp", s_express_fwoomp, 0.8, False, 0.1,
     "The fwoomp: a breathy rising 'fw-' into a deep, round, rubbery 'OOMP' and a soft 'mp'. No clang, no rattle",
     "At the rear door at every lever cycle's burst (volume 0.9), ATT_SFX_Large; inner door sealed: also 2D in the cabin, low-passed 800 Hz at 0.5"),
    ("ExpressJingle", s_express_jingle, 2.4, False, 0.15,
     "The Express Disembarkation jingle: vibraphone G4 C5 E5 G5 up, a held C6 with tremolo, the button G5 then C6 + E6, over a plucked bass",
     "2D (the PA) 0.6 s after the fwoomp; carries Gibby's line (volume 0.7)"),
    ("WalkUpFare", s_walk_up_fare, 0.9, False, 0.1,
     "A 60s cash register 'ka-CHING': a key clunk, a drawer rumble, a bright bell",
     "At the stowaway at the buy (volume 0.7). ATT_SFX_Medium"),
    ("PocketPat", s_pocket_pat, 2.6, False, 0.1,
     "Four soft cloth pats at 0.4, 1.0, 1.6 and 2.2 s, a faint coin 'tink' on the third",
     "At the stowaway at the start of Thinking (volume 0.4; Should). ATT_SFX_Small"),
    ("OversizeTubaParp", s_oversize_tuba_parp, 0.7, False, 0.05,
     "Placeholder: a sad, deflating tuba 'parp' (breathy attack, sagging sawtooth, a flutter out)",
     "`UCargoCrateType::DamageSound` on the tuba case's crate type (14d; volume 0.8). ATT_SFX_Medium"),
    ("OversizeClockBong", s_oversize_clock_bong, 2.0, False, 0.2,
     "Placeholder: one deep grandfather-clock BONG after a wooden knock, a tiny spring 'boing' at 0.25 s",
     "`UCargoCrateType::DamageSound` on the clock's crate type (14d; volume 0.8). ATT_SFX_Medium"),
    ("OversizeCanoeThunk", s_oversize_canoe_thunk, 0.6, False, 0.08,
     "Placeholder: a hollow aluminium canoe 'thunk' with a short ring",
     "`UCargoCrateType::DamageSound` on the canoe's crate type (14d; volume 0.8). ATT_SFX_Medium"),
    # F6e-3 the Gibby Jets (Docs/Art/Brief_F6e_GibbyJets.md section 5)
    ("JetFwipLoop", s_jet_fwip_loop, 0.5, True, 0.0,
     "Gibby Jets firing: a soft breathy hiss (band-pass 2.5 kHz, 8 Hz flutter, low-passed 6 kHz)",
     "F6e-3: one looping component per suit while any nozzle fires; +3 dB and pitch +5 % per extra firing direction. Wearer: 2D at -6 dB low-passed 3 kHz; others: 3D ATT_SFX_Small"),
    ("JetFwipStart_01", _jet_fwip(1), 0.12, False, 0.02,
     "A short jet 'fwip' (band-pass sweeping 1.2 to 3.5 kHz), take 1",
     "F6e-3: on each firing bit's rising edge (a direction starts), a random take. ATT_SFX_Small"),
    ("JetFwipStart_02", _jet_fwip(2), 0.12, False, 0.02,
     "Jet 'fwip', take 2", "F6e-3: as JetFwipStart_01"),
    ("JetFwipStart_03", _jet_fwip(3), 0.12, False, 0.02,
     "Jet 'fwip', take 3", "F6e-3: as JetFwipStart_01"),
    ("JetSputter", s_jet_sputter, 0.15, False, 0.03,
     "A jet 'pft' (band-pass falling 2 kHz to 700 Hz, a tiny thump)",
     "F6e-3: each sputter on-pulse. ATT_SFX_Small"),
    ("JetCutOut", s_jet_cut_out, 1.2, False, 0.1,
     "The jets cutting out: a two-part cough, then a sad whistle falling 1,200 to 380 Hz with vibrato",
     "F6e-3: once when the jets cut out on unclip. ATT_SFX_Small"),
    ("JetEmptyClick", s_jet_empty_click, 0.3, False, 0.04,
     "Empty tank: two dry valve clicks and a faint hiss",
     "F6e-3: jets pressed on an empty tank, owner only (PlaySound2D)"),
    ("JetHoldOn", _jet_hold(True), 0.45, False, 0.1,
     "Station hold on: 'ding-ding' up a major third (E6, G#6)",
     "F6e-3: hold bit rising edge. Wearer 2D, others quiet 3D ATT_SFX_Small"),
    ("JetHoldOff", _jet_hold(False), 0.45, False, 0.1,
     "Station hold off: 'ding-ding' down a major third (G#6, E6)",
     "F6e-3: hold bit falling edge. Wearer 2D, others quiet 3D ATT_SFX_Small"),
    ("JetLowBeep", s_jet_low_beep, 0.15, False, 0.02,
     "Low tank: one soft round 880 Hz beep",
     "F6e-3: every 2 s while the jet tank is Low (the code times it). Wearer 2D, others quiet 3D ATT_SFX_Small"),
    ("ValveHissLoop", s_valve_hiss_loop, 1.0, True, 0.0,
     "The JET TOP-UP valve filling: a bright steady hiss (high-passed 2 kHz) with a gentle swell",
     "F6e-3: AEvaJetTopUpValve, looping while the valve is held. ATT_SFX_Small"),
    ("ValveDialTick", s_valve_dial_tick, 0.05, False, 0.01,
     "The valve's dial tick", "F6e-3: AEvaJetTopUpValve, every 10 % filled. ATT_SFX_Small"),
    # Stage 17 V5 vitals and death (Docs/Art/Brief_Stage17V5_Vitals.md section 6)
    ("BreathLoop", s_breath_loop, 3.6, True, 0.0,
     "Helmet breath: in (band-pass noise 900 Hz, 1.2 s), out (600 Hz, 1.8 s), a 0.6 s gap",
     "V5: owner 2D (-6 dB, 3 kHz low-pass suited) when on the suit tank in bad air or Air under 30; under 30 pitch and rate x1.4"),
    ("ColdChatter", s_cold_chatter, 1.4, True, 0.0,
     "Teeth chatter: 2.5 kHz clicks at 14 Hz in 0.4 s bursts, 0.3 s apart",
     "V5: owner 2D while Warmth is under 30; volume rises with t = (30 - Warmth) / 30"),
    ("HeartbeatLubDub", s_heartbeat_lub_dub, 0.4, False, 0.05,
     "One heartbeat: a 55 Hz 'lub', a softer 48 Hz 'dub' 140 ms later, low-passed 400 Hz",
     "V5: the code times it. Owner 2D (80-110 bpm low, 70 to 40 bpm blacked out); others 3D on ATT_SFX_Heartbeat (silent at 300 cm), 90 bpm Low, 50 bpm Blacked out"),
    ("BlackoutDown", s_blackout_down, 0.6, False, 0.08,
     "A TV switching off: a whine falling 6 kHz to 200 Hz, a soft 'bwomp' and a click",
     "V5: BlackoutBegin, owner 2D"),
    ("WakeUp", s_wake_up, 0.8, False, 0.08,
     "A TV switching on (a whine rising 200 Hz to 4 kHz), then a cartoon gasp",
     "V5: WakeBegin. Owner 2D; others 3D ATT_SFX_Small"),
    ("CanisterHissLoop", s_canister_hiss_loop, 1.0, True, 0.0,
     "A soda-siphon hiss: high-passed noise with a fizz of clicks at about 40 per s",
     "V5: looping while the 2 s canister hold runs. ATT_SFX_Small"),
    ("CanisterPop", s_canister_pop, 0.4, False, 0.05,
     "A siphon 'pssht' and a cork 'pok'",
     "V5: CanisterUseEnd (used), then SFX_WakeUp for the woken. ATT_SFX_Small"),
    ("DeathSting", s_death_sting, 2.2, False, 0.3,
     "A muted trombone: G4, F#4, F4, then a long wobbling E4",
     "V5: Died. Owner 2D; others within 10 m 3D ATT_SFX_Medium. The PA chime and subtitle follow when it ends"),
    ("HaloChime", s_halo_chime, 0.6, False, 0.1,
     "A tiny harp glissando up an octave (8 plucks, 40 ms apart)",
     "V5: the halo appears. ATT_SFX_Small"),
    ("HeckleBoop", s_heckle_boop, 0.25, False, 0.05,
     "A soft 'boop': a sine gliding 660 to 520 Hz with a quiet 2nd harmonic",
     "V5: a heckle ping, 3D at the marker. ATT_SFX_Small"),
    ("CrewLostSting", s_crew_lost_sting, 2.8, False, 0.4,
     "An airline jingle on vibraphone (C5, E5, G5, C6) whose last note sags flat, over a soft organ chord",
     "V5: CrewLostBegin (the CREW LOST card), 2D on every machine"),
    ("TubeThunk", s_tube_thunk, 0.7, False, 0.12,
     "A pneumatic whoosh (noise through a band-pass sweeping 400 Hz to 3 kHz), then a hollow 110 Hz thunk with a 900 Hz ring",
     "R2: Wish Book ORDER sent, countersign done, a return (the capsule reaching the canopy). 3D ATT_SFX_Small at the lectern"),
    ("TillKaChing", s_till_ka_ching, 1.4, False, 0.3,
     "A cash register: two key clacks, a bell ping at E6 with a long tail, the drawer slide-clunk",
     "R2: a purchase paid. 2D for everyone (a UI sound, -3 dB)"),
    ("RejectedHonk", s_rejected_honk, 0.6, False, 0.06,
     "A bulb-horn honk, two notes falling A3 to F3, nasal (square through a 1.5 kHz band-pass)",
     "R2: an order refused (CREDIT HOLD, not enough money) and the CREDIT HOLD stamp slam, 2D for the requester; an order lapsed at -6 dB"),
    ("FitOutClatter", s_fit_out_clatter, 0.9, False, 0.1,
     "A toolbox clatter: six metal clinks, a wrench drop (thump and 2.2 kHz ring), a puff pop",
     "R2: a decor item appears (live OwnedIds change only). 3D ATT_SFX_Small at the decor"),
    ("GateLeverClunk", s_gate_lever_clunk, 0.4, False, 0.08,
     "A heavy railway lever latch: a low clunk with a steel ring",
     "R2: the OPEN THE GATE hold completes. 3D ATT_SFX_Medium at the lever"),
    ("GateLeverRatchet", s_gate_lever_ratchet, 0.5, True, 0.0,
     "A lever ratchet: a pawl click every 0.125 s (8 Hz)",
     "R2: looping while the lever's 1 s hold runs (stop on release or at the clunk). 3D ATT_SFX_Small"),
    ("ShutterRattle", s_shutter_rattle, 1.6, False, 0.1,
     "A roll-up shutter: slat clicks at 25 Hz slowing to 10 Hz over 1.5 s over a spring whir",
     "R2: the GATE CLOSED shutter rolls up (1.5 s). 3D ATT_SFX_Medium at the shutter"),
    ("BookPageFlip", s_book_page_flip, 0.15, False, 0.02,
     "A paper flip: a 120 ms noise burst band-passed 1.5 to 5 kHz",
     "R2: a Wish Book tab change or page turn, owner 2D; also the Fit-Out sign's paper flap as it falls (3D Small)"),
    ("QuickRatchetStrap", s_quick_ratchet_strap, 0.45, False, 0.03,
     "Zip-zip-clack: two fast ratchet runs (8 clicks at 3.5 kHz, 60 per s) 70 ms apart, then a 220 Hz latch thump and a click",
     "R3: a strap completes with the Quick-Ratchet upgrade. 3D ATT_SFX_Small at the tie-down point"),
    ("QuickRatchetRelease", s_quick_ratchet_release, 0.35, False, 0.06,
     "A pawl release tchk, then a strap slither (noise band-passed 1.8 kHz falling to 700 Hz over 0.2 s)",
     "R3: an unstrap with the Quick-Ratchet upgrade (Should; else reuse QuickRatchetStrap). 3D ATT_SFX_Small"),
    ("ClampHeld", s_clamp_held, 0.5, False, 0.08,
     "A spring-loaded clack-CLACK: two metal hits 90 ms apart (400 Hz thump, 2.6 kHz ring), the second louder, a short hiss",
     "R3: the Long-Reach clamp holds a surge, with the ring lamp's two green winks. 3D ATT_SFX_Small at the port"),
    ("CushionSit", s_cushion_sit, 0.35, False, 0.06,
     "A soft upholstery pfff (noise low-passed at 900 Hz, 0.25 s swell) with a faint spring creak",
     "R3: a passenger sits in a padded seat (Could). 3D ATT_SFX_Small at the seat"),
    ("DispatchKeyClunk", s_dispatch_key_clunk, 0.35, False, 0.06,
     "A heavy piano-key clunk (140 Hz thump, a 600 Hz wooden knock), then two spring thwips (900 to 1,400 Hz, 40 ms) 80 ms later",
     "S3: the host's Dispatch Console key goes down and the others pop up. 3D ATT_SFX_Small at the console"),
    ("DispatchBell", s_dispatch_bell, 1.7, False, 0.3,
     "A hotel desk bell: a soft plunger click, then a ding at A6 with partials at 2.76x and 5.4x, a 1.6 s ring",
     "S3: a client suggests a run (the console's bell). 3D ATT_SFX_Medium at the bell, so the whole deck hears"),
    ("DispatchBuzz", s_dispatch_buzz, 0.3, False, 0.02,
     "A short dry bzzt: a 110 Hz square low-passed at 1.2 kHz, 0.25 s, a click at each end",
     "S3: a press on a locked key, or after the gate opens (the code plays it at -6 dB then). 3D ATT_SFX_Small"),
    # Pillbox P2 (Docs/Pillbox_Plan.md section 6, Docs/Art/Pillbox_Brief.md "Effects and sounds")
    ("PillboxZap_L", s_pillbox_zap_l, 0.35, False, 0.06,
     "Ray-gun 'zee-OW', the higher pitch: a buzzy rise then a falling 'ow'",
     "Pillbox P2: each bolt from the port barrel (Bubble socket Barrel_L, at its Muzzle), every machine that draws the bolt. 3D ATT_SFX_Medium"),
    ("PillboxZap_R", s_pillbox_zap_r, 0.4, False, 0.06,
     "Ray-gun 'zee-OW', the lower pitch (x0.84): the two barrels take turns, so the fire reads 'zee-OW zee-ow'",
     "Pillbox P2: each bolt from the starboard barrel (Barrel_R, at its Muzzle). 3D ATT_SFX_Medium"),
    ("PillboxDryClick", s_pillbox_dry_click, 0.2, False, 0.03,
     "A trigger tick and a dull catch clack: the gun won't fire",
     "Pillbox P1/P2: the trigger on SAFE or while locked by overheat, on the gunner's machine, at the grip box. 3D ATT_SFX_Small"),
    ("PillboxDing", s_pillbox_ding, 0.9, False, 0.2,
     "The heat dial's small alarm-clock ding (A6)",
     "Pillbox P2: once as the gun overheats, at the grip box (HeatNeedle). 3D ATT_SFX_Small"),
    ("PillboxHiss", s_pillbox_hiss, 2.0, False, 0.4,
     "Overheat: spits, then a kettle hiss with a wavering whistle, falling away",
     "Pillbox P2: once as the gun overheats, at the Collar's SteamVent with NS_PillboxSteam (the cabin hears it). 3D ATT_SFX_Medium"),
    ("PillboxChip", s_pillbox_chip, 0.35, False, 0.06,
     "A bolt chips a rock: a zap tick, a stony 'tak', grit",
     "Pillbox P2: a non-final hit on a medium or large rock (with NS_RockShatter's chip), every machine; 2D (rocks are tens of metres out), quieter than the bust"),
    ("PillboxBust", s_pillbox_bust, 0.8, False, 0.12,
     "A rock busted: a cartoon 'ka-POW', a gravel burst and a falling sparkle",
     "Pillbox P2: a bust or a split (with NS_RockShatter), every machine; 2D"),
    ("PillboxSave", s_pillbox_save, 1.3, False, 0.3,
     "SAVE!: a rising vibraphone arpeggio C6 E6 G6 landing on C7",
     "Pillbox P2: with the SAVE! flash on the gunsight, every machine, under the cockpit bark; PlaySound2D"),
]


# --------------------------------------------------------------------------------------------------
# Finishing, checks, writing
# --------------------------------------------------------------------------------------------------

def normalize(x, dbfs=PEAK_DBFS):
    pk = max(abs(v) for v in x)
    g = (10.0 ** (dbfs / 20.0)) / pk if pk > 0 else 1.0
    return [v * g for v in x]


def finish_one_shot(x, fade_out):
    x = dc_block(x)
    n = len(x)
    fi = ns(0.001)
    fo = max(2, ns(fade_out))
    for i in range(fi):
        x[i] *= 0.5 - 0.5 * math.cos(math.pi * i / fi)
    for i in range(fo):
        j = n - fo + i
        x[j] *= 0.5 + 0.5 * math.cos(math.pi * (i + 1) / fo)
    x[0] = 0.0
    x[-1] = 0.0
    return normalize(x)


def make_loop(gen, rng, loop_sec, warm=0.3, xfade=0.08):
    """Generate warm + loop + xfade seconds, drop the warm-up (filters settle), crossfade the extra tail into the
    head (linear, so the periodic layers add up exactly), remove DC, rotate to an upward zero crossing."""
    n, w, xf = ns(loop_sec), ns(warm), ns(xfade)
    raw = gen(rng, w + n + xf)[w:]
    y = raw[:n]
    for i in range(xf):
        a = i / xf
        y[i] = raw[i] * a + raw[n + i] * (1.0 - a)
    mean = sum(y) / n
    y = [v - mean for v in y]
    best, best_i = None, 0
    for i in range(n):
        p = y[i - 1]
        if p <= 0.0 < y[i]:
            score = abs(y[i]) + abs(p) + abs(y[i] - p)
            if best is None or score < best:
                best, best_i = score, i
    y = y[best_i:] + y[:best_i]
    return normalize(y)


def loop_check(y):
    """Wrap step vs the loop's own steps: seamless if the step from the last sample to the first is ordinary."""
    steps = sorted(abs(y[i] - y[i - 1]) for i in range(1, len(y)))
    p99 = steps[int(0.99 * (len(steps) - 1))]
    wrap = abs(y[0] - y[-1])
    return wrap, p99, wrap <= p99


def write_wav(path, x):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    frames = bytearray()
    for v in x:
        s = int(round(max(-1.0, min(1.0, v)) * 32767.0))
        frames += struct.pack("<h", s)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(bytes(frames))


def write_readme():
    lines = [
        "# Audio",
        "",
        "Placeholder sound effects, synthesized by `Tools/Audio/synth_sfx.py` (no samples, no downloads; deterministic).",
        "Re-run: `python Tools/Audio/synth_sfx.py` (rewrites every WAV and this file). 48 kHz, 16-bit, mono, peaks at -3 dBFS.",
        "",
        "Import each WAV as `/Game/Audio/SFX/SFX_<Name>` (USoundWave). Waves marked **loop** must have **Looping** ticked",
        "on the imported Sound Wave: the code plays them with `UAudioComponent::Play()` and stops them with `Stop()`.",
        "",
        "| File | What it is | Goes in | Loop / one-shot | Unreal asset |",
        "| --- | --- | --- | --- | --- |",
    ]
    for name, _gen, dur, loop, _fo, what, where in SOUNDS:
        kind = "**loop** ({:.2g} s)".format(dur) if loop else "one-shot ({:.2g} s)".format(dur)
        lines.append("| `SFX/SFX_{0}.wav` | {1} | {2} | {3} | `/Game/Audio/SFX/SFX_{0}` |".format(name, what, where, kind))
    lines += [
        "",
        "## Setup suggestions",
        "",
        "- **Attenuation.** A Sound Wave with no attenuation plays at full volume everywhere, even through",
        "  `PlaySoundAtLocation`. Make three Sound Attenuation assets and set them on the waves (or cues):",
        "  - `/Game/Audio/ATT_SFX_Small`: inner radius 150 cm, falloff 1500 cm (clicks, buttons, clip, key, latch, crate bump, FizzPour, FizzServe, ScopePing, ScopeStatic;",
        "    F5: BoxSparks, PlugWhistle, CorkWhistle, MagnetClack, WeldCrackle_01-04, TapeRip_01-03, TapeFlutter, WrenchRatchet, FuseClick, BoltClunk, ExtinguisherEmpty, FoamSplat;",
        "    F6: AirlockBuzz, ClipOn, ReelRatchet, ReelPayout, ReelLever, SelfReel, RailGrab, RailHands, PuffJet_01-03, PushOff, HullBump, CrewOutBlip;",
        "    F6b: MagClamps, Scrape, JunkPeel, LanyardBonk_01-02; ship layout: CockpitDoorKnock).",
        "  - `/Game/Audio/ATT_SFX_Medium`: inner radius 300 cm, falloff 3000 cm (crate dents, pump sounds, buzzers, door, JunkSplat, RockCaution;",
        "    F5: LeakHiss, FireCrackle, CorkThwump, CorkPop, PlateClunk, PlatePopClang, WeldBuzz, CableYank, TapePeel, BoxDoorSlam, SmackThud, StrapTwang, ExtinguisherSpray, FireWhoomph, SteamHiss, LostOverboard;",
        "    F6: DoorWheel, DoorSeal, DoorSwing, SuitUp, SuitOff, GripBreak, TetherTwang, AdriftBuzzer; F7: DockBeep, DockChime, DockWaveOff;",
        "    F6b: MalletClang_01-03, PlateSnap, PlateBlownOff, RivetGun, RivetDone, PryCreak; ship layout: CockpitDoorSlide;",
        "    stage 11: RingCatch, FloatSqueal, BubblePop).",
        "    PumpThrum: same, so the crew hears the pump across the refuel pad but not from inside the far end of the ship.",
        "  - `/Game/Audio/ATT_SFX_Large`: inner radius 1000 cm, falloff 8000 cm (ClampClunk, HoseRip, RockKlaxon, the four rock hits, RockWhoosh; F5: LeakBurst, WeldDone, Zap;",
        "    F6: CycleOut, CycleIn, HatchOpen, HatchClose; F7a: ThrusterRelight; stage 11: SealHiss, BlowoutPop, TugScoop).",
        "  - No attenuation (2D): StampSlam (UI, PlaySound2D), PAChime, LaunchRumble, DraftWind and BlowoutRush (ship-wide beds);",
        "    F6: SuitBreath (the wearer only), RadioCrackle_01-03; F6c: TugHonk (PlaySound2D); F7: DockBonk (PlaySound2D);",
        "    F7a: EngineCough, EngineCatch (PlaySound2D: the whole ship coughs).",
        "- **Variation.** Crate dents repeat a lot in a pile-up: wrap SFX_CrateDent / SFX_CrateDentFragile / SFX_CrateBump in",
        "  Sound Cues (`SC_CrateDent` etc.) with a Modulator node (pitch 0.9-1.1, volume 0.85-1.0) and assign the cue",
        "  to DamageSound instead of the wave. Add a Sound Concurrency of max 4 (stop quietest) so a toppled stack",
        "  doesn't stack 20 crunches.",
        "- **Loops.** The loops have no fade at either end (a fade would dip on every repeat); the start sample sits on",
        "  a zero crossing so `Play()` doesn't click. For softer starts/stops the code could use `FadeIn`/`FadeOut`.",
        "- **Volume.** Every file peaks at -3 dBFS, so the sustained ones are much louder than the clicks. Start the",
        "  Sound Wave Volume at: DeliveryBuzzer and LaunchKeyBuzzer 0.35 (dense saturated buzz), PumpThrum 0.5,",
        "  LaunchRumble 0.6, DraftWind 0.5, PAChime 0.7, ScopePing 0.4, ScopeStatic 0.5, RockCaution 0.5;",
        "  F5: LeakHiss 0.5, FireCrackle 0.6 (times the fire's size), BoxSparks 0.5, PlugWhistle 0.3, CorkWhistle 0.3, WeldBuzz 0.45,",
        "  WeldCrackle 0.6, TapeRip 0.6, TapeFlutter 0.4, WrenchRatchet 0.3, ExtinguisherSpray 0.5, SteamHiss 0.7;",
        "  F6: CycleOut and CycleIn 0.7, ReelRatchet 0.4, ReelPayout 0.3, SelfReel 0.4, RailHands 0.3, SuitBreath 0.25, AdriftBuzzer 0.4;",
        "  F6b: RivetGun 0.6, Scrape 0.5, PryCreak 0.5, LanyardBonk 0.6; F6c: TugHonk 0.6 (dense saturated reeds, heard 2D);",
        "  F7: DockBeep 0.4 (it repeats), DockWaveOff 0.6; F7a: EngineCough 0.8, EngineCatch 0.6 (they repeat every 4-14 s), ThrusterRelight 0.9;",
        "  everything else 1.0.",
        "  Then mix by ear in PIE: the klaxon and the heavy hit are the loudest, the ping and the static the quietest; in F5 the",
        "  zap, the weld clank (WeldDone) and LeakBurst are the loudest, the whistles and the ratchet the quietest.",
        "- **Variants.** WeldCrackle_01-04 and TapeRip_01-03: pick one at random each time, or wrap them in a Sound Cue",
        "  (`SC_WeldCrackle`, `SC_TapeRip`) with a Random node and a Modulator (pitch 0.92-1.08).",
        "- **Outside (F6, Docs/Art/EVA_Brief.md \"Sounds\").** While the local player is past the hatch, world sounds go through",
        "  a low-pass (about 800 Hz) at -12 dB, except contact sounds (marked contact above: their tool, rail, suit, the hull under",
        "  their hands), which play at full level through a softer low-pass (about 3 kHz). Two Sound Classes (`SFX_World`,",
        "  `SFX_Contact`) and a Sound Mix pushed while outside do it. PuffJet_01-03 and RadioCrackle_01-03 are random variants.",
        "  F6b: MalletClang_01-03 and LanyardBonk_01-02 are random variants too (`SC_MalletClang`, `SC_LanyardBonk`).",
        "- **Sound Class.** Put all of them in an `SFX` Sound Class (and later a Sound Mix) so a volume slider can reach them.",
        "- **PA lines (F5, Docs/ShipFlightDamage_Plan.md F5.11).** Until Gibby's voice is decided (ArtStyle open question 14),",
        "  each plays SFX_PAChime, then shows the line as a subtitle:",
        "  - First leak: \"Folks, that whistling is just the ship saying hello to space. Please keep your hats, and yourselves, away from it.\"",
        "  - First fire: \"Gopher Spacelines reminds you that smoking is not permitted in the cabin. That includes the cabin.\"",
        "  - First weld: \"And that's a genuine Gopher Spacelines Temporary Repair. Warranty void if hit.\"",
        "  - A bag plugs a hole: \"Our thanks to the passenger who has kindly volunteered their luggage.\"",
    ]
    with open(README, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def write_preview(path, results):
    """Waveform sheet (PNG, no external libraries): one row per sound in SOUNDS order, loops in blue."""
    width, row = 1200, 48
    height = row * len(results)
    px = bytearray(b"\xff" * (width * height * 3))

    def put(x, y, c):
        if 0 <= x < width and 0 <= y < height:
            o = (y * width + x) * 3
            px[o:o + 3] = bytes(c)

    longest = max(len(x) for _n, x, _l in results)
    for r, (_name, x, loop) in enumerate(results):
        mid = r * row + row // 2
        for xx in range(width):
            put(xx, r * row, (200, 200, 200))
        c = (40, 90, 200) if loop else (200, 90, 30)
        per = longest / width
        for xx in range(width):
            a, b = int(xx * per), int((xx + 1) * per)
            if a >= len(x):
                break
            seg = x[a:max(a + 1, min(b, len(x)))]
            lo, hi = min(seg), max(seg)
            for yy in range(int(mid - hi * (row / 2 - 2)), int(mid - lo * (row / 2 - 2)) + 1):
                put(xx, yy, c)
    raw = b"".join(b"\x00" + bytes(px[y * width * 3:(y + 1) * width * 3]) for y in range(height))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("names", nargs="*", help="only these sounds (default: all)")
    ap.add_argument("--preview", help="also write a waveform sheet PNG here")
    args = ap.parse_args()
    wanted = set(args.names)
    unknown = wanted - {s[0] for s in SOUNDS}
    if unknown:
        sys.exit("Unknown sound(s): " + ", ".join(sorted(unknown)))

    ok = True
    results = []
    for name, gen, dur, loop, fade_out, _what, _where in SOUNDS:
        if wanted and name not in wanted:
            continue
        rng = random.Random(SEED ^ zlib.crc32(name.encode()))
        if loop:
            x = make_loop(gen, rng, dur)
            wrap, p99, good = loop_check(x)
            ok &= good
            note = "loop wrap step {:.4f} (p99 step {:.4f}) {}".format(wrap, p99, "OK" if good else "NOT SEAMLESS")
        else:
            x = finish_one_shot(gen(rng, ns(dur)), fade_out)
            note = "first/last sample {:.0f}/{:.0f}".format(x[0] * 32767, x[-1] * 32767)
        path = os.path.join(OUT_DIR, "SFX_{}.wav".format(name))
        write_wav(path, x)
        pk = 20 * math.log10(max(abs(v) for v in x))
        print("SFX_{:<18} {:5.2f} s  peak {:5.2f} dBFS  {}".format(name, len(x) / SR, pk, note))
        results.append((name, x, loop))

    write_readme()
    print("README:", README)
    if args.preview:
        write_preview(args.preview, results)
        print("Preview:", args.preview)
    if not ok:
        sys.exit("A loop failed the seam check.")


if __name__ == "__main__":
    main()
