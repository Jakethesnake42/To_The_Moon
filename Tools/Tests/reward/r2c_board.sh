#!/bin/bash
# R2 last look: the departure board from the hold side, the terminal side and the edge, plus its text depth numbers.
# bash r2c_board.sh <tag>. PIE 2P on Lvl_PassengerRun. Shots Saved/Shots/RewardR2c/b_<tag>_*.png
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward/r2c_lib.sh
T=$1
py "d._lookers.clear(); d.teleport('server',150,-330,90); d.teleport('client',150,330,-90)"; sleep 1
py "d.look_at('server',(150,60,240),True); d.look_at('client',(150,60,240),True)"; sleep 1.5; r2c b_${T}_hold_terminal
py "d._lookers.clear(); d.teleport('server',300,-20,180); d.teleport('client',300,150,180)"; sleep 1
py "d.look_at('server',(150,60,250),True); d.look_at('client',(150,60,250),True)"; sleep 1.5; r2c b_${T}_edges
M=$(mark)
py "w=d.pc('server').get_world(); b=[a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor) if 'DepartureBoard' in a.get_name()][0]; [unreal.log('[R2C] BTXT %s %s Y %.1f X %.1f..%.1f Z %.1f..%.1f color %s' % (c.get_name(), c.get_class().get_name(), o.y, o.x-e.x, o.x+e.x, o.z-e.z, o.z+e.z, c.get_editor_property('text_render_color') if isinstance(c, unreal.TextRenderComponent) else '-')) for c in b.get_components_by_class(unreal.PrimitiveComponent) for (o,e,r) in [unreal.SystemLibrary.get_component_bounds(c)]]"
py "w=d.pc('server').get_world(); [unreal.log('[R2C] BFACE x%d z%d from y%d: %s' % (x, z, y0, (lambda h: '%.1f' % h.to_tuple()[4].y if h and h.to_tuple()[0] else 'miss')(unreal.SystemLibrary.line_trace_single(w, unreal.Vector(x,y0,z), unreal.Vector(x,60,z), unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)))) for x in (100,150,200) for z in (260,280,325) for y0 in (160,-40)]"
sleep 1; tail -n +$M $LOG | grep -a "R2C\] B\(TXT\|FACE\)" | grep -v Bridge | cut -c40-300
