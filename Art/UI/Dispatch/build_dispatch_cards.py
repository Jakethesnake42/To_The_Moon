"""S3, the Gibby Dispatch Console: the flip cards' base texture and review samples (Docs/Art/Brief_DispatchConsole.md
section 3; Docs/SwitchOn_Plan.md section 6.2).

  python Art/UI/Dispatch/build_dispatch_cards.py

Writes:
  Art/UI/Dispatch/T_Dispatch_CardBase.png  720 x 800 (20 px per cm, the card 36 x 40 cm), RGB, sRGB. The code draws it
      first into each card's UCanvasRenderTarget2D, then the text. It holds: the Starlight face, the empty header band
      (0-7 cm, closed by an Ink rule; the code fills it with the key's colour), the Ink rule at 12.2 cm (0.15 cm), faint
      Station Panel rules at the other row edges (16.5, 21.0, 29.0), the field band's 0.3 cm Ink frame (30-36 cm), and
      the footer GIBBY DISPATCH . SUBJECT TO CHANGE WITHOUT NOTICE (cap 0.8 cm, 37.5-39.5).
      For a LOCKED card the code draws the base tinted by Station Panel / Starlight (LOCKED_TINT below), so the rules
      and the footer stay.
  Art/UI/Dispatch/Samples/Card_*.png  review samples only (never imported): the brief's layout drawn the way the code
      must draw it (rows below, left at 1.6 cm, centred in each box, shrink to 80 % then "..."), in Nunito (the U1
      font; the engine font until then is wider or narrower: the code applies the same rule to whatever it draws),
      at the brief's brightness (selected 1.0, unselected 0.7, locked 0.6, applied in linear light). The console
      render in build_dispatch.py puts them on the card faces.
  Art/FirstPlayable/Renders/63_DispatchCards.png and _Gray.png: the sheet (the states and the longest-line tests),
      with the fit report printed for each line.

Row boxes (cm from the card top), BOXES below; text sizes are cap heights. Deterministic.
Import: Art/UI/Dispatch/import_dispatch.py (headless), the base into /Game/Art/FirstPlayable/Textures/Dispatch.
"""
import importlib.util
import os

from PIL import Image, ImageDraw, ImageOps

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
RENDERS = os.path.join(ROOT, 'Art', 'FirstPlayable', 'Renders')
SAMPLES = os.path.join(HERE, 'Samples')
_spec = importlib.util.spec_from_file_location('build_vitals_hud', os.path.join(HERE, '..', 'HUD', 'build_vitals_hud.py'))
VH = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(VH)
nunito, righteous, save = VH.nunito, VH.righteous, VH.save

C = {k: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) for k, v in {
    'Starlight': 'FFF6D8', 'Ink': '1B1B1F', 'HullCream': 'F4EAD5', 'PanelSlate': '4A5266', 'CabinTeal': '1F7A8C',
    'ShuttleOrange': 'FF7A2F', 'HazardRed': 'E63946', 'StationPanel': 'D9D4C7', 'Regolith': 'BFC0C9',
    'GoGreen': '2EC4B6', 'SignalBlue': '3A86FF'}.items()}
PX = 20                                   # px per cm
W, H = 36 * PX, 40 * PX                   # 720 x 800
X0 = 1.6                                  # text left (cm)
X1 = 36 - 1.6                             # text right limit (cm)
MIN_SCALE = 0.8
BOXES = {'header': (0.0, 7.0), 'name': (7.5, 12.0), 'aboard': (12.5, 16.5), 'pay': (16.5, 21.0),
         'advice1': (21.0, 25.0), 'advice2': (25.0, 29.0), 'field': (30.0, 36.0), 'footer': (37.5, 39.5)}
CAPS = {'header': 4.2, 'name': 2.2, 'aboard': 1.8, 'pay': 2.4, 'advice': 1.8, 'field': 1.8, 'footer': 0.8,
        'banner': 2.0, 'unlock': 1.8}
ICON = 2.4                                # the aboard and crew icons (cm), with a 0.6 cm gap to the text
KEYS = {'FREIGHT': ('PanelSlate', 'HullCream'), 'PASSENGERS': ('CabinTeal', 'HullCream'), 'COMBO': ('ShuttleOrange', 'Ink')}
LOCKED_TINT = tuple(round(a / b, 3) for a, b in zip(C['StationPanel'], C['Starlight']))
FIT = []


