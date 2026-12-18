#!/bin/bash
# F7a shots for Jake and art-director (cargo level, 2P PIE). Fresh cargo Cruise (field off): host seated, MissionHUD off.
#  1 ThrusterLeft Broken, AUTO on (12 deg lean): the pilot's view out of the windshield with the hood lamps (f7a_s_lean),
#    and the lamp column close up (f7a_s_lamps; LAMPPOS logs the lamps' world spots).
#  2 EngineBay Holed: the quadrant with the red line (f7a_s_redline).
#  3 Fixed both; on to Docking: during the back-in the client stands at the station screen (f7a_s_dock_label) and STATION
#    logs the station screen's Channel parameter (6 = DOCK).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; source flight/f7a_lib.sh
loadf7a; M0=$(mark); echo "MARK $M0"
FIELD=off lcruise; M=$(mark)
py "f7a.seat('server')"; sleep 2; py "d.teleport('client', 40, -2330, -90)"
$B "server|MissionHUD" "client|MissionHUD"; $B "server|ShipDamage ThrusterLeft Broken"; sleep 5
py "c=f7a.console('server'); [f7a.log('LAMPPOS %s %s' % (x.get_name(), x.get_world_location())) for x in c.get_components_by_class(unreal.StaticMeshComponent) if x.get_name() in ('ThrusterLampL','ThrusterLampR','EngineLimitLamp','ThrottleRedLine')]"
sleep 0.5; LP=$(tail -n +$M $LOG | grep -a "LAMPPOS ThrusterLampL" | tail -1 | sed 's/.*x: \([-0-9.]*\), y: \([-0-9.]*\), z: \([-0-9.]*\).*/\1,\2,\3/'); echo "LAMP L at $LP"
py "d.look_at('server',(-58,-2700,190), keep=True)"; sleep 1; capl f7a_s_lean
py "d.look_at('server',($LP), keep=True)"; sleep 1; capl f7a_s_lamps
$B "server|ShipDamage EngineBay Holed"; sleep 1.5
RL=$(tail -n +$M $LOG | grep -a "LAMPPOS ThrottleRedLine" | tail -1 | sed 's/.*x: \([-0-9.]*\), y: \([-0-9.]*\), z: \([-0-9.]*\).*/\1,\2,\3/')
py "d.look_at('server',($RL), keep=True)"; sleep 1; capl f7a_s_redline
$B "server|ShipDamage ThrusterLeft Fixed" "server|ShipDamage EngineBay Fixed"
toarrive $M 120; A=$(mark)
waitlog $A "phase turnaround -> back-in" 60
py "d.teleport('client', 152, -1760, 90); d.look_at('client', (152,-1644,180), keep=True)"; sleep 2
py "import unreal
for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc('client'), unreal.Actor):
    if 'Dock' in a.get_class().get_name() and 'Station' in a.get_class().get_name():
        for m in a.get_components_by_class(unreal.StaticMeshComponent):
            for i in range(m.get_num_materials()):
                mt = m.get_material(i)
                if isinstance(mt, unreal.MaterialInstanceDynamic):
                    f7a.log('STATION %s %s slot %d Channel %.0f' % (a.get_name(), m.get_name(), i, mt.get_scalar_parameter_value('Channel')))"
capl f7a_s_dock_label
$B "server|MissionHUD" "client|MissionHUD"
tail -n +$M $LOG | grep -a "LAMPPOS\|STATION" | cut -c40-250
