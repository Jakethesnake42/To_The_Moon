#!/bin/bash
# Stage 11 art check 1 (the door lamp lit during the warning): shut the blown door with CYCLE (client on the room
# panel), then the host stands at DIST cm from the door looking at the lamp; EventBlowout; captures at intervals, each
# preceded by a log line with the lamp face mesh (LAMPSTATE) so the shot can be matched to on/off. Shots s11_<TAG>_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_lib.sh
TAG=${TAG:-L}; Y=${Y:-1612}
if [ "${CYCLE:-1}" = "1" ]; then py "d.teleport('server',0,-1400,-90); d.teleport('client',88,-1690,90)"; sleep 1.2; py "s11.hold('client','EVA_CyclePanel_Room',0.3)"; sleep 7; fi
py "d.teleport('server',0,-$Y,-90); d.look_at('server',(0,-423,297))"; py "d.teleport('client',88,-1780,90); d.look_at('client',(88,-1640,196))"; sleep 1.5
M=$(mark)
LS="a=s11.act('server','BO_SealWarn_Door'); t=s11.act('server','BO_SealWarn_TileRoom'); s11.log('LAMPSTATE %s door %s tile %s' % ('%s', [c.static_mesh.get_name() for c in a.get_components_by_class(unreal.StaticMeshComponent) if c.get_name()=='FaceMesh'], [c.static_mesh.get_name() for c in t.get_components_by_class(unreal.StaticMeshComponent) if 'Tile' in (c.static_mesh.get_name() if c.static_mesh else '')]))"
$B "server|EventBlowout"
for i in 1 2 3 4; do py "${LS//\'%s\', \[/\'$i\', [}"; cap11 s11_${TAG}_warn$i; done
sleep 4; tail -n +$M $LOG | grep -a "LAMPSTATE\|Warning (\|BURST" | cut -c40-260
