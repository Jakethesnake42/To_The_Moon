# Dispatch Console card greys from the rendered shots (Tools/Tests/mission/dispatch_shots.sh), gameplay-coder (S3 polish).
# Grey = Rec. 601 luma (PIL "L"). Face = the median of the card's rows 1-5 area (the empty Starlight face dominates);
# text core = the darkest 0.5 % of that area. Targets (Docs/Art/Brief_DispatchConsole.md section 3, Review 2):
# selected 225-245, unselected 200-210, locked 160-180, text cores under 60.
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
    px = sorted(img.getdata())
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
