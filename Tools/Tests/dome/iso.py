# Editor-only isolate: hide every level actor (temporarily, not saved) except those whose label starts with one of
# ISO_KEEP prefixes; ISO_KEEP = None shows everything again. Run through bridge_runpy with a wrapper that sets ISO_KEEP.
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
keep = globals().get('ISO_KEEP')
n = 0
for a in eas.get_all_level_actors():
    lab = a.get_actor_label()
    hide = keep is not None and not any(lab.startswith(k) for k in keep)
    a.set_is_temporarily_hidden_in_editor(hide)
    n += 0 if hide else 1
out('ISO shown %d (keep %s)' % (n, keep))
