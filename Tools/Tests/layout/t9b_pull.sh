#!/bin/bash
# Hole pull (802175e fix): manual Cruise, hold pressurised, one loose body 2-3 m from the hold hole (DZ_Hold, about
# (-187,-1500,224), normal +X tilted down). ShipDamage Hold Holed; read the "[Leak] Pull census" line and track the body
# for 6 s: it must creep toward the hole. OBJ=crate (cargo level, C-03) or OBJ=bag (passenger level, BAG=L-01).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/lt_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual
loadlt; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers')"
M=$(mark); echo "MARK $M"
py "d.teleport('server',60,-1720,-90); d.teleport('client',60,-1800,-90)"; sleep 1
if [ "${OBJ:-crate}" = "crate" ]; then
  PUT="f5.put('${CR:-C-03}',-40,-1380,60); u.masses()"; TR="lt.track"
else
  PUT="import px; px.bag_place('${BAG:-L-01}',-40,-1380,60)"; TR="u.bagpos"
fi
py "import usetrace as u; $PUT"; sleep 3; py "import usetrace as u; $TR('before')"
echo "HOLED $(mark)"; $B "server|ShipDamage Hold Holed"
for i in 1 2 3 4 5 6; do sleep 1; py "import usetrace as u; $TR('holed ${i}s')"; done; capl t9b_pull_${OBJ:-crate}
$B "server|ShipDamage Hold Intact"; sleep 2
since $M "Leak\]\|LT\] TRACK\|LT\] BAGS\|placed at\|put C-03\|^HOLED" | grep -v "Bridge" | cut -c30-330 | head -40
echo "CORR $(corr $M)"
