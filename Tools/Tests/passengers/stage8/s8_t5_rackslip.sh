#!/bin/bash
# Stage 8 round 8: the rack reveal's slip-past (PIE 2P, Lvl_PassengerRun, flying, no loose stowaway).
# Spawns a rack stowaway, puts the client at (30,-950) and the host at (-130,-1180), and the client grabs the case (real LMB).
# WALKIN=1: WALKAT s after the grab (default 0.4) the client walks into the rack step-out (110,-950) (real movement).
# SAMPLE=1: sample the client pawn (both machines) as WALKIN does, without walking.
# HX/HY/HLX/HLY: the host's spot and look point (default (-130,-1180) looking at (100,-950)); move it only for shots.
# SHOT=name: a cap8 shot SHOTAT s after the grab (default 1.0). TAG names the log lines.
# Client corrections are logged with p.NetShowCorrections 1 ("Error for" lines); the client pawn is sampled on both machines.
# Pass: "Pardon me! Coming through!" once, "slips past a crew member", "stops slipping past the crew" about 4 s in,
# no "boxed in" / "cowers" / "cornered" in the first 4 s, the stowaway ends up out of the rack, no big client corrections.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage8/s8_lib.sh
TAG=${TAG:-RS}; WALKIN=${WALKIN:-0}; WALKAT=${WALKAT:-0.4}; SHOT=${SHOT:-}; SHOTAT=${SHOTAT:-1.0}
HX=${HX:--130}; HY=${HY:--1180}; HLX=${HLX:-100}; HLY=${HLY:--950}
$B "client|p.NetShowCorrections 1" >/dev/null
$B "server|StowawaySpawn Rack" >/dev/null; sleep 1.2
py "d._lookers.clear(); d.teleport('client', 30, -950, 0); d.teleport('server', $HX, $HY, 45)"; sleep 1.2
py "d.look_at('client', (133,-950,80), True); d.look_at('server', ($HLX,$HLY,90), True)"; sleep 1
M=$(mark); echo "MARK $M"
py "s8.track(8, 0.25, '$TAG'); f5.grab('client', None)"; sleep 0.3
py "d._lookers.clear()"
# lag: the grab can miss; re-aim and press again until the server says it was found (the timings below start late then)
for g in 2 3 4; do
  for w in 1 2 3 4 5 6; do tail -n +$M $LOG | grep -aq "found (grabbed" && break 2; sleep 0.25; done
  echo "GRAB retry $g"; py "d.look_at('client', (133,-950,80), True)"; sleep ${AIMWAIT:-1.5}; py "d._lookers.clear(); f5.press('client','LeftMouseButton',0.15,0.0)"; sleep 0.3
done
T0=$(date +%s.%N)
if [ -n "$SHOT" ]; then sleep $SHOTAT; cap8 $SHOT >/dev/null; fi
if [ "$WALKIN" = 1 ] || [ "${SAMPLE:-0}" = 1 ]; then
  sleep $WALKAT
  [ "$WALKIN" = 1 ] && py "d.walk('client', 110, -950, look='forward', speed=1.0)"
  for i in $(seq 1 12); do py "import unreal; c=d.pawn('client'); h=d.pawn('server'); w=[p for p in s8._all('server', unreal.Character) if p.get_name().startswith('BP_FirstPerson') and p != h]; d.log('[S8] $TAG CLIENTPAWN client %s server %s' % (s8._f(c.get_actor_location()), s8._f(w[0].get_actor_location()) if w else '-'))"; sleep 0.15; done
fi
sleep 8
$B "client|p.NetShowCorrections 0" >/dev/null
tail -n +$M $LOG | grep -a "Stowaway\]\|Nobody:\|is stuck\|slips\|Error for\|CLIENTPAWN" | grep -av "Bridge\]" | sed 's/Location.*Actor:/Actor:/' | cut -c12-25,40-260
F=$(tail -n +$M $LOG | grep -a "Error for" | grep -aoE "is [0-9.]+ LocDiff" | awk '{n++; if ($2>m) m=$2} END{printf "corrections %d, largest %.1f cm", n, m}')
Z=$(tail -n +$M $LOG | grep -a "Error for" | grep -aoE "ClientLoc\(X=[-0-9.]+ Y=[-0-9.]+ Z=[-0-9.]+" | sed 's/.*Z=//' | sort -g | tail -1)
echo "SUMMARY $TAG: $F; highest client Z in a correction ${Z:-none}"
echo "--- stowaway (every 2nd sample)"
tail -n +$M $LOG | grep -a "\[S8\] ST $TAG " | awk 'NR%2==1' | cut -c55-130
