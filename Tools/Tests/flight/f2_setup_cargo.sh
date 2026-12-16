#!/bin/bash
# F2 setup on Lvl_CargoRun: MissionStart Cargo, C-01 + C-02 into the hold, PreflightAllDone (straps both, clamps cart), then
# in Boarding the host unstraps C-01 at its tie-down and unclamps the cart (real Use presses), launch, wait for Cruise, then
# C-01 to (100,-760) (right side, room to slide left) and the cart back in its bay (unclamped); players in the hold.
# Usage: f2_setup_cargo.sh [lag_ms loss_pct]   (lag is set after the launch)
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
M=$(mark); echo "MARK $M"
loadf2
$B "server|MissionStart Cargo"; sleep 1.5
$B "server|CargoToHold C-01" "server|CargoToHold C-02"; sleep 1.5
$B "server|ReadyToLaunch"; sleep 1.5
$B "@py|$P; p.place('C-01',-145,-650); p.place('C-02',145,-950,90)"; sleep 1
$B "server|PreflightAllDone"; sleep 1.5
$B "@py|$P; d.stop('server'); p.go('server','PF_TieDown_L1')"; sleep 1.2
$B "@py|$P; p.use('server','PF_TieDown_L1',1.9)"; sleep 2.8
$B "@py|$P; d.stop('server'); p.go('server','PF_CartBay')"; sleep 1.2
$B "@py|$P; p.use('server','PF_CartBay',1.4)"; sleep 2.5
$B "@py|$P; d.stop('server'); d.teleport('server',-20,-850,0); d.teleport('client',-20,-1050,0)"; sleep 1.5
$B "server|LaunchNow"
waitlog $M "Cruise leg" 60 || exit 1
$B "@py|$P; p.place('C-01',${C01X:-100},-760); p.place('CART',140,-1400,90,z=37)"; sleep 1
$B "@py|$P; d.teleport('server',-20,-850,0); d.teleport('client',-20,-1050,0)"; sleep 1
if [ -n "$1" ]; then $S/net_lag.sh $1 ${2:-0}; fi
sleep 1.5
since $M "unstrapped\|clamp off\|LaunchNow\|refus\|Cruise leg\|placed" | cut -c30-220 | head -20
