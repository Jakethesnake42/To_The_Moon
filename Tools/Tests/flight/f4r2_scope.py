"""F4 round 2 scope checks on PIE captures (client window 649x540, default seated view).
  python f4r2_scope.py face <intact.png> <dented.png> [...]   empty-face fraction within 15 grey of the intact face
  python f4r2_scope.py blips <shot.png>                         RGB of the brightest amber (non-white) blip cores
Disc centre / radius are found from the capture (CX, CY, R below are for the default client seated view)."""
import math, sys
from PIL import Image
CX, CY, R = 545, 426, 62          # scope face disc in the 649x540 client capture
DX, DY = 546, 455                 # the dart (sweep centre)


def grey(p):
    return 0.299 * p[0] + 0.587 * p[1] + 0.114 * p[2]


def face_pixels(im):
    for y in range(CY - R, CY + R + 1):
        for x in range(CX - R, CX + R + 1):
            if (x - CX) ** 2 + (y - CY) ** 2 <= (R - 3) ** 2:
                yield x, y


def face(intact, others):
    a = Image.open(intact).convert('RGB')
    empty = [(x, y) for x, y in face_pixels(a) if grey(a.getpixel((x, y))) < 35]
    print('intact: empty face px %d, mean grey %.1f' % (len(empty), sum(grey(a.getpixel(p)) for p in empty) / len(empty)))
    for o in others:
        b = Image.open(o).convert('RGB')
        # angular bins about the dart: drop the bins the sweep wedge lights (most of the bin brighter by > 15)
        bins = {}
        for x, y in empty:
            ang = int((math.degrees(math.atan2(x - DX, -(y - DY))) % 360) // 5)
            d = grey(b.getpixel((x, y))) - grey(a.getpixel((x, y)))
            bins.setdefault(ang, []).append(d)
        sweep = {k for k, v in bins.items() if sum(1 for d in v if d > 15) > 0.6 * len(v)}
        tot = ok = 0
        for k, v in bins.items():
            if k in sweep:
                continue
            tot += len(v); ok += sum(1 for d in v if abs(d) <= 15)
        allok = sum(1 for v in bins.values() for d in v if abs(d) <= 15)
        print('%s: within 15 grey %.1f%% of empty face outside the sweep (%d px, sweep bins %s); %.1f%% incl. sweep' % (
            o.split('/')[-1], 100.0 * ok / max(tot, 1), tot, sorted(k * 5 for k in sweep), 100.0 * allok / len(empty)))


def blips(shot):
    a = Image.open(shot).convert('RGB')
    cands = []
    for x, y in face_pixels(a):
        p = a.getpixel((x, y))
        if p[0] >= 150 and p[2] < 160 and not (p[0] > 235 and p[1] > 225):   # amber/cream, not the white hot marks
            cands.append((grey(p), p, (x, y)))
    cands.sort(reverse=True)
    for g, p, xy in cands[:12]:
        print('px %s RGB %s grey %.0f' % (xy, p, g))


if __name__ == '__main__':
    if sys.argv[1] == 'face':
        face(sys.argv[2], sys.argv[3:])
    else:
        for s in sys.argv[2:]:
            print(s); blips(s)
