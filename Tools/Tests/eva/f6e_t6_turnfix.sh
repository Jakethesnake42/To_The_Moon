#!/bin/bash
# F6e-1 re-test of the hold fix (46d5633): the client holds behind the rear door while the host flies a hard turn
# (NavInput 0.5 1 1 0 for 6 s), then levels. Per turn: the client's corrections (cc), the client-log "correction with the
# server's jets" lines, "station hold overpowered" / "catching", the tank before and after, and when the client settles again
# (the first 0.5 s snap after levelling with speed under 5 cm/s). TAG = lag level, TURNS = how many hard turns (default 1),
# GENTLE=1 adds a gentle turn first, IDLE=1 adds a 20 s still hold first.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e_lib.sh
loadf6e
T=${TAG:-l0}; M=$(mark); echo "MARK $M"
$B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1"
tank() { ej client | grep -a -o "jets [0-9]*%" | tail -1 | tr -dc 0-9; }
setup() { $B "client|EvaHold off"; sleep 0.3; py "f6e.put('client', 0, 350, 320, 0, 0)"; sleep 0.5; $B "client|EvaJets 100"; sleep 0.3; $B "client|EvaHold on"; sleep 4; }
counts() { # $1 from mark
  local a=$1 b=$(mark)
  echo "  corrections $(cc $a $b) [$(ccl $a $b)]"
  echo "  jets-state corrections $(sed -n "${a},${b}p" $LOG | grep -a "correction with the server's jets" | grep -avc Bridge)"
  sed -n "${a},${b}p" $LOG | grep -a "station hold overpowered\|station hold catching\|correction with the server's jets" | grep -av Bridge | cut -c1-24,40-220 | head -12
}
setup
if [ -n "$IDLE" ]; then
  py "f6e.ref('client','${T}ID')"; t0=$(tank); a=$(mark); sleep 20; t1=$(tank)
  py "f6e.snap('${T}ID','after 20 s')"; echo "IDLE 20 s: tank $t0 -> $t1"; counts $a
  sed -n "${a},\$p" $LOG | grep -a "${T}ID SNAP" | cut -c50-200
fi
if [ -n "$GENTLE" ]; then
  setup; py "f6e.ref('client','${T}GN')"; a=$(mark); $B "server|NavInput 0 0.3 0 0"
  for i in 1 2 3 4 5; do sleep 1; py "f6e.snap('${T}GN','gentle +${i}s')"; done
  $B "server|NavInput 0 0 0 0"; for i in 1 2 3; do sleep 1; py "f6e.snap('${T}GN','gentle level +${i}s')"; done
  echo "GENTLE"; counts $a; sed -n "${a},\$p" $LOG | grep -a "${T}GN SNAP" | cut -c50-200
fi
for n in $(seq 1 ${TURNS:-1}); do
  setup; py "f6e.ref('client','${T}H$n')"; t0=$(tank); a=$(mark)
  $B "server|NavInput 0.5 1 1 0"
  for i in 1 2 3 4 5 6; do sleep 1; py "f6e.snap('${T}H$n','turn +${i}s')"; done
  [ $n = 1 ] && cape f6e_fix_${T}_hardturn
  $B "server|NavInput 0 0 0 0"; L=$(mark)
  for i in $(seq 1 24); do sleep 0.5; py "f6e.snap('${T}H$n','level +$((i*5/10)).$((i*5%10))s')"; [ $i = 12 ] && tm=$(tank); done
  t1=$(tank); sleep 1
  echo "HARD $n: tank $t0 -> $t1 (cost $((t0-t1))%); at level +6 s (re-anchored) $tm: turn cost $((t0-tm))%, then $((tm-t1))% over the next ~7 s of holding"
  echo "  levelled at mark $L; corrections during the turn $(cc $a $L), after levelling $(cc $L)"
  counts $a
  sed -n "${a},\$p" $LOG | grep -a "\[F6E\] ${T}H$n SNAP" | cut -c50-200 > /tmp/f6e_h.txt; grep -a "turn +6s\|level +[0-9]*\.[05]s" /tmp/f6e_h.txt | head -26
  echo "  settled: $(grep -a 'level +' /tmp/f6e_h.txt | awk -F'speed local ' '{split($2,s," "); if (s[1]+0<5 && !f) {f=1; match($0,/level \+[0-9.]+s/); print substr($0,RSTART,RLENGTH)}}')"
  echo "  felt lines:"; sed -n "${a},\$p" $LOG | grep -a "Felt motion" | grep -av Bridge | cut -c12-24,55-160 | head -8
done
echo "DONE $(mark)"
