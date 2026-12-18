"""Mockups for the UI pass (Docs/UI_Plan.md). Not game assets: they show the look the build should match.

Draws four 1920x1080 sheets plus a grayscale copy of each (ArtStyle "Value before hue"):
  UI_Clipboard_Mockup.png  - the manifest clipboard raised with M, first person, on a mixed run during Boarding
  UI_Quiet_Play.png        - a typical moment under the quiet-HUD rules: the Next step chip and the use prompt only
  UI_Quiet_Busiest.png     - the most the HUD ever shows at once: a fresh Next step ticket, one message, the prompt
                             with its hold bar, the "manifest changed" corner
  UI_Kit_Sheet.png         - every piece on its own, labelled: fonts, key caps, ticket, caption, notice tapes, Dymo
                             strips, the pilot placard, the tool tag, the clipboard's pencil marks and stamps

    python Docs/Art/ui_mockups.py <out_dir> [cabin_screenshot.png] [hold_screenshot.png]

The screenshots are optional backgrounds (the project files i_cabin_from_hold.png and 02_CargoHold.png); without them a
flat Hull Cream / Panel Slate stand-in is used. Fonts come from Art/UI/Fonts (all SIL OFL 1.1).
"""
import math, os, sys
from PIL import Image, ImageDraw, ImageFont, ImageFilter, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.normpath(os.path.join(HERE, "..", "..", "Art", "UI", "Fonts"))
OUT = sys.argv[1] if len(sys.argv) > 1 else "."
CABIN = sys.argv[2] if len(sys.argv) > 2 else None
HOLD = sys.argv[3] if len(sys.argv) > 3 else None

def hx(h):
    h = h.lstrip('#'); return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))

C = {k: hx(v) for k, v in {
    'HazardRed': '#E63946', 'HiVis': '#FFC93C', 'GoGreen': '#2EC4B6', 'SignalBlue': '#3A86FF',
    'Orange': '#FF7A2F', 'Cream': '#F4EAD5', 'Teal': '#1F7A8C', 'Slate': '#4A5266', 'Ink': '#1B1B1F',
    'Chrome': '#C9D1D9', 'Walnut': '#8B5A3C', 'Starlight': '#FFF6D8', 'DeepSpace': '#14172E',
    'SunsetHaze': '#FFB4A2', 'Regolith': '#BFC0C9', 'StationPanel': '#D9D4C7',
}.items()}

def A(rgb, a):
    return rgb + (int(a * 255),)

# ---------------------------------------------------------------------------------------------------------- fonts
def nunito(size, weight='Bold'):
    f = ImageFont.truetype(os.path.join(FONTS, 'Nunito-Variable.ttf'), size)
    f.set_variation_by_name(weight)
    return f

def righteous(size):
    return ImageFont.truetype(os.path.join(FONTS, 'Righteous-Regular.ttf'), size)

def courier(size, bold=True):
    return ImageFont.truetype(os.path.join(FONTS, 'CourierPrime-Bold.ttf' if bold else 'CourierPrime-Regular.ttf'), size)

def kalam(size, bold=True):
    return ImageFont.truetype(os.path.join(FONTS, 'Kalam-Bold.ttf' if bold else 'Kalam-Regular.ttf'), size)

def tw(d, text, font):
    b = d.textbbox((0, 0), text, font=font); return b[2] - b[0]

# ---------------------------------------------------------------------------------------------------------- helpers
def layer(size):
    return Image.new('RGBA', size, (0, 0, 0, 0))

