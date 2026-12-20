#!/bin/bash
# Stage 14c, the passenger with freight (Docs/MixedRuns_Plan.md "14c code, as built"): Mr. Vandersnoot (P-02, seat 1B)
# and his crate C-03. 2P PIE in Lvl_PassengerRun, MissionStart Mixed, the host pilots (NavPilot). FLIGHT:
#   A  run 1 + the clean half of run 4: C-03 loose at (0,-1100); in Cruise the sign goes off and the host banks hard
#      (slide -> CheckCrate, "Was that my crate?!"); bubble shot; ignored 20 s he walks to his crate ("Oh, my poor
#      crate...", -1 per 5 s); the client suits up and presses CYCLE in the hold (refused, UNSUITED PERSON IN THE HOLD);
#      Reassure while loose ("It's not even strapped down!"), strap C-03 at R2, Reassure ("That's better.", back to 1B).
#      Docked: CargoToZone All, he waits by the DELIVERIES pad, post shots (CARGO), sign ("Splendid!", lounge 3 s
#      later), post shots (SIGNED), horn, round-up, depart; results "Crate arrived intact.".
#   B  run 2, run 3 and the dented half of run 4: PaxFret; at his crate the sign goes on (want closes, he walks back);
#      sign off, PaxFret, the client seals the inner door before he gets there (knocks, -2 per 20 s); sign on, door
#      open; docked, C-03 dropped from 5 m on the berth (dent), CargoToZone All, sign, Depart; results Furious.
#   C  run 5 + the label: label shots of C-03 at 0.8 m (both Y faces, both machines), C-03 strapped; sign off in Cruise,
#      the roll (or PaxFret after 62 s), Reassure at his seat (+15, "Oh, good. Thank you."); sign on + PaxFret: call lamp.
# Shots to Saved/Shots/Mixed14c as m14c_<FLIGHT>_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/company/r1_lib.sh >/dev/null 2>&1
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage12/s12_lib.sh >/dev/null 2>&1
loads12 >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14c
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
F=${FLIGHT:-A}; R=${PREFIX:-m14c}_$F
M=$(mark); echo "MARK $M FLIGHT $F"
PQ="import importlib, m14probe, cargo_driver as d; importlib.reload(m14probe)"
q() { $B "@py|$PQ; $1" >/dev/null; sleep ${2:-0.6}; }
pz() { $B "@py|import cargo_driver as d, pf_driver as p, px, s12; $1" >/dev/null; sleep ${2:-0.8}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
TS=$(date +%s); el() { echo "T+$(( $(date +%s) - TS ))"; }
VAN="Vandersnoot\|C-03\|CheckCrate\|crate\|Crate\|UNSUITED\|Hello?\|Splendid\|LOOK at it\|lounge\|call button\|call lamp\|Reassure"
vl() { since $1 "$VAN" | grep -av "PLACE\|STATE\|ITEM\|CW \|Use begin\|Use complete\|Use (local)\|\[Grab\]\|LABEL\|crate(s)\|Depot crew took\|entered the hold\|secured at\|client copy" | head -${2:-20}; }
pax() { local m=$(mark); $B "server|PaxStatus"; sleep 1; tail -n +$m $LOG | grep -a "P-02" | grep -av "Bridge\]" | sed 's/.*LogPassengers: //; s/.*Display: //' | cut -c1-230 | head -2; }
moodshot() { pz "s12.mood('$1', ['P-02'])" 1; tail -n +$(( $(mark) - 30 )) $LOG | grep -a "P-02 (" | tail -2 | cut -c40-330; }
sign() { $B "server|SeatBeltSign $1"; sleep 1; }
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.3
$B "server|MissionStart Mixed"; sleep 2
since $M "Mission started\|Vandersnoot's\|freight label\|FreightLabel" | head -4
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1
q "m14probe.place('C-01', -80, -650, 40)"; q "m14probe.place('C-04', -80, -1250, 40)"
q "m14probe.place('L-01', 102, -840, 45)"; q "m14probe.place('L-02', 102, -900, 45)"; q "m14probe.place('L-03', 102, -960, 45)"; q "m14probe.place('L-04', 102, -880, 120)" 2
if [ "$F" = "C" ]; then
  q "m14probe.place('C-03', 0, -1100, 40)" 3
  q "m14probe.label('$F boarding')" 1; since $M "LABEL" | cut -c40-330
  # the label faces: +Y side then -Y side, each from 80 cm, both machines
  q "d._lookers.clear(); d.teleport('server', 0, -1020, -90); d.teleport('client', 0, -1180, 90)" 1.2
  q "d.look_at('server', (0, -1100, 60), True); d.look_at('client', (0, -1100, 60), True)" 1.5; cap14 ${R}_label_pY_server_mY_client
  q "d._lookers.clear(); d.teleport('server', 0, -1180, 90); d.teleport('client', 0, -1020, -90)" 1.2
  q "d.look_at('server', (0, -1100, 60), True); d.look_at('client', (0, -1100, 60), True)" 1.5; cap14 ${R}_label_mY_server_pY_client
  q "d._lookers.clear()"
fi
if [ "$F" != "C" ]; then q "m14probe.place('C-03', 0, -1480, 40)" 3; q "m14probe.label('$F boarding')" 1; since $M "LABEL $F" | cut -c40-330; fi
q "d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 1
$B "server|ReadyToLaunch"; sleep 2; $B "server|PreflightAllDone"; sleep 1.5
since $M "strapped at" | sed 's/.*LogPreflight: //' | head -4
q "m14probe.state('$F at launch', ['C-03'])" 1; since $M "STATE $F at launch" | sed -E 's/rem=None rel=(True|False) //g' | cut -c48-230
$B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; C0=$(mark); TS=$(date +%s); echo "CRUISE $C0"; $B "server|NavFuel 100"
vl $M 8
# Cruise stays on AUTO (120 s): holding it at zero throttle drifts the ship into the lane walls, which throws passengers.
case "$F" in
A)
  # C-03 went up strapped; unstrap it by hand and move it (over 300 cm: a re-anchor, not a slide) to the starboard aft corner
  q "m14probe.face_crate('server', 'C-03', 110)" 1.2; U0=$(mark); $B "@py|import cargo_driver as d; d.key('server','E',2.2)"; sleep 3
  since $U0 "unstrapped\|strapped" | head -2; q "d._lookers.clear()"
  q "m14probe.place('C-03', 100, -600, 40)" 1.5; q "m14probe.place('C-03', 100, -1100, 40)" 3; q "d.teleport('server', 60, -2100, -90)" 1
  sign off; sleep 3
  B0=$(mark); $B "server|NavPilot on" "server|NavAuto off"; sleep 0.5; q "m14probe.slidewatch('C-03', 8, 'bankL')" 0.1; $B "server|NavInput 0 -1 -1"; sleep 3.3; $B "server|NavInput off"; sleep 1.5
  if waitlog $B0 "Was that my crate" 5 >/dev/null; then echo "WANT (bank L) $(el)"; else
    q "m14probe.slidewatch('C-03', 8, 'bankR')" 0.1; $B "server|NavInput 0 1 1"; sleep 3.3; $B "server|NavInput off"; sleep 1.5
    if waitlog $B0 "Was that my crate" 5 >/dev/null; then echo "WANT (bank R) $(el)"; else echo "NO SLIDE WANT FROM BANKS $(el)"; q "m14probe.shove('C-03', -300, 0)" 0.5; waitlog $B0 "Was that my crate" 6 >/dev/null && echo "WANT (shove) $(el)" || echo "NO SLIDE WANT AFTER SHOVE $(el)"; fi
  fi
  $B "server|NavAuto on"; sleep 1
  since $B0 "SLIDEWATCH\|slid \|Felt motion: hard" | cut -c30-200; vl $B0 8
  pz "px.face('server', 'P-02', 120); px.face('client', 'P-02', 170)" 1.5; moodshot A_want; cap14 ${R}_checkcrate_bubble
  # Out of his way again (parked in front of his seat, the players box him in: 3 stuck re-paths and he gives up)
  q "d._lookers.clear(); d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 0.5
  W0=$(mark); waitlog $B0 "Oh, my poor crate" 75 >/dev/null && echo "AT CRATE $(el)" || echo "NOT AT CRATE $(el)"
  vl $B0 14; pax; q "m14probe.where('server', 'A at crate')" 0.5; pz "px.face('server', 'P-02', 150)" 1.2; cap14 ${R}_at_crate
  # the client suits up in the hold and presses the hold CYCLE panel (by the rear door)
  $B "client|EvaSuit on"; sleep 1; q "d._lookers.clear(); d.teleport('client', -110, -440, 180); d.look_at('client', (-200, -440, 168), True)" 1.2; Y0=$(mark); $B "@py|import cargo_driver as d; d.key('client','E',0.3)"; sleep 2.5
  since $Y0 "UNSUITED\|CYCLE\|Cycle\|refus" | head -4; cap14 ${R}_cycle_refused
  $B "client|EvaSuit off"; sleep 1; q "d._lookers.clear(); d.teleport('client', -60, -2000, -90)" 0.5
  # reassure while loose
  pax; pz "d._lookers.clear(); px.face('server', 'P-02', 100)" 1.2; R0=$(mark); pz "s12.use_pax('server', 'P-02', 1.4)" 2.5; since $R0 "Vandersnoot\|Reassure\|strapped" | head -4
  # strap C-03 at R2 (move it over 300 cm first), then reassure again
  q "m14probe.place('C-03', 0, -1100, 40)" 2
  q "d._lookers.clear(); d.teleport('server', 80, -1210, 90); d.look_at('server', (80, -1100, 20), True)" 1.0; $B "@py|import cargo_driver as d; d.key('server','E',2.2)"; sleep 3
  since $R0 "strapped\|No crate" | head -2; sleep 4; pax
  pz "d._lookers.clear(); px.face('server', 'P-02', 100)" 1.2; R1=$(mark); pz "s12.use_pax('server', 'P-02', 1.4)" 2.5; since $R1 "Vandersnoot\|Reassure" | head -4
  waitlog $R1 "Vandersnoot sat in 1B" 40 >/dev/null; sleep 2; echo "BACK? $(el)"; pax
  since $W0 "Vandersnoot: mood" | head -8
  # arrival: the Turnaround
  $B "server|NavInput off"; sleep 0.5; T=$(mark); $B "server|DockNow"; waitlog $T "Turnaround: the shore clock runs" 40 >/dev/null; echo "TURNAROUND $(el)"
  pz "p.go('server','PF_DoorLatch')"; pz "p.use('server','PF_DoorLatch',1.8)" 2.6; pz "p.go('server','PF_DoorButton_Inside')"; pz "p.use('server','PF_DoorButton_Inside',0.2)" 4
  $B "server|CargoToZone All"; sleep 2
  # Both players in the cabin while he walks out to the pad (in the doorway or the aisle they block him)
  q "d._lookers.clear(); d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 0.5
  $B "client|SeatBeltSign off"; sleep 1; $B "client|PaxUnbelt All"; sleep 1
  waitlog $T "wait for my crate" 90 >/dev/null && echo "PAD WALK $(el)" || echo "NO PAD WALK $(el)"; sleep 14
  vl $T 12
  q "m14probe.where('server', 'A pad')" 0.5; pz "d._lookers.clear(); px.face('server', 'P-02', 220); px.face('client', 'P-02', 300)" 1.5; cap14 ${R}_by_the_pad
  q "m14probe.look_post('server', 150, 0)" 1.0; q "d.teleport('client', 0, -330, 90); d.look_at('client', (-140, -140, 246), True)" 1.5; cap14 ${R}_post_cargo_headon150_ramp
  S1=$(mark); $B "server|SignDelivery"; sleep 6; echo "SIGNED $(el)"; since $S1 "Vandersnoot\|Splendid\|lounge\|Receipt frozen" | head -8
  q "m14probe.look_post('server', 150, 0)" 1.0; q "d.look_at('client', (-140, -140, 246), True)" 1.5; cap14 ${R}_post_signed_headon150_ramp
  q "d._lookers.clear(); d.teleport('server', -20, -560, 90); d.teleport('client', 20, -560, 90)" 1
  H=$(mark); $B "server|ShoreHorn"; waitlog $H "Shore leave: all aboard" 75 >/dev/null || { $B "server|PaxToShip All"; waitlog $H "Shore leave: all aboard" 30 >/dev/null; }
  echo "ALL ABOARD $(el)"; waitlog $T "Phase 9/10" 20 >/dev/null
  D=$(mark); $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1; $B "server|RefuelFill 100"; sleep 2; $B "server|Depart"; waitlog $D "Run summary built" 40 >/dev/null; sleep 3 ;;
