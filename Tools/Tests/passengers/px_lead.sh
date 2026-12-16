#!/bin/bash
# Lead passenger $2 by the hand as player $1 from wherever it stands to the cabin, let go at ($3,$4). Usage: px_lead.sh server P-04 30 -1160 [dx dy]
cd $(dirname $0); source px_lib.sh
WHO=$1; ID=$2; GX=$3; GY=$4; SX=${5:-1}; SY=${6:-0}
py "px.face('$WHO','$ID',110,($SX,$SY))"; sleep 1.2
py "px.aim('$WHO','$ID',25)"; sleep 0.4
py "d.key('$WHO','LeftMouseButton')"; sleep 1.0
py "px.state('lead start')"; sleep 0.3
for wp in "-70 150" "-40 -250" "0 -470" "0 -900" "$GX $GY"; do
  set -- $wp
  py "d.walk('$WHO',$1,$2,look='forward')"; sleep 3.2
done
sleep 1
py "px.state('lead arrived')"; sleep 0.5
py "d.key('$WHO','LeftMouseButton')"; sleep 2
