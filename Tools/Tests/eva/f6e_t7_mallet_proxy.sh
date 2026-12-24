#!/bin/bash
# F6e-1 re-test: a mallet job on STATION HOLD (5 hits, the nudge and settle, corrections), then the jets figure each machine
# shows: the client spacewalker's own, the host's (server copy), and a proxy's (the host suits up and goes out, and the
# client's EvaStatus lists the host as a simulated proxy). Run after f6e_go.sh. TAG = lag level.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e_lib.sh
loadf6e
T=${TAG:-l0}MH; M=$(mark); echo "MARK $M"
$B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1"
$B "client|EvaHold off"; sleep 0.3; $B "server|ShipDamage CabinPort Dented"; sleep 1
py "f6b.stand('client','CabinPort',95,0,0)"; sleep 0.3; $B "client|EvaJets 100"; sleep 0.3; $B "client|EvaHold on"; sleep 0.5
$B "client|RepairGive Mallet"; sleep 1.5; py "f6b.look('client','CabinPort')"; sleep 2
py "f6e.ref('client','$T')"; A=$(mark)
for i in 1 2 3 4 5; do
  py "d.key('client','E',0.15)"; sleep 0.3; py "f6e.snap('$T','hit$i +0.3s')"; sleep 0.6; py "f6e.snap('$T','hit$i +0.9s')"
  [ $i = 3 ] && cape f6e_fix_${TAG:-l0}_hold_dent; sleep 0.1
done
sleep 1; echo "MALLET corrections $(cc $A) [$(ccl $A)] | jets-state corrections $(sed -n "$A,\$p" $LOG | grep -a "correction with the server's jets" | grep -av Bridge | wc -l)"
sed -n "$A,\$p" $LOG | grep -a "$T SNAP\|mallet hit [0-9]\|FIXED" | grep -av "Bridge\]" | cut -c50-200
echo "== jets figures"
$B "server|EvaSuit on"; sleep 1.5; $B "server|EvaOut"; sleep 2; $B "server|EvaHold on"; sleep 1
for v in 73 61 47; do
  $B "client|EvaJets $v" "server|EvaJets $v"; sleep 2.5
  m=$(mark); $B "client|EvaStatus"; sleep 0.8
  c=$(tail -n +$m $LOG | grep -av Bridge | grep -a "Client ToTheMoonPlayerState" | grep -a "jets [0-9]" | grep -o "^.*suit ON.*" | sed 's/.*\]   //' | sed 's/:.*jets \([0-9]*\)%.*/: \1%/' | tr '\n' ' ')
  m=$(mark); $B "server|EvaStatus"; sleep 0.8
  s=$(tail -n +$m $LOG | grep -av Bridge | grep -a "jets [0-9]" | grep -av "Client ToTheMoon" | sed 's/.*Display: \(\[[^]]*\]\)\? *//' | sed 's/:.*jets \([0-9]*\)%.*/: \1%/' | tr '\n' ' ')
  echo "set $v | client sees: $c | host sees: $s"
done
$B "server|EvaIn"; sleep 1
echo "DONE $(mark)"
