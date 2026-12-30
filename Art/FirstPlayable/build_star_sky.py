"""T_Stars_Sky: the 1960s star sky for the starfield sphere (Pillbox Review 2 section 2, Docs/Art/Pillbox_Brief.md).
Replaces the engine's T_Sky_Stars (tiled 8 x 4) in M_Starfield and M_SkyGradient's star term. One equirectangular map
over the whole sphere (UV 0..1 once: u = longitude, v = the north pole at the top), so every star is placed on purpose:

  counted stars   the ones a gunner sees as points (the meter counts blobs over grey 40 of 10 px or less):
                  about 7 per 100 x 100 px in the 649 px test window at 90 deg, 12-14 where a cluster or the band adds
                  to it, never over 15. 9 in 10 are 'normal' (peak 150 grey or under), 1 in 10 'sparkle' (brighter,
                  still under a rock's lit face). Sizes vary (FWHM 0.11-0.20 deg: about 1-2 px at 649, 2-3 at 1280).
  faint stars     under the meter's grey 40 at 649, a dust of points that only shows at the game's own resolution
                  and from the cockpit, so the sky stays rich: a Milky Way band on a tilted great circle and six
                  small open clusters (each with a few counted stars), on an even sprinkle.

Values are the emissive the material sees (linear, the texture is sRGB-encoded for precision in the darks) before
StarStrength (4: ShipExteriorRoot in flight, M_Starfield's multiply at the depot). The one calibration knob in game is
StarStrength; KSCALE below sets where the sparkle peak lands with this script's estimate of the tonemapper.

Run with Blender's Python (numpy; no Blender needed):
  "C:/Program Files/Blender Foundation/Blender 5.2/5.2/python/bin/python.exe" Art/FirstPlayable/build_star_sky.py
Writes Art/FirstPlayable/Textures/T_Stars_Sky.png (8192 x 4096, 8-bit grey, sRGB), a preview strip and a simulated
meter of the 649 px window (the same rules as Tools/Tests/flight/pb_grey.py) at SpaceEV -1.25.
"""
import math
import os
import struct
import sys
import zlib

import numpy as np

ROOT = os.path.dirname(os.path.abspath(__file__))
OUT_TEX = os.path.join(ROOT, 'Textures', 'T_Stars_Sky.png')
OUT_PREV = os.path.join(ROOT, 'Renders', '70_StarSky_Sim.png')
W, H = 8192, 4096
SEED = 1961

# the in-game chain this script assumes (for the simulated meter only)
STAR_STRENGTH = 4.0
EV100 = -1.25
EXPOSURE = 1.0 / (1.2 * 2.0 ** EV100)          # UE's EV100 -> exposure scale
BG_DISPLAY = 0.006                             # Deep Space on screen (grey about 18) under the stars
KSCALE = 0.08                                 # texel peak of a 'sparkle' star (linear emissive before StarStrength)

# populations: (count, tier, FWHM range deg); tier = relative peak
N_NORMAL, N_SPARKLE = 1300, 135
N_FAINT_EVEN, N_FAINT_BAND = 9000, 11000
BAND_COUNTED = 110
CLUSTERS = 6
CL_COUNTED, CL_FAINT = 5, 60
NORMAL_PEAK = (0.30, 0.62)                     # x KSCALE
SPARKLE_PEAK = (0.78, 0.88)
FAINT_PEAK = (0.06, 0.16)
NORMAL_FWHM = (0.11, 0.16)
SPARKLE_FWHM = (0.17, 0.20)
FAINT_FWHM = (0.08, 0.11)
POLE_CAP = 84.0                                # no stars nearer the poles than this latitude (the sphere's pinch)


def unit(lon, lat):
    lo, la = np.radians(lon), np.radians(lat)
    return np.stack([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)], -1)


def lonlat(v):
    return np.degrees(np.arctan2(v[..., 1], v[..., 0])) % 360.0, np.degrees(np.arcsin(np.clip(v[..., 2], -1, 1)))


def even(rng, n):
    z = rng.uniform(-math.sin(math.radians(POLE_CAP)), math.sin(math.radians(POLE_CAP)), n)
    lon = rng.uniform(0, 360, n)
    return lon, np.degrees(np.arcsin(z))


def around(rng, n, centre, sigma_deg):
    """n points scattered round a unit vector (a small-angle gaussian)."""
    c = centre / np.linalg.norm(centre)
    a = np.cross(c, [0, 0, 1.0]) if abs(c[2]) < 0.9 else np.cross(c, [1.0, 0, 0])
    a /= np.linalg.norm(a)
    b = np.cross(c, a)
    r = np.radians(rng.normal(0, sigma_deg, (n, 2)))
    v = c + r[:, :1] * a + r[:, 1:] * b
    v /= np.linalg.norm(v, axis=1, keepdims=True)
    return lonlat(v)


