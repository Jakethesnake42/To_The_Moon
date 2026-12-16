#!/bin/bash
# Test A (checklist core) after pf_setup.sh: every outcome in one run, then the launch key (2 s release, then 3 s).
# Done: door (host shuts, latches, signs). Faked: gyro (client signs, gyro off). Came undone: straps (3 strapped,
# signed, one unstrapped). Done-not-signed: hose (client unplugs, no sign). Skipped: cart.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh
P="import pf_driver as p, cargo_driver as d"
# hose: client outside, unplug (aim at the plate, clear of the nozzle), back inside
$B "@py|$P; d.teleport('client',40,-310)"; sleep 0.8
$B "@py|$P; p.use_pt('client',(95,-395,210),1.3)"; sleep 2.2
$B "@py|$P; d.stop('client'); d.teleport('client',0,-1000,-90)"; sleep 0.8
# door: shut, latch, try the button while latched (client), sign (host)
$B "@py|$P; p.go('server','PF_DoorButton_Inside')"; sleep 0.8
$B "@py|$P; p.use('server','PF_DoorButton_Inside',0.2)"; sleep 2.2
$B "@py|$P; p.go('server','PF_DoorLatch')"; sleep 0.8
$B "@py|$P; p.use('server','PF_DoorLatch',1.8)"; sleep 2.5
$B "@py|$P; p.go('client','PF_DoorButton_Inside', 70)"; sleep 0.8
$B "@py|$P; p.use('client','PF_DoorButton_Inside',0.2)"; sleep 1
$B "@py|$P; p.go('server','PF_Check_Door')"; sleep 0.8
$B "@py|$P; p.use('server','PF_Check_Door',0.2)"; sleep 1
# gyro: client fakes it
$B "@py|$P; d.stop('client'); p.go('client','PF_Check_Gyro')"; sleep 0.8
$B "@py|$P; p.use('client','PF_Check_Gyro',0.2)"; sleep 1
# straps: host L1 + L3, client R2, client signs, host unstraps L1
$B "@py|$P; d.stop('server'); d.stop('client'); d.teleport('server',15,-690); d.teleport('client',-15,-990)"; sleep 0.8
$B "@py|$P; p.use('server','PF_TieDown_L1',1.8); p.use('client','PF_TieDown_R2',1.8)"; sleep 2.6
$B "@py|$P; d.stop('server'); d.teleport('server',15,-1210)"; sleep 0.8
$B "@py|$P; p.use('server','PF_TieDown_L3',1.8)"; sleep 2.6
$B "@py|$P; d.stop('client'); p.go('client','PF_Check_Straps')"; sleep 0.8
$B "@py|$P; p.use('client','PF_Check_Straps',0.2)"; sleep 1
$B "@py|$P; d.stop('server'); d.teleport('server',15,-690)"; sleep 0.8
$B "@py|$P; p.use('server','PF_TieDown_L1',1.2)"; sleep 2
$B "@py|$P; d.stop('server'); d.stop('client'); p.state('A before key')" "server|ChecklistStatus" "client|ChecklistStatus"; sleep 1.5
# launch key: 2 s hold with unsigned items does nothing, then a full 3 s hold launches
$B "@py|$P; p.go('server','PF_LaunchKey')"; sleep 0.8
$B "@py|$P; p.use('server','PF_LaunchKey',2.0)"; sleep 3
$B "@py|$P; p.state('A after 2 s key')"; sleep 0.5
$B "@py|$P; p.use('server','PF_LaunchKey',3.4)"; sleep 4.5
$B "@py|$P; d.stop('server'); p.state('A after launch')" "server|ChecklistStatus" "client|ChecklistStatus" "server|MissionStatus"; sleep 1.5
