#!/bin/bash
# Popped tie-down (Lvl_CargoRun, DZ_Hold bUsePoppedTieDown): (a) control: hold intact, C-01 kicked along -Y over tie-down
# L1 slides past; (b) hold Holed: the same kick is caught by the bulge; (c) C-01 sitting on L1 when the hold goes Holed
# must not shoot out.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f3t_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 1.5
$B "server|CargoToHold All"; sleep 1.5
$B "@py|$P; d.teleport('server',60,-850,90); d.teleport('client',60,-800,90)"; sleep 1
for run in a b; do
  if [ $run = b ]; then $B "server|ShipDamage CargoHold Holed"; sleep 1; fi
  $B "@py|$P; p.place('C-01',-80,-520)"; sleep 1.5
  $B "@py|$P; f3t.watch('C-01',4,'$run'); p.kick('C-01',0,-500)"; sleep 4.5
done
$B "server|ShipDamage CargoHold Intact"; sleep 1
$B "@py|$P; p.place('C-01',-80,-650)"; sleep 1.5
$B "@py|$P; f3t.watch('C-01',4,'c'); "; sleep 0.2; $B "server|ShipDamage CargoHold Holed"; sleep 4.5
since $M "WATCH\|placed\|kicked\|CargoHold" | cut -c40-260
