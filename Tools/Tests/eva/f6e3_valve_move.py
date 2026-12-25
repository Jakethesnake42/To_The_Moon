"""F6e-3: move the JET TOP-UP valve in the loaded level out along its own +Z (the wall normal) by OUT cm.
Env-free: edit OUT / DO below via the bridge: f6e3_valve_move.run(out_cm, do) where do = 'info' | 'move' | 'save'."""
import unreal

def log(s):
    unreal.log('[F6E3] ' + s)

def valves():
    return [a for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
            if a.get_class().get_name() == 'EvaJetTopUpValve']

def run(out_cm=0.0, do='info'):
    lvl = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).get_current_level().get_outer().get_name()
    for v in valves():
        up = v.get_actor_up_vector()
        if do in ('move',):
            v.modify()
            v.set_actor_location(v.get_actor_location() + up * out_cm, False, False)
        log('VALVE %s %s loc (%.2f, %.2f, %.2f) rot %s up (%.2f, %.2f, %.2f)' % (lvl, v.get_actor_label(), v.get_actor_location().x,
            v.get_actor_location().y, v.get_actor_location().z, v.get_actor_rotation(), up.x, up.y, up.z))
    if do == 'save':
        # save_current_level() reports True without writing when the package is not dirty: force-save the map package.
        w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        log('SAVED %s' % unreal.EditorLoadingAndSavingUtils.save_packages([w.get_outermost()], False))
