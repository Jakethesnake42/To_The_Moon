"""Stage 12 retest helpers (editor-operator, 16 Dec): icon sizes and an audio watcher.
Logs as "LogPython: [S12R] ...". Load after s12_lib.sh's loads12: import s12r."""
import sys
import time
import unreal
import cargo_driver as d
import px


def log(msg):
    unreal.log("[S12R] " + msg)


def sizes(tag=''):
    """Both worlds: each passenger's face/want billboard element BaseSizeX/Y (half size) and the full size in cm."""
    lines = ['SIZES %s' % tag]
    for name in ('server', 'client'):
        try:
            pc = d.pc(name)
        except Exception:
            continue
        for pid, a in sorted(px.pax(pc).items()):
            row = []
            for k in ('MoodIcon', 'WantIcon'):
                c = a.get_editor_property(k)
                els = c.get_editor_property('elements') if c else []
                if not els:
                    row.append('%s=none' % k); continue
                e = els[0]
                bx, by = e.get_editor_property('base_size_x'), e.get_editor_property('base_size_y')
                rel = c.get_relative_location() if hasattr(c, 'get_relative_location') else c.relative_location
                row.append('%s half %.1fx%.1f -> %.0f cm at rel (%.0f,%.0f,%.0f) scale %.2f vis %s' % (
                    k, bx, by, 2 * bx, rel.x, rel.y, rel.z, c.get_component_scale().x if hasattr(c, 'get_component_scale') else c.get_world_scale().x, c.is_visible()))
            lines.append(' %s %s: %s' % (name, pid, ' | '.join(row)))
    log('\n'.join(lines))


# ---- audio watcher: au.Debug.ListWaves in a world the frame its cup count changes
_aw = {}


def audiowatch(seconds=20.0, tag=''):
    _aw.clear()
    _aw.update(dict(until=time.time() + seconds, tag=tag, last={}, n=0))
    old = getattr(sys, '_s12r_aw_handle', None)
    if old is not None:
        unreal.unregister_slate_post_tick_callback(old)
    sys._s12r_aw_handle = unreal.register_slate_post_tick_callback(_awtick)
    log('AUDIOWATCH %s start %.0fs' % (tag, seconds))


def _awtick(dt):
    if not _aw:
        return
    for name in ('server', 'client'):
        try:
            pc = d.pc(name)
            n = len(unreal.GameplayStatics.get_all_actors_of_class(pc, unreal.PaperCup))
        except Exception:
            continue
        last = _aw['last'].get(name)
        _aw['last'][name] = n
        if last is not None and n != last:
            log('AUDIOWATCH %s %s cups %d -> %d: ListWaves' % (_aw['tag'], name, last, n))
            unreal.SystemLibrary.execute_console_command(pc, 'au.Debug.ListWaves', pc)
    if time.time() >= _aw['until']:
        log('AUDIOWATCH %s done' % _aw['tag'])
        _aw.clear()
