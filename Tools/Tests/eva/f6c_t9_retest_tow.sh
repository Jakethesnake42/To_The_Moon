#!/bin/bash
# F6c retest (PIE 2P, Lvl_CargoRun, lag 100/2 unless LAG=0), after 9f670e1. Host rescues the client.
# DRAG: grab, self-reel, walk in: tow ends "back inside", no 100 fee; no "over the tow budget" and no corrections.
# HUD: grab again: shots of "HOLDING <name>" (rescuer) and "ADRIFT BEACON 0:xx TOWED BY <name>: hang on" (towed);
#      EvaBeacon 3 on the towed one: the tug variant while held.
# RESCUER: grab again, EvaUnclip on the host, EvaBeacon 1 on the host (tug for the host only): "Tow: ... (the rescuer is back inside)" within a
#      tick, the client floats free. Shots f6c_h*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
NL=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/net_lag.sh
loadf6b; $B "@py|import importlib, f6c; importlib.reload(f6c)"; sleep 0.3
F="import f6c, f6b, usetrace as u"
M=$(mark); echo "MARK $M"
$B "server|ttm.Eva.PerfLog 1" "client|ttm.Eva.PerfLog 1"; $B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.5
lmanual >/dev/null
[ "${LAG:-1}" = "1" ] && { $NL 100 2; sleep 1; }
outpair() { py "d.teleport('server',60,-1000,90); d.teleport('client',-60,-1000,90)"; sleep 1.0
  $B "client|EvaOut"; sleep 2.0; $B "server|EvaOut"; sleep 2.5; $B "client|EvaUnclip"; sleep 1.0; }
grabpair() { py "$F; u.put_still('server',-60,-250,420); u.put_still('client',-60,-130,420)"; sleep 0.6; py "import f6c; f6c.aim_grab('server','client')"; sleep 1.0; }
[ -n "$ONLY" ] || {
echo "DRAG $(mark)"; outpair; grabpair
py "$F; f6c.ptrack(15,0.25,'DRAG')"; py "d.set_view('server',0,-90); d.key('server','R',11)"; sleep 11.5
py "d.walk('server',20,-900,look='forward')"; sleep 4; $B "server|EvaAdriftStatus"; sleep 0.5
echo "HUD $(mark)"; outpair; grabpair; py "import f6c; f6c.aim('client','server')"; sleep 0.8; capl f6c_h1_holding_towed_by
$B "client|EvaBeacon 3"; sleep 4.5; capl f6c_h2_towed_tug_variant; sleep 8; $B "server|EvaAdriftStatus"; sleep 0.5
}
echo "RESCUER $(mark)"; py "d.teleport('client',-60,-1000,90)"; sleep 1; outpair; grabpair
# EvaTugNow takes every adrift crew member (the towed one too), so the host's own beacon calls the tug for the host only
$B "server|EvaUnclip"; sleep 1.0; $B "server|EvaBeacon 1"; sleep 4; py "import f6c; f6c.pair('rescuer adrift, holding')"; sleep 7.5
py "import f6c; f6c.where('client','after rescuer pickup'); f6c.quarters_check('server','rescuer')"; py "import f6c; f6c.pair('after rescuer pickup')"; $B "server|EvaAdriftStatus"; sleep 0.5; capl f6c_h3_rescuer_tugged
py "d.teleport('client',-60,-1000,90)"; sleep 1; $B "client|EvaIn"; sleep 1.5
$B "server|MissionStatus"; sleep 0.5
[ "${LAG:-1}" = "1" ] && $NL 0 0
tail -n +$M $LOG | grep -a "^[A-Z]* [0-9]\|\[EVA\] Tow\|safe\|Tug\|tug\|Fee recorded\|AdriftStatus:  \|\[F6C\] \(after\|QUARTERS\|aim\|PAIR\)\|budget\|wall is in the way\|did not trust\|corrected" | grep -av "Bridge\]\|Drive\]\|teleport" | cut -c1-30,40-300
