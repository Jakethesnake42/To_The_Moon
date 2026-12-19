#!/bin/bash
# Cabin refit round 3 (the pull's door funnel, the ring rope from the fairlead). Fresh passenger AUTO Cruise (bcruise).
#  PART=snag  : host strapped into JS_JumpSeat_Port; the client standing in the hold at (-100,-900); P-03 unbelted, put
#               at (-120,-700) 0.6 s before the burst (as s11_retest_E). EventBlowout. CT / PT tracks (X must centre
#               toward 0 through the door), [Pull] lines, jump seat TRACK (must be 0 cm). Shot r3_funnel mid-pull.
#               Then the LIFE RING: ttm.Ring.ThrowAt pax 250, LINE lines (LineExit vs the rope), ttm.Ring.Reel on, the
#               rescue lines and the bonus.
#  PART=inner : host standing in the cabin at (0,-1900), the client in the jump seat; EvaCycle open (seals the inner
#               door, vents the hold); EventBlowout: the burst must say SEALED and the host must move 0 cm.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/layout/refit_lib.sh
$B "@py|import importlib, refit_js; importlib.reload(refit_js)"; P="$P, refit_js"
G=$(mark); [ "${SKIPGO:-0}" = "1" ] || bcruise >/dev/null
M=$(mark); echo "MARK $M"; if tail -n +$G $LOG 2>/dev/null | grep -aq "NO PC for server"; then echo "== PIE GONE"; exit 3; fi
if [ "${PART:-snag}" = "snag" ]; then
  py "d._lookers.clear(); d.teleport('server', -120, -2490, 90)"; sleep 1; py "p.use('server','JS_JumpSeat_Port')"; sleep 1.8
  $B "server|SeatBeltSign off"; sleep 0.5; $B "server|PaxUnbelt P-03"; sleep 0.3; $B "server|PaxStand P-03"; sleep 2
  py "d.teleport('client', -100, -900, -90)"; sleep 1.5
  $B "server|p.NetShowCorrections 1" "client|p.NetShowCorrections 1"
  $B "server|EventBlowout"; py "refit_js.crewtrack('client', 8.0, 0.25, 'SNAG'); refit_js.track(9, 'snag')"; sleep 2.4
  py "px.place('P-03', -120, -700, 125, 90); s13.paxtrack(6, 0.25, 'SNAGPX')"; sleep 1.3
  # mid-pull shot from the cabin's aft end (the host's seat view is forward: a separate camera is the client's own view)
  capr r3_funnel; sleep 7
  $B "server|p.NetShowCorrections 0" "client|p.NetShowCorrections 0"
  echo "== snag"; tail -n +$M $LOG | grep -a "\[Pull\]\|sliding on after\|watched by the door\|ejected out of the rear door\|Adrift\|adrift\|\[JS\] TRACK\|\[JS\] CT SNAG\|PT SNAGPX\|PAXTRACK SNAGPX\|\] SNAGPX" | grep -av "Bridge\|aboard: 0 cm" | cut -c40-260
  echo "   corrections: $(tail -n +$M $LOG | grep -a -c 'Error for')"
  sleep 3; R=$(mark); echo "== ring"
  $B "server|ttm.Ring.ThrowAt pax 250"; sleep 1.5; py "refit_js.lines('server','ring'); refit_js.lines('client','ring')"; sleep 1
  $B "server|ttm.Ring.Reel on"; for i in $(seq 1 20); do sleep 3; tail -n +$R $LOG | grep -aq "rescued\|back aboard" && break; done; sleep 4
  $B "server|ttm.Ring.Status"; sleep 1
  tail -n +$R $LOG | grep -a "\[Ring\]\|\[JS\] LINE\|rescued\|back aboard\|bonus\|Bonus\|125" | grep -av "Bridge" | cut -c40-260 | head -30
elif [ "$PART" = "late" ]; then
  # Witness counting with a late ejection: the host strapped into the jump seat, P-03 put at (-120,-700) (out early in
  # the burst), the client at (0, LY, default -2080) on LAG/LOSS (default 200/2): out at or after the burst end. Expect one
  # "witness(es) saw" line, a "went out late in the same burst" line, and -5 once per passenger still aboard.
  bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh ${LAG:-200} ${LOSS:-2} >/dev/null
  py "d._lookers.clear(); d.teleport('server', -120, -2490, 90)"; sleep 1; py "p.use('server','JS_JumpSeat_Port')"; sleep 1.8
  $B "server|SeatBeltSign off"; sleep 0.5; $B "server|PaxUnbelt P-03"; sleep 0.3; $B "server|PaxStand P-03"; sleep 2
  py "d.teleport('client', 0, ${LY:--2080}, -90)"; sleep 2
  $B "server|EventBlowout"; sleep 2.4; py "px.place('P-03', -120, -700, 125, 90)"; sleep 12
  bash /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh 0 0 >/dev/null
  tail -n +$M $LOG | grep -a "\[Pull\] Burst\|out of the rear door (Blowout)\|witness\|went out late\|saw someone go out\|stays aboard: 0 cm" | grep -av "Bridge" | cut -c40-230
