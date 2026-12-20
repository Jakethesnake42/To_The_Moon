"""Pixel sampler for PIE shots: pxs.py img.png name:x0,y0,x1,y1 ... -> median and 10th percentile RGB and grey per box
(the median of a starfield box is the background, stars are few)."""
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert('RGB')
for spec in sys.argv[2:]:
    name, box = spec.split(':')
    x0, y0, x1, y1 = [int(v) for v in box.split(',')]
    px = sorted(im.crop((x0, y0, x1, y1)).get_flattened_data(), key=lambda c: sum(c))
    med = px[len(px) // 2]; lo = px[len(px) // 10]
    print('%-10s median %3d,%3d,%3d grey %3d | p10 %3d,%3d,%3d' % (name, med[0], med[1], med[2], sum(med) // 3, lo[0], lo[1], lo[2]))
