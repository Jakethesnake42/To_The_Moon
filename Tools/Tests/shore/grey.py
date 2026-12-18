# grey.py <png> name:x0,y0,x1,y1 ...: mean luminance (Rec.601, 0-255) of each box.
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert('RGB')
out = []
for spec in sys.argv[2:]:
    n, b = spec.split(':')
    x0, y0, x1, y1 = [int(v) for v in b.split(',')]
    px = list(im.crop((x0, y0, x1, y1)).getdata())
    lum = sum(0.299 * r + 0.587 * g + 0.114 * b for r, g, b in px) / len(px)
    out.append('%s %.0f' % (n, lum))
print(' | '.join(out))
