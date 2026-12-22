#!/bin/bash
# F6e-1 test 1+2 (client outside, floating, clipped; a manual Cruise; TAG names the lag level). From a still start behind
# the rear door: each of W S A D LeftShift LeftControl held HOLD s (default 1.5), then STATION HOLD (Space) to stop and
# Space again; then diagonals W+D, W+LeftShift, S+A+LeftControl; then a cap run (W 4.5 s); then the glide-past: W 1.2 s
# and let go, both copies tracked till still. Corrections (cc: the client's non-zero 'Client: Error for' lines, p.NetShowCorrections 1) are counted per item, in
# the thrust's start (first 0.4 s), the steady part, and the stop.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e_lib.sh
loadf6e
T=${TAG:-l0}; H=${HOLD:-1.5}
$B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1" "client|ttm.Eva.JetDebug 1" "server|ttm.Eva.JetDebug 1"
start() { $B "client|EvaJets 100"; sleep 0.3; py "f6e.put('client', 0, 350, 320, 0, 0)"; sleep 0.4; $B "client|EvaHold on"; sleep 3; $B "client|EvaHold off"; sleep 1.2; }
# one item: keys (space separated), hold secs, tag
item() {
  local keys="$1" hs=$2 tg=$3
  py "f6e.track($hs + 3.2, 0.1, '$T$tg', quiet=True)"
  local m0=$(mark)
  py "[d.key('client', k, $hs) for k in '$keys'.split()]"
  sleep 0.4; local m1=$(mark); sleep $(python -c "print(max(0.1,$hs-0.4))"); local m2=$(mark); sleep 3.3; local m3=$(mark)
  local c1=$(cc $m0 $m1); local c2=$(cc $m1 $m2); local c3="$(cc $m2 $m3) [$(ccl $m2 $m3)]"
  echo "ITEM $T $tg keys [$keys] ${hs}s | corrections start $c1 steady $c2 stop $c3 | $(trk $T$tg)"
}
[ "${ONLYGLIDE:-0}" = "1" ] || {
start; item "W" $H W
start; item "S" $H S
start; item "A" $H A
start; item "D" $H D
start; item "LeftShift" $H Up
start; item "LeftControl" $H Down
start; item "W D" $H WD
start; item "W LeftShift" $H WUp
start; item "S A LeftControl" $H SADn
start; py "f6e.view('client', 0, 0)"; sleep 0.3; item "W" 4.5 CAP
}
# glide-past: W 1.2 s with STATION HOLD on, let go: the hold brakes after the spool-down and re-anchors; both copies at rest
if [ "${ONLYGLIDE:-0}" = "1" ]; then :; fi
for g in 1 2; do
start; $B "client|EvaHold on"; sleep 1.5; py "f6e.track(6.5, 0.1, '${T}GL$g', quiet=True)"; G=$(mark); py "d.key('client','W',1.2)"; sleep 6.9
echo "GLIDE $T$g corrections $(cc $G) [$(ccl $G)] | $(trk ${T}GL$g)"
done
$B "client|EvaHold on"; sleep 0.2; ej client | grep -a "jets" | sed 's/.*ThePower/ThePower/' | cut -c1-220
echo "DONE $(mark)"
