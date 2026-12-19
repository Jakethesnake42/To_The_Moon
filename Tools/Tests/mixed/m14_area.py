# Mixed runs 14a: list the actors in a box of the open level (args via globals: X0, X1, Y0, Y1, set by the caller line).
import unreal

box = globals().get('BOX', (-700, 700, -1400, 900))
acts = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
rows = []
for a in acts:
    l = a.get_actor_location()
    if box[0] <= l.x <= box[1] and box[2] <= l.y <= box[3]:
        b = a.get_actor_bounds(False)
        rows.append((str(a.get_folder_path()), a.get_actor_label(), a.get_class().get_name(), l, b[1]))
rows.sort()
for f, lab, cn, l, e in rows:
    out('  %-22s %-30s %-28s (%.0f, %.0f, %.0f) ext (%.0f, %.0f, %.0f)' % (f, lab, cn, l.x, l.y, l.z, e.x, e.y, e.z))
