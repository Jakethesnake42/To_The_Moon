# Dispatch Console card greys from the rendered shots (Tools/Tests/mission/dispatch_shots.sh), gameplay-coder (S3 polish).
# Grey = Rec. 601 luma (PIL "L"). Face = the median of the card's rows 1-5 area (the empty Starlight face dominates);
# text core = the darkest 0.5 % of that area. Targets (Docs/Art/Brief_DispatchConsole.md section 3, Review 2):
# selected 225-245, unselected 200-210, locked 160-180, text cores under 60.
# Bands (Review 3, S3-M1: brightness lifts only the paper): the header band and the field band of the card each 0.9 m shot
# is centred on, as the modal colour (16-level bins, so the band text is left out), with grey and hue. Pass: a band on the
# chosen card within 15 grey and 5 deg of hue of the same band unselected; COMBO's header hue 20-26; red about (200, 40, 50).
#   python Tools/Tests/mission/dispatch_greys.py [shot dir]
import os
import sys
from PIL import Image

SHOTS = sys.argv[1] if len(sys.argv) > 1 else 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/S3'
# (x0, y0, x1, y1) of the rows 1-5 area, inset from the card edge past the border
CLOSE_CENTRE = (540, 230, 740, 360)                     # the card the 0.9 m shot is centred on
CONSOLE = [(512, 306, 590, 352), (601, 306, 679, 352), (690, 306, 768, 352)]   # FREIGHT, PASSENGERS, COMBO from 2.2 m
STATES = {'freight': ('selected', 'unselected', 'locked'), 'combo': ('unselected', 'unselected', 'selected')}
KEYS = ('freight', 'passengers', 'combo')
TARGET = {'selected': (225, 245), 'unselected': (200, 210), 'locked': (160, 180)}


def measure(path, box):
    img = Image.open(path).convert('L').crop(box)
    px = sorted(img.get_flattened_data() if hasattr(img, 'get_flattened_data') else img.getdata())
    return px[len(px) // 2], px[max(0, len(px) // 200)]


def verdict(state, face, core):
    lo, hi = TARGET[state]
    return 'ok' if lo <= face <= hi and core < 60 else 'MISS'


for tag, states in STATES.items():
    for k, key in enumerate(KEYS):
        st = states[k]
        p = os.path.join(SHOTS, f'dispatch_{tag}_card_{key}.png')
        if os.path.isfile(p):
            face, core = measure(p, CLOSE_CENTRE)
            print(f'{tag:8s} {key:10s} {st:10s} 0.9 m: face {face:3d}, text core {core:3d}  {verdict(st, face, core)}')
        p = os.path.join(SHOTS, f'dispatch_{tag}_console.png')
        if os.path.isfile(p):
            face, core = measure(p, CONSOLE[k])
            print(f'{tag:8s} {key:10s} {st:10s} 2.2 m: face {face:3d}, text core {core:3d}  {verdict(st, face, core)}')


import colorsys
HEADER = (545, 187, 735, 215)          # the header band of the centred card (inside the border)
FIELD = (548, 368, 732, 391)           # the field band
BORDER = (530, 240, 534, 350)          # the left border strip


def modal(path, box):
    img = Image.open(path).convert('RGB').crop(box)
    data = list(img.get_flattened_data() if hasattr(img, 'get_flattened_data') else img.getdata())
    bins = {}
    for c in data:
        bins.setdefault((c[0] // 16, c[1] // 16, c[2] // 16), []).append(c)
    top = max(bins.values(), key=len)
    r, g, b = (sum(c[i] for c in top) / len(top) for i in range(3))
    h = colorsys.rgb_to_hsv(r / 255, g / 255, b / 255)[0] * 360.0
    return (round(r), round(g), round(b)), round(0.299 * r + 0.587 * g + 0.114 * b), h, len(top) / len(data)


bands = {}
print()
for tag, states in STATES.items():
    for k, key in enumerate(KEYS):
        p = os.path.join(SHOTS, f'dispatch_{tag}_card_{key}.png')
        if not os.path.isfile(p):
            continue
        for name, box in (('header', HEADER), ('field', FIELD)) + ((('border', BORDER),) if states[k] == 'selected' else ()):
            rgb, grey, hue, share = modal(p, box)
            bands[(tag, key, name)] = (states[k], rgb, grey, hue)
            print(f'{tag:8s} {key:10s} {states[k]:10s} {name:6s} rgb {rgb}, grey {grey:3d}, hue {hue:5.1f} ({share:.0%} of the area)')
print()
for (tag, key, name), (st, rgb, grey, hue) in bands.items():
    if st != 'selected' or name == 'border':
        continue
    ref = [(t, v) for (t, k2, n2), v in bands.items() if k2 == key and n2 == name and v[0] == 'unselected']
    if ref:
        t2, (_, rgb2, grey2, hue2) = ref[0]
        dh = abs((hue - hue2 + 180) % 360 - 180)
        ok = abs(grey - grey2) <= 15 and dh <= 5
        print(f'{key} {name}: chosen {rgb} vs unselected ({t2}) {rgb2}: grey {grey - grey2:+d}, hue {dh:.1f} deg  {"ok" if ok else "MISS"}')
    if key == 'combo' and name == 'header':
        print(f'combo header hue {hue:.1f} (want 20-26)  {"ok" if 20 <= hue <= 26 else "MISS"}')
    if name == 'field':
        print(f'{key} field band on the chosen card {rgb} (want about (200, 40, 50))')
