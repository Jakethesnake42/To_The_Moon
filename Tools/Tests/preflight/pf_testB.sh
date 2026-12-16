#!/bin/bash
# Test B (straps, cart clamp, fuel port) on Lvl_CargoRun after pf_setup.sh noplace.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh
P="import pf_driver as p, cargo_driver as d"
$B "@py|$P; p.place('C-01',0,-670); p.place('C-02',145,-950,90); p.place('C-03',-145,-1250,90)"; sleep 1.5
# B1 too far: L2 has no crate within 160 cm (C-02 is 225 cm away)
$B "@py|$P; d.teleport('server',15,-990)"; sleep 0.8
$B "@py|$P; p.use('server','PF_TieDown_L2',1.8)"; sleep 2.2
# B2 strap C-01 at L1, then R1 (C-01 is in reach of both): already strapped
$B "@py|$P; d.stop('server'); d.teleport('server',-30,-760)"; sleep 0.8
$B "@py|$P; p.use('server','PF_TieDown_L1',1.8)"; sleep 2.4
$B "@py|$P; p.use('server','PF_TieDown_R1',1.8)"; sleep 2.2
# B3 held: client holds C-03, host tries L3
$B "@py|$P; d.stop('server'); d.teleport('server',15,-1150); d.teleport('client',-40,-1300)"; sleep 0.8
$B "@py|$P; d.look_at('client','C-03',keep=True)"; sleep 0.3
$B "@py|$P; d.key('client','LeftMouseButton',hold=3.5)"; sleep 1.0
$B "@py|$P; p.use('server','PF_TieDown_L3',1.8)"; sleep 3.0
$B "@py|$P; d.stop('client')"; sleep 1.5
# B4 moving: kick C-02 as the host presses at R2
$B "@py|$P; d.stop('server'); d.teleport('server',-15,-990)"; sleep 0.8
$B "@py|$P; p.aim('server','PF_TieDown_R2')"; sleep 0.4
$B "@py|$P; p.kick('C-02',0,-300); d.key('server','E',hold=1.8)"; sleep 2.5
# B5 strap C-02 (settled) and C-03; band on both screens
$B "@py|$P; p.use('server','PF_TieDown_R2',1.8)"; sleep 2.4
$B "@py|$P; d.stop('server'); d.teleport('server',15,-1210)"; sleep 0.8
$B "@py|$P; p.use('server','PF_TieDown_L3',1.8)"; sleep 2.4
$B "@py|$P; d.stop('server'); p.state('B strapped C-01 C-02 C-03')"; sleep 0.5
# B6 grab a strapped crate (client) and shove it (client walks into C-02)
$B "@py|$P; d.teleport('client',40,-950,0)"; sleep 0.8
$B "@py|$P; d.look_at('client','C-02',keep=True)"; sleep 0.3
$B "@py|$P; d.key('client','LeftMouseButton',hold=1.0)"; sleep 1.5
$B "@py|$P; d.stop('client'); p.compare(('C-02',),'before shove'); d.walk('client',200,-950,look='forward',timeout=3)"; sleep 3.5
$B "@py|$P; p.compare(('C-02',),'after shove'); p.state('B after shove')"; sleep 0.5
$S/cap_pie.sh pf1_B01_strapped_bands >/dev/null
# B7 unstrap C-02: released where it is
$B "@py|$P; d.stop('client'); d.teleport('server',-15,-990)"; sleep 0.8
$B "@py|$P; p.use('server','PF_TieDown_R2',1.2)"; sleep 2.0
$B "@py|$P; d.stop('server'); p.compare(('C-02',),'after unstrap')"; sleep 1.5
$B "@py|$P; p.compare(('C-02',),'1.5 s after unstrap')"; sleep 0.3
# B8 cart clamp with no cart in the bay, unclamp, cart into the bay, clamp, grab the clamped cart
$B "@py|$P; p.go('server','PF_CartBay')"; sleep 0.8
$B "@py|$P; p.use('server','PF_CartBay',1.3)"; sleep 2.0
$B "@py|$P; p.state('B clamp, no cart')"; sleep 0.3
$B "@py|$P; p.use('server','PF_CartBay',1.3)"; sleep 2.0
$B "@py|$P; d.stop('server'); p.place('CART',140,-1400,90)"; sleep 1.5
$B "@py|$P; p.use('server','PF_CartBay',1.3)"; sleep 2.0
$B "@py|$P; d.stop('server'); d.teleport('client',30,-1400,0)"; sleep 0.8
$B "@py|$P; d.look_at('client','CART',keep=True)"; sleep 0.3
$B "@py|$P; d.key('client','LeftMouseButton',hold=1.0)"; sleep 1.5
$B "@py|$P; d.stop('client'); p.state('B cart clamped in bay')" "server|ChecklistStatus"; sleep 1
$S/cap_pie.sh pf1_B02_cart_clamped >/dev/null
# B9 nozzle: unplug pops it
$B "@py|$P; d.teleport('client',40,-310)"; sleep 0.8
$B "@py|$P; p.use_pt('client',(95,-395,210),1.3)"; sleep 1.3
$B "@py|$P; p.compare(('NOZZLE',),'0.3 s after unplug')"; sleep 2.5
$B "@py|$P; d.stop('client'); p.compare(('NOZZLE',),'3 s after unplug')"; sleep 0.3
$S/cap_pie.sh pf1_B03_nozzle_popped >/dev/null
# B10 MissionStart puts everything back
$B "server|MissionStart Cargo"; sleep 2.5
$B "@py|$P; p.state('B after MissionStart')" "server|ChecklistStatus"; sleep 1
