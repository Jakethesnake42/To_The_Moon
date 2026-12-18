"""Stage 11 retest I: the door lamp pass numbers from two PIE captures of the same views, one with the lamp off (OFF) and
one with the lit face forced on (ON). Usage: python s11_lamp_numbers.py <off.png> <on.png> <near|far>
The lit face = the pixels that turned red between OFF and ON near the image centre; letters = the darkest 12 % inside
the face's box in ON; the Off face = the same box in OFF."""
import sys
from PIL import Image
off = Image.open(sys.argv[1]).convert('RGB'); on = Image.open(sys.argv[2]).convert('RGB'); mode = sys.argv[3]
w, h = on.size; po, pn = off.load(), on.load()
pts = [(x, y) for y in range(40, h) for x in range(w)
       if pn[x, y][0] > 120 and pn[x, y][0] > pn[x, y][1] + 50 and pn[x, y][0] - po[x, y][0] > 40]
if not pts:
    print('no lit pixels found'); sys.exit(1)
xs = sorted(p[0] for p in pts); ys = sorted(p[1] for p in pts)
x0, x1, y0, y1 = xs[len(xs)//20], xs[-len(xs)//20-1], ys[len(ys)//20], ys[-len(ys)//20-1]
box = [(x, y) for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)]
def med(vals):
    vals = sorted(vals); return vals[len(vals)//2]
lit = [pn[x, y] for x, y in pts]
litmed = tuple(med([c[i] for c in lit]) for i in range(3))
onbox = sorted((pn[x, y] for x, y in box), key=sum)
letters = onbox[:max(1, len(onbox)*12//100)]
letmed = tuple(med([c[i] for c in letters]) for i in range(3))
offmed = tuple(med([po[x, y][i] for x, y in box]) for i in range(3))
print('%s: face box x %d-%d y %d-%d (%d lit px); lit median %s; letters (darkest 12%%) median %s; Off face median %s'
      % (mode, x0, x1, y0, y1, len(pts), litmed, letmed, offmed))
if mode == 'near':
    ok = litmed[0] >= 200 and litmed[1] <= 80 and litmed[2] <= 90 and max(letmed) <= 60 and max(offmed) <= 40
    print('near pass:', ok, '(R>=200 G<=80 B<=90; letters <=60; Off <=40)')
else:
    ok = litmed[0] >= 170 and litmed[0] >= litmed[1] + 100
    print('far pass:', ok, '(R>=170, R>=G+100)')
