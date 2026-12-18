#!/bin/bash
# F6d test 3 (PIE 2P, Lvl_CargoRun, one AUTO Cruise): suits in colour and the Hull-O-Vision.
#  A. Both suit up in the hold (host Shuttle Orange, client Cobalt Blue): BRIEF lines (body / arms materials, the shown
#     Crew parts and their slot colours, tether) on both machines; shots of each other and of the first-person gloves.
#  B. EvaColour white / black on the host while suited (live change), then back to orange; client suit off and on.
#  C. Host in the pilot seat looking at the monitor; CAMMON (f6d.cam_mon) logs both machines' screen Channel / PowerOn /
#     Roll and the camera the capture sits at. The client goes out (EvaOut, clipped) and floats past job points (the
#     hold and cabin plates on both sides, the antenna, the door); then unclips and drifts. EvaStatus (local) on both.
#  D. Frame time with the feed running (host capturing) vs after everyone is in.
# Shots: Saved/Shots/ShipLayout/tests/f6d_s_*_{server,client1,both}.png. SKIPGO=1 skips the cruise (already in space).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b; $B "@py|import importlib, f6d; importlib.reload(f6d)"; sleep 0.5
F="import f6d, f6b, time"
M=$(mark); echo "MARK $M"
# ---- A
py "d.teleport('server',-60,-1000,-90); d.teleport('client',60,-1180,90)"; sleep 1.2
$B "server|EvaSuit on" "client|EvaSuit on"; sleep 2.0
py "$F; f6d.briefs('SUIT')"; sleep 0.3
py "d.look_at('server',(60,-1180,150)); d.look_at('client',(-60,-1000,150))"; sleep 1.0; capl f6d_s_suited_in
py "d.set_view('server',-55,-90); d.set_view('client',-55,90)"; sleep 1.0; capl f6d_s_fpgloves
# ---- B
py "d.look_at('client',(-60,-1000,150))"; $B "server|EvaColour white"; sleep 1.2; py "$F; f6d.briefs('WHITE')"; capl f6d_s_white
$B "server|EvaColour black"; sleep 1.2; py "$F; f6d.briefs('BLACK')"; capl f6d_s_black
$B "server|EvaColour orange"; sleep 1.0
$B "client|EvaSuit off"; sleep 2.0; py "$F; f6d.briefs('CLIENTOFF')"; py "d.look_at('server',(60,-1180,150))"; sleep 0.8; capl f6d_s_clientoff
$B "client|EvaSuit on"; sleep 2.0; py "$F; f6d.briefs('CLIENTON')"
# ---- C
py "d.teleport('server',-58,-2400,-90)"; sleep 1.0; py "p.use('server','FD_PilotSeat')"; sleep 2.0
py "$F; f6d.cam_mon(150, 0.25, 'C', 'client'); d.look_at('server',(-150,-2575,98), keep=True)"; sleep 1.0
$B "server|EvaStatus" "client|EvaStatus"; sleep 0.6
echo "OUT $(mark)"; $B "client|EvaOut"; sleep 0.5; capl f6d_s_warmup; sleep 3.0
$B "server|EvaStatus" "client|EvaStatus"; sleep 0.5; capl f6d_s_door
py "$F; f6b.perf(6.0, 'PERF feed on')"; sleep 7
for z in CargoHold CabinPort Antenna CabinStarboard ThrusterRight; do
  py "$F; f6b.stand('client','$z',150,0,0)"; sleep 4.5; $B "server|EvaStatus"; sleep 0.4; capl f6d_s_job_$z; done
# unclipped and adrift, port side well off the hull
$B "client|EvaUnclip"; sleep 0.5
py "$F; f6b.u.put_still('client',-520,-1300,260); d.look_at('client',(0,-1300,200))"; sleep 4.5
$B "server|EvaStatus"; sleep 0.4; capl f6d_s_adrift
# ---- D: everyone in
echo "IN $(mark)"; $B "client|EvaIn"; sleep 4.0; $B "server|EvaStatus" "client|EvaStatus"; sleep 0.5
py "$F; f6b.perf(6.0, 'PERF all in')"; sleep 7
tail -n +$M $LOG | grep -a "BRIEF\|CAMMON\|Hull cam\|PERF\|HullCam\]\|EvaOut\|outside at\|unclipped\|F6B\] client stands" | grep -av "Bridge\]" | cut -c40-420
