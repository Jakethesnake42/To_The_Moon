# Mixed runs 14a: dump the cargo kit (tie-downs, hold volumes, straps check, crates, bags) of the open level.
# Run with bridge_runpy.sh; prints one line per actor via out().
import unreal

world = unreal.EditorLevelLibrary.get_editor_world()
out('LEVEL %s' % world.get_name())
acts = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()


def line(a, extra=''):
    l = a.get_actor_location()
    r = a.get_actor_rotation()
    b = a.get_actor_bounds(False)
    out('  %-28s %-34s loc (%.0f, %.0f, %.0f) yaw %.0f ext (%.0f, %.0f, %.0f) folder %s %s' % (
        a.get_actor_label(), a.get_class().get_name(), l.x, l.y, l.z, r.yaw, b[1].x, b[1].y, b[1].z,
        a.get_folder_path(), extra))


for a in acts:
    cn = a.get_class().get_name()
    lab = a.get_actor_label()
    if cn == 'TieDownPoint' or 'TieDown' in lab:
        line(a)
    elif cn == 'HoldVolume':
        line(a, 'rack=%s' % a.get_editor_property('bLuggageRack'))
    elif 'Strap' in lab or 'Straps' in cn:
        line(a)
    else:
        comp = a.get_component_by_class(unreal.load_class(None, '/Script/ToTheMoon.CargoItemComponent'))
        if comp:
            ids = ''
            for p in ('CargoId', 'ItemId', 'DisplayId'):
                try:
                    ids = str(comp.get_editor_property(p))
                    break
                except Exception:
                    pass
            line(a, 'id=%s manifest=%s' % (ids, comp.get_editor_property('bCountsOnManifest') if hasattr(comp, 'get_editor_property') else '?'))
