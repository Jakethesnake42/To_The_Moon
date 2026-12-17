#!/bin/bash
# F3 test A: every zone through Dented -> ShipHit (Holed) -> Patched -> Fixed -> Intact, snapshot of both machines after
# each step. CabinPort is driven from the client. Usage: f3t_A_states.sh [zones...]
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f3t_lib.sh
ZONES=${@:-Nose CabinPort CabinStarboard CargoHold EngineBay ThrusterLeft ThrusterRight Antenna}
M=$(mark); echo "MARK $M"
py "f3t.bursts_on()"
for z in $ZONES; do
  who=server; [ "$z" = CabinPort ] && who=client
  $B "$who|ShipDamage $z Dented"; sleep 0.8; snap "$z.Dented"
  $B "$who|ShipHit $z"; sleep 0.8; snap "$z.Hit"
  $B "$who|ShipDamage $z Patched"; sleep 0.8; snap "$z.Patched"
  $B "$who|ShipDamage $z Fixed"; sleep 0.8; snap "$z.Fixed"
  $B "$who|ShipDamage $z Intact"; sleep 0.8; snap "$z.Intact"
done
py "f3t.bursts('A')"; sleep 0.3
