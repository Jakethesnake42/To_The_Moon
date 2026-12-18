"""Mission report card (RunResultsWidget, PR 34) test helpers (editor-operator, PIE). Buttons are found by their label
text inside name's own results widget and clicked by broadcasting OnClicked (no OS input). page(name) reads the
PageSwitcher (0 summary, 1 full statement)."""
import unreal
import cargo_driver as d


def log(m):
    unreal.log('[RC] ' + m)


def _owner(o):
    o = o.get_outer() if o else None
    while o is not None:
        if isinstance(o, unreal.RunResultsWidget):
            return o
        o = o.get_outer()
    return None


def _in_world(name, cls):
    world = d.pc(name).get_world()
    res = []
    for x in unreal.ObjectIterator(cls):
        try:
            if x.get_world() == world and _owner(x) is not None:
                res.append(x)
        except Exception:
            pass
    return res


def _label(b):
    try:
        c = b.get_child_at(0)
        if isinstance(c, unreal.TextBlock):
            return str(c.get_text())
        for t in unreal.ObjectIterator(unreal.TextBlock):
            if t.get_outer() == b.get_outer() and t.get_parent() == b:
                return str(t.get_text())
    except Exception as e:
        return 'err %s' % e
    return '?'


def buttons(name):
    return [(b, _label(b)) for b in _in_world(name, unreal.Button)]


def page(name):
    sw = _in_world(name, unreal.WidgetSwitcher)
    return [s.get_active_widget_index() for s in sw]


def state(tag=''):
    log('%s server page %s buttons %s | client page %s buttons %s' % (tag, page('server'), [l for _, l in buttons('server')],
        page('client'), [l for _, l in buttons('client')]))


def press(name, text):
    """Click the button on name's card whose label contains text (case-insensitive)."""
    n = 0
    for b, l in buttons(name):
        if text.lower() in l.lower() and b.is_visible():
            b.on_clicked.broadcast(); n += 1
    log('press %s "%s": %d click(s)' % (name, text, n))
