#!/bin/bash
# F6d test 5 (PIE 2P, Lvl_CargoRun): Hull-O-Vision AUTO follow in flight. MANUAL at throttle 0 (lmanual: about 50 s before
# the ship coasts in to Docking). Host in the pilot seat looking at the monitor (knob on AUTO); CAMMON logs both screens
# (Channel / PowerOn / Roll, the camera the capture sits at) and where the client is. The client goes out (EvaOut,
# clipped), then floats 5 s at each job point (CargoHold, CabinPort, Antenna, CabinStarboard, ThrusterRight), then
# unclips and floats adrift off the port side, then comes in (EvaIn). PERF: frame time with the feed on vs all in.
# Shots f6d_a_*: the monitor from the pilot seat at each stop (server) and the client's view.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b; $B "@py|import importlib, f6d; importlib.reload(f6d)"; sleep 0.5
F="import f6d, f6b"
M=$(mark); echo "MARK $M"
# leave the seat if seated, knob to AUTO
py "$F; f6d.log('seat check')"
[ "${SEATED:-0}" = "1" ] && { py "p.use('server','FD_PilotSeat')"; sleep 1.5; }
lmanual >/dev/null
py "d.teleport('server',-58,-2400,-90); d.teleport('client',-60,-1000,90)"; sleep 1.0
py "p.use('server','FD_PilotSeat')"; sleep 2.0
py "$F; f6d.knobs('A0'); f6d.cam_mon(70, 0.25, 'A', 'client'); d.look_at('server',(-153,-2572,95), keep=True)"; sleep 0.5
echo "OUT $(mark)"; $B "client|EvaOut"; sleep 0.6; capl f6d_a_warmup; sleep 2.5
$B "server|EvaStatus" "client|EvaStatus"; sleep 0.3; capl f6d_a_door
py "$F; f6b.perf(8.0, 'PERF feed on')"
for z in CargoHold CabinPort Antenna CabinStarboard ThrusterRight; do
  py "$F; f6b.stand('client','$z',150,0,0)"; sleep 4.2; $B "server|EvaStatus"; sleep 0.3; capl f6d_a_job_$z; done
$B "client|EvaUnclip"; sleep 0.3
py "$F; f6b.u.put_still('client',-560,-1300,300); d.look_at('client',(0,-1300,200), keep=True)"; sleep 4.2
$B "server|EvaStatus"; sleep 0.3; capl f6d_a_adrift
echo "IN $(mark)"; $B "client|EvaIn"; sleep 3.0; $B "server|EvaStatus" "client|EvaStatus"; sleep 0.3
py "$F; f6b.perf(8.0, 'PERF all in')"; sleep 9
tail -n +$M $LOG | grep -a "KNOB\|CAMMON A\|Hull cam\|PERF\|HullCam\]\|outside at\|unclipped\|clipped\|client stands\|Phase\|EvaIn" | grep -av "Bridge\]" | cut -c1-30,40-330
