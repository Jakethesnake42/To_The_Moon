#!/bin/bash
# F6d fix retest (PIE 2P, Lvl_CargoRun): feed exposure and AUTO line of sight. lmanual (about 50 s outside). Host in the
# pilot seat looking at the monitor (knob on AUTO). Client EvaOut, floats at the Antenna job on the crown in the sun; the
# host's feed is shot at HullCamExposure -1, -2, -3 (local, host only; the client stays at the placed value). Then the
# hold-job case that picked 3 PORT before the fix (stand CargoHold 150): AUTO must pick a camera that shows the walker.
# CAMMON logs both screens. The raw feed (render target) goes to Saved/Shots/F6d/feed/feed_*.png (f6d.feed_png). Shots f6d_x_* (server = pilot's view of the monitor), plus f6d_x_hold_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b; $B "@py|import importlib, f6d; importlib.reload(f6d)"; sleep 0.5
F="import f6d, f6b"; MON="(-153,-2572,95)"
M=$(mark); echo "MARK $M"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
lmanual >/dev/null
py "d.teleport('server',-58,-2400,-90); d.teleport('client',-60,-1000,90)"; sleep 1.0
py "p.use('server','FD_PilotSeat')"; sleep 2.0
py "$F; f6d.knobs('X0'); f6d.cam_mon(45, 0.5, 'X', 'client')"
$B "client|EvaOut"; sleep 3.0
py "$F; f6b.stand('client','Antenna',150,0,0)"; sleep 1.5
for ev in -1 -2 -3; do
  $B "server|HullCamExposure $ev"; py "$F; f6b.stand('client','Antenna',150,0,0)"; sleep 1.2
  py "d.look_at('server',$MON, keep=True)"; sleep 0.3; $B "server|EvaStatus"; py "$F; f6d.feed_png('server','feed_ev${ev#-}.png')"; capl f6d_x_ev${ev#-}; done
$B "server|HullCamExposure ${HOLD_EV:--2}"; sleep 0.3
py "$F; f6b.stand('client','CargoHold',150,0,0)"; sleep 4.0
py "d.look_at('server',$MON, keep=True)"; sleep 0.3; $B "server|EvaStatus"; py "$F; f6d.feed_png('server','feed_hold.png')"; capl f6d_x_hold
py "$F; f6d.knobs('XH')"; sleep 0.5
$B "client|EvaIn"; sleep 2.5
tail -n +$M $LOG | grep -a "KNOB\|CAMMON X\|HullCamExposure\|Hull cam\|HullCam\]\|stands at\|EvaIn\|Phase" | grep -av "Bridge\]" | cut -c1-30,40-330
