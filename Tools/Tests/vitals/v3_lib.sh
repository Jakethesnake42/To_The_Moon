#!/bin/bash
# Stage 17 V3 (spectating, the dead list, the all-dead end, the Lone Crew Policy) PIE helpers. Source after v2go (2P or
# NP=3) on Lvl_CargoRun. Shots go to Saved/Shots/Vitals3 (cap3 <name>); sl <mark> prints the V3 log lines since a mark.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v2_lib.sh
source $SH2/names.sh
V3S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals3
sl() { tail -n +$1 $LOG | grep -a "\[Spectate\]\|\[Gibby\]\|CREW LOST\|has died\|\[Ship\] Calm\|TOTAL LOSS\|TOWED\|Crew: \|returned to sender\|Returned to sender\|DIED\|Payout\] \|MissionStart" | grep -av "Bridge\|Cmd:" | cut -c12-24,40-230; }
v3py() { $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals'); import importlib, v3; importlib.reload(v3); $1"; }
# eyesmove <tag>: the client watches the host in EYES; the host walks a loop, turns, crouches; sampled 9 s
eyesmove() {
  local tag=$1; v3py "v3.sample('$tag', 9)"
  py "d.teleport('server',0,-1000,90)"; sleep 0.5
  py "d.key('server','W',2.0)"; sleep 0.4; py "d.turn('server', 90, 1.2)" 2>/dev/null || py "d.set_view('server',0,180)"; sleep 1.6
  py "d.key('server','LeftControl',1.5); d.key('server','W',1.5)"; sleep 1.8; py "d.key('server','C',1.2)"; sleep 1.5
  py "d.set_view('server',-20,270)"; py "d.key('server','S',1.2)"; sleep 2
  sleep 2; python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v3_stats.py /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals3/data/$tag.csv 1.0
}
# drift <tag>: the host goes out (EvaOut), unclips, pushes off; the client watches (sampled 26 s); shots in SHOULDER at the end
drift() {
  local tag=$1 M=$(mark); $B "server|EvaOut"; sleep 2; $B "server|EvaUnclip"; sleep 0.5; py "d.set_view('server',0,90)"; sleep 0.3
  v3py "v3.sample('$tag', 26)"; local i; for i in 1 2 3; do py "d.key('server','SpaceBar',0.15)"; sleep 0.6; done
  sleep 22; py "d.key('client','SpaceBar',0.15)"; sleep 1.5; cap3 v3_drift_${tag} >/dev/null; sleep 2
  local dist=$(tail -n 100 $LOG | grep -a "m from the hull" | tail -1 | grep -o "[0-9]* m from the hull")
  $B "server|AdriftStatus"; sleep 0.6; tail -n +$M $LOG | grep -a "ADRIFT\|Tug\|from the hull\|m out" | grep -av "Bridge\|PA\]" | cut -c12-24,40-200 | tail -3
  python /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/v3_stats.py /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals3/data/$tag.csv 3.0
  python - <<PY
import csv, math
r=[{k:float(v) for k,v in x.items()} for x in csv.DictReader(open('C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals3/data/$tag.csv'))]
print('host camera from the ship centre line at the end: %.0f m (x %.0f, y %.0f, z %.0f)' % (math.hypot(r[-1]['tx'], r[-1]['tz']-150)/100 if True else 0, r[-1]['tx'], r[-1]['ty'], r[-1]['tz']))
PY
}
# cont: press CONTINUE on the host's results card
cont() { py "ws=[w for w in unreal.ObjectIterator(unreal.RunResultsWidget) if w.get_owning_player()==d.pc('server')]; ws[0].call_method('HandleContinueClicked') if ws else unreal.log('[V3] no results widget')"; sleep 2; }
cap3() { capl "$1" >/dev/null; sleep 0.3; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/$1_*.png $V3S/; echo "SHOT $1"; }
# bodies: every crew body (server copy): name, owner, place, vitals state
bodies() { v2py "import cargo_driver as d; [unreal.log('[V2] BODY %s %s owner %s' % (c.get_name(), c.get_actor_location(), c.player_state.get_player_name() if c.player_state else None)) for c in unreal.GameplayStatics.get_all_actors_of_class(d.pc('server'), unreal.Character) if 'FirstPerson' in c.get_name()]"; sleep 0.5; grep -a "\[V2\] BODY" $LOG | grep -v "py ok" | tail -${1:-3} | cut -c50-240 | sed 's/<Struct[^{]*//'; }
# --- V4 money helpers
# details: open FULL STATEMENT on the host's results card
details() { py "ws=[w for w in unreal.ObjectIterator(unreal.RunResultsWidget) if w.get_owning_player()==d.pc('${1:-server}')]; ws[0].call_method('HandleDetailsClicked') if ws else unreal.log('[V3] no results widget')"; sleep 1; }
# ps: the host's PayoutStatus, fee and bonus lines
ps() { local m=$(mark); $B "server|PayoutStatus"; sleep 0.9; tail -n +$m $LOG | grep -av "Bridge\]\|Cmd:" | sed 's/.*ToTheMoonPlayerState_0\] //' | grep -v "^Server:"; }
# bank: CompanyList's first line
bank() { local m=$(mark); $B "server|CompanyList"; sleep 0.9; tail -n +$m $LOG | grep -a "| bank" | head -1 | sed 's/.*Franchise/Franchise/' | cut -c1-120; }
# sscroll <frac>: scroll every results-card scroll box on the host world (0 top, 1 end)
sscroll() { py "sb=[s for s in unreal.ObjectIterator(unreal.ScrollBox) if 'WBP_RunResults' in s.get_path_name() and 'UEDPIE_0' not in s.get_path_name()]; [s.set_scroll_offset(s.get_scroll_offset_of_end()*${1:-1}) for s in sb]; unreal.log('[V3] scroll boxes %d' % len(sb))"; sleep 0.6; }
