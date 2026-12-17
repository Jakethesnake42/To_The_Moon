"""Hide/show a level actor (by label) in one PIE world: set sys.argv-like globals HIDE_WHO, HIDE_LABEL, HIDE_ON first."""
import unreal, pie_console_bridge as bridge
def hide(who, label, on=True):
    pc = bridge._local_pie_pcs()[who]
    for a in unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.Actor):
        if a.get_actor_label() == label or a.get_name() == label:
            a.set_actor_hidden_in_game(on)
            unreal.log('[F3] %s %s in %s' % ('hid' if on else 'showed', label, who))
            return a
    unreal.log('[F3] no %s in %s' % (label, who))