B)
  sign off; sleep 1; F0=$(mark); $B "server|PaxFret P-02"; sleep 1; vl $F0 4
  waitlog $F0 "Oh, my poor crate" 75 >/dev/null && echo "AT CRATE $(el)" || echo "NOT AT CRATE $(el)"
  # CYCLE with him in the hold: the suited client seals the inner wheel from the hold side, presses the hold CYCLE panel
  Y0=$(mark); $B "client|EvaSuit on"; sleep 1; q "d._lookers.clear(); d.teleport('client', 0, -1560, -90); d.look_at('client', (0, -1639, 140), True)" 1.0; $B "@py|import cargo_driver as d; d.key('client','E',2.6)"; sleep 3.2
  q "d._lookers.clear(); d.teleport('client', -110, -440, 180); d.look_at('client', (-200, -440, 168), True)" 1.2; $B "@py|import cargo_driver as d; d.key('client','E',0.3)"; sleep 2.5; cap14 ${R}_cycle_unsuited
  since $Y0 "UNSUITED\|CYCLE\|refus\|sealed\|Sealed\|SEALED\|wheel" | head -6
  q "d._lookers.clear(); d.teleport('client', 0, -1560, -90); d.look_at('client', (0, -1639, 140), True)" 1.0; $B "@py|import cargo_driver as d; d.key('client','E',2.6)"; sleep 3.2; $B "client|EvaSuit off"; sleep 0.5
  q "d._lookers.clear(); d.teleport('client', -60, -2000, -90)" 0.5; since $Y0 "open\|OPEN\|unsealed" | grep -av "Bridge" | head -3
  sleep 3; G0=$(mark); sign on; sleep 4; echo "SIGN ON (run 2) $(el)"; vl $G0 6
  waitlog $G0 "Vandersnoot sat in 1B" 40 >/dev/null; sleep 3; pax
  # run 3: seal the inner door before he gets there
  sign off; sleep 1; F1=$(mark); $B "server|PaxFret P-02"; sleep 1; vl $F1 3
  pz "d.teleport('client', 0, -1730, 90)" 0.6; pz "p.use('client','EVA_Wheel_Hold', 2.4)" 3.4; echo "SEALED $(el)"; since $F1 "inner door\|Inner door\|sealed\|SEALED" | head -2
  pz "d.teleport('client', -90, -1900, 60)" 0.5
  waitlog $F1 "I just want to see my crate" 60 >/dev/null && echo "KNOCK $(el)" || echo "NO KNOCK $(el)"
  sleep 45; vl $F1 14; q "m14probe.where('server', 'B door')" 0.5; pz "px.face('server', 'P-02', 150)" 1.2; cap14 ${R}_door_knock
  since $F1 "Vandersnoot: mood" | head -6
  G1=$(mark); sign on; sleep 2; pz "d.teleport('client', 0, -1730, 90)" 0.6; pz "p.use('client','EVA_Wheel_Hold', 2.4)" 3.4; vl $G1 5
  waitlog $G1 "Vandersnoot sat in 1B" 40 >/dev/null; sleep 2; pax
  # docked: dent C-03 on the berth
  $B "server|NavInput off"; sleep 0.5; T=$(mark); $B "server|DockNow"; waitlog $T "Turnaround: the shore clock runs" 40 >/dev/null; echo "TURNAROUND $(el)"
  pz "p.go('server','PF_DoorLatch')"; pz "p.use('server','PF_DoorLatch',1.8)" 2.6; pz "p.go('server','PF_DoorButton_Inside')"; pz "p.use('server','PF_DoorButton_Inside',0.2)" 4
  q "m14probe.place('C-03', 0, 250, 500)" 4; since $T "C-03.*dent\|Dent\|dented\|Careful with that" | head -4
  $B "server|CargoToZone All"; sleep 3
  q "m14probe.look_post('server', 150, 0)" 1.0; q "d.look_at('server', (-140, -140, 246), True); d.teleport('client', 0, -330, 90); d.look_at('client', (-140, -140, 246), True)" 1.5; cap14 ${R}_post_cargo_crown_headon150_ramp
  S1=$(mark); $B "server|SignDelivery"; sleep 4; since $S1 "Vandersnoot\|LOOK at it\|Receipt frozen" | head -6
  q "m14probe.look_post('server', 150, 0)" 1.0; q "d.look_at('server', (-140, -140, 246), True); d.look_at('client', (-140, -140, 246), True)" 1.5; cap14 ${R}_post_signed_crown_headon150_ramp; q "d._lookers.clear()"
  D=$(mark); $B "server|Depart"; waitlog $D "Run summary built" 40 >/dev/null; sleep 3 ;;
