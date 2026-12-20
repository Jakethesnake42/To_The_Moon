#!/bin/bash
# Stage 14d check D part 2 (2P PIE, Lvl_PassengerRun, Mixed): Mrs. Kowalski (P-03) and her oversize item (ITEM=Tuba or
# Canoe) loose in the hold. In Cruise with the sign off the host banks hard (FRET=bank) until she says "Was that my <item>?!"
# (PaxFret P-03 as the fallback, or FRET=fret to go straight to it); she walks to it: she must stand beside it, not under
# or on it. Shots to Saved/Shots/Mixed14d.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh >/dev/null 2>&1
M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14d; mkdir -p $M14SHOTS
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mixed/m14_lib.sh >/dev/null 2>&1
Q="import importlib, m14d, m14probe, cargo_driver as d; importlib.reload(m14d)"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
ITEM=${ITEM:-Tuba}; FRET=${FRET:-bank}; TS=$(date +%s); el() { echo "T+$(( $(date +%s) - TS ))"; }
KOW="Kowalski\|P-03\|tuba\|canoe\|O-01"
M=$(mark)
$B "server|EventBlowoutRoll off" "server|NavField off"; sleep 0.3
$B "server|MissionStart Mixed"; sleep 2; $B "server|Oversize $ITEM"; sleep 1.5
$B "server|PaxAboard All"; sleep 2; $B "server|PaxSeat All"; sleep 2; $B "server|PaxBelt All"; sleep 1
# the freight crates along the port wall (strapped at L1..L3), the aisle clear for her walk aft
q "m14probe.place('C-01', -150, -700, 40)"; q "m14probe.place('C-04', -150, -900, 40)"; q "m14probe.place('C-03', -150, -1150, 40)"
q "m14probe.place('L-01', 102, -840, 45)"; q "m14probe.place('L-02', 102, -900, 45)"; q "m14probe.place('L-03', 102, -960, 45)"; q "m14probe.place('L-04', 102, -880, 120)" 2
# the item goes up strapped (a loose one slides 4 m aft at lift-off and dents); unstrapped by hand in Cruise
q "m14d.place('$ITEM', 30, -1150, 40, 90)" 3
$B "server|PreflightAllDone"; sleep 1.5; since $M "strapped at" | grep -a "O-01\|C-0" | sed 's/.*LogPreflight: //' | head -4
q "d.teleport('server', 60, -2100, -90); d.teleport('client', -60, -2000, -90)" 1
$B "server|ReadyToLaunch"; sleep 2; $B "server|CheckSign All"; sleep 1; $B "server|LaunchNow"
waitlog $M "Cruise (untimed" 200 >/dev/null; C0=$(mark); TS=$(date +%s); echo "CRUISE"; $B "server|NavFuel 100"
q "m14d.ov('cruise')" 1; since $C0 "OV cruise $ITEM server" | sed -E 's/ tag \[.*//'
U0=$(mark); # (E on the item from the aisle found nothing to use here; PropSecure off releases it the same way)
q "c=m14d.item('server','$ITEM').get_actor_location(); d._lookers.clear(); d.teleport('server', c.x, c.y-130, 90); d.look_at('server', (c.x, c.y, c.z+40), True)" 1.2
$B "server|PropSecure off"; sleep 1.5; since $U0 "PropSecure: \|released from" | head -2 | cut -c1-200
# the crew out of her way: aft end of the hold
q "d._lookers.clear(); d.teleport('server', -20, -520, -90); d.teleport('client', 70, -520, -90)" 1
q "m14d.ov('loose')" 1; since $U0 "OV loose $ITEM server" | sed -E 's/ tag \[.*//'
$B "server|SeatBeltSign off"; sleep 3
B0=$(mark)
if [ "$FRET" = bank ]; then
  $B "server|NavPilot on" "server|NavAuto off"; sleep 0.5; $B "server|NavInput 0 -1 -1"; sleep 3.3; $B "server|NavInput off"; sleep 1.5
  if waitlog $B0 "Was that my" 5 >/dev/null; then echo "WANT (bank L) $(el)"; else
    $B "server|NavInput 0 1 1"; sleep 3.3; $B "server|NavInput off"; sleep 1.5
    if waitlog $B0 "Was that my" 5 >/dev/null; then echo "WANT (bank R) $(el)"; else echo "NO WANT FROM BANKS, PaxFret $(el)"; $B "server|PaxFret P-03"; sleep 2; fi
  fi
  $B "server|NavAuto on"; sleep 1
else
  $B "server|PaxFret P-03"; sleep 2
fi
since $B0 "Was that my\|slid \|Is my\|CheckCrate" | grep -a "$KOW\|Was that" | cut -c1-200 | head -4
q "d._lookers.clear(); d.teleport('server', -20, -520, -90); d.teleport('client', 70, -520, -90)" 0.5
waitlog $B0 "Oh, my poor $(echo $ITEM | tr A-Z a-z)" 80 >/dev/null && echo "AT ITEM $(el)" || echo "NOT AT ITEM $(el)"
since $B0 "Oh, my poor\|gave up\|stuck\|in the aisle\|walks aft" | grep -a "$KOW\|Oh, my" | cut -c1-200 | head -6
sleep 2; q "m14d.pax_by('$ITEM', 'P-03', 'at+2s')" 4; q "m14d.pax_by('$ITEM', 'P-03', 'at+6s'); m14d.side_of('$ITEM', 'P-03', 'at+6s'); m14d.side_of('$ITEM', 'P-03', 'at+6s', 'client')" 1
since $B0 "BESIDE\|SIDE \|wringing his hands" | grep -a "Kowalski\|BESIDE\|SIDE" | cut -c1-300
q "import px; px.face('server', 'P-03', 170); k=px.pax(d.pc('server'))['P-03'].get_actor_location(); d.teleport('client', -100, -1560, 60); d.look_at('client', (k.x, k.y, k.z), True)" 1.5; cap14 m14d_D_kowalski_beside_${ITEM}${SFX:-}
if [ "${VAN:-0}" = 1 ]; then
  # C-03 regression: Vandersnoot's fret walk to his crate (loose at the port wall)
  V0=$(mark); $B "server|PaxFret P-02"; sleep 1
  waitlog $V0 "Oh, my poor crate" 80 >/dev/null && echo "VAN AT CRATE $(el)" || echo "VAN NOT AT CRATE $(el)"; sleep 2
  q "m14d.side_of_crate('C-03', 'P-02', 'van')" 1
  since $V0 "Vandersnoot\|SIDEC" | grep -a "Is my\|wringing\|Oh, my poor\|stuck\|can't get\|SIDEC" | cut -c1-300
  q "import px; px.face('server', 'P-02', 170); k=px.pax(d.pc('server'))['P-02'].get_actor_location(); d.teleport('client', -40, -1560, 60); d.look_at('client', (k.x, k.y, k.z), True)" 1.5; cap14 m14d_D_vandersnoot_beside_C03${SFX:-}
fi
echo "DONE $(mark)"