def cm(v):
    return int(round(v * PX))


def cap_font(cap_cm, weight=800):
    """Nunito at the size whose cap height (the H) is cap_cm."""
    probe = nunito(200, weight)
    b = probe.getbbox('H')
    k = 200 / (b[3] - b[1])
    return nunito(max(4, int(round(cap_cm * PX * k))), weight)


def fit_line(d, s, cap_cm, weight, x0_cm, x1_cm, yc_cm, fill, row):
    """The brief's rule: left at x0, the cap centred on yc, shrink to fit down to 80 %, then end in '...'."""
    max_w = cm(x1_cm) - cm(x0_cm)
    f = cap_font(cap_cm, weight)
    w = d.textlength(s, font=f)
    scale, out = 1.0, s
    if w > max_w:
        scale = max(MIN_SCALE, max_w / w)
        f = cap_font(cap_cm * scale, weight)
        while d.textlength(s, font=f) > max_w and scale - 0.01 >= MIN_SCALE:     # whole-pixel font sizes round up
            scale -= 0.01
            f = cap_font(cap_cm * scale, weight)
        if d.textlength(s, font=f) > max_w:
            n = len(s)
            while n > 1 and d.textlength(s[:n].rstrip() + '...', font=f) > max_w:
                n -= 1
            out = s[:n].rstrip() + '...'
    b = f.getbbox('H')
    cap_px = b[3] - b[1]
    base = cm(yc_cm) + cap_px / 2
    d.text((cm(x0_cm), base), out, font=f, fill=fill, anchor='ls')
    w_out = d.textlength(out, font=f)
    FIT.append(f'{row:8s} "{s}" ({len(s)} chars): {w:.0f} px at 100 % for {max_w} px -> '
               f'{"fits" if scale == 1.0 else f"shrunk to {scale * 100:.0f} %"}'
               f'{", ends in ..." if out != s else ""}; drawn {w_out:.0f} px, right edge {cm(x0_cm) + w_out:.0f} <= {cm(x1_cm)}')
    return out


def base():
    img = Image.new('RGB', (W, H), C['Starlight'])
    d = ImageDraw.Draw(img)
    d.rectangle([0, cm(7.0) - 2, W, cm(7.0)], fill=C['Ink'])                       # the header band's lower edge
    d.rectangle([cm(X0), cm(12.2) - 1, cm(X1), cm(12.2) + 2], fill=C['Ink'])       # the printed rule, 0.15 cm
    for y in (16.5, 21.0, 29.0):                                                   # faint row edges
        d.rectangle([cm(X0), cm(y) - 1, cm(X1), cm(y)], fill=C['StationPanel'])
    d.rectangle([cm(0.6), cm(30.0), cm(35.4), cm(36.0)], outline=C['Ink'], width=cm(0.3))   # the field band's frame
    f = cap_font(CAPS['footer'], 700)
    d.text((W / 2, cm(38.5) + (f.getbbox('H')[3] - f.getbbox('H')[1]) / 2),
           'GIBBY DISPATCH \u00b7 SUBJECT TO CHANGE WITHOUT NOTICE', font=f, fill=C['Ink'], anchor='ms')
    return img


