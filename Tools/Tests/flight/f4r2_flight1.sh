#!/bin/bash
# F4 round 2 flight 1 (client pilot, AUTO, seed 42): PA + notice seated HUD shot, scope Dented with blips, fresh blips,
# windshield with/without glass (client), field core shots for the rock checks.
cd $(dirname $0); source f4r2_lib.sh
bash f4r2_launch.sh ${1:-42}
M=$(mark)
$B "@py|import importlib, f4r2; importlib.reload(f4r2)"
waitlog $M "\[PA\] GIBBY" 60; $B "client|ShipDamage Antenna Dented"; sleep 0.9; cap pa_notice
sleep 0.6; cap scope_dented_blips
$B "server|ShipDamage Antenna Intact"; sleep 1.2; cap blips_a; sleep 0.5; cap blips_b
cap ws_glass; $B "@py|f4r2.glass('client', False)"; sleep 0.6; cap ws_noglass; $B "@py|f4r2.glass('client', True)"
sleep 1; cap core_a; sleep 2; cap core_b; sleep 2; cap core_c
since $M "PA\]\|Antenna\|HIT:\|Glancing\|Field\] " | cut -c30-220
