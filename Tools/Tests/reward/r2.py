"""Reward loop R2 test helpers (editor-operator), driven from the PIE bridge:
  import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward'); import r2
book(machine, 'Next'|'Prev'|'Close') presses a local Wish Book button through its UFUNCTION (the same handler a mouse
click runs). Never ORDER, RETURN or CANCEL this way: those send RPCs, and an RPC called from editor Python in PIE crashes
the editor or is lost (Docs/Gotchas.md). Use the console commands WishBookOrder/Return/Cancel on that machine instead, shown(machine) logs whether the book is open, decor(machine) logs the decor sockets."""
import unreal
import cargo_driver as d


def _log(s):
    unreal.log('[R2] ' + s)


def widget(machine):
    pc = d.pc(machine)
    for w in unreal.ObjectIterator(unreal.UserWidget):
        try:
            if w.get_class().get_name().find('WishBook') >= 0 and w.get_owning_player() == pc and w.is_in_viewport():
                return w
        except Exception:
            pass
    return None


def book(machine, button):
    if button not in ('Next', 'Prev', 'Close'):
        _log('BOOK %s: %s refused here (RPC; use the console command)' % (machine, button))
        return
    w = widget(machine)
    if not w:
        _log('BOOK %s: not open' % machine)
        return
    w.call_method('Handle%sClicked' % button)
    _log('BOOK %s pressed %s' % (machine, button))


def shown(machine, tag=''):
    _log('SHOWN %s %s %s' % (tag, machine, widget(machine) is not None))


def decor(machine, tag=''):
    for a in unreal.GameplayStatics.get_all_actors_of_class(d.pc(machine), unreal.CompanyDecorSocket):
        vis = []
        for c in a.get_components_by_class(unreal.StaticMeshComponent):
            vis.append('%s:%d' % (c.get_name(), 1 if c.is_visible() else 0))
        _log('DECOR %s %s %s %s' % (tag, machine, a.get_editor_property('item_id'), ' '.join(vis)))


def bank(tag=''):
    gs = unreal.GameplayStatics.get_game_state(d.pc('server'))
    _log('BANKQ %s' % tag)
    unreal.SystemLibrary.execute_console_command(d.pc('server'), 'CompanyList', d.pc('server'))


# R2 recheck: the lever's ratchet sound, frame by frame. ratchet_watch(secs) logs "[R2] RATCHET t=<s> <machine> play=<0|1>"
# whenever a machine's ratchet audio starts or stops, plus "[R2] RATCHET END" after secs.
_rw = {}


def _levers():
    out = []
    for m in ('server', 'client'):
        try:
            w = d.pc(m).get_world()
            for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.HangarGateLever):
                out.append((m, a))
        except Exception:
            pass
    return out


def _rw_tick(dt):
    import time
    t = time.time() - _rw['t0']
    for m, a in _rw['levers']:
        playing = 0
        for c in a.get_components_by_class(unreal.AudioComponent):
            if c.is_playing():
                playing = 1
        if _rw['last'].get(m) != playing:
            _rw['last'][m] = playing
            _log('RATCHET t=%.3f %s play=%d' % (t, m, playing))
    if t > _rw['secs']:
        unreal.unregister_slate_post_tick_callback(_rw['h'])
        _log('RATCHET END')


def ratchet_watch(secs=6.0):
    import time
    if _rw.get('h'):
        try:
            unreal.unregister_slate_post_tick_callback(_rw['h'])
        except Exception:
            pass
    _rw.update(t0=time.time(), secs=secs, levers=_levers(), last={})
    _log('RATCHET watch %d levers' % len(_rw['levers']))
    _rw['h'] = unreal.register_slate_post_tick_callback(_rw_tick)
