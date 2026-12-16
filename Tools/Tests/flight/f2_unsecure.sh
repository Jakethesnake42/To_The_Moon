#!/bin/bash
# In Cruise: host unstraps C-01 at its tie-down and unclamps the cart (real Use presses), then C-01 to (100,-760).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/flight/f2_lib.sh
M=$(mark)
TD=${1:-PF_TieDown_L1}
$B "@py|$P; d.stop('server'); p.go('server','$TD')"; sleep 1.2
$B "@py|$P; p.use('server','$TD',1.9)"; sleep 2.8
$B "@py|$P; d.stop('server'); p.go('server','PF_CartBay')"; sleep 1.2
$B "@py|$P; p.use('server','PF_CartBay',1.4)"; sleep 2.5
$B "@py|$P; p.place('C-01',100,-760)"; sleep 1
$B "@py|$P; d.stop('server'); d.teleport('server',-20,-850,0); d.teleport('client',-20,-1050,0)"; sleep 2
$B "@py|$P; d.dump('unsecured')"; sleep 0.5
since $M "Use\|strap\|Strap\|clamp\|Clamp\|refus\|placed\|DUMP\|C-0\|CART" | cut -c30-240 | head -30
