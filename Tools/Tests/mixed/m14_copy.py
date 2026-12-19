# Mixed runs 14a, step A (run in Lvl_CargoRun): select the cargo kit and copy it to the clipboard.
# Then load Lvl_PassengerRun and run m14_paste.py.
import unreal

KIT = ['PF_TieDown_L1', 'PF_TieDown_R1', 'PF_TieDown_L2', 'PF_TieDown_R2', 'PF_TieDown_L3', 'PF_TieDown_R3',
       'HoldVolume', 'PF_Check_Straps', 'Crate_C-01_Small', 'Crate_C-03_Fragile', 'Crate_C-04_Heavy']
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.EditorLevelLibrary.get_editor_world()
if world.get_name() != 'Lvl_CargoRun':
    out('REFUSE: open level is %s' % world.get_name())
else:
    sel = [a for a in eas.get_all_level_actors() if a.get_actor_label() in KIT]
    out('found %d of %d: %s' % (len(sel), len(KIT), sorted(a.get_actor_label() for a in sel)))
    eas.set_selected_level_actors(sel)
    unreal.SystemLibrary.execute_console_command(world, "EDIT COPY")
    eas.select_nothing()
    out('copied')
