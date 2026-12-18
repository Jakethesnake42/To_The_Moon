#!/bin/bash
# Jake's playtest bugs (18 Dec): shots of the cockpit doorway floor and the cockpit horn, from the host's view in PIE.
# Usage: shot_jakebugs.sh <tag> (before / after). Writes Saved/Shots/ShipLayout/tests/jb_<view>_<tag>_server.png.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
T=${1:-before}
py "import usetrace as u; u.put_still('server',-40,-2150,125); d.look_at('server',(0,-2209,35),keep=True)"; sleep 1.5
py "d.look_at('server',(0,-2209,35),keep=True)"; sleep 0.8; capl jb_doorway_low_$T
py "import usetrace as u; u.put_still('server',40,-2265,125); d.look_at('server',(0,-2205,35),keep=True)"; sleep 1.5
py "d.look_at('server',(0,-2205,35),keep=True)"; sleep 0.8; capl jb_doorway_cockpit_$T
py "import usetrace as u; u.put_still('server',-60,-2330,125); d.look_at('server',(190,-2330,225),keep=True)"; sleep 1.5
py "d.look_at('server',(190,-2330,225),keep=True)"; sleep 0.8; capl jb_horn_$T
py "import usetrace as u; u.put_still('server',60,-2250,125); d.look_at('server',(190,-2340,225),keep=True)"; sleep 1.5
py "d.look_at('server',(190,-2340,225),keep=True)"; sleep 0.8; capl jb_horn_side_$T
