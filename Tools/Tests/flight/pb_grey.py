"""Pillbox space-exposure grey check (Docs/Art/Pillbox_Brief.md Review 2 section 2) on a 649x540 client window shot,
gunner looking level at the nose: python pb_grey.py shot.png [...]. Pure PIL.
nose: white hull pixels under the sight (box 150-500 x 370-455, low saturation, grey > 90): median, p90, % >= 250.
sky (box 10-640 x 125-345): blobs over grey 40; blobs >= 30 px are rocks (lit face = p90 of the blob), <= 10 px stars
(peak grey): count, median peak, % over 150."""
import sys
from PIL import Image

def grey(p):
    return 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]

def pct(v, q):
    v = sorted(v)
    return v[min(len(v) - 1, int(q * len(v)))] if v else -1

def check(path):
    im = Image.open(path).convert('RGB'); px = im.load()
    nose = []
    for y in range(370, 455):
        for x in range(150, 500):
            p = px[x, y]
            if max(p) - min(p) < 30 and grey(p) > 90:
                nose.append(grey(p))
    X0, X1, Y0, Y1 = 10, 640, 125, 345
    seen = set(); rocks = []; stars = []
    for y in range(Y0, Y1):
        for x in range(X0, X1):
            if (x, y) in seen or grey(px[x, y]) <= 40:
                continue
            st = [(x, y)]; seen.add((x, y)); blob = []
            while st:
                a, b = st.pop(); blob.append(grey(px[a, b]))
                for c, d in ((a + 1, b), (a - 1, b), (a, b + 1), (a, b - 1)):
                    if X0 <= c < X1 and Y0 <= d < Y1 and (c, d) not in seen and grey(px[c, d]) > 40:
                        seen.add((c, d)); st.append((c, d))
            if len(blob) >= 30:
                rocks.append(pct(blob, 0.9))
            elif len(blob) <= 10:
                stars.append(max(blob))
    area = (X1 - X0) * (Y1 - Y0) / 10000.0
    print('%s | nose n%d med %.0f p90 %.0f >=250 %.1f%% | rocks %d lit med %.0f [%s] | stars %d (%.0f/100x100) med %.0f p90 %.0f >150 %.0f%%' % (
        path.split('/')[-1], len(nose), pct(nose, 0.5), pct(nose, 0.9), 100.0 * sum(g >= 250 for g in nose) / max(1, len(nose)),
        len(rocks), pct(rocks, 0.5), ' '.join('%.0f' % r for r in sorted(rocks)[:12]), len(stars), len(stars) / area,
        pct(stars, 0.5), pct(stars, 0.9), 100.0 * sum(s > 150 for s in stars) / max(1, len(stars))))

for f in sys.argv[1:]:
    check(f)
