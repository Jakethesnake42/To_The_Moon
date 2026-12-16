#!/bin/bash
# Retest 8d: the client picks P-01 out of seat 1A, is teleported to a spot facing a wall or corner, walks into it and
# puts P-01 down. Pass: never inside the carrier (2D gap >= 68 cm), on the floor. Usage: px_r8d_putdown.sh x y yaw
cd $(dirname $0); source px_lib.sh
X=$1; Y=$2; YAW=$3
M=$(mark); echo "MARK $M"
loadpx
$B "server|MissionStart Passenger"; sleep 1.5
$B "server|PaxAboard P-01"; sleep 2; $B "server|PaxSeat P-01"; sleep 0.5
py "d.teleport('server',150,-1480,90)"
py "px.face('client','P-01',110,(1,0))"; sleep 1.2
py "px.aim('client','P-01',25)"; sleep 0.5
py "d.key('client','RightMouseButton')"; sleep 1.2
py "d._lookers.pop('client',None); d.teleport('client',$X,$Y,$YAW)"; sleep 1.2
py "d.set_view('client',-10,$YAW)"; sleep 0.3
py "import math; d.walk('client',$X+80*math.cos(math.radians($YAW)),$Y+80*math.sin(math.radians($YAW)),look=None)"; sleep 1.5
py "d.key('client','RightMouseButton')"; sleep 0.35
py "import math; s=d.server_pawn('client').get_actor_location(); a=px.pax(d.pc('server'))['P-01']; l=a.get_actor_location(); px.log('PUTDOWN facing ($X,$Y,$YAW) carrier %s pax %s gap2d %.0f dz %.0f attached %s' % (px._f(s), px._f(l), math.hypot(s.x-l.x,s.y-l.y), l.z-125, a.get_attach_parent_actor()))"; sleep 0.5
since $M "PUTDOWN\|picks\|carry mode\|no clear\|boxed\|last resort\|put down" | cut -c1-240