# ---------------------------------------------------------------- icons (Ink line art, 2.4 cm boxes)
def icon(d, kind, x_cm, yc_cm, col):
    s = cm(ICON)
    x, y = cm(x_cm), cm(yc_cm) - s // 2
    w = max(3, s // 14)
    if kind in ('crate', 'both'):
        k = 0.62 if kind == 'both' else 1.0
        cs = int(s * k)
        cy = y + s - cs
        d.rectangle([x, cy, x + cs, cy + cs], outline=col, width=w)
        d.line([x, cy, x + cs, cy + cs], fill=col, width=w)
        d.line([x + cs, cy, x, cy + cs], fill=col, width=w)
    if kind in ('seat', 'both'):
        k = 0.7 if kind == 'both' else 1.0
        ox = x + (s - int(s * k)) if kind == 'both' else x
        ss = int(s * k)
        oy = y + s - ss
        d.line([ox + ss * 0.25, oy, ox + ss * 0.25, oy + ss * 0.7], fill=col, width=w)          # the back
        d.line([ox + ss * 0.25, oy + ss * 0.7, ox + ss * 0.9, oy + ss * 0.7], fill=col, width=w)  # the pan
        d.line([ox + ss * 0.8, oy + ss * 0.7, ox + ss * 0.8, oy + ss], fill=col, width=w)        # the leg
        d.line([ox + ss * 0.3, oy + ss * 0.7, ox + ss * 0.3, oy + ss], fill=col, width=w)
    if kind.startswith('crew'):
        n = int(kind[4:])
        r = s * (0.2 if n <= 2 else 0.14)                 # heads with shoulders; 3-4 in two rows of two
        rows = [list(range(n))] if n <= 2 else [[0, 1], list(range(2, n))]
        for ri, row in enumerate(rows):
            m_ = len(row)
            yt = y + (s * 0.12 if n <= 2 else s * (0.02 + 0.5 * ri))
            pitch = (s - 2.6 * r) / max(1, 1 if n > 2 else m_ - 1)
            x_ = x + 1.3 * r if (m_ > 1 or n > 2) else x + s / 2
            for k in range(m_):
                cx = x_ + k * pitch
                d.ellipse([cx - r, yt, cx + r, yt + 2 * r], fill=col)
                d.pieslice([cx - r * 1.3, yt + 2.15 * r, cx + r * 1.3, yt + 4.75 * r], 180, 360, fill=col)


def tri(d, x_cm, yc_cm, size_cm, col, w):
    s = cm(size_cm)
    x, y = cm(x_cm), cm(yc_cm)
    pts = [(x + s / 2, y - s * 0.45), (x + s, y + s * 0.42), (x, y + s * 0.42)]
    d.line(pts + [pts[0]], fill=col, width=w, joint='curve')
    d.line([x + s / 2, y - s * 0.15, x + s / 2, y + s * 0.15], fill=col, width=w)
    d.ellipse([x + s / 2 - w * 0.6, y + s * 0.24, x + s / 2 + w * 0.6, y + s * 0.24 + w * 1.2], fill=col)


def check_disc(d, x_cm, yc_cm, size_cm):
    s = cm(size_cm)
    x, y = cm(x_cm), cm(yc_cm) - s // 2
    d.ellipse([x, y, x + s, y + s], fill=C['GoGreen'], outline=C['Ink'], width=3)
    d.line([x + s * 0.25, y + s * 0.52, x + s * 0.44, y + s * 0.72, x + s * 0.76, y + s * 0.3], fill=C['Ink'],
           width=max(3, s // 9), joint='curve')


def diamond(d, x_cm, yc_cm, size_cm, col):
    s = cm(size_cm)
    x, y = cm(x_cm), cm(yc_cm)
    d.polygon([(x + s / 2, y - s / 2), (x + s, y), (x + s / 2, y + s / 2), (x, y)], fill=col, outline=C['Ink'])


def mid(box):
    return (BOXES[box][0] + BOXES[box][1]) / 2


def card(c):
    """c: key, name, aboard, pay, advice (1-2 lines), crew (1-4), field (None / 'light' / 'field'), state
    ('selected' / 'unselected' / 'locked'), unlock (the locked line)."""
    img = base()
    locked = c['state'] == 'locked'
    if locked:
        img = Image.merge('RGB', [ch.point(lambda v, t=t: int(round(v * t))) for ch, t in zip(img.split(), LOCKED_TINT)])
    d = ImageDraw.Draw(img)
    band, txt = (('Regolith', 'Ink') if locked else KEYS[c['key']])
    d.rectangle([0, 0, W, cm(7.0) - 3], fill=C[band])
    fit_line(d, c['key'], CAPS['header'], 900, X0, X1, mid('header'), C[txt], 'header')
    fit_line(d, c['name'], CAPS['name'], 800, X0, X1, mid('name'), C['Ink'], 'name')
    kind = {'FREIGHT': 'crate', 'PASSENGERS': 'seat', 'COMBO': 'both'}[c['key']]
    icon(d, kind, X0, mid('aboard'), C['Ink'])
    fit_line(d, c['aboard'], CAPS['aboard'], 600, X0 + ICON + 0.6, X1, mid('aboard'), C['Ink'], 'aboard')
    fit_line(d, c['pay'], CAPS['pay'], 800, X0, X1, mid('pay'), C['Ink'], 'pay')
    if locked:
        # the slanted cream banner (the Wish Book COMING SOON look), then the unlock line with a Signal Blue diamond
        # the field band is hidden: the base's frame is painted over in the locked face colour (the code does the same)
        y0, y1 = BOXES['field']
        d.rectangle([cm(0.6) - 1, cm(y0) - 1, cm(35.4) + 1, cm(y1) + 1],
                    fill=tuple(int(round(v * t)) for v, t in zip(C['Starlight'], LOCKED_TINT)))
        ban = Image.new('RGBA', (cm(32), cm(3.4)), C['HullCream'] + (255,))
        bd = ImageDraw.Draw(ban)
        bd.rectangle([0, 0, ban.width - 1, ban.height - 1], outline=C['Ink'], width=3)
        f = cap_font(CAPS['banner'], 900)
        bw = bd.textlength('COMING SOON TO GATE 3', font=f)
        if bw > ban.width - cm(1.6):                  # the banner obeys the card rule too: shrink to fit
            k_ = (ban.width - cm(1.6)) / bw
            FIT.append(f'banner   "COMING SOON TO GATE 3": {bw:.0f} px at cap 2.0 black for {ban.width - cm(1.6)} px -> {k_ * 100:.0f} %')
            f = cap_font(CAPS['banner'] * k_, 900)
        bc = f.getbbox('H')
        bd.text((ban.width / 2, ban.height / 2 + (bc[3] - bc[1]) / 2), 'COMING SOON TO GATE 3', font=f, fill=C['Ink'],
                anchor='ms')
        ban = ban.rotate(3, resample=Image.BICUBIC, expand=True)       # 3 deg: turned, it spans 21.4-26.4 cm (rows 4-5)
        img.paste(ban, ((W - ban.width) // 2, cm(23.9) - ban.height // 2), ban)
        d = ImageDraw.Draw(img)
        diamond(d, X0, 27.7, 1.6, C['SignalBlue'])
        fit_line(d, c['unlock'], CAPS['unlock'], 700, X0 + 2.2, X1, 27.7, C['Ink'], 'unlock')
    else:
        icon(d, f'crew{c["crew"]}', X0, mid('advice1') if len(c['advice']) < 2 else BOXES['advice1'][1], C['Ink'])
        for k, line in enumerate(c['advice']):
            fit_line(d, line, CAPS['advice'], 600, X0 + ICON + 0.6, X1, mid(f'advice{k + 1}'), C['Ink'], f'advice{k + 1}')
        y0, y1 = BOXES['field']
        inner = [cm(0.6) + cm(0.3), cm(y0) + cm(0.3), cm(35.4) - cm(0.3), cm(y1) - cm(0.3)]
        if c['field']:
            d.rectangle(inner, fill=C['HazardRed'])
            tri(d, X0, mid('field'), 3.2, C['HullCream'], 5)
            # hazard pay rides on the band (S1 data: +100 in the field, +40 in the light field). The rule from Review 1:
            # a field line that does not fit one line at full size breaks at the agreed point (area / HAZARD PAY +n),
            # cap 1.8 then 1.5; it never shrinks below 80 % and never runs to a third line
            area = 'ASTEROID AREA' if c['field'] == 'field' else 'LIGHT ASTEROID AREA'
            pay = f'HAZARD PAY +{c.get("hazard", 100 if c["field"] == "field" else 40)}'
            one = f'{area} \u00b7 {pay}'                     # 'ASTEROID AREA . HAZARD PAY +100': 940+ px, so it breaks
            if d.textlength(one, font=cap_font(CAPS['field'], 800)) <= cm(X1) - cm(X0 + 4.0):
                fit_line(d, one, CAPS['field'], 800, X0 + 4.0, X1, mid('field'), C['HullCream'], 'field')
            else:
                fit_line(d, area, CAPS['field'], 800, X0 + 4.0, X1, y0 + 1.75, C['HullCream'], 'field1')
                fit_line(d, pay, 1.5, 800, X0 + 4.0, X1, y1 - 1.65, C['HullCream'], 'field2')
        else:
            d.rectangle(inner, fill=C['StationPanel'])
            check_disc(d, X0, mid('field'), 3.2)
            fit_line(d, 'CLEAR SKIES', CAPS['field'], 800, X0 + 4.0, X1, mid('field'), C['Ink'], 'field')
    k = {'selected': 1.0, 'unselected': 0.7, 'locked': 0.6}[c['state']]
    if k < 1.0:                                       # Brightness, applied in linear light as the material does
        lut = [int(round(255 * ((((v / 255) ** 2.2) * k) ** (1 / 2.2)))) for v in range(256)]
        img = img.point(lut * 3)
    return img


CARDS = {
    'Freight_Selected': dict(key='FREIGHT', name='Gibby Freight 001', aboard='4 crates: 1 fragile, 1 heavy',
                             pay='Pays up to 3,100', advice=['Any crew. Easiest solo.'], crew=1, field=None,
                             state='selected'),
    'Passengers_Unselected': dict(key='PASSENGERS', name='Depot Shuttle 001', aboard='4 passengers and their bags',
                                  pay='Pays up to 3,100', advice=['Best with 2+: someone flies,', 'someone serves.'],
                                  crew=2, field='light', state='unselected'),
    'Combo_Locked': dict(key='COMBO', name='Depot Combo 001', aboard='3 crates and 4 passengers', pay='Pays up to 5,100',
                         advice=[], crew=3, field='field', state='locked', unlock='Fly 1 passenger run first: 0/1'),
    'Combo_Selected': dict(key='COMBO', name='Depot Combo 001', aboard='3 crates and 4 passengers', pay='Pays up to 5,100',
                           advice=['Best with 3-4: the biggest job', 'Gibby has.'], crew=4, field='field',
                           state='selected'),
    'Passengers_Locked': dict(key='PASSENGERS', name='Depot Shuttle 001', aboard='4 passengers and their bags',
                              pay='Pays up to 3,100', advice=[], crew=2, field=None, state='locked',
                              unlock='Fly 1 run first: 0/1'),
    # the longest lines the data rules allow (name 22, aboard 30, advice 2 x 30, pay 20 characters)
    'Longest_Realistic': dict(key='PASSENGERS', name='Gibby Moonlight Cruise', aboard='3 crates, 4 passengers, 1 tuba',
                              pay='Pays up to 1,234,567', advice=['Best with 3-4: the biggest job', 'Gibby has. Bring snacks too!'],
                              crew=4, field='field', state='selected'),
    'Longest_Worst': dict(key='COMBO', name='MMMMMMMMMMMMMMMMMMMMMM', aboard='WWWWWWWWWWWWWWWWWWWWWWWWWWWWWW',
                          pay='MMMMMMMMMMMMMMMMMMMM', advice=['WWWWWWWWWWWWWWWWWWWWWWWWWWWWWW', 'MMMMMMMMMMMMMMMMMMMMMMMMMMMMMM'],
                          crew=3, field='light', state='unselected'),
}


def main():
    b = base()
    save(b, os.path.join(HERE, 'T_Dispatch_CardBase.png'))
    tiles = []
    for nm, c in CARDS.items():
        FIT.append(f'-- {nm}')
        im = card(c)
        save(im, os.path.join(SAMPLES, f'Card_{nm}.png'))
        tiles.append((nm, im))
    print('\n'.join(FIT))
    # the sheet: the base, then every sample, 4 across at half size, labelled
    tw, th = W // 2, H // 2
    sheet = Image.new('RGB', (4 * (tw + 20) + 20, 2 * (th + 50) + 20), (40, 40, 44))
    d = ImageDraw.Draw(sheet)
    lab = nunito(22, 700)
    for k, (nm, im) in enumerate([('T_Dispatch_CardBase', b)] + tiles):
        x, y = 20 + (k % 4) * (tw + 20), 20 + (k // 4) * (th + 50)
        sheet.paste(im.resize((tw, th), Image.LANCZOS), (x, y + 30))
        d.text((x, y + 4), nm, font=lab, fill=(240, 240, 240))
    save(sheet, os.path.join(RENDERS, '63_DispatchCards.png'))
    save(ImageOps.grayscale(sheet), os.path.join(RENDERS, '63_DispatchCards_Gray.png'))
    print(f'LOCKED_TINT (Station Panel / Starlight, sRGB per channel): {LOCKED_TINT}')


if __name__ == '__main__':
    main()
