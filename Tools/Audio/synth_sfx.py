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
        "  - `/Game/Audio/ATT_SFX_Small`: inner radius 150 cm, falloff 1500 cm (clicks, buttons, clip, key, latch, crate bump, FizzPour, FizzServe, ScopePing, ScopeStatic).",
        "  - `/Game/Audio/ATT_SFX_Medium`: inner radius 300 cm, falloff 3000 cm (crate dents, pump sounds, buzzers, door, JunkSplat, RockCaution).",
        "    PumpThrum: same, so the crew hears the pump across the refuel pad but not from inside the far end of the ship.",
        "  - `/Game/Audio/ATT_SFX_Large`: inner radius 1000 cm, falloff 8000 cm (ClampClunk, HoseRip, RockKlaxon, the four rock hits, RockWhoosh).",
        "  - No attenuation (2D): StampSlam (UI, PlaySound2D), PAChime, LaunchRumble and DraftWind (ship-wide beds).",
        "- **Variation.** Crate dents repeat a lot in a pile-up: wrap SFX_CrateDent / SFX_CrateDentFragile / SFX_CrateBump in",
        "  Sound Cues (`SC_CrateDent` etc.) with a Modulator node (pitch 0.9-1.1, volume 0.85-1.0) and assign the cue",
        "  to DamageSound instead of the wave. Add a Sound Concurrency of max 4 (stop quietest) so a toppled stack",
        "  doesn't stack 20 crunches.",
        "- **Loops.** The loops have no fade at either end (a fade would dip on every repeat); the start sample sits on",
        "  a zero crossing so `Play()` doesn't click. For softer starts/stops the code could use `FadeIn`/`FadeOut`.",
        "- **Volume.** Every file peaks at -3 dBFS, so the sustained ones are much louder than the clicks. Start the",
        "  Sound Wave Volume at: DeliveryBuzzer and LaunchKeyBuzzer 0.35 (dense saturated buzz), PumpThrum 0.5,",
        "  LaunchRumble 0.6, DraftWind 0.5, PAChime 0.7, ScopePing 0.4, ScopeStatic 0.5, RockCaution 0.5; everything else 1.0.",
        "  Then mix by ear in PIE: the klaxon and the heavy hit are the loudest, the ping and the static the quietest.",
        "- **Sound Class.** Put all of them in an `SFX` Sound Class (and later a Sound Mix) so a volume slider can reach them.",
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
