#!/bin/bash
# Stage 13 Review 3 corridor exposure (PIE 2P, at the depot). Client: inside the near end (-515,1000) looking at the dead
# end (the Review 2 a3 view); server: at the dead end (-515,1420) looking back at the door. Grey means: near-end view
# near wall / far end / floor; far-end view side wall / door frame. Args: <tag> [ev|-] [comp|-].
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
TAG=$1; EV=${2:--}; CO=${3:--}
[ "$EV" = "-" ] && EVP=None || EVP=$EV; [ "$CO" = "-" ] && COP=None || COP=$CO
[ "$EV$CO" = "--" ] || py "s13.ppv($EVP, $COP, '$TAG')"
py "d._lookers.clear(); d.teleport('client',-515,1000,90); d.look_at('client',(-515,1450,170),keep=True); d.teleport('server',-515,1420,-90); d.look_at('server',(-515,870,150),keep=True)"; sleep 6
capl s13_cor_$TAG >/dev/null
G=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/grey.py; SH=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests
echo "$TAG ev $EV comp $CO | near-end view: $(python -W ignore $G $SH/s13_cor_${TAG}_client1.png near:80,150,200,250 end:280,200,350,260 floor:150,450,300,520) | far-end view: $(python -W ignore $G $SH/s13_cor_${TAG}_server.png side:800,150,900,300 floor:300,500,600,580)"
