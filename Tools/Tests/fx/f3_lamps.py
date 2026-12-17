"""Lamp pass test from DamageZones_Brief: sample each lens in a PIE shot at its projected centre.
usage: python f3_lamps.py <shot_on.png> <shot_off.png> <proj.json> [radius]
Prints, per lens: centre pixel, the median of the lit pixels within radius (max channel >= 120), and pass/fail;
for the blink pairs, grey(lit) - grey(off) at the same spot (needs >= 60)."""
import json, sys, statistics as st
from PIL import Image

on, off, pj = Image.open(sys.argv[1]).convert('RGB'), Image.open(sys.argv[2]).convert('RGB'), json.load(open(sys.argv[3]))
R = int(sys.argv[4]) if len(sys.argv) > 4 else 8


def grey(p):
    return 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]


def disc(im, x, y, r):
    return [im.getpixel((x + dx, y + dy)) for dx in range(-r, r + 1) for dy in range(-r, r + 1) if dx * dx + dy * dy <= r * r]


def med(px):
    return tuple(int(st.median(c[i] for c in px)) for i in range(3)) if px else None


def check(state, p):
    r, g, b = p
    two = sum(c >= 250 for c in p) >= 2
    if state == 'Ok':
        ok = g >= r and g >= b and r < 120
    elif state == 'Dent':
        ok = r >= g and r >= b and 90 <= g <= 180 and b < 100
    elif state in ('Hole', 'Fire'):
        ok = r >= g and r >= b and g < 110 and b < 110
    else:
        return 'n/a' + (' TWO>=250' if two else '')
    return ('PASS' if ok and not two else 'FAIL') + (' TWO>=250' if two else '')


for name, (x, y) in sorted(pj['pts'].items()):
    zone, state = name.rsplit('_', 1)
    if state == 'Off':
        continue
    x, y = int(round(x)), int(round(y))
    c = on.getpixel((x, y))
    lit = med([p for p in disc(on, x, y, R) if max(p) >= 120])
    print('%-24s centre %-16s lit median %-16s %s' % (name, c, lit, check(state, lit or c)))
    if state in ('Hole', 'Fire'):
        lit_g = grey(lit)
        off_px = med(disc(off, x, y, max(2, R // 2)))
        print('%-24s off median %-16s grey lit %.0f off %.0f diff %.0f  %s' % (
            '  blink', off_px, lit_g, grey(off_px), lit_g - grey(off_px), 'PASS' if lit_g - grey(off_px) >= 60 else 'FAIL'))
