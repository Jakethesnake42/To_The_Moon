"""Contact sheet of R2 recheck shots: python r2c_sheet.py <out.png> <cols> <shot1.png> ... (labels from the file names)."""
import sys, os
from PIL import Image, ImageDraw
out, cols, files = sys.argv[1], int(sys.argv[2]), sys.argv[3:]
ims = [Image.open(f).convert('RGB') for f in files]
w = max(i.width for i in ims); h = max(i.height for i in ims) + 18
rows = (len(ims) + cols - 1) // cols
sheet = Image.new('RGB', (w * cols, h * rows), (40, 40, 40))
dr = ImageDraw.Draw(sheet)
for n, (f, im) in enumerate(zip(files, ims)):
    x, y = (n % cols) * w, (n // cols) * h
    sheet.paste(im, (x, y + 18)); dr.text((x + 4, y + 3), os.path.basename(f), fill=(255, 255, 0))
sheet.save(out); print(out, sheet.size)
