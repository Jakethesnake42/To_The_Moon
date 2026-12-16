#!/bin/bash
# Retest S2: client braces on the surge warning, then disconnects (reconnect) during the warning: the surge must pop,
# the server's HUD line drops "(braced: ...)" and bracers go to 0.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
$R/rp_setup.sh
$B "server|NozzleToPort"; sleep 1
$B "@py|import cargo_driver as d; d.teleport('client',120,-270,-90)"; sleep 1.2
$B "@py|import rp; rp.auto_brace('client', 3.0, aim_at=(120,-400,185))"
$B "@py|import rp; rp.when('s.surge_state==unreal.RefuelSurgeState.WARNING and len(s.bracers)>0', \"log('S2 braced, client reconnecting'); unreal.SystemLibrary.execute_console_command(d.pc('server'), 'RefuelStatus', d.pc('server')); unreal.SystemLibrary.execute_console_command(d.pc('client'), 'reconnect', d.pc('client'))\", 60, 'S2a')"
mark S2_start
pump server 20
sleep 16
$B "@py|import rp; rp.auto_brace(None)"; sleep 0.5
$B "server|RefuelStatus"; sleep 0.5
$S/refuel/rp_cap.sh rp2_S2_after_disconnect_pop >/dev/null
$B "@py|import cargo_driver as d; d.install()"; sleep 0.5
mark S2_END
