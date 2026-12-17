"""Builds the radar scope textures for M_RadarScope and the scope's render-target marks (F4, Docs/Art/AsteroidField_Brief.md
section 4.3). Pillow only, no Blender.

Run (from the repo root):
  python Art/FirstPlayable/build_radar_textures.py [out_dir]      (default Art/FirstPlayable/Textures/Radar)

Writes:
  T_RadarScope_Graticule.png  512  R: range rings (300 / 600 m on FAR) round the dart, 12 edge ticks; G: the own-ship dart
  T_RadarScope_Noise.png       64  L: chunky static, 4 x 4 px blocks (16 per tile), tiles seamlessly; about half the blocks dark
  T_RadarScope_Blip.png        32  filled disc, 1 px anti-aliased edge (RGB = A = coverage; code tints and scales it)
  T_RadarScope_Ring.png        32  ring, 4 px stroke (junk)
  T_RadarScope_Bracket.png     64  four L-shaped corners, 6 px stroke (threat)

Texture space = Unreal UV (V down): the scope's top row is "ahead". The dart sits at UV (0.5, 0.6923), RT pixel (128, 177).
Import settings (import_to_unreal.py --set AsteroidField): sRGB off, no mips, UserInterface2D (Masks for the noise),
Nearest filter on the noise only.
"""
import math, os, random, sys
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(HERE, 'Textures', 'Radar')
os.makedirs(OUT, exist_ok=True)

DART_UV = (0.5, 0.6923)                 # 400 m behind / 1,300 m total, from the bottom
RINGS_UV = (0.2308, 0.4615)             # 300 and 600 m on FAR (1 UV = 1,300 m)
SS = 4                                  # supersampling for the anti-aliased channels
# the hull dial's dart (build_first_playable.py HULL_DART), cm, nose up, bounding box centred on (0, 0): 3.4 W x 3.0 H
_FW = 0.55
HULL_DART = ([(_FW, -1.5), (_FW, -1.1), (1.7, -1.4), (1.7, -1.0), (_FW, 0.35)]
             + [(_FW * math.cos(math.radians(180 * k / 6)), 1.5 - _FW + _FW * math.sin(math.radians(180 * k / 6))) for k in range(7)]
             + [(-_FW, 0.35), (-1.7, -1.0), (-1.7, -1.4), (-_FW, -1.1), (-_FW, -1.5)])


def channel(size, draw_fn):
    """An 'L' channel drawn at SS x and filtered down (anti-aliased)."""
    big = Image.new('L', (size * SS, size * SS), 0)
    draw_fn(ImageDraw.Draw(big), SS)
    return big.resize((size, size), Image.LANCZOS)


def graticule():
    S = 512

    def rings_ticks(d, k):
        cx, cy = DART_UV[0] * S * k, DART_UV[1] * S * k
        for r_uv in RINGS_UV:
            r = r_uv * S * k
            d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=255, width=2 * k)
        c = S * k / 2
        for a in range(0, 360, 30):                         # 12 ticks just inside the disc edge, 10 px long, 3 px wide
            ca, sa = math.cos(math.radians(a)), math.sin(math.radians(a))
            r0, r1 = (S / 2 - 14) * k, (S / 2 - 4) * k
            d.line([c + ca * r0, c + sa * r0, c + ca * r1, c + sa * r1], fill=255, width=3 * k)

    def dart(d, k):
        sc = 24.0 / 3.0                                     # 24 px tall
        cx, cy = DART_UV[0] * S, DART_UV[1] * S
        d.polygon([((cx + x * sc) * k, (cy - y * sc) * k) for x, y in HULL_DART], fill=255)
    r = channel(S, rings_ticks)
    g = channel(S, dart)
    b = Image.new('L', (S, S), 0)
    Image.merge('RGB', (r, g, b)).save(os.path.join(OUT, 'T_RadarScope_Graticule.png'))


def noise():
    S, B = 64, 4
    rng = random.Random(15)
    img = Image.new('L', (S, S), 0)
    d = ImageDraw.Draw(img)
    for by in range(0, S, B):
        for bx in range(0, S, B):
            n = rng.random()
            v = max(0.0, (n - 0.5) * 1.6)                   # about half the blocks dark, the rest 0-0.8
            d.rectangle([bx, by, bx + B - 1, by + B - 1], fill=int(round(min(1.0, v) * 255)))
    img.save(os.path.join(OUT, 'T_RadarScope_Noise.png'))


def mark(name, size, draw_fn):
    a = channel(size, draw_fn)
    Image.merge('RGBA', (a, a, a, a)).save(os.path.join(OUT, name))


def blip(d, k):
    d.ellipse([1 * k, 1 * k, 31 * k, 31 * k], fill=255)


def ring(d, k):
    d.ellipse([0.5 * k, 0.5 * k, 31.5 * k, 31.5 * k], fill=255)
    d.ellipse([4.5 * k, 4.5 * k, 27.5 * k, 27.5 * k], fill=0)


def bracket(d, k):
    L, w = 22, 6                                            # arm length, stroke
    for sx in (0, 1):
        for sy in (0, 1):
            x0 = 0 if sx == 0 else 64 - w
            y0 = 0 if sy == 0 else 64 - w
            ax0 = 0 if sx == 0 else 64 - L
            ay0 = 0 if sy == 0 else 64 - L
            d.rectangle([ax0 * k, y0 * k, (ax0 + L) * k - 1, (y0 + w) * k - 1], fill=255)    # horizontal arm
            d.rectangle([x0 * k, ay0 * k, (x0 + w) * k - 1, (ay0 + L) * k - 1], fill=255)    # vertical arm


graticule()
noise()
mark('T_RadarScope_Blip.png', 32, blip)
mark('T_RadarScope_Ring.png', 32, ring)
mark('T_RadarScope_Bracket.png', 64, bracket)
for f in sorted(os.listdir(OUT)):
    if f.startswith('T_RadarScope_'):
        print('wrote', os.path.join(OUT, f))
