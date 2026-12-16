#!/bin/bash
# Buckling resets the unbelted-under-the-sign timer (Boarding, sign lit): wait for one -3 tick on everyone, then 20 s
# later the client buckles P-01 at its seat and the server unbelts it 2 s later. P-01's next -3 must come ~30 s after
# the unbelt, not with the others' next tick 10 s later. Run after s12_iconshot.sh (Boarding, all seated, unbelted).
cd $(dirname $0); source s12_lib.sh
M=$(mark); echo "MARK $M"
loads12
echo "waiting for a tick"
for i in $(seq 1 40); do tail -n +$M $LOG | grep -q "Ploom: mood -3 (unbelted" && break; sleep 1; done
sleep 19
py "d.teleport('client',0,-1150,180)"; sleep 1.2
py "p.use('client','PX_Seat_1A',1.3)"; sleep 2.0
$B "server|PaxUnbelt P-01"; sleep 40
tail -n +$M $LOG | grep -a "unbelted under\|buckled\|unbuckled\|PaxUnbelt\|Use complete" | cut -c1-200
