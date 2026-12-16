"""F1: shortens each level HoldVolume so it ends where the flight deck starts (y -1360); CargoToHold drop spots used to land on the pilot seat. Loads, fixes and saves both test levels."""
import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
DECK_Y = -1360.0   # flight deck starts here (deck floor x -180 from the console at -1550, plus a margin)
for lvl in ('/Game/Maps/Test/Lvl_PassengerRun', '/Game/Maps/Test/Lvl_CargoRun'):
    les.load_level(lvl)
    for a in eas.get_all_level_actors():
        if isinstance(a, unreal.HoldVolume):
            b = a.get_component_by_class(unreal.BoxComponent)
            e = b.get_editor_property('box_extent'); c = b.get_world_location()
            near = c.y + e.y; far = c.y - e.y
            out('%s %s before: y %.1f..%.1f (centre %.1f ext %.1f)' % (lvl.split('_')[-1], a.get_actor_label(), near, far, c.y, e.y))
            if far < DECK_Y:
                ne = (near - DECK_Y) / 2.0
                a.modify(); b.modify()
                b.set_editor_property('box_extent', unreal.Vector(e.x, ne, e.z))
                a.set_actor_location(unreal.Vector(a.get_actor_location().x, near - ne + (a.get_actor_location().y - c.y), a.get_actor_location().z), False, False)
                c2 = b.get_world_location(); e2 = b.get_editor_property('box_extent')
                out('   after: y %.1f..%.1f' % (c2.y + e2.y, c2.y - e2.y))
    out('%s saved %s' % (lvl, les.save_current_level()))
