#!/bin/bash
# F4 round 2 flight 2 (client pilot, AUTO, seed 42): client MissionHUD off, field core with the glass hidden on the client
# (rock checks: core_ng_*), host close-up of the scope (fresh blips: blips_host_*), then after the field: shatter tests.
cd $(dirname $0); source f4r2_lib.sh
bash f4r2_launch.sh ${1:-42}
M=$(mark)
$B "client|MissionHUD" "server|MissionHUD"
py "d.teleport('server', 44, -1488, -90)"; sleep 1; py "d.look_at('server', (44.0, -1546.5, 124.0))"
waitlog $M "\[PA\] GIBBY" 60; sleep 3.5
$B "@py|import f4r2; f4r2.glass('client', False)"; sleep 0.5
for k in 1 2 3 4 5; do cap core_ng_$k; sleep 1.2; done
$B "@py|import f4r2; f4r2.glass('client', True)"; sleep 0.4; cap core_g_1
since $M "PA\]\|HIT:\|Glancing\|Near miss\|Field\] " | cut -c30-220
