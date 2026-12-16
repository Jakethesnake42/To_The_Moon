#!/bin/bash
# Test B part 2 (after pf_setup.sh noplace): grab refusals on a strapped crate and a clamped cart, shove a strapped
# crate, unstrap without a jump, nozzle pop. Grab is a toggle: one press grabs, the next drops.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; B=$S/bridge_send.sh
P="import pf_driver as p, cargo_driver as d"
$B "@py|$P; p.place('C-01',-145,-650); p.place('C-02',145,-950,90); p.place('C-03',-145,-1250,90); p.place('CART',140,-1400,90)"; sleep 1.5
$B "@py|$P; d.teleport('server',-15,-990)"; sleep 0.8
$B "@py|$P; p.use('server','PF_TieDown_R2',1.8)"; sleep 2.4
$B "@py|$P; d.stop('server'); d.teleport('server',15,-1210)"; sleep 0.8
$B "@py|$P; p.use('server','PF_TieDown_L3',1.8)"; sleep 2.4
$B "@py|$P; d.stop('server'); p.go('server','PF_CartBay')"; sleep 0.8
$B "@py|$P; p.use('server','PF_CartBay',1.3)"; sleep 2.0
$B "client|log LogCargoPhysics Verbose" "@py|$P; d.stop('server'); d.teleport('client',30,-950,0)"; sleep 0.8
$B "@py|$P; d.look_at('client','C-02',keep=True)"; sleep 0.4
$B "@py|$P; d.key('client','LeftMouseButton',hold=0.2)"; sleep 1.0
$B "@py|$P; d.teleport('client',30,-1400,0)"; sleep 0.8
$B "@py|$P; d.look_at('client','CART',keep=True)"; sleep 0.4
$B "@py|$P; d.key('client','LeftMouseButton',hold=0.2)"; sleep 1.0
$B "client|log LogCargoPhysics Log" "@py|$P; d.stop('client'); p.state('B2 strapped + clamped, grabs tried')"; sleep 0.5
# shove: client walks into C-02 from the centre line
$B "@py|$P; d.teleport('client',20,-950,0)"; sleep 0.8
$B "@py|$P; p.compare(('C-02','CART'),'before shove'); d.walk('client',200,-950,look='forward',timeout=3)"; sleep 3.5
$B "@py|$P; p.compare(('C-02','CART'),'after shove')"; sleep 0.3
$S/cap_pie.sh pf1_B01_strapped_bands >/dev/null
# unstrap C-02: released where it is, no jump
$B "@py|$P; d.stop('client'); d.teleport('client',100,-700); d.teleport('server',-15,-990)"; sleep 0.8
$B "@py|$P; p.use('server','PF_TieDown_R2',1.2)"; sleep 1.6
$B "@py|$P; d.stop('server'); p.compare(('C-02',),'0.3 s after unstrap')"; sleep 1.5
$B "@py|$P; p.compare(('C-02',),'1.8 s after unstrap'); p.state('B2 after unstrap')"; sleep 0.5
# nozzle pop
$B "@py|$P; d.teleport('client',40,-310)"; sleep 0.8
$B "@py|$P; p.use_pt('client',(95,-395,210),1.3)"; sleep 1.6
$B "@py|$P; p.compare(('NOZZLE',),'0.3 s after unplug')"; sleep 2.5
$B "@py|$P; d.stop('client'); p.compare(('NOZZLE',),'3 s after unplug')"; sleep 0.3
$S/cap_pie.sh pf1_B03_nozzle_popped >/dev/null
