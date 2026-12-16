#!/bin/bash
# Stage 5 F3-F6 (departure bills), each from a clean unload (rp_setup.sh), debug fills for speed:
# F3 leave short (RefuelFill 60): 3 s hold + buzzer, emergency top-up + tanker call-out.
# F4 drive off with the nozzle seated (NozzleToPort, RefuelFill 100): rip, jolt, 400.
# F5 client left on the berth at departure: crew quarters + depot crew shuttle fee.
# F6 nozzle dropped on the berth (hose left out): 150, nozzle back in the holster.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/refuel/rp_lib.sh
ledger() { $B "server|MissionStatus" "server|PayoutStatus"; sleep 1; }
# F3
$R/rp_setup.sh; mark F3_start
$B "server|RefuelFill 60"; sleep 1
depart server 3.6 client; sleep 1.6
$S/refuel/rp_cap.sh rp1_F3_depart_short_holding >/dev/null; sleep 3
ledger; mark F3_END
# F4
$R/rp_setup.sh; mark F4_start
$B "server|NozzleToPort"; sleep 1; $B "server|RefuelFill 100"; sleep 1
$B "@py|import rp; rp.track(5, 0.1, 'F4_rip')"
depart server 3.6 client; sleep 3.1
$S/refuel/rp_cap.sh rp1_F4_rip >/dev/null; sleep 2
ledger; $B "@py|import rp; rp.state('F4 after')"; sleep 0.5; mark F4_END
# F5
$R/rp_setup.sh; mark F5_start
$B "server|RefuelFill 100"; sleep 1
$B "@py|import cargo_driver as d, pf_driver as p; d.teleport('client',0,200,90); p.go('server','PF_LaunchKey')"; sleep 1.5
$B "@py|import pf_driver as p; p.use('server','PF_LaunchKey',3.6)"; sleep 5
$B "@py|import cargo_driver as d; d.dump('F5 after')"; ledger
$S/refuel/rp_cap.sh rp1_F5_client_shuttled >/dev/null; mark F5_END
# F6
$R/rp_setup.sh; mark F6_start
take_nozzle client 1.5
$B "@py|import cargo_driver as d; d.walk('client',-100,100,look='forward',timeout=5)"; sleep 4
$B "@py|import cargo_driver as d; d.key('client','LeftMouseButton')"; sleep 1.5
$B "@py|import rp; rp.state('F6 dropped')"; sleep 0.3
$B "server|RefuelFill 100"; sleep 1
depart server 3.6 client; sleep 5
ledger; $B "@py|import rp; rp.state('F6 after')"; sleep 0.5; mark F6_END
