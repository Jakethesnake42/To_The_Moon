#!/bin/bash
# F7a engine cap and coughs (F7a.4; checklist "Engine bay Holed"). One fresh cargo Cruise per MODE (field off, 45 s):
#   cap   host seated on AUTO; EngineBay Holed: lamps and red line, speed at the cap, coughs (log times); the knob to
#         1 DOOR, NavSputter: sounds, the cough feedback line, the DOOR feed (puffs) and a cockpit shot; Next step;
#         NavSputter long then RepairJob EngineBay box mid-cough: cap off, the red line Off at the top, coughs stop
#   red   AUTO off, NavInput lever 1.0 (past the red line) 25 s: speed, cough spacing; then fire: Fire on the Holed box,
#         NoFire: the cap stays; ShipDamage EngineBay Fixed: cap off
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source flight/f7a_lib.sh
$B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva'); import importlib, f6d; importlib.reload(f6d)"
MODE=${MODE:-cap}; T=${TAG:-c}
loadf7a; M0=$(mark); echo "MARK $M0 MODE=$MODE"
$B "server|EvaSuit off" "client|EvaSuit off"; sleep 0.3
FIELD=off lcruise; M=$(mark)
py "f7a.events('server'); f7a.events('client'); f7a.loose_start()"
case $MODE in
cap)
  py "f7a.seat('server')"; sleep 2
  py "d.teleport('client', 40, -2330, -90)"; sleep 0.5
  $B "server|ShipDamage EngineBay Holed"; sleep 1.2
  py "f7a.lamps('server','cap'); f7a.lamps('client','cap'); f7a.fd('server','cap'); f7a.track(36, 1.0, ('server',), '${T}S')"
  py "d.look_at('server',(-20,-2600,110), keep=True); d.look_at('client',(-20,-2600,110), keep=True)"; sleep 1; capl f7a${T}_redline_lamps
  py "p.use('server','FD_HullCamSelector')"; sleep 1.0
  py "d.look_at('server',(-151,-2564,86), keep=True); d.look_at('client',(-151,-2564,86), keep=True)"; sleep 1.0
  C=$(mark); $B "server|NavSputter"; sleep 0.15; py "f6d.feed_png('server','${T}_cough_door')"; snd client cough; snd server cough; ns client | grep -a "Fly feedback"
  capl f7a${T}_cough_monitor; sleep 1.5; py "f6d.feed_png('server','${T}_after_cough_door')"
  $B "client|NextStep on" "server|NextStep on"; sleep 1; capl f7a${T}_nextstep
  sleep 6
  R=$(mark); $B "server|NavSputter long"; sleep 0.3; $B "server|RepairJob EngineBay box"; sleep 1.5
  py "f7a.lamps('server','reseat'); f7a.lamps('client','reseat'); f7a.fd('server','reseat')"; capl f7a${T}_after_reseat
  sleep 12; py "f7a.fd('server','reseat12')"
  echo "COUGHS after the reseat: $(tail -n +$R $LOG | grep -a 'Engine cough #' | grep -avc 'over')";;
red)
  $B "server|NavAuto off" "server|NavInput 0 0 0 1.0"; sleep 0.5
  $B "server|ShipDamage EngineBay Holed"; py "f7a.track(25, 1.0, ('server',), '${T}R')"; sleep 25
  $B "server|NavInput 0 0 0 0.35"; sleep 1
  F=$(mark); $B "server|ShipDamage EngineBay Fire"; sleep 1; py "f7a.fd('server','fire')"
  $B "server|ShipDamage EngineBay NoFire"; sleep 1; py "f7a.fd('server','fireout'); f7a.lamps('server','fireout')"
  $B "server|ShipDamage EngineBay Fixed"; sleep 1; py "f7a.fd('server','fixed'); f7a.lamps('server','fixed')";;
esac
py "f7a.evcount('$MODE')"; sleep 0.5
since $M "\[FlyDamage\]\|LAMPS\|EVCOUNT\|NextStep\|Next step\|RepairJob\|junction\|\[F6D\].*feed\|FEED" | grep -av "Bridge\]" | cut -c30-300 | head -60
echo "COUGH times:"; tail -n +$M $LOG | grep -a "Engine cough #[0-9]* (" | cut -c13-24,60-200
