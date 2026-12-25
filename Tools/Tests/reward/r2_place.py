"""Reward loop R2 placement (editor-operator): the Wish Book lectern, the GATE CLOSED shutter, the OPEN THE GATE lever on
the Gate 3 deck, and the two cabin decor sockets in the cockpit. Same spots in Lvl_CargoRun and Lvl_PassengerRun.
Idempotent: removes earlier R2_* actors first. Run from the bridge in the open editor with the level loaded:
  import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward'); import r2_place; r2_place.place()
then save the level. World notes (both levels): the deck (E2_GateDeck, top z 35) runs Y -398 (ship) to about 1000
(terminal); the terminal-side rail gap is X -155..155 at Y 1000 with the terminal wall at Y 1006; players spawn at
(+-150, -250) by the hold door."""
import math
import unreal

# the Gate 3 deck
LECTERN = ((520.0, 80.0, 35.0), None)          # yaw: placard (+X) toward the hold's rear door (brief N6)
DOOR = (0.0, -408.0)
SHUTTER = ((0.0, 975.0, 35.0), -90.0, 320.0 / 300.0)   # +X toward the deck; Y scale fits the 310 gap plus the rail posts
LEVER = ((-210.0, 870.0, 35.0), -90.0)        # the puller (+X) stands on the deck side
# the cockpit (attached to the cockpit shell)
BOBBLE = ((-96.0, -2822.0, 135.0), 78.0)       # left end of the pilot's glare shield under the pillar root (R2 recheck: 12 cm left, clear of the windshield), +X toward the pilot's eye
LAVA = ((105.0, -2415.0, 192.0), -90.0, 1.0)   # rear bulkhead (face Y -2415), over the starboard jump seat, by the door
HULL = 'SL_CockpitShell'


def _log(s):
    unreal.log('[R2P] ' + s)


def _sub():
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def _find(label):
    for a in _sub().get_all_level_actors():
        if a.get_actor_label() == label:
            return a
    return None


def _spawn(cls_name, label, loc, yaw, scale=(1.0, 1.0, 1.0)):
    cls = unreal.load_class(None, '/Script/ToTheMoon.' + cls_name)
    a = _sub().spawn_actor_from_class(cls, unreal.Vector(*loc), unreal.Rotator(0.0, 0.0, yaw))
    a.set_actor_label(label)
    a.set_actor_scale3d(unreal.Vector(*scale))
    a.modify()
    _log('%s %s at %s yaw %.1f scale %s' % (label, cls_name, loc, yaw, scale))
    return a


def clear():
    n = 0
    for a in list(_sub().get_all_level_actors()):
        if a.get_actor_label().startswith('R2_'):
            _sub().destroy_actor(a)
            n += 1
    _log('cleared %d' % n)


def place():
    clear()
    (lx, ly, lz), _ = LECTERN
    yaw = math.degrees(math.atan2(DOOR[1] - ly, DOOR[0] - lx))
    _spawn('WishBookLectern', 'R2_WishBookLectern', (lx, ly, lz), yaw)
    loc, yaw, sy = SHUTTER
    _spawn('HangarGateShutter', 'R2_GateShutter', loc, yaw, (1.0, sy, 1.0))
    loc, yaw = LEVER
    _spawn('HangarGateLever', 'R2_GateLever', loc, yaw)
    hull = _find(HULL)
    loc, yaw = BOBBLE
    b = _spawn('CompanyDecorSocket', 'R2_Decor_Bobblehead', loc, yaw)
    b.set_editor_property('item_id', 'DECOR_Bobblehead')
    loc, yaw, s = LAVA
    l = _spawn('CompanyDecorSocket', 'R2_Decor_LavaLamp', loc, yaw, (s, s, s))
    l.set_editor_property('item_id', 'DECOR_LavaLamp')
    for a in (b, l):
        a.set_actor_location(a.get_actor_location(), False, False)  # reruns the construction (decor meshes)
        if hull:
            a.attach_to_actor(hull, '', unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD,
                              unreal.AttachmentRule.KEEP_WORLD, False)
    _log('decor attached to %s' % (hull.get_actor_label() if hull else 'NOTHING (no %s)' % HULL))
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
    _log('saved %s' % unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name())


def report():
    for lab in ('R2_WishBookLectern', 'R2_GateShutter', 'R2_GateLever', 'R2_Decor_Bobblehead', 'R2_Decor_LavaLamp'):
        a = _find(lab)
        if not a:
            _log('MISSING %s' % lab)
            continue
        o, e = a.get_actor_bounds(False)
        p = a.get_attach_parent_actor()
        _log('%s at %s rot %s scale %s bounds centre (%.0f,%.0f,%.0f) ext (%.0f,%.0f,%.0f) parent %s' % (
            lab, a.get_actor_location(), a.get_actor_rotation(), a.get_actor_scale3d(), o.x, o.y, o.z, e.x, e.y, e.z,
            p.get_actor_label() if p else '-'))