def band(rng, n, sigma_deg):
    """n points along a great circle tilted 62 deg to the equator, gaussian across it (the Milky Way)."""
    t = rng.uniform(0, 2 * math.pi, n)
    tilt = math.radians(62.0)
    p = np.stack([np.cos(t), np.sin(t) * math.cos(tilt), np.sin(t) * math.sin(tilt)], -1)
    nrm = np.array([0.0, -math.sin(tilt), math.cos(tilt)])
    off = np.radians(rng.normal(0, sigma_deg, n))[:, None]
    v = p * np.cos(off) + nrm * np.sin(off)
    lon, lat = lonlat(v)
    keep = np.abs(lat) < POLE_CAP
    return lon[keep], lat[keep]


def stamp(img, lon, lat, peak, fwhm):
    """Gaussian stars into the equirect map, widened along the rows by 1/cos(lat) so they stay round on the sphere."""
    tx = W / 360.0
    for lo, la, pk, fw in zip(lon, lat, peak, fwhm):
        s = fw / 2.3548 * tx                                   # sigma in texels (rows)
        sx = s / max(math.cos(math.radians(la)), 0.1)
        cx, cy = lo * tx, (90.0 - la) * tx
        rx, ry = int(3 * sx) + 1, int(3 * s) + 1
        xs = np.arange(int(cx) - rx, int(cx) + rx + 1)
        ys = np.arange(max(int(cy) - ry, 0), min(int(cy) + ry + 1, H))
        g = pk * np.exp(-0.5 * (((xs[None, :] + 0.5 - cx) / sx) ** 2 + ((ys[:, None] + 0.5 - cy) / s) ** 2))
        img[np.ix_(ys, xs % W)] = np.maximum(img[np.ix_(ys, xs % W)], g)


def build():
    rng = np.random.default_rng(SEED)
    img = np.zeros((H, W), np.float32)
    groups = []                                               # (lon, lat, tier name)

    def add(lon, lat, peak_rng, fwhm_rng, name):
        n = len(lon)
        groups.append((name, n))
        stamp(img, lon, lat, rng.uniform(*peak_rng, n) * KSCALE, rng.uniform(*fwhm_rng, n))

    lon, lat = even(rng, N_FAINT_EVEN); add(lon, lat, FAINT_PEAK, FAINT_FWHM, 'faint even')
    lon, lat = band(rng, N_FAINT_BAND, 7.0); add(lon, lat, FAINT_PEAK, FAINT_FWHM, 'faint band')
    centres = []
    while len(centres) < CLUSTERS:                            # off the band, off the poles, apart from each other
        lo, la = rng.uniform(0, 360), rng.uniform(-55, 55)
        c = unit(np.array(lo), np.array(la))
        tilt = math.radians(62.0)
        if abs(np.dot(c, [0.0, -math.sin(tilt), math.cos(tilt)])) < math.sin(math.radians(25)):
            continue
        if any(np.dot(c, d) > math.cos(math.radians(40)) for d in centres):
            continue
        centres.append(c)
    for c in centres:
        lon, lat = around(rng, CL_FAINT, c, 1.8); add(lon, lat, (0.10, 0.20), FAINT_FWHM, 'cluster faint')
        lon, lat = around(rng, CL_COUNTED, c, 1.5); add(lon, lat, NORMAL_PEAK, NORMAL_FWHM, 'cluster counted')
    lon, lat = band(rng, BAND_COUNTED, 6.0); add(lon, lat, NORMAL_PEAK, NORMAL_FWHM, 'band counted')
    lon, lat = even(rng, N_NORMAL); add(lon, lat, NORMAL_PEAK, NORMAL_FWHM, 'normal')
    lon, lat = even(rng, N_SPARKLE); add(lon, lat, SPARKLE_PEAK, SPARKLE_FWHM, 'sparkle')
    return img, groups, centres


def srgb(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= 0.0031308, 12.92 * x, 1.055 * np.power(x, 1 / 2.4) - 0.055)


def write_png(path, a8):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    h, w = a8.shape
    raw = b''.join(b'\x00' + a8[y].tobytes() for y in range(h))

    def chunk(t, d):
        return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d) & 0xFFFFFFFF)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 0, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(raw, 6)) + chunk(b'IEND', b''))


