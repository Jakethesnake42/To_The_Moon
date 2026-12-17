#!/bin/bash
# F4 round 3 re-shoot (Saved/Shots/F4/round3): cargo field run, seed <seed>, client seated (PilotEye, AUTO), glass shown:
# F2_pa_subtitle, F2_collision, L1_core, C1_bar_b, C2_dented, C2_broken; field core with the client's glass hidden
# (rk_ng_*, for f4r2_rocks.py); after the field, empty space with the glass shown / hidden (sp_glass / sp_noglass).
cd $(dirname $0); export SHROUND=round3; source f4r2_lib.sh
bash f4r2_launch.sh ${1:-42}
M=$(mark)
waitlog $M "\[PA\] GIBBY" 60; sleep 0.8; cap F2_pa_subtitle
waitlog $M "Threat bar: ROCK COLLISION" 20 >/dev/null; sleep 0.3; cap F2_collision
waitlog $M "HIT: " 10 >/dev/null; sleep 1; cap L1_core; cap C1_bar_b
$B "client|ShipDamage Antenna Dented"; sleep 1.5; cap C2_dented
$B "client|ShipDamage Antenna Broken"; sleep 1.5; cap C2_broken
$B "client|ShipDamage Antenna Intact"
$B "@py|import f4r2; f4r2.glass('client', False)"; sleep 0.4
for k in 1 2 3; do cap rk_ng_$k; done
$B "@py|import f4r2; f4r2.glass('client', True)"; sleep 0.4; cap rk_g_1
waitlog $M "\-> passed" 60; sleep 1
cap sp_glass; $B "@py|import f4r2; f4r2.glass('client', False)"; sleep 0.6; cap sp_noglass; $B "@py|import f4r2; f4r2.glass('client', True)"
since $M "PA\]\|HIT:\|Near miss\|Antenna set\|klaxon PLAY\|-> passed\|\[F4R2\] glass" | cut -c30-200
