"""Median colour of a box given in FRACTIONS of the image (works whatever the PIE window size).
python pxc.py shot.png name:x0,y0,x1,y1 ...   (fractions 0-1)"""
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert('RGB')
W, H = im.size
for spec in sys.argv[2:]:
    n, b = spec.split(':')
    x0, y0, x1, y1 = [float(v) for v in b.split(',')]
    px = list(im.crop((int(x0 * W), int(y0 * H), int(x1 * W), int(y1 * H))).get_flattened_data())
    med = [sorted(c[i] for c in px)[len(px) // 2] for i in range(3)]
    print('%s median %3d,%3d,%3d grey %3d' % (n, med[0], med[1], med[2], sum(med) // 3))
