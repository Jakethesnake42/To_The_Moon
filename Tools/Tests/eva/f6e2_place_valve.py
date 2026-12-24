"""F6e-2: place an EvaJetTopUpValve beside the rear-door CYCLE panel (AEvaAirlockControl) in the loaded map.
Copies the panel's rotation, attach parent and tags; offsets it along the wall (the panel's local Y: the controls face +Z
out of the wall with +X down) by OFFSET cm, the side away from the door frame. Leaves Airlock empty. Run with
MAP set (load + place) and DO = 'info' | 'place'. Logs [F6E2] lines."""
import unreal

MAP = globals().get('MAP', '/Game/Maps/Test/Lvl_CargoRun')
DO = globals().get('DO', 'info')
OFFSET = globals().get('OFFSET', 45.0)
SIDE = globals().get('SIDE', 1.0)

def log(s):
    unreal.log('[F6E2] ' + s)

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if les.get_current_level() is None or unreal.EditorLevelLibrary.get_editor_world().get_path_name().split('.')[0] != MAP:
    les.load_level(MAP)
world = unreal.EditorLevelLibrary.get_editor_world()
acts = eas.get_all_level_actors()

def cls(a):
    return a.get_class().get_name()

panels = [a for a in acts if cls(a) == 'EvaAirlockControl']
valves = [a for a in acts if cls(a) == 'EvaJetTopUpValve']
rings = [a for a in acts if 'Ring' in cls(a) or 'DRing' in a.get_actor_label() or 'Ring' in a.get_actor_label()]
for p in panels:
    par = p.get_attach_parent_actor()
    log('%s panel %s | loc %s | rot %s | parent %s | tags %s | label %s' % (MAP.split('/')[-1], p.get_name(),
        p.get_actor_location(), p.get_actor_rotation(), par.get_name() if par else None, list(p.tags), p.get_actor_label()))
    try:
        log('   role %s' % p.get_editor_property('role'))
    except Exception as e:
        pass
for r in rings:
    log('ring-ish %s %s %s' % (r.get_name(), cls(r), r.get_actor_location()))
for v in valves:
    log('existing valve %s %s' % (v.get_name(), v.get_actor_location()))

if DO == 'place':
    # the CYCLE panel: the one whose label or role says CYCLE / rear, else the first
    pick = None
    for p in panels:
        s = (p.get_actor_label() + ' ' + str(getattr(p, 'tags', ''))).lower()
        try:
            s += ' ' + str(p.get_editor_property('role')).lower()
        except Exception:
            pass
        if 'cyclepanel_hold' in p.get_actor_label().lower():
            pick = p
    pick = pick or (panels[0] if panels else None)
    if not pick:
        log('no CYCLE panel')
    elif valves and not globals().get('REPLACE'):
        log('valve already there: %s' % valves[0].get_name())
    else:
        for old in valves:
            log('removing %s at %s' % (old.get_name(), old.get_actor_location())); eas.destroy_actor(old)
        rot = pick.get_actor_rotation()
        right = unreal.MathLibrary.get_right_vector(rot)
        loc = pick.get_actor_location() + right * (OFFSET * SIDE) + unreal.Vector(0, 0, globals().get('ZUP', 0.0))
        vcls = unreal.load_class(None, '/Script/ToTheMoon.EvaJetTopUpValve')
        v = eas.spawn_actor_from_class(vcls, loc, rot)
        v.set_actor_label('EvaJetTopUpValve')
        v.tags = list(pick.tags)
        par = pick.get_attach_parent_actor()
        if par:
            v.attach_to_actor(par, '', unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, False)
        log('placed %s at %s rot %s parent %s tags %s (panel %s at %s)' % (v.get_name(), v.get_actor_location(), v.get_actor_rotation(),
            v.get_attach_parent_actor().get_name() if v.get_attach_parent_actor() else None, list(v.tags), pick.get_name(), pick.get_actor_location()))

if DO == 'save':
    log('save %s: %s' % (MAP, unreal.EditorLoadingAndSavingUtils.save_current_level()))
