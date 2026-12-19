#!/bin/bash
# Cabin refit C4 (Docs/ShipLayout_Plan.md 19.8): the repair kit on bay 1900's port wall. For each zone in ZONES (default
# Hold Nose CabinPort CabinStarboard) the client patches and welds a hole alone: plate on, let go, welder from the kit
# (RepairGive), hold E. Logs the welder cable's straight line from the kit's outlet (CABLE lines, max over the weld) and
# the zone's result; prints the Next step / refusal strings that name the kit. A fresh MissionStart ${RUN:-Cargo} first.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/refit_lib.sh
ZONES=${ZONES:-"CargoHold Nose CabinPort CabinStarboard"}   # f5.ZONES names (the hold is CargoHold)
[ "${SKIPLOAD:-0}" = "1" ] || loads11 >/dev/null 2>&1
CAB="import unreal; L=[a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.RepairLocker)][0]; O=[c for c in L.get_components_by_class(unreal.StaticMeshComponent) if c.get_name()=='Body'][0].get_socket_location('CableOutlet'); W=[a for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.RepairTool) if 'Weld' in a.get_class().get_name()]"
M0=$(mark); echo "MARK $M0"
$B "server|MissionStart ${RUN:-Cargo}"; sleep 2
py "d.teleport('server', 0, -1300)"; sleep 0.3
for Z in $ZONES; do
  M=$(mark); echo "=== $Z (mark $M)"
  $B "server|RepairReset"; sleep 1
  py "f5.go('client', '$Z', ${DIST:-95})"; sleep 1.2
  $B "client|RepairGive Plate"; sleep 0.8
  py "f5.aim('client', '$Z')"; sleep 0.8
  $B "server|ShipDamage $Z Holed"; sleep 2
  case " ${PUSH:-Nose} " in *" $Z "*) py "f5.hold_e('client', 0.3)"; sleep 1;; esac
  py "f5.grab('client')"; sleep 2
  $B "client|RepairGive Welder"; sleep 1
  py "f5.aim('client', '$Z')"; sleep 0.5
  py "f5.hold_e('client', ${WELD:-26})"
  for i in $(seq 1 13); do sleep 2; py "$CAB; f5.log('CABLE $Z %.0f cm' % ((W[0].get_actor_location() - O).length() if W else -1))"; done
  sleep 2; [ "$Z" = "${SHOTZ:-none}" ] && capr r_repair_$Z
  py "f5.aim('client', '$Z', keep=False)"
  rlog $M | grep -av "back on its hook\|Drive\] .* look_at\|SNAP\|SAMPLE\|CABLE" | grep -a "Holed\|Patched\|patched\|weld\|Weld\|seat\|Seat\|refus\|kit\|locker\|Intact" | head -12
  echo "CABLE max: $(tail -n +$M $LOG | grep -a "\[F5\] CABLE $Z" | sed 's/.* \([0-9-]*\) cm.*/\1/' | sort -n | tail -1) cm"
  rs | grep -a "$Z" | head -2
done
tail -n +$M0 $LOG | grep -a "repair kit\|repair locker" | grep -av Bridge | cut -c30-260 | sort -u | head -6
