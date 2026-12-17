#!/bin/bash
# F5 test 9b: after a client ZAP, the client's smack within 3 s is refused; the host's is not.
cd $(dirname $0); source f5_lib.sh
M=$(mark)
for i in 1 2 3 4 5 6 7 8; do
  $B "server|ShipDamage EngineBay Holed"; sleep 0.5
  py "f5.go('client', 'EngineBay', 100); d.teleport('server', 60, -490)"; sleep 1.0
  py "f5.aim('client', 'EngineBay'); f5.aim('server', 'EngineBay')"; sleep 0.4
  N=$(mark); py "f5.sample(('client',), 2.0, 0.05, 'zap$i')"; py "f5.hold_e('client', 0.2)"; sleep 2.2
  if tail -n +$N $LOG | grep -aq "ZAP (shoved"; then
    echo "ZAP on try $i, corrections in window: $(corr $N)"
    true
    py "f5.hold_e('server', 0.2)"; sleep 1.0
    break
  fi
done
tail -n +$M $LOG | grep -a "smacked\|shove\|Use begin" | cut -c1-200
