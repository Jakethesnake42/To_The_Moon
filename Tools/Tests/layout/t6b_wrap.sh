#!/bin/bash
# Tether wrap (802175e): the line wraps round the hull. Client outside on reel 1 (host stays in), manual Cruise.
# Spots: W2 port flank high, W3 starboard low, W5 port aft, W4 hull top, WN the nose JobPoint (copilot pane hole; wrapped
# length must be under 30 m). lt.cable logs each machine's cable and its hull crossings. Then R from the flank (W2):
# the walker's track must go round the aft edge (WALK lines, 0 crossings).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt; py "import importlib, usetrace as u; importlib.reload(u)"
M=$(mark); echo "MARK $M"
$B "client|EvaOut"; sleep 1.5
py "d.teleport('server',0,-700,90); d.set_view('server',0,90)"
# PART=1: the four spots; PART=2: the nose JobPoint and the reel from the flank (one manual Cruise lasts about 100 s)
SPOTS=${SPOTS:-"W2 -280 -900 300|W3 260 -700 60|W5 -250 -550 200|W4 0 -1000 470"}
[ "${PART:-1}" = "1" ] && IFS="|" read -ra SP <<< "$SPOTS" || SP=()
for spot in "${SP[@]}"; do
  set -- $spot
  echo "$1 $(mark)"; py "import usetrace as u; u.put_still('client',$2,$3,$4); d.look_at('client',(0.0,-420.0,170.0))"; sleep 2
  py "lt.cable('server','client','$1'); lt.cable('client','client','$1')"; $B "client|EvaStatus"; sleep 0.8; capl t6b_${1,,}
done
if [ "${PART:-1}" = "2" ]; then
echo "WN nose $(mark)"; py "import usetrace as u; s = u.nose_spot2(); u.put_still('client', s.x, s.y, s.z); d.look_at('client',(0.0,-420.0,170.0))"; sleep 3
py "lt.cable('server','client','WN'); lt.cable('client','client','WN')"; $B "client|EvaStatus"; sleep 1; capl t6b_wn_nose
echo "PULL past the limit $(mark)"; py "import usetrace as u; u.put_still('client',-300,-3350,250)"; sleep 0.5; py "import usetrace as u; u.walker_track('client', 5.0, 0.25, 'PULL')"; sleep 2.5; py "lt.cable('server','client','PULL')"; capl t6b_pull; sleep 3; $B "client|EvaStatus"; sleep 1
echo "REEL from the flank $(mark)"; py "import usetrace as u; u.put_still('client',-280,-900,300)"; sleep 2.5; py "lt.cable('server','client','R0')"
py "import usetrace as u; u.walker_track('client', ${REEL_TRACK:-22.0}, 0.5, 'R'); d.key('client','R',${REEL_HOLD:-18.0})"; sleep 8; py "lt.cable('server','client','R-mid')"; capl t6b_reel_mid; sleep 15
py "lt.cable('server','client','R-end')"; $B "client|EvaStatus"; sleep 1
fi
since $M "did not trust\|corrected\|CABLE\|tether [0-9]\|put at\|put still\|NOSESPOT\|WALK\|Pull\|pull" | grep -v Bridge | cut -c40-900
echo "CORR $(corr $M)"