def tonemap(x):
    """UE filmic stand-in (Narkowicz ACES on 0.6 x): scene linear -> display linear."""
    x = 0.6 * x
    return np.clip((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0, 1)


def view(lin, yaw, pitch, w=649, h=540, hfov=90.0, ss=3):
    """The sphere seen from its centre (90 deg across the window width), 3 x 3 supersampled and box-filtered (the
    minification a mip chain gives), to grey 0-255 as the meter reads it."""
    f = (w * ss / 2) / math.tan(math.radians(hfov / 2))
    xs = (np.arange(w * ss) + 0.5 - w * ss / 2) / f
    ys = (h * ss / 2 - np.arange(h * ss) - 0.5) / f
    X, Y = np.meshgrid(xs, ys)
    d = np.stack([np.ones_like(X), -X, Y], -1)
    cp, sp, cy, sy = math.cos(math.radians(pitch)), math.sin(math.radians(pitch)), math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    d = d @ np.array([[cp, 0, -sp], [0, 1, 0], [sp, 0, cp]]).T          # pitch about Y (up positive)
    d = d @ np.array([[cy, -sy, 0], [sy, cy, 0], [0, 0, 1]]).T          # yaw about Z
    d /= np.linalg.norm(d, axis=-1, keepdims=True)
    lon, lat = lonlat(d)
    u = lon / 360.0 * W - 0.5
    v = (90.0 - lat) / 180.0 * H - 0.5
    u0, v0 = np.floor(u).astype(int), np.clip(np.floor(v).astype(int), 0, H - 2)
    fu, fv = u - u0, np.clip(v - v0, 0, 1)
    u1 = (u0 + 1) % W; u0 %= W
    s = (lin[v0, u0] * (1 - fu) * (1 - fv) + lin[v0, u1] * fu * (1 - fv) + lin[v0 + 1, u0] * (1 - fu) * fv
         + lin[v0 + 1, u1] * fu * fv)
    s = s.reshape(h, ss, w, ss).mean(axis=(1, 3))
    disp = tonemap(s * STAR_STRENGTH * EXPOSURE) + BG_DISPLAY
    return srgb(disp) * 255.0


def meter(g):
    """Tools/Tests/flight/pb_grey.py's star count on the sky box 10-640 x 125-345 of a 649 x 540 shot."""
    X0, X1, Y0, Y1 = 10, 640, 125, 345
    m = g[Y0:Y1, X0:X1] > 40
    seen = np.zeros_like(m)
    stars, sizes = [], []
    for y, x in zip(*np.nonzero(m)):
        if seen[y, x]:
            continue
        st = [(y, x)]; seen[y, x] = True; blob = []
        while st:
            a, b = st.pop(); blob.append(g[Y0 + a, X0 + b])
            for c, d in ((a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)):
                if 0 <= c < m.shape[0] and 0 <= d < m.shape[1] and m[c, d] and not seen[c, d]:
                    seen[c, d] = True; st.append((c, d))
        if len(blob) <= 10:
            stars.append(max(blob)); sizes.append(len(blob))
    area = (X1 - X0) * (Y1 - Y0) / 10000.0
    stars = np.array(stars) if stars else np.zeros(1)
    return len(stars) / area, float(np.mean(stars > 150) * 100), float(np.percentile(stars, 90)), float(stars.max()), \
        float(np.percentile(sizes, 90)) if sizes else 0.0


def main():
    img, groups, centres = build()
    for n, k in groups:
        print(f'STARS {n}: {k}')
    a8 = np.round(srgb(img) * 255).astype(np.uint8)
    write_png(OUT_TEX, a8)
    print(f'WROTE {OUT_TEX} {W} x {H}, texels over 0: {int((a8 > 0).sum())}')
    lin = img
    # simulated meter: eight looks round the equator, one into the band, one at each of two clusters
    looks = [(yaw, 0.0) for yaw in range(0, 360, 45)]
    tilt = math.radians(62.0)
    looks.append((0.0, 0.0))
    for c in centres[:2]:
        lo, la = lonlat(c)
        looks.append((float(lo), float(la)))
    worst = 0.0
    tiles = []
    for yaw, pitch in looks:
        g = view(lin, yaw, pitch)
        dens, over, p90, mx, sz90 = meter(g)
        worst = max(worst, dens)
        print(f'METER 649 yaw {yaw:5.1f} pitch {pitch:+5.1f}: {dens:4.1f} stars / 100x100, {over:4.1f} % over 150, '
              f'p90 {p90:.0f}, max {mx:.0f}, p90 size {sz90:.0f} px')
        tiles.append(g)
    print(f'METER worst density {worst:.1f} / 100x100 (limit 15)')
    try:
        strip = np.concatenate([np.concatenate(tiles[i:i + 4], 1) for i in (0, 4)], 0).astype(np.uint8)
        write_png(OUT_PREV, strip)
        print(f'WROTE {OUT_PREV}')
    except Exception as e:                                   # preview only
        print('preview skipped', e)
    # the same sky at 1280 x 720 (no mip loss at this size: the faint band and the clusters show), looking into the band
    g = view(lin, 0.0, 0.0, w=1280, h=720, ss=2)
    write_png(OUT_PREV.replace('.png', '_1280.png'), np.clip(g, 0, 255).astype(np.uint8))
    print(f'WROTE {OUT_PREV.replace(".png", "_1280.png")}')


if __name__ == '__main__':
    main()