C)
  sign off; sleep 1; echo "SIGN OFF $(el)"
  if waitlog $C0 "Is my crate all right back there" 64 >/dev/null; then echo "ROLL FIRED $(el)"; else echo "ROLL MISSED $(el)"; $B "server|PaxFret P-02"; sleep 2; fi
  vl $C0 6
  pz "px.face('server', 'P-02', 100)" 1.2; R0=$(mark); pz "s12.use_pax('server', 'P-02', 1.4)" 2.5; since $R0 "Vandersnoot\|Reassure" | head -5
  # dae9ccc add-on 1: strap-shove-strap, then the want again and Reassure at his seat: no second +15
  sleep 2; q "m14probe.state('C strapped', ['C-03'])" 1; since $R0 "STATE C strapped" | sed -E 's/rem=None rel=(True|False) //g' | cut -c48-200
  X0=$(mark); q "m14probe.place('C-03', 100, -600, 40)" 2; q "m14probe.place('C-03', 0, -1100, 40)" 2
  q "d._lookers.clear(); d.teleport('server', 80, -1210, 90); d.look_at('server', (80, -1100, 20), True)" 1.0; $B "@py|import cargo_driver as d; d.key('server','E',2.2)"; sleep 3
  since $X0 "strapped\|No crate\|Was that" | head -3
  $B "server|PaxFret P-02"; sleep 2; vl $X0 4
  pz "d._lookers.clear(); px.face('server', 'P-02', 100)" 1.2; R2=$(mark); pz "s12.use_pax('server', 'P-02', 1.4)" 2.5; since $R2 "Vandersnoot\|Reassure" | head -5
  sleep 3; G0=$(mark); sign on; sleep 2; $B "server|PaxFret P-02"; sleep 4; vl $G0 6; pz "s12.lamps('C sign on')" 1; since $G0 "LAMPS" | head -1; tail -n +$G0 $LOG | grep -a "^ server:\|^ client:" | head -2 | cut -c1-200
  pz "px.face('server', 'P-02', 130); px.face('client', 'P-02', 180)" 1.5; cap14 ${R}_call_lamp
  # dae9ccc add-on 2: MissionJump Payout from Cruise (the unload skipped): "Saw his crate. Furious.", mood 0
  $B "server|NavInput off"; sleep 0.5; T=$(mark); $B "server|MissionJump Payout"; waitlog $T "Run summary built" 30 >/dev/null; sleep 3
  since $T "Vandersnoot\|Receipt frozen\|C-03" | grep -av "Use \|LABEL" | head -8 ;;