def shadow_under(base, shape_rgba, offset=(0, 8), blur=14, alpha=0.45):
    """Soft drop shadow of an RGBA layer's alpha, blurred at quarter size (cheap), pasted under it."""
    a = shape_rgba.split()[3]
    small = a.resize((max(1, a.width // 4), max(1, a.height // 4))).filter(ImageFilter.GaussianBlur(blur / 4))
    a2 = small.resize(a.size).point(lambda v: int(v * alpha))
    sh = Image.new('RGBA', a.size, C['Ink'] + (0,)); sh.putalpha(a2)
    base.alpha_composite(sh, offset)

def keycap(d, x, y, key, h, font=None):
    """Hi-Vis key cap (the only round-cornered yellow square on the HUD). Returns its width."""
    font = font or nunito(int(h * 0.58), 'Black')
    w = max(h, tw(d, key, font) + h * 0.55)
    d.rounded_rectangle((x, y + h * 0.1, x + w, y + h + h * 0.1), h * 0.22, fill=C['Ink'])
    d.rounded_rectangle((x, y, x + w, y + h), h * 0.22, fill=C['HiVis'])
    d.rounded_rectangle((x + h * 0.1, y + h * 0.08, x + w - h * 0.1, y + h * 0.5), h * 0.16, fill=(255, 220, 120))
    d.text((x + w / 2, y + h * 0.5), key, font=font, fill=C['Ink'], anchor='mm')
    return w

def diamond(d, cx, cy, r, fill, outline=None):
    d.polygon([(cx, cy - r), (cx + r, cy), (cx, cy + r), (cx - r, cy)], fill=fill, outline=outline)

def triangle(d, cx, cy, r, fill):
    d.polygon([(cx, cy - r), (cx + r * 1.1, cy + r * 0.85), (cx - r * 1.1, cy + r * 0.85)], fill=fill)
    d.rectangle((cx - r * 0.09, cy - r * 0.35, cx + r * 0.09, cy + r * 0.35), fill=C['Ink'])
    d.ellipse((cx - r * 0.1, cy + r * 0.48, cx + r * 0.1, cy + r * 0.68), fill=C['Ink'])

def check(d, x, y, s, fill, width=None):
    """A tick with an Ink edge, so it keeps its value on cream paper in grayscale."""
    width = width or max(3, int(s * 0.18))
    d.line([(x, y + s * 0.55), (x + s * 0.35, y + s * 0.9), (x + s, y + s * 0.05)], fill=C['Ink'], width=width + 5, joint='curve')
    d.line([(x, y + s * 0.55), (x + s * 0.35, y + s * 0.9), (x + s, y + s * 0.05)], fill=fill, width=width, joint='curve')

def gibby_badge(d, cx, cy, r):
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=C['Orange'], outline=C['Ink'], width=max(2, int(r * 0.12)))
    d.ellipse((cx - r * 0.72, cy - r * 0.72, cx + r * 0.72, cy + r * 0.72), fill=C['Cream'])
    d.text((cx, cy + r * 0.04), 'G', font=righteous(int(r * 1.2)), fill=C['Orange'], anchor='mm')

def mood_face(d, cx, cy, r, mood):
    col = {'Happy': C['GoGreen'], 'Fine': C['Cream'], 'Uneasy': C['HiVis'], 'Upset': C['Orange'], 'Furious': C['HazardRed']}[mood]
    d.ellipse((cx - r * 1.15, cy - r * 1.15, cx + r * 1.15, cy + r * 1.15), fill=C['Starlight'])
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=col, outline=C['Ink'], width=max(2, int(r * 0.14)))
    e = r * 0.16
    for sx in (-0.35, 0.35):
        d.ellipse((cx + sx * r - e, cy - r * 0.25 - e, cx + sx * r + e, cy - r * 0.25 + e), fill=C['Ink'])
    lw = max(2, int(r * 0.13))
    if mood == 'Happy':
        d.arc((cx - r * 0.5, cy - r * 0.3, cx + r * 0.5, cy + r * 0.5), 20, 160, fill=C['Ink'], width=lw)
    elif mood == 'Fine':
        d.line((cx - r * 0.35, cy + r * 0.3, cx + r * 0.35, cy + r * 0.3), fill=C['Ink'], width=lw)
    elif mood == 'Uneasy':
        d.line((cx - r * 0.35, cy + r * 0.35, cx + r * 0.35, cy + r * 0.25), fill=C['Ink'], width=lw)
        d.ellipse((cx + r * 0.55, cy - r * 0.55, cx + r * 0.85, cy - r * 0.15), fill=C['SignalBlue'])
    else:
        d.arc((cx - r * 0.45, cy + r * 0.2, cx + r * 0.45, cy + r * 0.8), 200, 340, fill=C['Ink'], width=lw)

def bg(path, fallback, size=(1920, 1080)):
    if path and os.path.exists(path):
        im = Image.open(path).convert('RGB')
        tr = size[0] / size[1]
        if im.width / im.height > tr:
            w = int(im.height * tr); x = (im.width - w) // 2; im = im.crop((x, 0, x + w, im.height))
        else:
            h = int(im.width / tr); y = (im.height - h) // 2; im = im.crop((0, y, im.width, y + h))
        return im.resize(size, Image.LANCZOS).convert('RGBA')
    im = Image.new('RGBA', size, fallback)
    ImageDraw.Draw(im).rectangle((0, int(size[1] * 0.62), size[0], size[1]), fill=C['Slate'])
    return im

def find_coeffs(dst, src):
    """Perspective coefficients for Image.transform mapping the output quad dst onto the source quad src."""
    import numpy as np
    m = []
    for (x, y), (X, Y) in zip(dst, src):
        m.append([x, y, 1, 0, 0, 0, -X * x, -X * y]); m.append([0, 0, 0, x, y, 1, -Y * x, -Y * y])
    a = np.array(m, dtype=float); b = np.array(src, dtype=float).reshape(8)
    return np.linalg.solve(a, b).tolist()

def warp(img, quad, size):
    w, h = img.size
    co = find_coeffs(quad, [(0, 0), (w, 0), (w, h), (0, h)])
    return img.transform(size, Image.PERSPECTIVE, co, Image.BICUBIC)

def save(img, name):
    rgb = img.convert('RGB')
    rgb.save(os.path.join(OUT, name + '.png'))
    ImageOps.grayscale(rgb).save(os.path.join(OUT, name + '_Gray.png'))
    print('wrote', name)

# ---------------------------------------------------------------------------------------------------------- pieces
def next_step_ticket(lines, width):
    """The Next step panel as a boarding-pass stub: cream ticket, orange livery stub with the blue diamond, perforation."""
    f = nunito(30, 'ExtraBold'); hf = righteous(20)
    stub = 92; pad = 22; lh = 40
    h = pad * 2 + 26 + lh * len(lines)
    lay = layer((width + 20, h + 20)); d = ImageDraw.Draw(lay)
    d.rounded_rectangle((0, 0, width, h), 16, fill=C['Cream'], outline=C['Ink'], width=3)
    d.rounded_rectangle((0, 0, stub, h), 16, fill=C['Orange'], outline=C['Ink'], width=3)
    d.rectangle((stub - 18, 3, stub, h - 3), fill=C['Orange'])
    for y in range(10, h - 8, 14):                      # perforation
        d.ellipse((stub - 4, y, stub + 4, y + 8), fill=C['Ink'])
    diamond(d, stub / 2, h / 2 - 8, 20, C['SignalBlue'], C['Ink'])
    d.text((stub / 2, h - 22), 'NEXT', font=righteous(18), fill=C['Ink'], anchor='mm')
    x = stub + 26
    d.text((x, pad - 4), 'NEXT STEP  ·  BOARDING  ·  DOCK CLOCK 2:14', font=hf, fill=C['Teal'])
    y = pad + 26
    for ln in lines:
        cx = x
        for part in ln:
            if isinstance(part, tuple):
                cx += keycap(d, cx, y + 6, part[0], 34) + 8
            else:
                d.text((cx, y), part, font=f, fill=C['Ink']); cx += tw(d, part, f)
        y += lh
    # cut the two notches out of the ticket
    m = Image.new('L', lay.size, 255); md = ImageDraw.Draw(m)
    for cy in (0, h):
        md.ellipse((stub - 12, cy - 12, stub + 12, cy + 12), fill=0)
    lay.putalpha(Image.composite(lay.split()[3], Image.new('L', lay.size, 0), m))
    return lay

def pa_caption(text, width):
    """Gibby's PA subtitle as a 60s TV caption: Ink panel, speaker grille, Gibby badge, cream italic-ish quote."""
    f = nunito(28, 'Bold'); h = 78
    lay = layer((width + 20, h + 20)); d = ImageDraw.Draw(lay)
    d.rounded_rectangle((0, 0, width, h), h / 2, fill=A(C['Ink'], 0.88))
    gibby_badge(d, h / 2, h / 2, 27)
    for i in range(3):                                   # speaker grille
        for j in range(3):
            d.ellipse((h + 6 + i * 10, 24 + j * 12, h + 12 + i * 10, 30 + j * 12), fill=C['Slate'])
    d.text((h + 48, 12), 'GIBBY ON THE PA', font=righteous(17), fill=C['Orange'])
    d.text((h + 48, 33), text, font=f, fill=C['Starlight'])
    return lay

def use_prompt(key, label, progress=None):
    f = nunito(32, 'ExtraBold'); kh = 40
    dummy = ImageDraw.Draw(layer((10, 10)))
    w = kh + 26 + tw(dummy, label, f) + 40; h = 58 + (22 if progress is not None else 0)
    lay = layer((w + 20, h + 20)); d = ImageDraw.Draw(lay)
    d.rounded_rectangle((0, 0, w, h), 14, fill=A(C['Ink'], 0.86))
    kw = keycap(d, 14, 9, key, kh)
    d.text((14 + kw + 16, 29), label, font=f, fill=C['Starlight'], anchor='lm')
    if progress is not None:
        bx0, bx1, by = 14, w - 14, 62
        d.rounded_rectangle((bx0, by, bx1, by + 12), 6, fill=C['Slate'])
        d.rounded_rectangle((bx0, by, bx0 + (bx1 - bx0) * progress, by + 12), 6, fill=C['GoGreen'])
        for t in range(1, 10):                           # gauge ticks
            x = bx0 + (bx1 - bx0) * t / 10
            d.line((x, by + 2, x, by + 10), fill=A(C['Ink'], 0.5), width=2)
    return lay

def teletype(text, width, danger=False, typed=1.0):
    """A notice as a strip of teletype tape: torn ends, Courier caps, an orange (or red + triangle) edge."""
    f = courier(27); h = 56
    lay = layer((width + 20, h + 20)); d = ImageDraw.Draw(lay)
    zig = 8
    right = [(width - (10 if (i // zig) % 2 else 0), i) for i in range(0, h + 1, zig)]
    left = [((10 if (i // zig) % 2 else 0), i) for i in range(h, -1, -zig)]
    d.polygon([(10, 0), (width - 10, 0)] + right + [(width - 10, h), (10, h)] + left, fill=C['Starlight'])
    edge = C['HazardRed'] if danger else C['Orange']
    d.rectangle((10, 0, width - 10, 6), fill=edge)
    x = 30
    if danger:
        triangle(d, x + 14, h / 2 + 2, 15, C['HazardRed']); x += 40
    shown = text[:max(0, int(len(text) * typed))]
    d.text((x, h / 2 + 3), shown, font=f, fill=C['Ink'], anchor='lm')
    if typed < 1.0:
        cx = x + tw(d, shown, f) + 4
        d.rectangle((cx, h / 2 - 10, cx + 14, h / 2 + 14), fill=C['Ink'])
    return lay

def dymo(text, tape, chip=None, size=30):
    """Dymo embossed label tape: coloured tape, raised Starlight caps, a little highlight on each letter."""
    f = nunito(size, 'Black'); dummy = ImageDraw.Draw(layer((10, 10)))
    spaced = text
    tx = tw(dummy, spaced, f)
    w = tx + 60 + (44 if chip else 0); h = int(size * 1.75)
    lay = layer((w + 20, h + 20)); d = ImageDraw.Draw(lay)
    d.rounded_rectangle((0, 0, w, h), 6, fill=tape)
    d.line((6, 4, w - 6, 4), fill=A((255, 255, 255), 0.25), width=2)
    d.line((6, h - 4, w - 6, h - 4), fill=A(C['Ink'], 0.25), width=2)
    for x in (12, w - 12):                               # cut ends
        d.ellipse((x - 3, h / 2 - 3, x + 3, h / 2 + 3), fill=A(C['Ink'], 0.3))
    x = 30
    if chip:
        d.rounded_rectangle((x, h / 2 - 14, x + 28, h / 2 + 14), 6, fill=C['Starlight'])
        d.rounded_rectangle((x + 4, h / 2 - 10, x + 24, h / 2 + 10), 4, fill=chip)
        x += 44
    d.text((x + 1, h / 2 + 2), spaced, font=f, fill=A(C['Ink'], 0.35), anchor='lm')
    d.text((x, h / 2), spaced, font=f, fill=C['Starlight'], anchor='lm')
    return lay

def placard(lines, width):
    """The seated pilot's key list as a walnut placard: chrome screws, engraved Starlight text, key caps."""
    f = nunito(25, 'ExtraBold'); lh = 40; pad = 22
    h = pad * 2 + 30 + lh * len(lines)
    lay = layer((width + 20, h + 20)); d = ImageDraw.Draw(lay)
    d.rounded_rectangle((0, 0, width, h), 12, fill=C['Walnut'], outline=C['Ink'], width=3)
    for gy in range(14, h - 10, 9):                       # veneer grain
        d.line((14, gy, width - 14, gy + ((gy * 7) % 5) - 2), fill=A(C['Ink'], 0.10), width=2)
    for sx, sy in ((14, 14), (width - 14, 14), (14, h - 14), (width - 14, h - 14)):
        d.ellipse((sx - 7, sy - 7, sx + 7, sy + 7), fill=C['Chrome'], outline=C['Ink'], width=1)
        d.line((sx - 4, sy, sx + 4, sy), fill=C['Slate'], width=2)
    d.text((pad + 10, pad - 2), 'PILOT  ·  MANUAL', font=righteous(22), fill=C['Starlight'])
    y = pad + 32
    for keys, label in lines:
        x = pad + 10
        for k in keys:
            x += keycap(d, x, y, k, 30) + 6
        d.text((x + 6, y + 15), label, font=f, fill=A(C['Ink'], 0.5), anchor='lm')
        d.text((x + 5, y + 14), label, font=f, fill=C['Starlight'], anchor='lm')
        y += lh
    return lay

def corner_peek(size=150):
    """Bottom-right "the manifest changed" corner: a dog-eared clipboard corner with an [M] cap and a pencil tick."""
    lay = layer((size + 60, size + 60)); d = ImageDraw.Draw(lay)
    d.rounded_rectangle((20, 30, size + 90, size + 90), 18, fill=C['Walnut'], outline=C['Ink'], width=3)
    d.polygon([(38, 52), (size + 60, 52), (size + 60, size + 60), (38, size + 60)], fill=C['Starlight'])
    d.polygon([(38, 52), (78, 52), (38, 92)], fill=C['Cream'], outline=C['Ink'])
    for i in range(4):
        d.line((56, 96 + i * 18, size + 30, 96 + i * 18), fill=C['Regolith'], width=3)
    check(d, size - 6, 78, 34, C['GoGreen'], 7)
    keycap(d, 50, 112, 'M', 40)
    return lay

# ---------------------------------------------------------------------------------------------------------- clipboard
def clipboard_flat():
    W, H = 1100, 1480
    img = layer((W + 160, H + 40)); d = ImageDraw.Draw(img)
    # board
    d.rounded_rectangle((20, 40, W, H), 46, fill=C['Walnut'], outline=C['Ink'], width=5)
    for gy in range(70, H - 20, 13):
        d.line((40, gy, W - 20, gy + ((gy * 13) % 7) - 3), fill=A(C['Ink'], 0.09), width=3)
    # index tabs on the right edge, behind the paper
    tabs = [('MANIFEST', C['Starlight'], C['Ink']), ('CHECKLIST', C['Teal'], C['Starlight']), ('ORDERS', C['Slate'], C['Starlight'])]
    for i, (label, fill, ink) in enumerate(tabs):
        y0 = 300 + i * 200
        d.rounded_rectangle((W - 120, y0, W + 70, y0 + 170), 20, fill=fill, outline=C['Ink'], width=4)
        t = layer((170, 60)); td = ImageDraw.Draw(t)
        td.text((85, 30), label, font=righteous(30), fill=ink, anchor='mm')
        t = t.rotate(-90, expand=True)
        img.alpha_composite(t, (W + 6, y0 + 0))
    # under-sheets and paper
    for k, off in enumerate((24, 12)):
        d.rectangle((86 + off, 150 + off, W - 66 + off * 0.3, H - 70 + off * 0.2), fill=C['Cream'], outline=A(C['Ink'], 0.4), width=2)
    P0, P1 = (80, 140), (W - 70, H - 80)
    d.rectangle((*P0, *P1), fill=C['Starlight'], outline=A(C['Ink'], 0.5), width=2)
    # header band
    d.rectangle((P0[0], 250, P1[0], 352), fill=C['Orange'])
    gibby_badge(d, 160, 301, 40)
    d.text((216, 262), 'GOPHER SPACELINES', font=righteous(46), fill=C['Starlight'])
    d.text((218, 314), 'FLIGHT MANIFEST  ·  FORM GS-7  ·  KEEP THIS CLIPBOARD DRY', font=courier(22), fill=C['Ink'])
    x0 = P0[0] + 36; xr = P1[0] - 36
    y = 372
    d.text((x0, y), 'DEPOT RUN 001  ·  MIXED  ·  TO GIBBY\'S ORBITAL DEPOT', font=courier(26), fill=C['Ink']); y += 36
    d.text((x0, y), 'PHASE: BOARDING        DOCK CLOCK  2:14', font=courier(26), fill=C['Ink'])
    d.text((xr, y - 18), 'OPEN', font=righteous(40), fill=C['Teal'], anchor='ra')
    y += 52
    rule = C['Regolith']
    def section(title, right):
        nonlocal y
        d.text((x0, y), title, font=righteous(34), fill=C['Teal'])
        d.text((xr, y + 6), right, font=courier(26), fill=C['Ink'], anchor='ra')
        y += 46
        d.line((x0, y, xr, y), fill=C['Ink'], width=3); y += 8
    def row(idc, name, where, state, note=None, mood=None, strike=False):
        nonlocal y
        f = courier(26, bold=False); fb = courier(26)
        d.text((x0 + 52, y + 8), idc, font=fb, fill=C['Ink'])
        d.text((x0 + 152, y + 8), name, font=f, fill=C['Ink'])
        d.text((x0 + 590, y + 8), where, font=f, fill=C['Ink'])
        bx = x0
        if state == 'done':
            d.rectangle((bx, y + 10, bx + 30, y + 40), outline=C['Ink'], width=3); check(d, bx + 2, y - 4, 40, C['GoGreen'], 8)
        elif state == 'open':
            d.rectangle((bx, y + 10, bx + 30, y + 40), outline=C['Ink'], width=3)
        elif state == 'bad':
            triangle(d, bx + 15, y + 26, 17, C['HazardRed'])
        if mood:
            mood_face(d, xr - 24, y + 26, 18, mood)
        if note:
            d.text((x0 + 722, y + 2), note, font=kalam(30), fill=C['Slate'])
        if strike:
            d.line((x0 + 48, y + 30, x0 + 720, y + 24), fill=C['HazardRed'], width=5)
        y += 52
        d.line((x0, y, xr, y), fill=rule, width=2)
    section('CARGO', '2 / 3 IN HOLD')
    row('C-01', 'Standard crate', 'hold', 'done')
    stamp_y = y
    row('C-02', 'Fragile  THIS WAY UP', 'hold', 'done')
    row('C-03', 'Heavy  (2 to lift)', 'dock', 'open', note='help!')
    y += 18
    section('BAGS', '3 / 4 IN RACK')
    row('L-01', "Ploom's hatbox", 'rack', 'done')
    row('L-02', "Vandersnoot's golf bag", 'rack', 'done')
    row('L-03', "Kowalski's suitcase", 'aisle', 'open', note='loose')
    row('L-04', "Fitch's trunk", 'rack', 'done')
    y += 18
    section('PASSENGERS', '2 / 4 BELTED')
    row('P-01', 'Mrs. Dorothy Ploom', '1A belt', 'done', mood='Happy')
    row('P-02', 'Mr. Chet Vandersnoot', '2B seat', 'open', note='belt!', mood='Uneasy')
    row('P-03', 'Bev Kowalski', 'gate', 'open', note='slow', mood='Fine')
    row('P-04', 'Dr. Ambrose Fitch', '1B belt', 'done', note='not 3A', mood='Upset')
    # stamp: DAMAGED on the fragile line
    st = layer((196, 64)); sd = ImageDraw.Draw(st)
    sd.rounded_rectangle((4, 4, 192, 60), 8, outline=C['HazardRed'], width=5)
    sd.text((98, 33), 'DAMAGED', font=righteous(32), fill=C['HazardRed'], anchor='mm')
    st = st.rotate(7, expand=True, resample=Image.BICUBIC); st.putalpha(st.split()[3].point(lambda v: int(v * 0.85)))
    img.alpha_composite(st, (x0 + 712, stamp_y - 26))
    # footer
    y = P1[1] - 120
    d.line((x0, y, xr, y), fill=C['Ink'], width=3)
    d.text((x0, y + 18), 'MANIFEST 4   ·   SIGNED: ___________', font=courier(28), fill=C['Ink'])
    d.text((x0 + 404, y + 4), 'Kip', font=kalam(44), fill=C['Slate'])
    d.text((xr, y + 22), 'p. 1 / 3', font=courier(24, False), fill=C['Ink'], anchor='ra')
    # chrome clip with the Gibby badge
    d.rounded_rectangle((W / 2 - 230, 70, W / 2 + 230, 210), 30, fill=C['Chrome'], outline=C['Ink'], width=5)
    d.rounded_rectangle((W / 2 - 200, 92, W / 2 + 200, 120), 12, fill=(235, 240, 245))
    d.rounded_rectangle((W / 2 - 120, 18, W / 2 + 120, 96), 30, fill=C['Chrome'], outline=C['Ink'], width=5)
    d.ellipse((W / 2 - 40, 30, W / 2 + 40, 84), fill=C['Slate'], outline=C['Ink'], width=4)
    gibby_badge(d, W / 2, 160, 34)
    return img

def mock_clipboard():
    base = bg(CABIN, C['Cream'])
    # the world dims a little behind the clipboard (depth of field stand-in)
    blur = base.resize((480, 270)).filter(ImageFilter.GaussianBlur(3)).resize(base.size)
    base = Image.blend(base, blur, 0.65)
    base.alpha_composite(Image.new('RGBA', base.size, A(C['Ink'], 0.18)))
    flat = clipboard_flat()
    quad = [(600, 34), (1400, 62), (1452, 1050), (536, 1050)]        # lifted, tilted toward the eye
    warped = warp(flat, quad, base.size)
    shadow_under(base, warped, (18, 26), 40, 0.5)
    base.alpha_composite(warped)
    d = ImageDraw.Draw(base)
    # left glove holding the board's edge (suit trim, simple shapes)
    suit, glove = hx('#2E5AAE'), C['Starlight']                      # Cobalt suit, Starlight trim glove (EVA_Brief s.22)
    d.polygon([(330, 1080), (470, 1080), (575, 880), (470, 845)], fill=suit, outline=C['Ink'], width=5)       # sleeve
    d.polygon([(458, 842), (585, 885), (572, 912), (445, 868)], fill=C['Starlight'], outline=C['Ink'], width=4)  # cuff
    d.ellipse((478, 700, 592, 872), fill=glove, outline=C['Ink'], width=5)                                    # palm
    d.rounded_rectangle((548, 706, 628, 748), 21, fill=glove, outline=C['Ink'], width=5)                      # thumb on the board
    for fy in (770, 800, 830):
        d.arc((470, fy - 20, 520, fy + 20), 100, 260, fill=C['Regolith'], width=4)                           # finger seams
    # small hints strip at the bottom centre while the clipboard is up
    hint = layer((900, 80)); hd = ImageDraw.Draw(hint)
    hd.rounded_rectangle((0, 0, 880, 64), 32, fill=A(C['Ink'], 0.86))
    x = 22
    for k, lab in (('M', 'put away'), ('LMB', 'next page'), ('RMB', 'back'), ('E', 'put away and use')):
        x += keycap(hd, x, 12, k, 40) + 10
        hd.text((x, 32), lab, font=nunito(26, 'ExtraBold'), fill=C['Starlight'], anchor='lm'); x += tw(hd, lab, nunito(26, 'ExtraBold')) + 26
    base.alpha_composite(hint, ((1920 - 880) // 2 + 40, 1006))
    # callouts (mockup only)
    note(base, (1530, 210), 'Index tabs: MANIFEST / CHECKLIST / ORDERS\n(LMB, RMB flip the page)')
    note(base, (1530, 560), 'Live rows: a pencil tick draws in,\na red stamp lands, a row is struck\n(scritch sound, every machine the same)')
    note(base, (60, 240), 'M: raise / lower (0.25 s).\nWalk and look while reading;\nno crosshair, no use prompt')
    note(base, (60, 520), 'World blurs and dims a\nlittle behind the board')
    save(base, 'UI_Clipboard_Mockup')

def note(base, xy, text):
    d = ImageDraw.Draw(base); f = nunito(22, 'Bold')
    lines = text.split('\n'); w = max(tw(d, l, f) for l in lines) + 30; h = 30 * len(lines) + 20
    x, y = xy
    x = min(x, base.width - w - 16)
    d.rounded_rectangle((x, y, x + w, y + h), 10, fill=A(C['DeepSpace'], 0.9), outline=C['SignalBlue'], width=2)
    for i, l in enumerate(lines):
        d.text((x + 15, y + 10 + i * 30), l, font=f, fill=C['Chrome'])

# ---------------------------------------------------------------------------------------------------------- prompts
def next_step_chip(text, count):
    """The Next step after its first 6 s: a small one-line ticket, top centre."""
    f = nunito(26, 'ExtraBold'); dummy = ImageDraw.Draw(layer((10, 10)))
    stub = 52; w = stub + 22 + tw(dummy, text, f) + 18 + tw(dummy, count, f) + 22; h = 50
    lay = layer((w + 20, h + 20)); d = ImageDraw.Draw(lay)
    d.rounded_rectangle((0, 0, w, h), 12, fill=C['Cream'], outline=C['Ink'], width=3)
    d.rounded_rectangle((0, 0, stub, h), 12, fill=C['Orange'], outline=C['Ink'], width=3)
    d.rectangle((stub - 12, 3, stub, h - 3), fill=C['Orange'])
    for y in range(8, h - 6, 10):
        d.ellipse((stub - 3, y, stub + 3, y + 6), fill=C['Ink'])
    diamond(d, stub / 2, h / 2, 13, C['SignalBlue'], C['Ink'])
    d.text((stub + 22, h / 2), text, font=f, fill=C['Ink'], anchor='lm')
    d.text((w - 22, h / 2), count, font=f, fill=C['Teal'], anchor='rm')
    return lay

def crosshair(base):
    d = ImageDraw.Draw(base)
    d.ellipse((953, 533, 967, 547), outline=C['Ink'], width=5); d.ellipse((954, 534, 966, 546), outline=C['Starlight'], width=3)

def caption(base, text):
    d = ImageDraw.Draw(base); f = nunito(24, 'Bold')
    w = tw(d, text, f) + 30
    d.rounded_rectangle((30, 1080 - 70, 30 + w, 1080 - 26), 10, fill=A(C['DeepSpace'], 0.9), outline=C['SignalBlue'], width=2)
    d.text((45, 1080 - 48), text, font=f, fill=C['Chrome'], anchor='lm')

def mock_quiet():
    # A typical moment: the Next step chip and the use prompt. Nothing else.
    base = bg(HOLD, C['Cream'])
    chip = next_step_chip('Load the crates into the hold', '2/3')
    put(base, chip, ((1920 - chip.width) // 2, 22))
    crosshair(base)
    up = use_prompt('E', 'Lift: Heavy crate (needs two)')
    put(base, up, ((1920 - up.width) // 2 + 10, 578))
    caption(base, 'Mockup: a typical moment. Two things on screen; the strips, PA and notices are all quiet.')
    save(base, 'UI_Quiet_Play')
    # The busiest allowed moment: the step just changed (full ticket, 6 s), one message, the prompt with its hold bar.
    base = bg(HOLD, C['Cream'])
    t = next_step_ticket([["Hold ", ('E',), " on the green READY button (back of the hold, starboard wall)"]], 1180)
    put(base, t, ((1920 - 1180) // 2, 22))
    tt = teletype('C-02 FRAGILE KNOCKED. DENTED. -150 CR ON DELIVERY', 900, danger=True)
    put(base, tt, ((1920 - 900) // 2, 22 + t.height + 4))
    crosshair(base)
    up = use_prompt('E', 'Ready to launch (hold)', progress=0.55)
    put(base, up, ((1920 - up.width) // 2 + 10, 578))
    cp = corner_peek()
    put(base, cp, (1920 - cp.width, 1080 - cp.height))
    caption(base, 'Mockup: the most ever on screen at once. Step just changed (6 s), one message, the prompt, a manifest peek.')
    save(base, 'UI_Quiet_Busiest')

def put(base, lay, xy):
    full = layer(base.size); full.alpha_composite(lay, (int(xy[0]), int(xy[1])))
    shadow_under(base, full, (0, 6), 10, 0.35); base.alpha_composite(full)

# ---------------------------------------------------------------------------------------------------------- kit sheet
def mock_kit():
    base = Image.new('RGBA', (1920, 1080), C['StationPanel'] + (255,))
    d = ImageDraw.Draw(base)
    d.rectangle((0, 0, 1920, 110), fill=C['Orange'])
    gibby_badge(d, 70, 55, 38)
    d.text((126, 24), 'GOPHER SPACELINES  UI KIT', font=righteous(56), fill=C['Starlight'])
    d.text((1880, 40), 'Docs/UI_Plan.md  ·  mockup, not an asset', font=nunito(24, 'Bold'), fill=C['Ink'], anchor='ra')
    def label(x, y, t):
        d.text((x, y), t, font=righteous(24), fill=C['Teal'])
    # fonts
    label(40, 130, 'TYPE')
    d.text((40, 165), 'Righteous: headers, signs, stamps', font=righteous(36), fill=C['Ink'])
    d.text((40, 212), 'Nunito ExtraBold: every HUD line, readable at a glance', font=nunito(30, 'ExtraBold'), fill=C['Ink'])
    d.text((40, 255), 'COURIER PRIME: TYPED FORMS, TELETYPE NOTICES', font=courier(28), fill=C['Ink'])
    d.text((40, 293), 'Kalam: pencil notes on the clipboard', font=kalam(34), fill=C['Slate'])
    # key caps
    label(1000, 130, 'KEY CAPS (Hi-Vis = you can use this)')
    x = 1000
    for k in ('E', 'M', 'Space', 'LMB', 'Shift', 'R'):
        x += keycap(d, x, 172, k, 48) + 16
    # ticket
    label(40, 350, 'NEXT STEP TICKET')
    t = next_step_ticket([["Hold ", ('E',), " on the green READY button"]], 860)
    put(base, t, (40, 385))
    label(1000, 260, 'PA CAPTION')
    put(base, pa_caption('"Please remain buckled. We mean it."', 860), (1000, 295))
    # use prompts
    label(1000, 400, 'USE PROMPT (+ hold gauge)')
    put(base, use_prompt('E', 'Buckle in: Mrs. Ploom'), (1000, 435))
    put(base, use_prompt('E', 'Ready to launch (hold)', progress=0.7), (1000, 515))
    # teletype
    label(40, 520, 'NOTICE TAPE (types on, 14 chars per 0.1 s)')
    put(base, teletype('BOARDING CLOSES IN 30 S', 860), (40, 555))
    put(base, teletype('HULL BREACH: CARGO HOLD', 860, danger=True), (40, 625))
    # dymo
    label(1000, 625, 'DYMO STRIPS (held tool, suit wrist)')
    put(base, dymo('TAPE 3/4', C['Slate']), (1000, 660))
    put(base, dymo('EXTINGUISHER 2.1 S', C['Orange']), (1230, 660))
    put(base, dymo('ADRIFT  BEACON 0:57', C['HazardRed'], chip=hx('#9C2335')), (1000, 735))
    label(1000, 815, 'TOOL TAG (over the job)')
    tag = dymo('MALLET 2/5', C['Slate'], size=26)
    put(base, tag, (1080, 855))
    d.line((1080 + tag.width / 2 - 10, 855 + tag.height - 20, 1080 + tag.width / 2 - 10, 960), fill=C['Ink'], width=3)
    diamond(d, 1080 + tag.width / 2 - 10, 965, 9, C['HiVis'], C['Ink'])
    # placard
    label(40, 700, 'PILOT PLACARD (bottom left, seated)')
    put(base, placard([(('W', 'S'), 'pitch'), (('A', 'D'), 'bank'), (('Shift',), 'throttle up'), (('Space',), 'leave the seat')], 560), (40, 735))
    # clipboard marks
    label(660, 700, 'CLIPBOARD MARKS')
    yy = 745
    d.rectangle((660, yy, 692, yy + 32), outline=C['Ink'], width=3); check(d, 662, yy - 12, 42, C['GoGreen'], 8)
    d.text((710, yy), 'done (tick draws in)', font=nunito(24, 'Bold'), fill=C['Ink'])
    yy += 50; d.rectangle((660, yy, 692, yy + 32), outline=C['Ink'], width=3)
    d.text((710, yy), 'still to do', font=nunito(24, 'Bold'), fill=C['Ink'])
    yy += 50; triangle(d, 676, yy + 18, 18, C['HazardRed']); d.line((700, yy + 18, 960, yy + 14), fill=C['HazardRed'], width=5)
    d.text((710, yy + 26), 'forfeit / left behind', font=nunito(24, 'Bold'), fill=C['Ink'])
    yy += 70
    for i, m in enumerate(('Happy', 'Fine', 'Uneasy', 'Upset', 'Furious')):
        mood_face(d, 680 + i * 52, yy + 18, 18, m)
    d.text((660, yy + 44), 'mood stickers (existing)', font=nunito(22, 'Bold'), fill=C['Ink'])
    cp = corner_peek(120)
    label(1560, 815, 'MANIFEST CHANGED (screen corner)')
    put(base, cp, (1920 - cp.width, 1080 - cp.height))
    save(base, 'UI_Kit_Sheet')

if __name__ == '__main__':
    os.makedirs(OUT, exist_ok=True)
    mock_clipboard(); mock_quiet(); mock_kit()
