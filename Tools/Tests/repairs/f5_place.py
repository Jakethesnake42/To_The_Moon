"""F5f placement (editor, not PIE) in the open level (Lvl_CargoRun / Lvl_PassengerRun): the repair locker, the two
extinguisher brackets and the poster (Art/FirstPlayable/README.md "Inside repairs" > placement). Run through
bridge_runpy.sh. Idempotent: deletes F5_* actors and re-places them. Each spot traces the hull wall at its height range
so nothing is buried by the hull arc. Prints the cable outlet's distance to every hole point (must be under 800)."""
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.EditorLevelLibrary.get_editor_world()
LVL = world.get_name()


def actors():
    return unreal.EditorLevelLibrary.get_all_level_actors()


for a in list(actors()):
    if a.get_actor_label().startswith('F5_'):
        eas.destroy_actor(a)


def wall_x(side, y, zs):
    """Nearest hull wall x along +-X from the centre line at y, over heights zs (min distance)."""
    best = None
    for z in zs:
        s = unreal.Vector(0, y, z); e = unreal.Vector(300 * side, y, z)
        h = unreal.SystemLibrary.line_trace_single(world, s, e, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [],
                                                    unreal.DrawDebugTrace.NONE, True)
        t = h.to_tuple()
        if t[0]:
            x = t[5].x
            out('  wall trace y %.0f z %.0f: x %.1f (%s)' % (y, z, x, t[9].get_actor_label() if t[9] else None))
            if best is None or abs(x) < abs(best):
                best = x
    return best


def rot(yaw):
    return unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)


def place(cls, label, side, y, z, zs, yaw):
    x = wall_x(side, y, zs)
    if x is None:
        x = 200.0 * side
    a = eas.spawn_actor_from_class(cls, unreal.Vector(x, y, z), rot(yaw))
    a.set_actor_label(label)
    return a


locker = place(unreal.RepairLocker, 'F5_RepairLocker', 1, -900, 35, (45, 100), -90)   # the hull arc at z 200 (x 196.7) only clips the board top, hidden
PAX = LVL == 'Lvl_PassengerRun'
if PAX:
    # Lvl_PassengerRun has no free starboard bay at y -900 or -565: the Gibby Fizz galley nook (165, -800) sat in the
    # locker's aft end (its tape and wrench pegs were inside the cabinet), and the luggage rack cage covers y -497..-703.
    # So the Fizz moves 55 cm aft (the -700 bay, between the rack and the -800 rib), the AFT bracket goes on the port wall
    # opposite (the hold cart stands 13 cm in front of it until the pre-flight cart check), and the poster goes on the
    # port wall at -835 (clear of the hold zone panel and seat 3A).
    for a in actors():
        if a.get_actor_label() == 'PX_GibbyFizz':
            l = a.get_actor_location()
            a.set_actor_location(unreal.Vector(l.x, -745.0, l.z), False, False)
            out('moved PX_GibbyFizz to (%.0f, -745, %.0f)' % (l.x, l.z))
    aft = place(unreal.ExtinguisherBracket, 'F5_Ext_AFT', -1, -565, 35, (100, 160), 90)   # the cart is in front below z 97
else:
    aft = place(unreal.ExtinguisherBracket, 'F5_Ext_AFT', 1, -565, 35, (65, 100, 160), -90)
aft.set_editor_property('debug_tag', 'AFT')
fwd = place(unreal.ExtinguisherBracket, 'F5_Ext_FWD', -1, -1365, 35, (65, 100, 160), 90)
fwd.set_editor_property('debug_tag', 'FWD')
PSIDE, PY = (-1, -835) if PAX else (1, -765)
px = wall_x(PSIDE, PY, (75, 105, 140))
poster = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(px if px else 200 * PSIDE, PY, 70), rot(-90 * PSIDE))
poster.set_actor_label('F5_Poster')
pc = poster.static_mesh_component
pc.set_static_mesh(unreal.load_asset('/Game/Art/FirstPlayable/Meshes/SM_Poster_PatchItUp'))
pc.set_collision_profile_name('NoCollision')
pc.set_editor_property('can_ever_affect_navigation', False)
pc.set_editor_property('cast_shadow', False)

# Reach check: cable outlet to every hole point
body = locker.get_editor_property('body')
outlet = body.get_socket_location('CableOutlet')
out('%s outlet (%.1f, %.1f, %.1f)' % (LVL, outlet.x, outlet.y, outlet.z))
for a in actors():
    c = a.get_class().get_name()
    if 'ZoneActor' in c:
        best = None
        for comp in a.get_components_by_class(unreal.StaticMeshComponent):
            if comp.does_socket_exist('Hole'):
                best = comp.get_socket_location('Hole'); break
        if best is None:
            out('  %s: no Hole socket' % a.get_actor_label()); continue
        d = (best - outlet).length()
        out('  %s hole (%.0f, %.0f, %.0f) dist %.0f cm %s' % (a.get_actor_label(), best.x, best.y, best.z, d, 'OK' if d <= 800 else 'TOO FAR'))
for a in actors():
    if a.get_actor_label().startswith('F5_'):
        l = a.get_actor_location(); r = a.get_actor_rotation()
        out('%s %s loc(%.1f,%.1f,%.1f) yaw %.0f' % (LVL, a.get_actor_label(), l.x, l.y, l.z, r.yaw))