K)
  # run 3: the inner door sealed before he gets there: he waits about 90 cm short and knocks, -2 per 20 s
  sign off; sleep 1; F1=$(mark); $B "server|PaxFret P-02"; sleep 1; vl $F1 3
  q "d.teleport('client', 0, -1730, 90)" 0.6; pz "p.use('client','EVA_Wheel_Hold', 2.4)" 3.4; echo "SEALED $(el)"; since $F1 "Inner door" | head -2
  q "d.teleport('client', -90, -1900, 60)" 0.5
  waitlog $F1 "I just want to see my crate" 60 >/dev/null && echo "KNOCK $(el)" || echo "NO KNOCK $(el)"
  for i in 1 2 3 4 5 6 7; do $B "@py|import px, cargo_driver as d; a=px.pax(d.pc('server'))['P-02']; l=a.get_actor_location(); unreal.log('[P02] knock at (%.0f, %.0f) %.0f cm short of the door plane y -1639' % (l.x, l.y, -1639 - l.y))" >/dev/null; sleep 6; done
  vl $F1 16 | grep -av "slid "; since $F1 "\[P02\]" | cut -c30-140
  pz "d._lookers.clear(); px.face('server', 'P-02', 150)" 1.2; cap14 ${R}_door_knock
  G1=$(mark); sign on; sleep 1; q "d.teleport('client', 0, -1730, 90)" 0.6; pz "p.use('client','EVA_Wheel_Hold', 2.4)" 3.4; vl $G1 5
  waitlog $G1 "Vandersnoot sat in 1B" 40 >/dev/null; sleep 2; pax
  $B "server|NextRun" ;;
esac
if [ "$F" != "K" ]; then
  since $T "Run summary built"; stmt server >/dev/null; sleep 1
  m14 "m14probe.stmt_texts('server','S'); m14probe.stmt_texts('client','C')" 2 | grep -a "Vandersnoot\|intact\|Furious\|crate" | cut -c1-200
  q "d._lookers.clear()"; cap14 ${R}_results
fi
echo "DONE $(mark)"
