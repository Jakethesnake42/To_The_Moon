#!/bin/bash
# 14d: drop the Heavy C-04 at speed onto the lying clock (O-01). Expect exactly 1 more dent on the clock.
# Run right after m14d_b2.sh (the clock lies in the hold). Env: VZ (down speed, cm/s, default 700), H (drop height above the clock, cm), SFX.
cd "$(dirname "$0")/.."; source blowout/s11_lib.sh >/dev/null 2>&1; M14SHOTS=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Mixed14d; source mixed/m14_lib.sh
Q="import importlib, m14d, m14probe, cargo_driver as d; importlib.reload(m14d)"
q() { $B "@py|$Q; $1" >/dev/null; sleep ${2:-0.6}; }
since() { tail -n +$1 $LOG | grep -a "$2" | grep -av "Bridge\]" | cut -c12-24,30-300; }
VZ=${VZ:-700}; H=${H:-130}
M=$(mark)
$B "server|CrateStatus"; sleep 1; echo "before: $(since $M 'O-01 Kowalski' | tail -1)"
# park it first (moving it off its tie-down releases the strap lock), then put it above the clock's middle and fire it down in one call
q "c=m14d.item('server','Clock').get_actor_location(); m14probe.place('C-04', c.x+60, c.y-250, 60, 0)" 1.5
if [ -n "${VX:-}" ]; then
  # shove: C-04 on the deck DX cm to +x of the lying clock's middle (its bounds), fired at it along -x at VX cm/s
  q "b=m14d.item('server','Clock').get_actor_bounds(False)[0]; m14probe.place('C-04', b.x+${DX:-170}, b.y, ${Z:-45}, 0); r=m14probe._items('server')['C-04'].get_editor_property('RootComponent'); r.set_physics_linear_velocity(unreal.Vector(-$VX,0,0)); m14d.log('SHOVE C-04 at %d cm/s from %d cm (%.0f,%.0f)' % ($VX, ${DX:-170}, b.x, b.y))" 0.4
else
q "a=m14d.item('server','Clock'); c=a.get_actor_location()+a.get_actor_up_vector()*${MID:-90}; m14probe.place('C-04', c.x, c.y, c.z+$H, 0); r=m14probe._items('server')['C-04'].get_editor_property('RootComponent'); r.set_physics_linear_velocity(unreal.Vector(0,0,-$VZ)); m14d.log('DROP C-04 at %d cm/s from %.0f cm above (%.0f,%.0f)' % ($VZ, $H, c.x, c.y))" 0.4
fi
q "d._lookers.clear(); c=m14d.item('server','Clock').get_actor_location(); d.teleport('server', c.x+40, c.y-220, 90); d.teleport('client', c.x+130, c.y-180, 120); d.look_at('server', (c.x, c.y, c.z+20), True); d.look_at('client', (c.x, c.y, c.z+20), True)" 3
cap14 m14d_B_clock_knock${SFX:-}
M2=$(mark); $B "server|CrateStatus"; sleep 1
since $M "DROP\|SHOVE\|O-01\|C-04.*\(HARD\|dent\|knock\)" | grep -av "CrateStatus" | cut -c1-260
echo "after: $(since $M2 'O-01 Kowalski' | tail -1)"
echo "DONE $(mark)"
