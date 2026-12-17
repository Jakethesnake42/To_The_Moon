#!/bin/bash
# F6b test 1: Dented CabinPort, the client takes the mallet from the board (RepairGive: the hook first), goes out and bangs
# it out: 5 hits at least 0.6 s apart. Fixed (BangedOut) on both machines, the board lamp, the PA line. GAP: seconds between
# presses (default 0.8); FAST=1 also tries two presses 0.3 s apart (the cooldown: no hit counted).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lcruise >/dev/null
loadf6b
M=$(mark); echo "MARK $M"
$B "server|ShipDamage CabinPort Dented"; sleep 1
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.5; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
# Both players outside (the server watches from outside); frame time over the hits
py "f6b.perf(8.0, 'PERF2OUT')"
py "f6b.stand('client','CabinPort',95,0,0)"; sleep 1.5
$B "client|RepairGive Mallet"; sleep 1.5; py "f6b.look('client','CabinPort')"; sleep 0.5
py "h = f6b.held('client'); f6b.log('client holds %s' % (h.get_name() if h else None))"; sleep 0.3
py "f6b.stand('server','CabinPort',260,60,-120)"; sleep 0.5; py "f6b.look('server','CabinPort')"; sleep 1
capl f6b_dent_before
if [ "${FAST:-0}" = "1" ]; then echo "FAST $(mark)"; py "d.key('client','E',0.12)"; sleep 0.3; py "d.key('client','E',0.12)"; sleep 1.0; fi
for i in 1 2 3 4 5; do echo "HIT $i $(mark)"; py "d.key('client','E',0.15)"; sleep ${GAP:-0.8}; [ $i = 3 ] && capl f6b_dent_mid; done
sleep 1.5; capl f6b_dent_after
$B "server|ShipDamageStatus server" "client|ShipDamageStatus"; sleep 1
jlog $M | grep -v "TRK"
