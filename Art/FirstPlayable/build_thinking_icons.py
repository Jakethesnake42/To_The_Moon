"""Builds the stowaway's thinking stickers for To the Moon (passenger stage 9, the ticket offer): T_Pax_Thinking_1..3.

Brief: Docs/Art/Brief_Stage9_Lever.md, section 5a. Plain system Python with Pillow, no Blender:
  python Art/FirstPlayable/build_thinking_icons.py [Art/FirstPlayable]

Writes into the output folder (default: this script's folder):
  Textures/Icons/T_Pax_Thinking_1.png, _2.png, _3.png     RGBA 128, straight alpha, transparent background
  Renders/47_Stage9_Thinking.png (+ _Gray.png)             preview: 128 px and 32 px on Hull Cream and Deep Space

The want bubble's shape (build_mood_icons.py: a round body with four soft bumps and two trailing dots to the lower
left, toward the mood face) in Hull Cream with an Ink outline and a Starlight rim, at the asleep sticker's weights for
128 px (build_zzz_icon.py: 72 px outline, 36 px rim at 1024). One, two or three round Ink dots across its middle, in
fixed places (left, middle, right), so the row fills in like "..." as the code swaps one texture a second. No Signal
Blue diamond (it is not a job for the crew) and no colour: thinking is a state, not a mood. Colours come from
Textures/Palette.csv by swatch name.

The checks print the alpha bounds (the sticker must not touch the canvas edge) and the smallest gap between a dot and
the Ink outline (px at 1024, then at 128).
"""
import csv
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

OUT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(__file__))
ICON_DIR = os.path.join(OUT, 'Textures', 'Icons')
REN_DIR = os.path.join(OUT, 'Renders')
os.makedirs(ICON_DIR, exist_ok=True)
os.makedirs(REN_DIR, exist_ok=True)

with open(os.path.join(OUT, 'Textures', 'Palette.csv'), newline='') as f:
    PAL = {r['Name']: r['Hex'] for r in csv.DictReader(f)}


def C(name):
    h = PAL[name].lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4)) + (255,)


S = 1024                    # working size
FINAL = 128
STROKE = 72                 # Ink outline (9 px at 128), as the asleep sticker
RIM = 36                    # Starlight rim outside the outline

# the want bubble (build_mood_icons.py), centre-line radii: the Ink outline is centred on these circles
BX, BY, BR = 565, 405, 285
BUMPS = [(-140, 200, 140), (-78, 200, 92), (5, 215, 112), (165, 215, 112)]     # angle (deg, y down), distance, radius
DOTS = [(258, 778, 32), (156, 880, 8)]                                         # the trailing dots (solid Ink)
# the thinking dots: fixed places across the body's middle, filled left to right
THINK_R = 50
THINK_X = [BX - 150, BX, BX + 150]
THINK_Y = BY + 10


def disc(d, cx, cy, r, fill):
    if r > 0:
        d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=fill)


def circles():
    out = [(BX, BY, BR)]
    for ang, dist, r in BUMPS:
        out.append((BX + dist * math.cos(math.radians(ang)), BY + dist * math.sin(math.radians(ang)), r))
    return out + DOTS


def bubble(d):
    for grow, col in ((STROKE / 2 + RIM, C('Starlight')), (STROKE / 2, C('Ink')), (-STROKE / 2, C('HullCream'))):
        for cx, cy, r in circles():
            disc(d, cx, cy, r + grow, col)


def draw(k):
    im = Image.new('RGBA', (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    bubble(d)
    for x in THINK_X[:k]:
        disc(d, x, THINK_Y, THINK_R, C('Ink'))
    return im


def dot_gap():
    """Smallest gap in px (at 1024) from a thinking dot's edge to the Ink outline: the dot's farthest point in the
    deepest fill disc (a lower bound where discs overlap)."""
    best = 1e9
    fills = [(cx, cy, r - STROKE / 2) for cx, cy, r in circles()[:1 + len(BUMPS)]]
    for x in THINK_X:
        for a in range(0, 360, 5):
            px, py = x + THINK_R * math.cos(math.radians(a)), THINK_Y + THINK_R * math.sin(math.radians(a))
            best = min(best, max(r - math.hypot(px - cx, py - cy) for cx, cy, r in fills))
    return best


def font(size):
    try:
        return ImageFont.load_default(size)
    except TypeError:
        return ImageFont.load_default()


if __name__ == '__main__':
    icons = []
    for k in (1, 2, 3):
        big = draw(k)
        box = big.getchannel('A').getbbox()
        out = big.resize((FINAL, FINAL), Image.LANCZOS)     # LANCZOS on RGBA premultiplies: clean straight-alpha edges
        name = f'T_Pax_Thinking_{k}'
        out.save(os.path.join(ICON_DIR, name + '.png'))
        icons.append((name, out))
        print(f'THINK wrote {name}.png {FINAL}x{FINAL}; alpha bounds at 1024 {box}, margin '
              f'{min(box[0], box[1], S - box[2], S - box[3])} px')
    g = dot_gap()
    print(f'THINK dot-to-outline gap: {g:.0f} px at 1024 ({g * FINAL / S:.1f} px at {FINAL})')
    # preview: 128 px and 32 px (shown 4x, nearest, and actual) on Hull Cream and on Deep Space
    PAD, GAP, LAB = 24, 20, 24
    W = PAD * 2 + (FINAL + GAP) * 3 - GAP
    H1 = PAD + LAB + FINAL + GAP + 128 + PAD
    sheet = Image.new('RGBA', (W, H1 * 2))
    for row, (bg, fg) in enumerate((('HullCream', 'Ink'), ('DeepSpaceGlass', 'Starlight'))):
        st = Image.new('RGBA', (W, H1), C(bg))
        d = ImageDraw.Draw(st)
        for i, (name, im) in enumerate(icons):
            x = PAD + i * (FINAL + GAP)
            d.text((x, PAD), name[2:], fill=C(fg), font=font(14))
            st.alpha_composite(im, (x, PAD + LAB))
            small = im.resize((32, 32), Image.LANCZOS)
            st.alpha_composite(small.resize((96, 96), Image.NEAREST), (x, PAD + LAB + FINAL + GAP))
            st.alpha_composite(small, (x + 100, PAD + LAB + FINAL + GAP + 32))
        sheet.alpha_composite(st, (0, row * H1))
    sheet = sheet.convert('RGB')
    p = os.path.join(REN_DIR, '47_Stage9_Thinking.png')
    sheet.save(p)
    sheet.convert('L').convert('RGB').save(p.replace('.png', '_Gray.png'))
    print('THINK preview', p)
