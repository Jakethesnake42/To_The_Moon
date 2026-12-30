# Pillbox P2 gun checks in 2-player PIE (editor-operator). Source after r2c_lib, s123_lib and pb_lib.
# gstart <server|client>: fresh PIE, quick launch to Cruise, the gunner mans, field on and woken (AUTO keeps flying)
# gstat <tag>: each machine's "here:" line (heat, lamps, needle, played counts) and the server's gun line
gstart() { local G=$1; stoppie; sleep 3; pbstart 2; local M=$(mark); pbquick
  for i in $(seq 1 60); do sleep 2; tail -n +$M $LOG | grep -aq -e "Phase 4/9: Cruise" && break; done
  $B "server|NavFieldGod on"; cord $G; $B "server|NavField on"; sleep 0.5; $B "server|NavFieldNow"; sleep 2; }
gstat() { local M=$(mark); $B "server|PillboxStatus"; $B "client|PillboxStatus"; sleep 1.5
  tail -n +$M $LOG | grep -a "here: \|gun \(ARMED\|SAFE\)" | grep -av Bridge | sed "s/.*\(here: \)/$1 \1/; s/.*\(gun \(ARMED\|SAFE\)\)/$1 server: \1/" | cut -c1-330; }
# grock <gunner> <size>: a NavRock 2.2 m above the nose axis (about the gunner's eye line), 5 s out; the gunner looks
# level along the nose and fires 2.2 s from 2 s; prints the server's hits and the bust lines on both machines
grock() { local G=$1 M; r2py "d.set_view('$G', 0, -90)"; sleep 0.5; M=$(mark)
  $B "server|NavRock $2 0 2.2 5"; sleep 2; rendw $G; r2py "d.key('$G','LeftMouseButton',2.2)"; sleep 4
  tail -n +$M $LOG | grep -a "HIT #\|BUST\|bust serial\|rock hit:" | grep -av "Bridge" | cut -c40-200; }
# gsuite <gunner> <tag> [lag_ms loss_pct]: fire 2 s, a medium rock, a small rock, an overheat (6 s of held fire), status each step
gsuite() { local G=$1 T=$2; gstart $G; [ -n "$3" ] && bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh $3 $4; r2py "d.set_view('$G', 0, -90)"; sleep 1; rendw $G; r2py "d.key('$G','LeftMouseButton',2.0)"; sleep 3
  gstat ${T}_fire; grock $G medium; sleep 2; grock $G small; gstat ${T}_rocks; sleep 3
  rendw $G; r2py "d.key('$G','LeftMouseButton',6.0)"; sleep 6.5; gstat ${T}_hot; }
