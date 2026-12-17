#!/bin/bash
# F5 test 9: EngineBay junction box. Wrench path (client: reseat 3 s, then shut). Then the smack path (client, holding a
# plate): smack until a ZAP, sampling the client's slide (server and client copies); the client is locked out 3 s, the host
# is not. Then a Dented box: the client smacks 5 times in 2 s (one bonk per 3 s).
cd $(dirname $0); source f5_lib.sh
M=$(mark); echo "MARK $M"
$B "server|MissionStart Cargo"; sleep 2
py "d.teleport('server', -60, -700, yaw=-90)"; sleep 0.3
py "f5.go('client', 'EngineBay', 100)"; sleep 1
$B "server|ShipDamage EngineBay Holed"; sleep 1
$B "client|RepairGive Wrench"; sleep 0.8
py "f5.aim('client', 'EngineBay')"; sleep 0.4
[ -n "$CAP" ] && cap5 ${CAP}_holed
py "f5.hold_e('client', 3.5)"; sleep 1.5
[ -n "$CAP" ] && cap5 ${CAP}_wrenching
sleep 3
py "f5.hold_e('client', 0.3)"; sleep 1.5
rs | grep -i "EngineBay"
$B "client|RepairGive Wrench"; sleep 0.3   # (no-op if still held)
# smack path
for i in 1 2 3 4 5 6 7 8; do
  $B "server|ShipDamage EngineBay Holed"; sleep 0.5
  py "f5.go('client', 'EngineBay', 100)"; sleep 1.0
  $B "client|RepairGive Plate"; sleep 0.8
  py "f5.aim('client', 'EngineBay')"; sleep 0.4
  N=$(mark)
  py "f5.sample(('client',), 2.0, 0.05, 'zap$i')"; py "f5.hold_e('client', 0.2)"; sleep 2.4
  if tail -n +$N $LOG | grep -aq "ZAP (shoved"; then
    echo "ZAP on try $i"
    [ -n "$CAP" ] && cap5 ${CAP}_zap
    py "f5.aim('client', 'EngineBay')"; sleep 0.3; py "f5.hold_e('client', 0.2)"; sleep 0.8     # within 3 s: refused
    py "d.teleport('server', 50, -380); f5.aim('server', 'EngineBay')"; sleep 0.5; py "f5.hold_e('server', 0.2)"; sleep 1.0   # host may
    break
  fi
  $B "client|RepairGive Wrench"; sleep 0.3
done
# Dented: bonks
$B "server|ShipDamage EngineBay Dented"; sleep 0.5
py "d.teleport('server', -60, -700)"; py "f5.go('client', 'EngineBay', 100)"; sleep 1
py "f5.aim('client', 'EngineBay')"; sleep 0.4
for i in 1 2 3 4 5; do py "f5.hold_e('client', 0.15, None)"; sleep 0.45; done
sleep 1
rlog $M | grep -v "back on its hook\|Drive\] .* look_at\|SNAP\|\[F5\]"
tail -n +$M $LOG | grep -a "refused\|BONK\|ringing\|buzzing\|Error for" | cut -c40-230