elif [ "$PART" = "funnelshot" ]; then
  # The host watches from the cabin's aft end (X 60, Y -2400, looking aft at the rear door), HUD off. The client stands
  # at (-100,-900) in the hold and P-03 is put at (-120,-700): both snag-line spots, so the funnel to X 0 shows.
  $B "server|SeatBeltSign off"; sleep 0.5; $B "server|PaxUnbelt P-03"; sleep 0.3; $B "server|PaxStand P-03"; sleep 2
  py "d._lookers.clear(); d.teleport('server', 60, -2400, 90); d.teleport('client', -100, -900, -90)"; sleep 1
  py "d.set_view('server', -4, 90)"; $B "server|MissionHUD toggle"; sleep 1
  $B "server|EventBlowout"; sleep 2.4; py "px.place('P-03', -120, ${PXY:--700}, 125, 90); d.set_view('server', -4, 90)"
  for i in $(seq 1 40); do tail -n +$M $LOG | grep -aq "\[Pull\] Burst [0-9]* (Blowout)" && break; sleep 0.1; done; sleep ${SHOTAT:-0.3}
  capr r3_funnel_aft; sleep 6; $B "server|MissionHUD toggle"
  tail -n +$M $LOG | grep -a "out of the rear door\|stays aboard: [1-9]\|Burst [0-9]* over" | grep -av "Bridge" | cut -c40-200
elif [ "$PART" = "row3shot" ]; then
  # Row 3 (Y -2150, the host) stays aboard; the client watches from the cabin's aft end (X 60, Y -2400). Shots after
  # the burst: the host's own view of the open door ahead, and the client's view down the ship.
  py "d._lookers.clear(); d.teleport('server', 0, -2150, 90); d.teleport('client', 60, -2400, 90)"; sleep 1
  py "d.set_view('client', -4, 90); d.set_view('server', -4, 90)"; $B "server|MissionHUD toggle" "client|MissionHUD toggle"; sleep 1
  $B "server|EventBlowout"; sleep 9; py "d.set_view('client', -4, 90); d.set_view('server', -4, 90)"; sleep 0.5
  capr r3_row3_aboard; $B "server|MissionHUD toggle" "client|MissionHUD toggle"
  tail -n +$M $LOG | grep -a "out of the rear door\|stays aboard: [1-9]\|Burst [0-9]* over" | grep -av "Bridge" | cut -c40-200
elif [ "$PART" = "ring" ]; then
  # Only the passenger goes out: host in the jump seat, client at the cabin's aft end (Y -2400 stays aboard).
  py "d._lookers.clear(); d.teleport('server', -120, -2490, 90)"; sleep 1; py "p.use('server','JS_JumpSeat_Port')"; sleep 1.8
  $B "server|SeatBeltSign off"; sleep 0.5; $B "server|PaxUnbelt P-03"; sleep 0.3; $B "server|PaxStand P-03"; sleep 2
  py "d.teleport('client', 0, -2400, -90)"; sleep 1.5; $B "server|ttm.Ring.Reel off"
  $B "server|EventBlowout"; sleep 2.4; py "px.place('P-03', -120, -700, 125, 90)"; sleep 4
  R=$(mark); $B "server|ttm.Ring.ThrowAt pax 250"
  for i in $(seq 1 12); do sleep 1; tail -n +$R $LOG | grep -aq "catches the life ring" && break; done; sleep 0.5
  py "refit_js.lines('server','ring'); refit_js.lines('client','ring')"; sleep 0.5; $B "server|ttm.Ring.Reel on"
  for i in $(seq 1 40); do sleep 2; tail -n +$R $LOG | grep -aq "rescued\|back aboard" && break; done; sleep 3
  tail -n +$M $LOG | grep -a "\[Ring\]\|LINE ring .* BO_\|rescued\|back aboard\|bonus\|out of the rear door\|Burst [0-9]* over" | grep -av "Bridge" | cut -c40-260
else
  py "d._lookers.clear(); d.teleport('client', -120, -2490, 90)"; sleep 1; py "p.use('client','JS_JumpSeat_Port')"; sleep 1.8
  py "d.teleport('server', 0, -1900, -90)"; sleep 1
  $B "server|EvaCycle open"; sleep 6; $B "server|EvaStatus server"; sleep 1
  py "refit_js.track(9, 'inner')"; $B "server|EventBlowout"; sleep 10
  tail -n +$M $LOG | grep -a "\[Pull\]\|EvaCycle\|Airlock\|\[JS\] TRACK\|refus" | grep -av "Bridge" | cut -c40-260 | head -20
fi
