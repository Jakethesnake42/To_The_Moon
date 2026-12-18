#!/bin/bash
# Stage 13 test library: sources flight/f7a_lib.sh (bridge, py, mark, waitlog, since, capl, ...) and adds s13.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f7a_lib.sh
P="import cargo_driver as d, pf_driver as p, f6, lt, f7a, s13, s13_nav, px"
loads13() { loadf7a; $B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('shore','passengers')]; import importlib, s13, s13_nav, px; [importlib.reload(m) for m in (s13, s13_nav, px)]"; sleep 0.5; }
# unbuckle <who> <P-0n>: hold Use 1.3 s on a seated passenger
unbuckle() { py "px.face('$1','$2',95)"; sleep 1.2; py "px.aim('$1','$2',0)"; sleep 0.5; py "d.key('$1','E',1.3)"; sleep 2.1; }
# srun: passenger run, belted, launched, waits for Shore Leave (docked by AUTO)
srun() { local m=$(mark); $B "server|NavField off"; sleep 0.3; $B "server|MissionStart Passenger"; sleep 1.5; $B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1; py "d.teleport('server',60,-2100,-90); d.teleport('client',-60,-1000,90)"; sleep 1; $B "server|ReadyToLaunch"; sleep 1.5; $B "server|PreflightAllDone"; sleep 1.5; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"; waitlog $m "Phase 8/10: Shore Leave" 420; }
# shore lines since a mark
sl() { tail -n +$1 $LOG | grep -a "Shore\|shore\|Finally\|knock\|Hello\|Phase\|\[PA\]\|PA:\|horn\|Horn\|aboard\|Aboard\|ABOARD\|tug\|Tug\|late\|Late\|Ow\|behaviour\|Dragging\|Lost\|asleep\|Asleep\|wakes\|hat\|Hmph\|Error for" | grep -av "Bridge\]\|PaxShoreStatus" | cut -c30-300; }
ss() { M_=$(mark); $B "server|ShoreStatus"; sleep 0.8; since $M_ "PaxShoreStatus" | cut -c60-300; }
# gr <shot base name (server)> <boxes...>: grey levels of a capl shot
gr() { local f=$1; shift; python -W ignore C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/grey.py "C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/${f}_server.png" "$@"; }
LBOX="wall:840,220,880,300 carpet:520,480,620,540 dado:880,330,940,360 planet:450,250,490,280 farwall:770,170,800,200"
# wk <who> <x> <y> [timeout]: walk (facing forward) and wait for the ARRIVED / TIMEOUT line; prints it
wk() { local m=$(mark); py "d.walk('$1',$2,$3,look='forward',timeout=${4:-20})"; waitlog $m "$1 walk to ($2, $3)" 6 >/dev/null; local n=$(grep -an "$1 walk to ($2, $3)" $LOG | tail -1 | cut -d: -f1); waitlog $n "$1 walk \(ARRIVED\|TIMEOUT\)" $(( ${4:-20} + 5 )) >/dev/null; tail -n +$n $LOG | grep -a "$1 walk \(ARRIVED\|TIMEOUT\)" | head -1 | cut -c60-250; }
# grab <who> <P-0n> [dist]: face and aim at the passenger, Grab (LMB)
grab() { py "px.face('$1','$2',${3:-100})"; sleep 1.2; py "px.aim('$1','$2',20)"; sleep 0.5; py "d.key('$1','LeftMouseButton')"; sleep 1; }
# throwp <who> <P-0n>: face, aim low, Throw (RMB): pick up over the shoulder
throwp() { py "px.face('$1','$2',${3:-100})"; sleep 1.2; py "px.aim('$1','$2',${4:-0})"; sleep 0.5; py "d.key('$1','RightMouseButton')"; sleep 1.2; }
