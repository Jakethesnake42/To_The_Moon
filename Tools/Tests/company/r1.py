"""Milestone 5 R1 test helpers (editor-operator, PIE): the results card's full statement scrolled, and its text read back.
scroll(name, where): 'end' / 'start' / an offset in px on name's statement ScrollBox. texts(name, tag): logs every visible
TextBlock of name's results widget that mentions the company (ledger strip and section), so the numbers can be checked
without a picture."""
import unreal
import cargo_driver as d
import rc


def log(m):
    unreal.log('[R1] ' + m)


def scroll(name, where='end'):
    n = 0
    for s in rc._in_world(name, unreal.ScrollBox):
        if where == 'end':
            s.scroll_to_end()
        elif where == 'start':
            s.scroll_to_start()
        else:
            s.set_scroll_offset(float(where))
        n += 1
    log('scroll %s %s: %d scroll box(es)' % (name, where, n))


KEYS = ('COMPANY', 'LEDGER', 'BANK', 'Opening', 'This run', 'Easy Credit', 'forgives', 'CREDIT HOLD', 'Gibby', 'Franchise',
        'FRANCHISE', 'Moon Movers', 'Test', 'NET', 'Closing', 'closing', 'opening')


def texts(name, tag='', allv=False):
    out = []
    for t in rc._in_world(name, unreal.TextBlock):
        try:
            s = str(t.get_text())
        except Exception:
            continue
        if not s.strip():
            continue
        if allv or any(k in s for k in KEYS):
            vis = t.is_visible()
            out.append('%s%s' % (s.replace('\n', ' / '), '' if vis else ' (hidden)'))
    log('TEXTS %s %s: %s' % (name, tag, ' | '.join(out)))
