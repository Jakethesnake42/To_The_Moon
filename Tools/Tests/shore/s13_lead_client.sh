#!/bin/bash
# The client leads Stubborn passenger $1 from the lounge (telescope side) through the rear door into the hold and lets go;
# px.track samples server vs client positions (snapping) and s13.leadtrack the server-side gap. Tag $2.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_lib.sh
ID=$1; TAG=${2:-lead}
M=$(mark)
py "d._lookers.clear()"; py "px.face('client','$ID',100,(${SX:-1},${SY:-0}))"; sleep 1.2; py "px.aim('client','$ID',20)"; sleep 0.5; py "d.key('client','LeftMouseButton')"; sleep 1; sleep 0.5
py "px.track(('$ID',), 30, 0.25, '$TAG'); s13.leadtrack('$ID','client',30,0.5,'$TAG')"
for w in "-1050 90" "-620 60" "-540 0" "-380 -10" "-160 -40" "-40 -150" "0 -350" "-40 -700"; do set -- $w; wk client $1 $2 14 >/dev/null; done
sleep 1.5; py "d.key('client','LeftMouseButton')"; sleep 6
py "s13.paxpos('server','$TAG end')"; sleep 0.5
tail -n +$M $LOG | grep -a "carry mode\|takes\|Where did\|TRACK $TAG\|LEADTRACK $TAG\|PAXPOS $TAG\|gap\|max" | grep -av "Bridge\|LT $TAG" | cut -c40-300 | head -20
