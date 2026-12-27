#!/bin/bash
# Gate 3 deck light (Review 8 L1), editor-operator: grey of the screenshot at fixed deck points, standing height.
#   bash deck_meas.sh <tag> [who=server]     PIE running on Lvl_PassengerRun (2P), the Hangar (MissionStart cargo hangar)
# For each point the player stands ~3 m off, looks at it (it lands at the viewport centre), and the median sRGB grey of a
# 40x40 patch round the centre (the 14x14 crosshair cut out) is logged: "DECK <tag> <who> <point> <grey>".
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward/r2c_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mission/s123_lib.sh
T=${1:-base}; W=${2:-server}; S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/S123
# name  stand_x stand_y  target_x target_y target_z
PTS="under_A1:-320,-500:-320,-250,36 under_A2:-320,-150:-320,117,36 under_B3:150,250:150,483,36 under_B4:150,600:150,850,36
between_A12:-320,-200:-320,-66,36 between_AB2:-85,950:-85,700,36 between_B23:150,100:150,300,36 floor_mid:-85,350:-85,600,36
wall_terminal:300,500:400,1006,330 apron_sun:850,-330:1300,-1500,-184 hold_door:0,-900:60,-480,40 hold_mid:0,-1300:60,-1000,40"
[ "$W" == server ] && SUF=server || SUF=client1
for p in $PTS; do
  n=${p%%:*}; r=${p#*:}; st=${r%%:*}; tg=${r#*:}
  r2py "d._movers.clear(); d._lookers.clear(); import s5_body as s5, unreal; c=s5.body_on('server', s5._name('$W')); c.set_actor_location(unreal.Vector($st,133), False, True)"; sleep 1.0
  r2py "d.look_at('$W',($tg),keep=True)"; sleep 1.6
  sc dk_${T}_$n >/dev/null
  g=$(python - "$S/dk_${T}_${n}_${SUF}.png" <<'PY'
import sys
from PIL import Image
im=Image.open(sys.argv[1]).convert('RGB'); w,h=im.size
vw,vh=(960,540) if w>900 else (w-10,h-60)
x0=(w-vw)//2; y0=h-vh-x0; cx,cy=x0+vw//2,y0+vh//2
v=[]
for y in range(cy-20,cy+20):
    for x in range(cx-20,cx+20):
        if abs(x-cx)<7 and abs(y-cy)<7: continue
        r,g,b=im.getpixel((x,y)); v.append(0.2126*r+0.7152*g+0.0722*b)
v.sort(); print('%.0f' % v[len(v)//2])
PY
)
  echo "DECK $T $W $n $g"
done
# gpu <tag>: the host stands at (-85,-300) looking down the deck; profilegpu x3; logs "GPU <tag> Scene .. Lights .." (ms,
# inclusive, summed over the graphics and async compute pipelines; Tools/Tests/mission/gpu_parse.py)
gpu() { local i m; for i in 1 2 3; do
  r2py "d._movers.clear(); d._lookers.clear(); import s5_body as s5, unreal; c=s5.body_on('server', s5._name('server')); c.set_actor_location(unreal.Vector(-85,-300,133), False, True)"; sleep 0.8
  r2py "d.look_at('server',(-85,900,150),keep=True)"; sleep 1.5; m=$(mark); $B "server|profilegpu"; sleep 3
  echo "GPU $1 $(python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mission/gpu_parse.py "$LOG" $m)"
done; }
[ -n "$GPU" ] && gpu $T
