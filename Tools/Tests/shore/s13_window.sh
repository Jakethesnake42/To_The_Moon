#!/bin/bash
# Stage 13 Review 3 window check (PIE 2P, at the depot): the server looks from just inside the archway at the window
# card; grey means of the card's sky, the planet, the walls and the carpet. Args: <tag> [sput wash glass(1|0)].
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
TAG=$1; SP=${2:-60}; WA=${3:-300}; GL=${4:-1}
G=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/grey.py; SH=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests
py "s13.lights('server',$SP,$WA); s13.lights('client',$SP,$WA); s13.mesh_vis('SM_Lounge_WindowGlass', $GL, '$TAG')"
py "d._lookers.clear(); d.teleport('server',-470,-20,180); d.look_at('server',(-1400,250,170),keep=True)"; sleep 5
capl s13_win_$TAG >/dev/null
echo "$TAG sput $SP wash $WA glass $GL: $(python -W ignore $G $SH/s13_win_${TAG}_server.png sky1:490,250,530,300 sky2:545,250,595,300 sky3:680,285,730,330 planet:395,268,440,300 farwall:400,200,600,225 rwall:830,180,900,300 carpet:420,450,600,520)"
