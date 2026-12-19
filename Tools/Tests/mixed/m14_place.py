# Mixed runs 14a, step C (Lvl_PassengerRun): move the pasted kit pieces that collide with passenger-level things.
# - PF_TieDown_R2: (80, -950) is inside the LUGGAGE rack frame (x 24..180, y -1003..-797); move aft along the rail.
# - Crate_C-03_Fragile: (120, 40) is under the DEPARTURES board; move to the starboard strip, off the gate-to-door line.
import unreal

MOVES = {'PF_TieDown_R2': unreal.Vector(80, -1100, 35), 'Crate_C-03_Fragile': unreal.Vector(350, -60, 36)}
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.EditorLevelLibrary.get_editor_world()
if world.get_name() != 'Lvl_PassengerRun':
    out('REFUSE: open level is %s' % world.get_name())
else:
    for a in eas.get_all_level_actors():
        lab = a.get_actor_label()
        if lab in MOVES:
            old = a.get_actor_location()
            a.set_actor_location(MOVES[lab], False, False)
            n = a.get_actor_location()
            out('moved %s (%.0f, %.0f, %.0f) -> (%.0f, %.0f, %.0f)' % (lab, old.x, old.y, old.z, n.x, n.y, n.z))
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() == 'HoldVolume':
            out('HoldVolume %s rack=%s' % (a.get_actor_label(), a.get_editor_property('bLuggageRack')))
    out('dirty: %s' % [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()])
