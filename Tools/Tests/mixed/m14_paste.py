# Mixed runs 14a, step B (run in Lvl_PassengerRun after m14_copy.py in Lvl_CargoRun): paste the cargo kit, report where it landed.
import unreal

KIT = ['PF_TieDown_L1', 'PF_TieDown_R1', 'PF_TieDown_L2', 'PF_TieDown_R2', 'PF_TieDown_L3', 'PF_TieDown_R3',
       'HoldVolume', 'PF_Check_Straps', 'Crate_C-01_Small', 'Crate_C-03_Fragile', 'Crate_C-04_Heavy']
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.EditorLevelLibrary.get_editor_world()
if world.get_name() != 'Lvl_PassengerRun':
    out('REFUSE: open level is %s' % world.get_name())
else:
    have = [a.get_actor_label() for a in eas.get_all_level_actors() if a.get_actor_label() in KIT]
    if have:
        out('REFUSE: already here: %s' % have)
    else:
        eas.select_nothing()
        unreal.SystemLibrary.execute_console_command(world, 'EDIT PASTE')
        sel = eas.get_selected_level_actors()
        out('pasted %d' % len(sel))
        for a in sel:
            l = a.get_actor_location()
            out('  %-22s %-24s (%.0f, %.0f, %.0f) folder %s' % (a.get_actor_label(), a.get_class().get_name(), l.x, l.y, l.z, a.get_folder_path()))
        eas.select_nothing()
