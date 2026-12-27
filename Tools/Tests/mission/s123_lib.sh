#!/bin/bash
# Switch-on S1-S3 two-player PIE round (editor-operator, 27 Dec 2026). Source after reward/r2c_lib.sh, with PIE running
# on Lvl_PassengerRun (piew 2 1280 720) and the test paths on sys.path (see the R3 scripts).
# Shots go to Saved/Shots/S123/.
#   sc <name>               capture both windows
#   keypos <FREIGHT|PASSENGERS|COMBO>   world spot of that key's Use target
#   press <server|client> <FREIGHT|PASSENGERS|COMBO>   walk up to the console and tap E on the key
#   quickrun [secs]         gate -> Pre-flight -> LaunchNow -> wait for the launch to end -> Cruise on AUTO for secs
#                           (default 60, NavFieldGod on so hits don't end the run) -> Payout, statements on both
#   bank                    MissionNext: Payout completes and banks the run
S123=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/S123; mkdir -p $S123
sc() { capl "$1" > /dev/null; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/$1_*.png $S123/ 2>/dev/null; echo "SHOT $1"; }
keyx() { case $1 in FREIGHT) echo -278;; PASSENGERS) echo -316;; COMBO) echo -354;; esac; }
press() { local w=$1 x=$(keyx $2)
  r2py "d._lookers.clear(); d.teleport('$w',$x,770,90)"; sleep 1.2
  r2py "d.look_at('$w',($x,881.6,132.6),keep=True)"; sleep 1; r2py "d.key('$w','E',0.15)"; sleep 1.2; }
waitphase() { local m=$1 pat=$2 t=${3:-120} i; for i in $(seq 1 $((t/2))); do sleep 2; since $m "$pat" | grep -q . && return 0; done; return 1; }
quickrun() { local secs=${1:-60} M
  M=$(mark); $B "server|HangarOpen"; sleep 3
  $B "server|MissionJump PreflightChecks"; sleep 2; $B "server|LaunchNow"
  waitphase $M "Phase [45]/" 150 || echo "QR no phase after Launch"
  $B "server|MissionJump Cruise"; sleep 2; $B "server|NavFieldGod on"; $B "server|NavAuto on"
  sleep $secs
  $B "server|NavFieldStatus server"; $B "client|NavFieldStatus"; sleep 1
  $B "server|MissionJump Payout"; sleep 3; $B "server|PayoutStatus"; $B "client|PayoutStatus"; sleep 1.5
  since $M "Phase|\[Field\]|\[PA\]|Hazard|hazard|Payout:|Statement #|Field (none|light|full|awake|passed)|FIELD|Gentle|klaxon" | cut -c40-300 | grep -v "^$" | head -60; }
bank() { local M=$(mark); $B "server|MissionNext"; sleep 3; since $M "Company\]|Banked|banked|NEW AT|Phase|Hangar|Record" | cut -c40-260 | head -20; }
# ww <tag> <secs>: au.Debug.ListWaves on each machine's world (vitals/v5.wavewatch); wp <mark> <tag>: the waves seen
ww() { r2py "import v5; v5.wavewatch('$1', $2, 2)"; }
wp() { python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/wave_parse.py "$LOG" $1 $2; }
