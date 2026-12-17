#!/bin/bash
# F5 test 5: extinguisher recoil on the client: standing, crouched, and with the host right behind. Flat aim at the nose,
# pushed aft along the cabin. Samples the client pawn on the server and on the client every 0.1 s (gap = server vs client).
cd $(dirname $0); source f5_lib.sh
W=${W:-client}
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
run() { # $1 tag, $2 crouch 0/1, $3 host behind 0/1 (MissionStart first: no tools left on the floor)
  $B "server|MissionStart Cargo"; sleep 2
  py "d.teleport('$W', 0, -1350, yaw=-90)"; sleep 0.3
  py "d.teleport('server', 120, -700, yaw=-90)"; sleep 1
  $B "$W|RepairGive Extinguisher"; sleep 1
  if [ "$3" = 1 ]; then py "c=d.server_pawn('$W').get_actor_location(); d.teleport('server', c.x, c.y + ${GAP:-75}, yaw=-90)"; sleep 0.8; fi
  py "d.set_view('$W', 0, -90)"; sleep 0.3
  [ "$2" = 1 ] && py "d.pawn('$W').crouch()" && sleep 0.8
  [ "$3" = 1 ] && py "d.set_view('server', 0, -90)"
  NN=$(mark); echo "WINDOW $1 $NN"
  py "f5.sample(('client','server'), 3.0, 0.1, '$1')"; py "f5.hold_e('$W', 2.0, None)"; sleep 3.4
  [ "$2" = 1 ] && py "d.pawn('$W').un_crouch()"
  sleep 0.5
  echo "corrections in $1 window: $(corr $NN)"
  $B "$W|RepairGive Wrench"; sleep 0.6     # put the can down (hands it the wrench)
}
for r in ${RUNS:-stand crouch behind}; do case $r in stand) run stand 0 0;; crouch) run crouch 1 0;; behind) run behind 0 1;; esac; done
tail -n +$M $LOG | grep -a "SAMPLE \|Error for\|Corrected\|sprays" | cut -c30-220
