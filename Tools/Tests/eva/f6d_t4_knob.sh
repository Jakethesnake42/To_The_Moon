#!/bin/bash
# F6d test 4 (PIE 2P, any phase, nobody outside): the Hull-O-Vision knob. Host in the pilot seat turns it through all 5
# positions (real Use, 1.5 s apart): KNOB lines (knob yaw on both machines, both screens' Channel / PowerOn / Roll) and a
# "[HullCam] Selector to" line each. Then the client (standing behind the seats) turns it once. With nobody outside, a
# turn powers the screen for 20 s: CAMMON logs PowerOn falling 22-25 s after the last turn. Shots f6d_k_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b; $B "@py|import importlib, f6d; importlib.reload(f6d)"; sleep 0.5
F="import f6d"
M=$(mark); echo "MARK $M"
$B "client|EvaSuit off" "server|EvaSuit off"; sleep 1.0
py "d.teleport('server',-58,-2400,-90); d.teleport('client',40,-2330,-90)"; sleep 1.0
py "p.use('server','FD_PilotSeat')"; sleep 2.0
py "$F; f6d.cam_mon(60, 0.25, 'K', 'client'); f6d.knobs('K0')"
py "d.look_at('server',(-151,-2564,86), keep=True); d.look_at('client',(-151,-2564,86), keep=True)"; sleep 1.0; capl f6d_k_0_auto
for i in 1 2 3 4 5; do
  py "p.use('server','FD_HullCamSelector')"; sleep 0.25; py "$F; f6d.knobs('K$i')"; sleep 1.0
  py "d.look_at('server',(-151,-2564,86), keep=True)"; sleep 0.2; capl f6d_k_$i; done
py "p.use('client','FD_HullCamSelector')"; sleep 0.3; py "$F; f6d.knobs('KC')"; sleep 1.0; capl f6d_k_client
py "d.look_at('server',(-153,-2572,95), keep=True)"; sleep 0.5; capl f6d_k_screen
echo "LAST TURN $(date +%s)"; sleep 26
py "$F; f6d.knobs('K_after26s')"; sleep 0.5
tail -n +$M $LOG | grep -a "KNOB\|CAMMON K \*\|HullCam\]\|Use begin\|refused" | grep -av "Bridge\]" | cut -c1-30,40-300
