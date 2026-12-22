# x1_grey.py <shot prefix>: Review 7 grey targets on the X1 shots (server at GATE 1 looking at the pylon, client looking
# up at PANE 14): median grey of the dome floor, the tube's cream floor edge, the teal runner, an orange chair/arch, and
# space (stars dropped).
import sys, statistics as st
from PIL import Image
D = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/DomeT2/'
def m(f, box, sky=False):
    px = list(Image.open(D + f).convert('RGB').crop(box).getdata())
    if sky:
        px = [p for p in px if max(p) < 120]
    if not px:
        return 'n/a'
    r = [int(st.median([p[i] for p in px])) for i in range(3)]
    return '%d (%d,%d,%d)' % (sum(r) / 3, *r)
p = sys.argv[1]
s, c = p + '_server.png', p + '_client1.png'
print(p, '| dome floor', m(s, (380, 340, 470, 350)), '| tube cream', m(s, (215, 540, 245, 580)), '| teal runner', m(s, (440, 540, 520, 580)),
      '| orange chair', m(s, (283, 330, 297, 345)), '| space GATE1', m(s, (560, 80, 760, 130), True), '| space PANE14', m(c, (60, 380, 300, 470), True),
      '| near lamp', m(c, (80, 60, 150, 140), True))
