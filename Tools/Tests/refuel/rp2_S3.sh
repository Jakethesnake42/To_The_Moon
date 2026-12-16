#!/bin/bash
# Retest S3: the host lets go of the pump handle during the surge warning, nobody braces: the surge still pops and the
# spill bill is the full 92 (80 L x 0.4 + 60 cleaning), not 60.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
$R/rp_setup.sh
$B "server|NozzleToPort"; sleep 1
$B "@py|import rp; rp.when('s.surge_state==unreal.RefuelSurgeState.WARNING', \"d._keys[:] = [x for x in d._keys if x[1] != 'server']; unreal.SystemLibrary.execute_console_command(d.pc('server'), 'Input.-key E', d.pc('server')); log('S3 host let go of the handle in the warning')\", 60, 'S3')"
mark S3_start
pump server 30
sleep 14
$B "server|RefuelStatus"; sleep 0.5
$B "server|RefuelFill 100"; sleep 1
$B "@py|import cargo_driver as d; d.teleport('client',0,-900,90)"; sleep 1
depart server 1.4 client; sleep 4
$B "server|PayoutStatus"; sleep 1
mark S3_END
